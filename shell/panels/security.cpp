/* The Security control panel (zacos9-controlpanel security): the
 * WhiteGate firewall (on or off, how it protects, ad and tracker blocking),
 * the virus check (ClamAV: Downloads scanned as files arrive, a scan of a
 * chosen folder, the quarantine, new definitions; shell/antivirus), and the
 * tamper check (Inspectan: checks on a schedule, a scan now, its window,
 * a newer Inspectan; tamper.h). WhiteGate itself is its own package; this
 * panel talks to its service, whitegated, over the system bus, and opens
 * its window for the details. */
#include "controlpanel.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QJsonDocument>
#include <QFileInfo>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTime>

#include <functional>
#include <memory>

#include "alert.h"
#include "avcore.h"
#include "settings.h"
#include "tamper.h"

static const char WG_SERVICE[] = "org.whitegate.Daemon1";
static const char WG_PATH[] = "/org/whitegate/Daemon1";

/* whitegated's answer as JSON, or an empty object if it isn't there. */
static QJsonObject wgGet(const char *method) {
	QDBusInterface i(WG_SERVICE, WG_PATH, WG_SERVICE, QDBusConnection::systemBus());
	QDBusReply<QString> r = i.call(method);
	return r.isValid() ? QJsonDocument::fromJson(r.value().toUtf8()).object() : QJsonObject();
}

/* A change; why it couldn't be made, or empty. */
static QString wgChange(const char *method, const QVariantList &args) {
	QDBusInterface i(WG_SERVICE, WG_PATH, WG_SERVICE, QDBusConnection::systemBus());
	QDBusMessage r = i.callWithArgumentList(QDBus::Block, method, args);
	if (r.type() != QDBusMessage::ErrorMessage) {
		return QString();
	}
	return r.errorName().endsWith("NotAllowed") ? QStringLiteral("Only an administrator can change this.")
		: r.errorMessage();
}

/* The modes the panel offers, in its radio buttons' order. */
static const char *const MODES[] = { "normal", "hard", "log" };

class SecurityPanel : public ControlPanel {
public:
	static constexpr int ROW = 20;
	static constexpr int FW_H = 1 + PL_GROUP_MARGIN_TOP + 6 * ROW + 6 + PL_BUTTON_H + PL_GROUP_MARGIN;
	static constexpr int AV_H = 1 + PL_GROUP_MARGIN_TOP + 2 * ROW + 6 + PL_BUTTON_H + PL_GROUP_MARGIN;
	static constexpr int TAMPER_H = 1 + PL_GROUP_MARGIN_TOP + 3 * ROW + 6 + PL_BUTTON_H + PL_GROUP_MARGIN;

