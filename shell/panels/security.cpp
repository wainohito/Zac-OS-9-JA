/* The Security control panel (zacos9-controlpanel security): the
 * WhiteGate firewall (on or off, how it protects, ad and tracker blocking),
 * and places kept for what is still to come (a virus check, a rootkit
 * check). WhiteGate itself is its own package; this panel talks to its
 * service, whitegated, over the system bus, and opens its window for the
 * details. */
#include "controlpanel.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QJsonDocument>
#include <QFileInfo>
#include <QJsonObject>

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
	static constexpr int LATER_H = 1 + PL_GROUP_MARGIN_TOP + 2 * ROW + PL_GROUP_MARGIN;

	SecurityPanel() : ControlPanel(_("Security"), 26 + FW_H + 12 + LATER_H + 12 + LATER_H + 40) {
		const int g1 = 26, g2 = g1 + FW_H + 12, g3 = g2 + LATER_H + 12;
		m_groups = { { g1, g1 + FW_H, "Firewall (WhiteGate)" },
			{ g2, g2 + LATER_H, "Virus Check" },
			{ g3, g3 + LATER_H, "Rootkit Check" } };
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
		/* Kept for later: shown, not usable yet. */
		m_virus = PanelCheckbox("Scan downloaded files for viruses", QPoint(x, g2 + 1 + PL_GROUP_MARGIN_TOP));
		m_virus.enabled = false;
		m_virus.hint = "Not available yet: coming in a later version.";
		m_rootkit = PanelCheckbox("Check the system for rootkits every week", QPoint(x, g3 + 1 + PL_GROUP_MARGIN_TOP));
		m_rootkit.enabled = false;
		m_rootkit.hint = m_virus.hint;
		m_checks.push_back(&m_virus);
		m_checks.push_back(&m_rootkit);
		m_laterY = { g2 + 1 + PL_GROUP_MARGIN_TOP + ROW + 12, g3 + 1 + PL_GROUP_MARGIN_TOP + ROW + 12 };
		m_notes = { "Turning protection off needs an administrator.",
			"Over SSH: sudo whitegatectl (allow, pause, answer)." };
		refresh();
		/* WhiteGate may change elsewhere (its window, whitegatectl). */
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] { refresh(); });
		timer->start(2000);
	}

protected:
	void paintExtra(pl_canvas *c) override {
		m_open.enabled = m_installed;
		button().paint(c);
		m_help.paint(c);
		panelText(c, m_status, M + IN, m_statusY, PL_FONT_VIEWS, m_problem ? GRAY(0x0) : GRAY(0x5),
			W - 2 * M - 2 * IN - 8);
		for (int y : m_laterY) {
			panelText(c, "Not available yet.", M + IN + PL_CHECKBOX_LABEL_X, y, PL_FONT_VIEWS, GRAY(0x7),
				W - 2 * M - 2 * IN - 8);
		}
	}

	bool pressExtra(QPoint pos, bool) override {
		return button().press(pos) || m_help.press(pos);
	}
	void moveExtra(QPoint pos) override {
		const bool moved = button().move(pos);
		if (m_help.move(pos) || moved) {
			update();
		}
	}
	void releaseExtra(QPoint pos) override {
		button().release(pos);
		m_help.release(pos);
	}

private:
	PanelCheckbox m_on, m_ads, m_virus, m_rootkit;
	PanelRadios m_mode;
	PanelButton m_open, m_install, m_help;
	bool m_absent = false; /* WhiteGate isn't installed at all */
	int m_statusY = 0;

	PanelButton &button() { return m_absent ? m_install : m_open; }
	std::vector<int> m_laterY;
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

	void refresh() {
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
