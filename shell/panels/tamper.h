#pragma once

/*
 * ZacOS 9 JA: the Security control panel's tamper check, done by Inspectan
 * (https://github.com/wainohito/inspectan; installed from the newest
 * release of ZacOS 9 JA by zacos9-update --inspectan). Inspectan's window
 * keeps when it checks in its settings file and a systemd user timer; the
 * panel turns the same timer on and off, writing the same files, so either
 * one can change it and both show the same.
 *
 *   $XDG_CONFIG_HOME/inspectan/settings.json       "schedule": {enabled,
 *       frequency (daily, weekly, monthly), weekday (0 Monday), day, hour, minute}
 *   $XDG_CONFIG_HOME/systemd/user/inspectan-scheduled.{service,timer}
 *
 * The scans themselves run in Inspectan's own service; its status comes
 * from /run/inspectan/inspectan.sock ({"cmd":"status"}, one JSON line).
 */

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <vector>

namespace tamper {

/* ZacOS 9 JA: after an install from the ISO (its installer leaves this
 * file; INSPECTAN_OFFER_MARKER overrides it), the first login asks
 * whether to use tamper detection. */
QString offerMarker();
/* Whether to ask: after an ISO install, not asked before (desktop.conf
 * tamper-offered), and Inspectan not installed yet. */
bool shouldOffer(bool markerExists, bool asked, bool inspectanInstalled);
/* Asks it, once (zacos9-controlpanel security --offer-tamper, from the
 * autostart entry zacos9-tamper-offer.desktop); true for "Use It". In
 * security.cpp, beside the panel that then turns it on. */
bool askToUseTamper();

/* inspectan-agent, which starts scans and shows their progress. */
bool installed();
/* Inspectan's window (inspectan-gui), which the Settings… button opens. */
bool windowInstalled();

QString settingsPath();
QString unitDir();
/* The service's socket; INSPECTAN_SOCKET overrides it, as for Inspectan. */
QString socketPath();

/* The schedule from settings.json; without one, a weekly check (Monday at
 * noon), which is what turning the check on in the panel sets. */
QJsonObject schedule();
/* systemd's OnCalendar= for a schedule, as Inspectan's window writes it:
 * "*-*-* 12:00:00", "Mon *-*-* 12:00:00", "*-*-01 12:00:00". */
QString onCalendar(const QJsonObject &schedule);
/* The two unit files' text. `agent` is inspectan-agent's full path. */
QString serviceUnit(const QString &agent);
QString timerUnit(const QJsonObject &schedule);

/* Turns the schedule on or off in settings.json (keeping everything else
 * there) and writes the two units; false, with why, if a file couldn't be
 * written. Then run systemctlCommands(on), in order. */
bool writeSchedule(bool on, QString *error);
std::vector<QStringList> systemctlCommands(bool on);
/* Whether the timer is enabled (systemctl --user enable's link). */
bool scheduleOn();

/* Inspectan's status reply, read. */
struct Status {
	bool valid = false;    /* the service answered */
	bool baseline = false; /* the first check was done */
	bool running = false;
	QString lastResult;    /* ok, problems, resolved, error, cancelled */
	qint64 lastScanMs = 0; /* when, in ms since the epoch; 0 for never */
};
Status parseStatus(const QByteArray &line);

}
