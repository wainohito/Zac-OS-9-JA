/* ZacOS 9 JA: Inspectan's menu in the menu bar, beside WhiteGate's.
 * Inspectan (tamper detection, packaged apart) checks the system's
 * programs against what Debian installed. While inspectan-agent runs a
 * check, the menu bar shows it here instead of the agent drawing a window
 * of its own: a small shield that fills from the bottom as the check goes
 * on, the percentage beside it in fixed columns (as the network gauge's
 * figures, so the title keeps its width), then the result, a white tick on
 * green or a mark on red, until the agent exits.
 *
 * The agent's state comes over the session bus (org.inspectan.Agent1):
 * when the name appears the menu bar calls Attach, which tells the agent
 * the menu bar shows it, then reads GetStatus and each Changed signal, a
 * small JSON object. The title is made again only when what it shows
 * changes (the percentage, the result); the menu, with the time taken so
 * far, is made when it opens. */
#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "i18n.h"
#include "menubar.h"
#include "menudraw.h"

#define AG_NAME "org.inspectan.Agent1"
#define AG_PATH "/org/inspectan/Agent1"

static GDBusConnection *session_bus;
static bool present;
static struct insp_status status;
static char shown[32]; /* what the title shows, to tell when it changed */
static uint32_t shield[MBAR_ICON_W * MBAR_ICON_H];

/* ---- the agent's JSON ------------------------------------------------------ */

/* The value after "key": in a flat object the agent writes (serde_json:
 * no spaces). */
static const char *value_of(const char *json, const char *key) {
	char pattern[40];
	snprintf(pattern, sizeof(pattern), "\"%s\":", key);
	const char *v = strstr(json, pattern);
	return v ? v + strlen(pattern) : NULL;
}

static void string_of(const char *json, const char *key, char *out, size_t size) {
	*out = 0;
	const char *v = value_of(json, key);
	if (!v || *v != '"') {
		return;
	}
	size_t n = 0;
	for (v++; *v && *v != '"' && n + 1 < size; v++) {
		if (*v == '\\' && v[1]) {
			v++; /* \" and \; the agent's text has no other escapes */
		}
		out[n++] = *v;
	}
	out[n] = 0;
}

bool inspmenu_parse(const char *json, struct insp_status *out) {
	memset(out, 0, sizeof(*out));
	if (!json) {
		return false;
	}
	string_of(json, "phase", out->phase, sizeof(out->phase));
	if (!*out->phase) {
		return false;
	}
	const char *v;
	if ((v = value_of(json, "percent"))) {
		out->percent = strtod(v, NULL);
		out->percent = out->percent < 0 ? 0 : out->percent > 100 ? 100 : out->percent;
	}
	if ((v = value_of(json, "elapsed_ms"))) {
		out->elapsed_ms = strtoll(v, NULL, 10);
	}
	if ((v = value_of(json, "problems"))) {
		out->problems = atoi(v);
	}
	if ((v = value_of(json, "init"))) {
		out->first = strncmp(v, "true", 4) == 0;
	}
	string_of(json, "label", out->label, sizeof(out->label));
	return true;
}

static bool running(void) {
	return strcmp(status.phase, "running") == 0;
}

/* ---- the shield -------------------------------------------------------------- */

/* 11 by 13 pixels in the middle of the title's icon, as WhiteGate's, but
 * navy: while checking, a white track filled from the bottom as far as the
 * check has gone (as the CPU gauge's bars); then green with a white tick,
 * red with a white mark, or grey when the check couldn't finish. */
static void paint_shield(void) {
	memset(shield, 0, sizeof(shield));
	const int w = 11, h = 13;
	const int x0 = (MBAR_ICON_W - w) / 2, y0 = (MBAR_ICON_H - h) / 2;
	uint32_t line = 0xFF1E3A5Fu, fill = 0xFF3B82F6u, track = 0xFFFFFFFFu;
	int filled = h - 2; /* rows inside the outline that are filled */
	if (running()) {
		filled = (int)((h - 2) * status.percent / 100.0 + 0.5);
	} else if (strcmp(status.phase, "ok") == 0) {
		line = 0xFF1E5A28u;
		fill = 0xFF3A9A48u;
	} else if (strcmp(status.phase, "problems") == 0) {
		line = 0xFF801818u;
		fill = 0xFFCC3333u;
	} else {
		line = 0xFF505050u;
		fill = 0xFF9A9A9Au;
	}
	for (int y = 0; y < h; y++) {
		/* Straight sides, then narrowing to a point. */
		const int half = y < 7 ? 5 : 5 - (y - 6);
		const int cx = x0 + w / 2;
		const bool in_fill = y >= h - 1 - filled;
		for (int x = cx - half; x <= cx + half; x++) {
			const bool edge = x == cx - half || x == cx + half || y == 0 || y == h - 1 ||
				(y >= 7 && (x == cx - half + 1 || x == cx + half - 1) && half > 1);
			shield[(y0 + y) * MBAR_ICON_W + x] = edge ? line : in_fill ? fill : track;
		}
	}
	if (strcmp(status.phase, "ok") == 0) {
		const int tick[][2] = { { 3, 6 }, { 4, 7 }, { 5, 8 }, { 6, 7 }, { 7, 6 }, { 8, 5 } };
		for (size_t i = 0; i < sizeof(tick) / sizeof(tick[0]); i++) {
			shield[(y0 + tick[i][1]) * MBAR_ICON_W + x0 + tick[i][0]] = 0xFFFFFFFFu;
		}
	} else if (strcmp(status.phase, "problems") == 0) {
		/* "!": a stroke and a dot. */
		for (int y = 2; y <= 7; y++) {
			shield[(y0 + y) * MBAR_ICON_W + x0 + 5] = 0xFFFFFFFFu;
		}
		shield[(y0 + 9) * MBAR_ICON_W + x0 + 5] = 0xFFFFFFFFu;
	}
}