	SecurityPanel() : ControlPanel(_("Security"), 26 + FW_H + 12 + AV_H + 12 + TAMPER_H + 40) {
		const int g1 = 26, g2 = g1 + FW_H + 12, g3 = g2 + AV_H + 12;
		m_groups = { { g1, g1 + FW_H, "Firewall (WhiteGate)" },
			{ g2, g2 + AV_H, "Virus Check" },
			{ g3, g3 + TAMPER_H, "Tamper Detection" } };
		const int x = M + IN, y = g1 + 1 + PL_GROUP_MARGIN_TOP;
		m_on = PanelCheckbox("Protect this computer with WhiteGate", QPoint(x, y));
		m_on.hint = "Checks every new connection: only the apps you allowed may use the network, "
			"and nothing from outside reaches a service you didn't open.";
		m_on.toggled = [this](bool on) { setEnabled(on); };
		m_checks.push_back(&m_on);
		m_mode.add("Ask before an app connects for the first time", QPoint(x + 18, y + ROW));
		m_mode.add("Strict: only what is allowed, nothing asked", QPoint(x + 18, y + 2 * ROW));
		m_mode.add("Record only (nothing blocked)", QPoint(x + 18, y + 3 * ROW));
		m_mode.hint = "How WhiteGate protects. Strict never asks: an app not allowed yet can't connect "
			"until you allow it in WhiteGate.";
		m_mode.changed = [this](int i) { setMode(MODES[i]); };
		m_radios.push_back(&m_mode);
		m_ads = PanelCheckbox("Block ads and trackers", QPoint(x, y + 4 * ROW));
		m_ads.hint = "Refuses connections to the ad and tracker sites on public filter lists. "
			"Choose the lists in WhiteGate.";
		m_ads.toggled = [this](bool on) {
			report(wgChange("SetAdblock", { QStringLiteral("{\"enabled\":%1}").arg(on ? "true" : "false") }));
		};
		m_checks.push_back(&m_ads);
		m_statusY = y + 5 * ROW + 12;
		m_open = PanelButton("Open WhiteGate…", QRect(W - M - IN - 4 - 130, y + 6 * ROW + 6, 130, PL_BUTTON_H));
		m_open.hint = "Shows which apps used the network, what was blocked, and every rule.";
		m_open.clicked = [] { QProcess::startDetached("whitegate", {}); };
		m_hintRects.push_back({ &m_open.rect, m_open.hint });
		/* Without WhiteGate (a system updated from an older ZacOS 9 JA, or
		 * one that removed it), the same place offers to install it. */
		m_install = PanelButton("Install WhiteGate…",
			QRect(m_open.rect.right() + 1 - 180, m_open.rect.y(), 180, PL_BUTTON_H));
		m_install.hint = "Gets WhiteGate from the newest release of ZacOS 9 JA and installs it.";
		m_install.clicked = [] { QProcess::startDetached("zacos9-update", { "--whitegate" }); };
		/* ZacOS Help's page on the firewall: the question, the modes,
		 * sharing and SSH, and what to do when an app can't connect. */
		m_help = PanelButton("Help…", QRect(x, m_open.rect.y(), 80, PL_BUTTON_H));
		m_help.hint = "Opens ZacOS Help at “Security and WhiteGate”.";
		m_help.clicked = [] { QProcess::startDetached("zacos9-help", { "zacos9/security.html" }); };
		m_hintRects.push_back({ &m_help.rect, m_help.hint });
		/* The virus check (ClamAV). Turning it on the first time installs
		 * ClamAV (zacos9-av-helper); then what arrives in Downloads is
		 * scanned (zacos9-antivirus --watch). */
		const int v = g2 + 1 + PL_GROUP_MARGIN_TOP;
		m_virus = PanelCheckbox("Scan downloaded files for viruses", QPoint(x, v));
		m_virus.hint = "Scans each file that arrives in Downloads with ClamAV, and moves one with a virus "
			"to the quarantine. The first time, ClamAV and its definitions are installed (about 300 MB).";
		m_virus.toggled = [this](bool on) { setVirusCheck(on); };
		m_checks.push_back(&m_virus);
		m_avStatusY = v + ROW + 12;
		const int by = v + 2 * ROW + 6;
		m_scan = PanelButton("Scan…", QRect(x, by, 76, PL_BUTTON_H));
		m_scan.hint = "Scans a folder you choose (your home folder at first) for viruses.";
		m_scan.clicked = [] { QProcess::startDetached("zacos9-antivirus", { "--scan" }); };
		m_quarantine = PanelButton("Quarantine…", QRect(x + 84, by, 118, PL_BUTTON_H));
		m_quarantine.hint = "Shows the files the virus check moved aside, to put back or delete.";
		m_quarantine.clicked = [] { QProcess::startDetached("zacos9-antivirus", { "--quarantine" }); };
		m_update = PanelButton("Update Now", QRect(W - M - IN - 4 - 96, by, 96, PL_BUTTON_H));
		m_update.hint = "Fetches new virus definitions now. They are also fetched once a day by themselves.";
		m_update.clicked = [this] { updateDefinitions(); };
		for (PanelButton *b : { &m_scan, &m_quarantine, &m_update }) {
			m_hintRects.push_back({ &b->rect, b->hint });
		}
		/* The tamper check (Inspectan). Turning it on installs Inspectan
		 * when it isn't there (zacos9-update --inspectan) and ClamAV, which
		 * it scans with, with its definitions (zacos9-av-helper enable);
		 * then it checks on a schedule, a systemd user timer it shares
		 * with Inspectan's own window. After an install from the ISO, the
		 * first login asks (askToUseTamper, below). */
		const int t = g3 + 1 + PL_GROUP_MARGIN_TOP;
		m_tamper = PanelCheckbox("Use tamper detection", QPoint(x, t));
		m_tamper.hint = "Inspectan checks the programs and system files on a schedule (every week at first; "
			"change it in Settings…) and reports what changed outside of package management. Turning it on "
			"installs Inspectan and ClamAV, which it scans files with (about 300 MB; the definitions are "
			"updated once a day).";
		m_tamper.toggled = [this](bool on) { setTamper(on); };
		m_checks.push_back(&m_tamper);
		/* Two lines: when it checks, then how the last check went. */
		m_inStatusY = t + ROW + 12;
		const int ty = t + 3 * ROW + 6;
		m_inScan = PanelButton("Scan", QRect(x, ty, 76, PL_BUTTON_H));
		m_inScan.hint = "Checks this computer now. The menu bar shows how far it has got.";
		m_inScan.clicked = [this] { scanNow(); };
		m_inSettings = PanelButton("Settings…", QRect(x + 84, ty, 96, PL_BUTTON_H));
		m_inSettings.hint = "Opens Inspectan: what the checks found, what was set aside, and when it checks.";
		m_inSettings.clicked = [] { QProcess::startDetached("inspectan-gui", {}); };
		m_inUpdate = PanelButton("Update…", QRect(W - M - IN - 4 - 96, ty, 96, PL_BUTTON_H));
		m_inUpdate.hint = "Looks for a newer Inspectan in the newest release of ZacOS 9 JA.";
		m_inUpdate.clicked = [this] { runInspectanUpdate(false); };
		for (PanelButton *b : { &m_inScan, &m_inSettings, &m_inUpdate }) {
			m_hintRects.push_back({ &b->rect, b->hint });
		}
		/* The first login's question was answered "Use It": turn it on,
		 * with this panel showing how it goes. */
		if (QCoreApplication::arguments().contains("--offer-tamper")) {
			QTimer::singleShot(0, this, [this] {
				m_tamper.on = true;
				setTamper(true);
				update();
			});
		}
		m_notes = { "Turning protection off needs an administrator.",
			"Over SSH: sudo whitegatectl (allow, pause, answer)." };
		refresh();
		queryTamper();
		/* WhiteGate may change elsewhere (its window, whitegatectl). */
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] { refresh(); });
		timer->start(2000);
		/* Inspectan's service starts for each question: ask less often. */
		auto *tamperTimer = new QTimer(this);
		connect(tamperTimer, &QTimer::timeout, this, [this] { queryTamper(); });
		tamperTimer->start(10000);
	}

