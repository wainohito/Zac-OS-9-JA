#include "tamper.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace tamper {

static const char TIMER[] = "inspectan-scheduled.timer";
static const char *const WEEKDAYS[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };

static QString configHome() {
	const QString env = qEnvironmentVariable("XDG_CONFIG_HOME");
	return env.isEmpty() ? QDir::homePath() + "/.config" : env;
}

static QString agentPath() {
	const QString found = QStandardPaths::findExecutable("inspectan-agent");
	return found.isEmpty() ? QStringLiteral("/usr/bin/inspectan-agent") : found;
}

QString offerMarker() {
	const QString env = qEnvironmentVariable("INSPECTAN_OFFER_MARKER");
	return env.isEmpty() ? QStringLiteral("/var/lib/zacos9/offer-tamper") : env;
}

bool shouldOffer(bool markerExists, bool asked, bool inspectanInstalled) {
	return markerExists && !asked && !inspectanInstalled;
}

bool installed() {
	return !QStandardPaths::findExecutable("inspectan-agent").isEmpty();
}

bool windowInstalled() {
	return !QStandardPaths::findExecutable("inspectan-gui").isEmpty();
}

QString settingsPath() {
	return configHome() + "/inspectan/settings.json";
}

QString unitDir() {
	return configHome() + "/systemd/user";
}

QString socketPath() {
	const QString env = qEnvironmentVariable("INSPECTAN_SOCKET");
	return env.isEmpty() ? QStringLiteral("/run/inspectan/inspectan.sock") : env;
}

static QJsonObject readSettings() {
	QFile f(settingsPath());
	if (!f.open(QIODevice::ReadOnly)) {
		return QJsonObject();
	}
	return QJsonDocument::fromJson(f.readAll()).object();
}

QJsonObject schedule() {
	QJsonObject s{ { "enabled", false }, { "frequency", "weekly" }, { "weekday", 0 },
		{ "day", 1 }, { "hour", 12 }, { "minute", 0 } };
	const QJsonObject saved = readSettings().value("schedule").toObject();
	for (auto it = saved.begin(); it != saved.end(); ++it) {
		s.insert(it.key(), it.value());
	}
	return s;
}

static int number(const QJsonObject &o, const char *key, int fallback) {
	const QJsonValue v = o.value(key);
	return v.isDouble() ? v.toInt() : v.isString() ? v.toString().toInt() : fallback;
}

QString onCalendar(const QJsonObject &sc) {
	const QString time = QString::asprintf("%02d:%02d:00", number(sc, "hour", 12), number(sc, "minute", 0));
	const QString frequency = sc.value("frequency").toString();
	if (frequency == "weekly") {
		const int day = ((number(sc, "weekday", 0) % 7) + 7) % 7;
		return QString("%1 *-*-* %2").arg(QLatin1String(WEEKDAYS[day]), time);
	}
	if (frequency == "monthly") {
		return QString::asprintf("*-*-%02d ", number(sc, "day", 1)) + time;
	}
	return "*-*-* " + time;
}

QString serviceUnit(const QString &agent) {
	return "[Unit]\nDescription=Inspectan scheduled scan\n\n"
		"[Service]\nType=oneshot\nExecStart=" + agent + " scan --scheduled\n";
}

QString timerUnit(const QJsonObject &sc) {
	return "[Unit]\nDescription=Inspectan scheduled scan\n\n"
		"[Timer]\nOnCalendar=" + onCalendar(sc) + "\nPersistent=true\n\n"
		"[Install]\nWantedBy=timers.target\n";
}

static bool save(const QString &path, const QByteArray &data, QString *error) {
	QDir().mkpath(QFileInfo(path).path());
	QSaveFile f(path);
	if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
		*error = QString("%1: %2").arg(path, f.errorString());
		return false;
	}
	return true;
}

bool writeSchedule(bool on, QString *error) {
	QJsonObject settings = readSettings();
	QJsonObject sc = schedule();
	sc.insert("enabled", on);
	settings.insert("schedule", sc);
	return save(settingsPath(), QJsonDocument(settings).toJson(QJsonDocument::Indented), error) &&
		save(unitDir() + "/inspectan-scheduled.service", serviceUnit(agentPath()).toUtf8(), error) &&
		save(unitDir() + "/" + TIMER, timerUnit(sc).toUtf8(), error);
}

std::vector<QStringList> systemctlCommands(bool on) {
	std::vector<QStringList> commands{ { "--user", "daemon-reload" } };
	if (on) {
		commands.push_back({ "--user", "enable", "--now", TIMER });
		commands.push_back({ "--user", "restart", TIMER });
	} else {
		commands.push_back({ "--user", "disable", "--now", TIMER });
	}
	return commands;
}

bool scheduleOn() {
	return QFileInfo::exists(unitDir() + "/timers.target.wants/" + TIMER);
}

Status parseStatus(const QByteArray &line) {
	Status s;
	const QJsonObject o = QJsonDocument::fromJson(line).object();
	if (o.value("type").toString() != "status") {
		return s;
	}
	s.valid = true;
	s.baseline = o.value("baseline").toBool();
	s.running = o.value("running").toBool();
	s.lastResult = o.value("last_result").toString();
	s.lastScanMs = static_cast<qint64>(o.value("last_scan_at").toDouble());
	return s;
}

}