/* ---- the bus ----------------------------------------------------------------- */

void inspmenu_status(const char *json) {
	struct insp_status s;
	if (!inspmenu_parse(json, &s)) {
		return;
	}
	status = s;
	char now[32];
	if (running()) {
		snprintf(now, sizeof(now), "running %d", (int)status.percent);
	} else {
		snprintf(now, sizeof(now), "%s %d", status.phase, status.problems);
	}
	if (!present || strcmp(now, shown) != 0) {
		present = true;
		snprintf(shown, sizeof(shown), "%s", now);
		menubar_apps_changed();
	}
}

void inspmenu_gone(void) {
	if (present) {
		present = false;
		*shown = 0;
		menubar_apps_changed();
	}
}

static void status_read(GObject *source, GAsyncResult *res, gpointer data) {
	GVariant *r = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), res, NULL);
	if (!r) {
		return;
	}
	const char *json = NULL;
	g_variant_get(r, "(&s)", &json);
	inspmenu_status(json);
	g_variant_unref(r);
}

static void on_changed(GDBusConnection *c, const char *sender, const char *path,
		const char *iface, const char *signal, GVariant *params, gpointer data) {
	if (!g_variant_is_of_type(params, G_VARIANT_TYPE("(s)"))) {
		return;
	}
	const char *json = NULL;
	g_variant_get(params, "(&s)", &json);
	inspmenu_status(json);
}

static void appeared(GDBusConnection *c, const char *name, const char *owner, gpointer data) {
	/* Attach first: from then on the agent draws nothing of its own. */
	g_dbus_connection_call(session_bus, AG_NAME, AG_PATH, AG_NAME, "Attach", NULL, NULL,
		G_DBUS_CALL_FLAGS_NONE, 2000, NULL, NULL, NULL);
	g_dbus_connection_call(session_bus, AG_NAME, AG_PATH, AG_NAME, "GetStatus", NULL,
		G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL, status_read, NULL);
}

static void vanished(GDBusConnection *c, const char *name, gpointer data) {
	inspmenu_gone();
}

void inspmenu_init(void) {
	session_bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
	if (!session_bus) {
		return;
	}
	g_dbus_connection_signal_subscribe(session_bus, AG_NAME, AG_NAME, "Changed", AG_PATH, NULL,
		G_DBUS_SIGNAL_FLAGS_NONE, on_changed, NULL, NULL);
	g_bus_watch_name_on_connection(session_bus, AG_NAME, G_BUS_NAME_WATCHER_FLAGS_NONE,
		appeared, vanished, NULL, NULL);
}

/* ---- the menu ---------------------------------------------------------------- */

/* 1:05, or 0:04. */
static void minutes(long long ms, char *out, size_t size) {
	const long long s = ms / 1000;
	snprintf(out, size, "%lld:%02lld", s / 60, s % 60);
}

void inspmenu_add(struct mb_menu *menus, int *n) {
	if (!present) {
		return;
	}
	struct mb_menu *menu = menus_new_menu(menus, n, NULL);
	if (!menu) {
		return;
	}
	paint_shield();
	menu->icon = shield;
	if (running()) {
		menu->cells_w = gauges_percent_cells(menu, 0, (int)status.percent);
	}

	char line[256], time[24];
	minutes(status.elapsed_ms, time, sizeof(time));
	if (running()) {
		snprintf(line, sizeof(line),
			status.first ? _("Inspectan: First check, %d%% done") : _("Inspectan: Checking, %d%% done"),
			(int)status.percent);
		menus_add_item(menu, line, 0, false, ACT_NONE, NULL);
		if (*status.label) {
			menus_add_item(menu, status.label, 0, false, ACT_NONE, NULL);
		}
		snprintf(line, sizeof(line), _("Time so far: %s"), time);
	} else {
		if (strcmp(status.phase, "ok") == 0) {
			snprintf(line, sizeof(line), "%s", _("Inspectan: No problems found"));
		} else if (strcmp(status.phase, "problems") == 0) {
			snprintf(line, sizeof(line), _("Inspectan: Problems found (%d)"), status.problems);
		} else {
			snprintf(line, sizeof(line), "%s", _("Inspectan: The check couldn't finish"));
		}
		menus_add_item(menu, line, 0, false, ACT_NONE, NULL);
		snprintf(line, sizeof(line), _("Time taken: %s"), time);
	}
	menus_add_item(menu, line, 0, false, ACT_NONE, NULL);
	menus_add_item(menu, NULL, 0, false, ACT_NONE, NULL);
	menus_add_item(menu, _("Open Inspectan…"), 0, true, ACT_LAUNCH, "inspectan-agent open");
	if (running()) {
		menus_add_item(menu, _("Stop Checking"), 0, true, ACT_LAUNCH, "inspectan-agent cancel");
	}
}