protected:
	void paintExtra(pl_canvas *c) override {
		m_open.enabled = m_installed;
		button().paint(c);
		m_help.paint(c);
		panelText(c, m_status, M + IN, m_statusY, PL_FONT_VIEWS, m_problem ? GRAY(0x0) : GRAY(0x5),
			W - 2 * M - 2 * IN - 8);
		const bool installed = avInstalled();
		m_scan.enabled = installed && !m_avRun;
		m_update.enabled = installed && !m_avRun;
		m_scan.paint(c);
		m_quarantine.paint(c);
		m_update.paint(c);
		panelText(c, m_avStatus, M + IN, m_avStatusY, PL_FONT_VIEWS, GRAY(0x5), W - 2 * M - 2 * IN - 8);
		const bool have = tamper::installed();
		const bool busy = m_inRun || m_schedRun || m_inClamAV;
		m_inScan.enabled = have && !busy && !(m_inState.valid && m_inState.running);
		m_inSettings.enabled = tamper::windowInstalled();
		m_inUpdate.enabled = have && !busy;
		m_inScan.paint(c);
		m_inSettings.paint(c);
		m_inUpdate.paint(c);
		panelText(c, m_inStatus, M + IN, m_inStatusY, PL_FONT_VIEWS, GRAY(0x5), W - 2 * M - 2 * IN - 8);
		panelText(c, m_inLast, M + IN, m_inStatusY + 16, PL_FONT_VIEWS, GRAY(0x5), W - 2 * M - 2 * IN - 8);
	}

	std::vector<PanelButton *> buttons() {
		return { &button(), &m_help, &m_scan, &m_quarantine, &m_update, &m_inScan, &m_inSettings, &m_inUpdate };
	}
	bool pressExtra(QPoint pos, bool) override {
		for (PanelButton *b : buttons()) {
			if (b->press(pos)) {
				return true;
			}
		}
		return false;
	}
	void moveExtra(QPoint pos) override {
		bool moved = false;
		for (PanelButton *b : buttons()) {
			moved = b->move(pos) || moved;
		}
		if (moved) {
			update();
		}
	}
	void releaseExtra(QPoint pos) override {
		for (PanelButton *b : buttons()) {
			b->release(pos);
		}
	}

