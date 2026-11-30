#pragma once

/*
 * ZacOS 9 JA: services some people use and others needn't keep in memory,
 * turned on and off where they're used, through zacos9-services-helper
 * (system/services): "printing" (CUPS and cups-browsed, Printer Picker)
 * and "modem" (ModemManager, TCP/IP). The helper's path can be set with
 * ZACOS9_SERVICES_HELPER (tests).
 */

#include <QObject>
#include <QProcess>
#include <QString>
#include <functional>

#include "tr.h"

namespace zservices {

inline QString helper() {
	const QString env = qEnvironmentVariable("ZACOS9_SERVICES_HELPER");
	return env.isEmpty() ? QStringLiteral("/usr/libexec/zacos9/zacos9-services-helper") : env;
}

enum class State { On, Off, Unknown };

/* Whether it's on now (the helper's status, which needs no privileges).
 * Unknown without the helper: callers then behave as before it existed. */
inline State state(const QString &what) {
	QProcess p;
	p.start(helper(), { "status" });
	if (!p.waitForFinished(3000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
		return State::Unknown;
	}
	for (const QString &line : QString::fromUtf8(p.readAllStandardOutput()).split('\n')) {
		if (line.section(' ', 0, 0) == what) {
			return line.section(' ', 1, 1) == "on" ? State::On : State::Off;
		}
	}
	return State::Unknown;
}

/* Turns it on or off as root (pkexec; administrators at the computer
 * aren't asked for a password). done(ok, why) when finished. */
inline void set(QObject *context, const QString &what, bool on,
		std::function<void(bool, const QString &)> done) {
	auto *p = new QProcess(context);
	QObject::connect(p, &QProcess::finished, context,
		[p, done](int code, QProcess::ExitStatus status) {
			const QString err = QString::fromUtf8(p->readAllStandardError()).trimmed().section('\n', -1);
			p->deleteLater();
			if (status == QProcess::NormalExit && code == 0) {
				done(true, QString());
			} else if (code == 126 || code == 127) {
				done(false, tr9("This needs an administrator."));
			} else {
				done(false, err);
			}
		});
	p->start("pkexec", { helper(), what, on ? "on" : "off" });
}

} // namespace zservices
