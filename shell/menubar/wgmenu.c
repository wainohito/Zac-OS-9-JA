/* ZacOS 9 JA: WhiteGate's menu in the menu bar, beside the input method's.
 * It shows while whitegated (WhiteGate, the personal firewall) runs: a
 * small shield in the colour of its mode, and a menu that opens each of
 * WhiteGate's pages. Its state comes from whitegated over the system bus. */
#include <gio/gio.h>
#include <string.h>

#include "i18n.h"
#include "menubar.h"
#include "menudraw.h"

#define WG_NAME "org.whitegate.Daemon1"
#define WG_PATH "/org/whitegate/Daemon1"

static GDBusConnection *system_bus;
static bool present;
static char mode[16]; /* "log", "normal", "hard" */
static uint32_t shield[MBAR_ICON_W * MBAR_ICON_H];
static guint changed_signal;

/* The shield: 11 by 13 pixels in the middle of the title's icon, filled
 * with the mode's colour and outlined a shade darker. */
static void draw_shield(uint32_t fill, uint32_t line) {
	memset(shield, 0, sizeof(shield));
	const int w = 11, h = 13;
	const int x0 = (MBAR_ICON_W - w) / 2, y0 = (MBAR_ICON_H - h) / 2;
	for (int y = 0; y < h; y++) {
		/* Straight sides, then narrowing to a point. */
		const int half = y < 7 ? 5 : 5 - (y - 6);
		const int cx = x0 + w / 2;
		for (int x = cx - half; x <= cx + half; x++) {
			const bool edge = x == cx - half || x == cx + half || y == 0 || y == h - 1 ||
				(y >= 7 && (x == cx - half + 1 || x == cx + half - 1) && half > 1);
			shield[(y0 + y) * MBAR_ICON_W + x] = edge ? line : fill;
		}
	}
	/* A white tick: allowed things pass. */
	const int tick[][2] = { { 3, 6 }, { 4, 7 }, { 5, 8 }, { 6, 7 }, { 7, 6 }, { 8, 5 } };
	for (size_t i = 0; i < sizeof(tick) / sizeof(tick[0]); i++) {
		shield[(y0 + tick[i][1]) * MBAR_ICON_W + x0 + tick[i][0]] = 0xFFFFFFFFu;
	}
}

static void paint_for_mode(void) {
	if (strcmp(mode, "hard") == 0) {
		draw_shield(0xFFCC3333u, 0xFF801818u);
	} else if (strcmp(mode, "normal") == 0) {
		draw_shield(0xFF3A9A48u, 0xFF1E5A28u);
	} else {
		draw_shield(0xFFE0A020u, 0xFF8A5E0Au); /* log mode: amber, nothing is stopped */
	}
}

static void status_read(GObject *source, GAsyncResult *res, gpointer data) {
	GVariant *r = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), res, NULL);
	if (!r) {
		return;
	}
	const char *json = NULL;
	g_variant_get(r, "(&s)", &json);
	/* {"mode":"log",...}: the one field this needs. */
	const char *m = json ? strstr(json, "\"mode\":\"") : NULL;
	if (m) {
		m += 8;
		const char *end = strchr(m, '"');
		const size_t n = end ? (size_t)(end - m) : 0;
		if (n > 0 && n < sizeof(mode)) {
			memcpy(mode, m, n);
			mode[n] = 0;
		}
	}
	g_variant_unref(r);
	paint_for_mode();
	present = true;
	menubar_apps_changed();
}

static void ask_status(void) {
	g_dbus_connection_call(system_bus, WG_NAME, WG_PATH, WG_NAME, "GetStatus", NULL,
		G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL, status_read, NULL);
}

static void on_changed(GDBusConnection *c, const char *sender, const char *path,
		const char *iface, const char *signal, GVariant *params, gpointer data) {
	const char *what = NULL;
	g_variant_get(params, "(&s)", &what);
	if (what && strcmp(what, "mode") == 0) {
		ask_status();
	}
}

static void appeared(GDBusConnection *c, const char *name, const char *owner, gpointer data) {
	ask_status();
}

static void vanished(GDBusConnection *c, const char *name, gpointer data) {
	if (present) {
		present = false;
		menubar_apps_changed();
	}
}

void wgmenu_init(void) {
	system_bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (!system_bus) {
		return;
	}
	strcpy(mode, "log");
	paint_for_mode();
	changed_signal = g_dbus_connection_signal_subscribe(system_bus, WG_NAME, WG_NAME, "Changed",
		WG_PATH, NULL, G_DBUS_SIGNAL_FLAGS_NONE, on_changed, NULL, NULL);
	g_bus_watch_name_on_connection(system_bus, WG_NAME, G_BUS_NAME_WATCHER_FLAGS_NONE,
		appeared, vanished, NULL, NULL);
}

void wgmenu_add(struct mb_menu *menus, int *n) {
	if (!present) {
		return;
	}
	struct mb_menu *menu = menus_new_menu(menus, n, NULL);
	if (!menu) {
		return;
	}
	menu->icon = shield;
	const char *state = strcmp(mode, "hard") == 0 ? _("WhiteGate: Strict (only allowed connections)")
		: strcmp(mode, "normal") == 0 ? _("WhiteGate: On (asks before new connections)")
		: _("WhiteGate: Log mode (nothing is blocked yet)");
	menus_add_item(menu, state, 0, false, ACT_NONE, NULL);
	menus_add_item(menu, NULL, 0, false, ACT_NONE, NULL);
	menus_add_item(menu, _("Apps' Connections…"), 0, true, ACT_LAUNCH, "whitegate --show apps");
	menus_add_item(menu, _("System's Connections…"), 0, true, ACT_LAUNCH, "whitegate --show system");
	menus_add_item(menu, _("Connections Now…"), 0, true, ACT_LAUNCH, "whitegate --show now");
	menus_add_item(menu, _("Open to Others…"), 0, true, ACT_LAUNCH, "whitegate --show listen");
}