private:
	PanelCheckbox m_on, m_ads, m_virus, m_tamper;
	PanelRadios m_mode;
	PanelButton m_open, m_install, m_help, m_scan, m_quarantine, m_update;
	PanelButton m_inScan, m_inSettings, m_inUpdate;
	int m_inStatusY = 0;
	QString m_inStatus, m_inLast;
	QString m_inDoing;  /* installing, turning on or off: shown instead */
	QString m_inResult; /* how the last of those went, for a while */
	QProcess *m_inRun = nullptr;  /* zacos9-update --inspectan */
	bool m_schedRun = false;      /* systemctl --user, turning the timer on or off */
	bool m_inClamAV = false; /* ClamAV being installed for Inspectan */
	tamper::Status m_inState;     /* Inspectan's service's last answer */
	QLocalSocket *m_inAsk = nullptr;
	std::vector<std::function<void()>> m_inThen; /* waiting for its answer */
	int m_avStatusY = 0;
	QString m_avStatus;
	QString m_avDoing;  /* what the helper is doing now, shown instead */
	QString m_avResult; /* how the last turn-on or check for updates went */
	QProcess *m_avRun = nullptr;
	bool m_absent = false; /* WhiteGate isn't installed at all */
	int m_statusY = 0;

	PanelButton &button() { return m_absent ? m_install : m_open; }
	QString m_status, m_error;
	bool m_installed = false, m_problem = false;

	void report(const QString &error) {
		m_error = error;
		refresh();
	}

	void setEnabled(bool on) {
		report(wgChange("SetEnabled", { on }));
	}

	void setMode(const char *mode) {
		/* From record only, protection starts from what was recorded. */
		const QString was = wgGet("GetStatus").value("mode").toString();
		const bool start = was == "log" && strcmp(mode, "log") != 0;
		report(wgChange(start ? "StartProtection" : "SetMode", { QString::fromUtf8(mode) }));
	}

	/* zacos9-av-helper through pkexec (no password for an administrator
	 * at the computer: 50-zacos9-antivirus.rules). */
	void runHelper(const QString &verb, std::function<void(int, const QString &)> done) {
		m_avRun = new QProcess(this);
		QProcess *p = m_avRun;
		auto out = std::make_shared<QString>();
		connect(p, &QProcess::readyReadStandardOutput, this, [this, p, out] {
			while (p->canReadLine()) {
				const QString l = QString::fromUtf8(p->readLine()).trimmed();
				*out += l + "\n";
				/* apt's progress while ClamAV is installed. */
				const QStringList f = l.split(':');
				if (f.size() >= 4 && (f[0] == "pmstatus" || f[0] == "dlstatus")) {
					m_avDoing = tr9("Installing ClamAV… %1%").arg(static_cast<int>(f[2].toDouble()));
					refreshVirus();
				}
			}
		});
		connect(p, &QProcess::finished, this, [this, p, out, done](int code, QProcess::ExitStatus status) {
			const QString err = QString::fromUtf8(p->readAllStandardError()).trimmed().section('\n', -1);
			*out += QString::fromUtf8(p->readAllStandardOutput());
			p->deleteLater();
			m_avRun = nullptr;
			m_avDoing.clear();
			done(status == QProcess::NormalExit ? code : -1, code == 0 ? *out : err);
			const QString shown = m_avResult;
			QTimer::singleShot(10000, this, [this, shown] {
				if (m_avResult == shown) {
					m_avResult.clear();
					refreshVirus();
				}
			});
			refreshVirus();
		});
		p->start("pkexec", { "/usr/libexec/zacos9/zacos9-av-helper", verb });
	}

	void setVirusCheck(bool on) {
		m_avResult.clear();
		if (!on) {
			avSetDownloadScan(false); /* the watch quits by itself */
			/* Tamper detection scans with ClamAV too: its definitions
			 * stay up to date while that is on. */
			if (!tamper::scheduleOn()) {
				runHelper("disable", [](int, const QString &) {});
			}
			return;
		}
		m_avDoing = avInstalled() ? tr9("Turning it on…")
			: tr9("Installing ClamAV… (about 300 MB)");
		runHelper("enable", [this](int code, const QString &why) {
			if (code == 0) {
				avSetDownloadScan(true);
				QProcess::startDetached("zacos9-antivirus", { "--watch" });
			} else {
				m_virus.on = false;
				m_avResult = code == 126 || code == 127
					? tr9("Turning it on needs an administrator.")
					: tr9("Couldn’t turn it on: %1").arg(why);
			}
		});
		m_virus.on = true; /* while it is being turned on */
		refreshVirus();
	}

	void updateDefinitions() {
		m_avResult.clear();
		m_avDoing = tr9("Checking for new definitions…");
		runHelper("update", [this](int code, const QString &out) {
			if (code != 0) {
				m_avResult = tr9("Couldn’t fetch new definitions: %1").arg(out.isEmpty() ? tr9("no answer") : out);
			} else if (out.contains("updated (version")) {
				m_avResult = tr9("New definitions were downloaded.");
			} else {
				m_avResult = tr9("The definitions are up to date.");
			}
		});
		refreshVirus();
	}

	/* ---- the tamper check (Inspectan) ---- */

	/* Shows a result for ten seconds, unless another replaces it. */
	void tamperResult(const QString &result) {
		m_inResult = result;
		QTimer::singleShot(10000, this, [this, result] {
			if (m_inResult == result) {
				m_inResult.clear();
				refreshTamper();
			}
		});
		refreshTamper();
	}

	void setTamper(bool on) {
		m_inResult.clear();
		if (on && !tamper::installed()) {
			m_inDoing = tr9("Installing Inspectan…");
			runInspectanUpdate(true);
			return;
		}
		if (on) {
			withClamAV([this] { applySchedule(true); });
			return;
		}
		applySchedule(false);
		/* Nothing uses ClamAV's definitions now: their updates stop. */
		if (!avDownloadScanOn() && avUpdatesOn() && !m_avRun) {
			runHelper("disable", [](int, const QString &) {});
		}
	}

	/* ClamAV and up-to-date definitions for Inspectan, then `then`:
	 * zacos9-av-helper enable, as the virus check uses. Inspectan works
	 * without ClamAV (its reports say so), so `then` runs either way. */
	void withClamAV(std::function<void()> then) {
		if ((avInstalled() && avUpdatesDaily()) || m_avRun) {
			then();
			return;
		}
		m_inClamAV = true;
		m_inDoing = avInstalled() ? tr9("Fetching the virus definitions…")
			: tr9("Installing ClamAV… (about 300 MB)");
		m_avDoing = m_inDoing;
		runHelper("enable", [this, then](int code, const QString &why) {
			m_inClamAV = false;
			m_inDoing.clear();
			if (code != 0) {
				m_avResult = code == 126 || code == 127
					? tr9("Installing ClamAV needs an administrator.")
					: tr9("Couldn’t install ClamAV: %1").arg(why);
			}
			then();
		});
		refreshVirus();
		refreshTamper();
	}

	/* zacos9-update --inspectan: its own window asks, downloads, checks
	 * and installs. `turnOn`: the check was being turned on, so start the
	 * schedule once Inspectan is there. */
	void runInspectanUpdate(bool turnOn) {
		if (m_inRun) {
			return;
		}
		m_inRun = new QProcess(this);
		QProcess *p = m_inRun;
		connect(p, &QProcess::finished, this, [this, p, turnOn](int, QProcess::ExitStatus) {
			p->deleteLater();
			m_inRun = nullptr;
			m_inDoing.clear();
			if (turnOn) {
				if (tamper::installed()) {
					withClamAV([this] { applySchedule(true); });
				} else {
					tamperResult(tr9("Inspectan wasn’t installed."));
				}
			}
			queryTamper();
			refreshTamper();
		});
		connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
			if (e == QProcess::FailedToStart) {
				p->deleteLater();
				m_inRun = nullptr;
				m_inDoing.clear();
				tamperResult(tr9("Software Update couldn’t be opened."));
			}
		});
		p->start("zacos9-update", { "--inspectan" });
		refreshTamper();
	}

	/* The schedule on or off: the files, then systemctl --user, one
	 * command after another. Turned on, a first check is started if
	 * there has never been one. */
	void applySchedule(bool on) {
		QString error;
		if (!tamper::writeSchedule(on, &error)) {
			tamperResult(tr9("Couldn’t change when Inspectan checks: %1").arg(error));
			return;
		}
		m_schedRun = true;
		m_inDoing = on ? tr9("Turning it on…") : tr9("Turning it off…");
		auto commands = std::make_shared<std::vector<QStringList>>(tamper::systemctlCommands(on));
		/* Each step holds the next through its process's handler; the
		 * runner itself only refers to itself weakly. */
		auto next = std::make_shared<std::function<void(size_t)>>();
		std::weak_ptr<std::function<void(size_t)>> self = next;
		*next = [this, commands, self, on](size_t i) {
			if (i >= commands->size()) {
				m_schedRun = false;
				m_inDoing.clear();
				if (on) {
					queryTamper([this] {
						if (m_inState.valid && !m_inState.baseline && !m_inState.running) {
							QProcess::startDetached("inspectan-agent", { "init" });
							QTimer::singleShot(2000, this, [this] { queryTamper(); });
						}
					});
				}
				refreshTamper();
				return;
			}
			auto next = self.lock();
			auto *p = new QProcess(this);
			connect(p, &QProcess::finished, this, [this, p, next, i, commands](int code, QProcess::ExitStatus) {
				const QString err = QString::fromUtf8(p->readAllStandardError()).trimmed().section('\n', -1);
				p->deleteLater();
				if (code != 0) {
					m_schedRun = false;
					m_inDoing.clear();
					tamperResult(tr9("Couldn’t change when Inspectan checks: %1")
						.arg(err.isEmpty() ? commands->at(i).join(' ') : err));
					return;
				}
				(*next)(i + 1);
			});
			p->start("systemctl", commands->at(i));
		};
		(*next)(0);
		refreshTamper();
	}

	void scanNow() {
		QProcess::startDetached("inspectan-agent", { m_inState.valid && !m_inState.baseline ? "init" : "scan" });
		m_inState.running = true;
		refreshTamper();
		QTimer::singleShot(2000, this, [this] { queryTamper(); });
	}

	/* Asks Inspectan's service how it is; `then` runs with the answer
	 * (or none) in m_inState. */
	void queryTamper(std::function<void()> then = {}) {
		if (!tamper::installed()) {
			m_inState = tamper::Status();
			refreshTamper();
			if (then) {
				then();
			}
			return;
		}
		/* One question at a time; whoever asks meanwhile gets its answer. */
		if (then) {
			m_inThen.push_back(then);
		}
		if (m_inAsk) {
			return;
		}
		m_inAsk = new QLocalSocket(this);
		QLocalSocket *s = m_inAsk;
		auto done = std::make_shared<bool>(false);
		auto finish = [this, s, done](const tamper::Status &st) {
			if (*done) {
				return;
			}
			*done = true;
			m_inState = st;
			m_inAsk = nullptr;
			s->deleteLater();
			refreshTamper();
			const auto waiting = std::move(m_inThen);
			m_inThen.clear();
			for (const auto &f : waiting) {
				f();
			}
		};
		connect(s, &QLocalSocket::connected, this, [s] { s->write("{\"cmd\":\"status\"}\n"); });
		connect(s, &QLocalSocket::readyRead, this, [s, finish] {
			if (s->canReadLine()) {
				finish(tamper::parseStatus(s->readLine()));
			}
		});
		connect(s, &QLocalSocket::errorOccurred, this, [finish] { finish(tamper::Status()); });
		QTimer::singleShot(8000, s, [finish] { finish(tamper::Status()); });
		s->connectToServer(tamper::socketPath());
	}

	static QString scheduleText(const QJsonObject &sc) {
		const QString time = QLocale::system().toString(
			QTime(sc.value("hour").toInt(12), sc.value("minute").toInt(0)), QLocale::ShortFormat);
		const QString frequency = sc.value("frequency").toString();
		if (frequency == "weekly") {
			const int day = ((sc.value("weekday").toInt(0) % 7) + 7) % 7;
			return tr9("every %1 at %2").arg(QLocale::system().dayName(day + 1), time);
		}
		if (frequency == "monthly") {
			return tr9("on day %1 of every month at %2").arg(sc.value("day").toInt(1)).arg(time);
		}
		return tr9("every day at %1").arg(time);
	}

	void refreshTamper() {
		const bool have = tamper::installed();
		const bool busy = m_inRun || m_schedRun || m_inClamAV;
		if (!busy) {
			m_tamper.on = have && tamper::scheduleOn();
		}
		m_tamper.enabled = !busy;
		const QString when = QLocale::system().toString(
			QDateTime::fromMSecsSinceEpoch(m_inState.lastScanMs), QLocale::ShortFormat);
		m_inLast.clear();
		if (!m_inDoing.isEmpty()) {
			m_inStatus = m_inDoing;
		} else if (!m_inResult.isEmpty()) {
			m_inStatus = m_inResult;
		} else if (!have) {
			m_inStatus = tr9("Turning this on installs Inspectan and ClamAV.");
		} else {
			m_inStatus = m_tamper.on ? tr9("Checks %1.").arg(scheduleText(tamper::schedule()))
				: tr9("Off: no checks on a schedule.");
			if (!m_inState.valid) {
				m_inLast = tr9("Inspectan isn’t answering.");
			} else if (m_inState.running) {
				m_inLast = tr9("Checking this computer…");
			} else if (!m_inState.baseline) {
				m_inLast = tr9("Not checked yet.");
			} else if (m_inState.lastResult == "problems") {
				m_inLast = tr9("Last check %1: problems found.").arg(when);
			} else if (m_inState.lastResult == "ok" || m_inState.lastResult == "resolved") {
				m_inLast = tr9("Last check %1: no problems.").arg(when);
			} else {
				m_inLast = tr9("Last check %1 didn’t finish.").arg(when);
			}
		}
		update();
	}

	void refreshVirus() {
		const QDateTime date = avDefinitionsDate();
		const QString of = date.isValid() ? QLocale::system().toString(date, QLocale::ShortFormat) : QString();
		if (!m_avRun) {
			m_virus.on = avDownloadScanOn() && avInstalled();
		}
		m_virus.enabled = !m_avRun;
		if (!m_avDoing.isEmpty()) {
			m_avStatus = m_avDoing;
		} else if (!m_avResult.isEmpty()) {
			m_avStatus = m_avResult;
		} else if (!avInstalled()) {
			m_avStatus = tr9("Turning the check on installs ClamAV.");
		} else if (!avDefinitionsReady()) {
			/* Off with ClamAV there (installed for Inspectan) and no
			 * definitions yet: the daily timer fetches them once online. */
			m_avStatus = m_virus.on ? tr9("Downloading the definitions… (a few minutes)")
				: tr9("Off. No definitions yet.");
		} else if (m_virus.on) {
			m_avStatus = tr9("On. Definitions of %1.").arg(of);
		} else {
			m_avStatus = tr9("Off. Definitions of %1.").arg(of);
		}
		update();
	}

	void refresh() {
		refreshVirus();
		refreshTamper();
		const QJsonObject s = wgGet("GetStatus");
		m_installed = !s.isEmpty();
		m_absent = !m_installed && !QFileInfo::exists("/usr/libexec/whitegate/whitegated");
		const QString mode = s.value("mode").toString();
		const bool on = m_installed && mode != "off";
		m_on.on = on;
		m_on.enabled = m_installed;
		m_mode.enabled = on;
		for (int i = 0; i < 3; i++) {
			if (mode == MODES[i]) {
				m_mode.selected = i;
			}
		}
		m_ads.enabled = on;
		m_ads.on = m_installed && wgGet("GetAdblock").value("enabled").toBool();
		m_problem = !m_error.isEmpty() || !on;
		if (!m_error.isEmpty()) {
			m_status = m_error;
		} else if (m_absent) {
			m_status = "WhiteGate isn't installed.";
		} else if (!m_installed) {
			m_status = "WhiteGate isn't running.";
		} else if (!on) {
			m_status = "Off: every app can connect anywhere.";
		} else if (s.value("paused_until").toDouble() > 0) {
			m_status = "Paused for now: nothing is blocked.";
		} else if (mode == "log") {
			m_status = "Recording only: nothing is blocked.";
		} else {
			m_status = "Protecting this computer.";
		}
		update();
	}
};

