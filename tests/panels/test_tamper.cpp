/*
 * The Security control panel's tamper check (shell/panels/tamper.cpp):
 * the schedule written as Inspectan's own window writes it, settings kept,
 * and Inspectan's status reply.
 */
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <cstdio>

#include "tamper.h"

static int fails;

static void check(bool ok, const char *what) {
	std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	fails += !ok;
}

static QByteArray read(const QString &path) {
	QFile f(path);
	return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

int main(int argc, char **argv) {
	QCoreApplication app(argc, argv);
	QTemporaryDir root;
	qputenv("XDG_CONFIG_HOME", root.path().toUtf8());
	using namespace tamper;

	/* OnCalendar=, as inspectan-gui's on_calendar() writes it. */
	check(onCalendar({ { "frequency", "daily" }, { "hour", 7 }, { "minute", 5 } }) == "*-*-* 07:05:00",
		"daily");
	check(onCalendar({ { "frequency", "weekly" }, { "weekday", 6 }, { "hour", 23 }, { "minute", 30 } }) ==
		"Sun *-*-* 23:30:00", "weekly, Sunday");
	check(onCalendar({ { "frequency", "monthly" }, { "day", 3 }, { "hour", 12 }, { "minute", 0 } }) ==
		"*-*-03 12:00:00", "monthly");
	check(onCalendar({ { "frequency", "weekly" }, { "weekday", "2" }, { "hour", "9" }, { "minute", "0" } }) ==
		"Wed *-*-* 09:00:00", "numbers written as strings still count");

	/* Nothing saved: a weekly check, Monday at noon, off. */
	const QJsonObject fresh = schedule();
	check(fresh.value("frequency").toString() == "weekly" && !fresh.value("enabled").toBool() &&
		onCalendar(fresh) == "Mon *-*-* 12:00:00", "the panel's first schedule is weekly");

	/* Turning it on keeps what Inspectan's window saved. */
	QDir().mkpath(root.path() + "/inspectan");
	QFile s(settingsPath());
	s.open(QIODevice::WriteOnly);
	s.write(R"({"indicator":"menubar","schedule":{"enabled":false,"frequency":"daily","hour":8,"minute":15}})");
	s.close();
	QString error;
	check(writeSchedule(true, &error) && error.isEmpty(), "the schedule is written");
	const QJsonObject saved = QJsonDocument::fromJson(read(settingsPath())).object();
	check(saved.value("indicator").toString() == "menubar", "other settings are kept");
	const QJsonObject sc = saved.value("schedule").toObject();
	check(sc.value("enabled").toBool() && sc.value("frequency").toString() == "daily" &&
		sc.value("hour").toInt() == 8, "turned on, with the frequency the window chose");
	const QByteArray timer = read(unitDir() + "/inspectan-scheduled.timer");
	check(timer.contains("OnCalendar=*-*-* 08:15:00\n") && timer.contains("Persistent=true") &&
		timer.contains("WantedBy=timers.target"), "the timer unit");
	check(read(unitDir() + "/inspectan-scheduled.service").contains(" scan --scheduled\n"),
		"the service unit runs a scheduled scan");
	check(writeSchedule(false, &error) &&
		!QJsonDocument::fromJson(read(settingsPath())).object().value("schedule").toObject()
			.value("enabled").toBool(), "turned off again");

	const auto on = systemctlCommands(true);
	check(on.size() == 3 && on[0] == QStringList({ "--user", "daemon-reload" }) &&
		on[1] == QStringList({ "--user", "enable", "--now", "inspectan-scheduled.timer" }),
		"turning on reloads, then enables and starts the timer");
	const auto off = systemctlCommands(false);
	check(off.size() == 2 && off[1] == QStringList({ "--user", "disable", "--now", "inspectan-scheduled.timer" }),
		"turning off disables and stops it");
	check(!scheduleOn(), "no timer link: off");
	QDir().mkpath(unitDir() + "/timers.target.wants");
	QFile::link(unitDir() + "/inspectan-scheduled.timer",
		unitDir() + "/timers.target.wants/inspectan-scheduled.timer");
	check(scheduleOn(), "systemctl's link: on");

	/* The service's status reply. */
	const Status st = parseStatus(R"({"baseline":true,"firstboot_pending":false,"last_origin":"manual",)"
		R"("last_report_id":"20261206-190103-scan","last_result":"ok","last_scan_at":1796551263686,)"
		R"("last_scan_at_text":"2026-12-06 19:01:03","running":false,"type":"status"})");
	check(st.valid && st.baseline && !st.running && st.lastResult == "ok" &&
		st.lastScanMs == 1796551263686LL, "a status reply");
	check(!parseStatus(R"({"type":"error","message":"x"})").valid, "an error isn't a status");
	check(!parseStatus("not json").valid, "nor is garbage");

	/* The first login's question, once, only after an ISO install. */
	check(shouldOffer(true, false, false), "asked after an install from the ISO");
	check(!shouldOffer(false, false, false), "not after an update (no marker)");
	check(!shouldOffer(true, true, false), "only once");
	check(!shouldOffer(true, false, true), "not once Inspectan is there");
	qputenv("INSPECTAN_OFFER_MARKER", "/tmp/x-marker");
	check(offerMarker() == "/tmp/x-marker", "the marker can be moved for tests");
	return fails ? 1 : 0;
}