PANEL("security", N_("Security"), false, SecurityPanel);

bool tamper::askToUseTamper() {
	if (!qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains("ZacOS9")) {
		return false;
	}
	char v[8];
	const bool asked = pl_setting("tamper-offered", v, sizeof(v));
	if (!tamper::shouldOffer(QFileInfo::exists(tamper::offerMarker()), asked, tamper::installed())) {
		return false;
	}
	/* Recorded before asking: a session closed with the question open
	 * doesn't ask again at every login. */
	pl_setting_set("tamper-offered", "yes");
	const QString message = tr9(
		"Use tamper detection?\n\n"
		"Tamper detection (Inspectan) records the programs and system files, checks them again on a "
		"schedule (every Monday at noon at first), and tells you what changed outside of package management.\n\n"
		"It is best to start now. The first check records how this computer is, and every later check "
		"compares against that record. A computer just installed hasn’t been touched by anyone yet, so "
		"its record is the one to trust most.\n\n"
		"Starting installs these (an administrator’s password may be needed; it takes a few minutes):\n"
		"- Inspectan, from the newest release of ZacOS 9 JA\n"
		"- ClamAV and its virus definitions (about 300 MB), which Inspectan scans files with. The "
		"definitions are updated once a day from database.clamav.net.\n\n"
		"You can also turn it on later in the Security control panel.");
	Alert alert(message, tr9("Use It"), tr9("Later"), QString(), 400);
	return alert.exec() == QDialog::Accepted;
}
