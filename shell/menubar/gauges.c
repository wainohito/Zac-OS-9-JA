/* ZacOS 9 JA: activity gauges at the left of the menu bar's right side,
 * each turned on in Zac Menu Options (desktop.conf menubar-cpu and
 * menubar-network, "true"):
 *
 * - CPU: a bar per core, filled from the bottom as busy as the core was
 *   over the last second (/proc/stat), in the accent colour.
 * - Network: what came in and went out over the last second, all
 *   interfaces but loopback (/proc/net/dev), as "↓1.2M ↑34K": each figure
 *   in a field of fixed width, a digit to a column of its own (as figures
 *   in a monospaced font), so the arrows and the units stay put.
 *
 * Each is a menu: the figures, then Pedigree or WhiteGate's live
 * connections. They are read once a second (main.c's gauge timer, only
 * while one is on) and only their titles are redrawn (menus_refresh_gauges). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "draw.h"
#include "i18n.h"
#include "menubar.h"
#include "menudraw.h"
#include "settings.h"
#include "text.h"

#define MAX_CORES 256

static int cores;
static unsigned long long busy_was[MAX_CORES], total_was[MAX_CORES];
static double load[MAX_CORES];  /* 0..1 per core */
static double load_all;
static unsigned long long rx_was, tx_was;
static double rx_rate, tx_rate; /* bytes a second */
static bool have_cpu, have_net;
static uint32_t cpu_icon[MBAR_ICON_W * MBAR_ICON_H];

static bool setting_on(const char *key) {
	char v[8];
	return pl_setting(key, v, sizeof(v)) &&
		(strcmp(v, "true") == 0 || strcmp(v, "on") == 0 || strcmp(v, "1") == 0);
}

bool gauges_cpu_shown(void) {
	return setting_on("menubar-cpu");
}

bool gauges_network_shown(void) {
	return setting_on("menubar-network");
}

bool gauges_wanted(void) {
	return gauges_cpu_shown() || gauges_network_shown();
}

/* The files read; tests point them elsewhere. */
static const char *proc_file(const char *env, const char *path) {
	const char *v = getenv(env);
	return v && *v ? v : path;
}

static void read_cpu(void) {
	FILE *f = fopen(proc_file("ZACOS9_PROC_STAT", "/proc/stat"), "r");
	if (!f) {
		return;
	}
	char line[512];
	int n = 0;
	unsigned long long busy_sum = 0, total_sum = 0, busy_sum_was = 0, total_sum_was = 0;
	while (fgets(line, sizeof(line), f) && n < MAX_CORES) {
		int id;
		unsigned long long v[8] = { 0 };
		/* "cpuN user nice system idle iowait irq softirq steal": the
		 * per-core lines, not the "cpu " total. */
		if (strncmp(line, "cpu", 3) != 0 || line[3] < '0' || line[3] > '9') {
			continue; /* the "cpu " total and the other lines */
		}
		if (sscanf(line, "cpu%d %llu %llu %llu %llu %llu %llu %llu %llu", &id,
				&v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) < 5) {
			continue;
		}
		const unsigned long long idle = v[3] + v[4];
		const unsigned long long total = v[0] + v[1] + v[2] + v[3] + v[4] + v[5] + v[6] + v[7];
		const unsigned long long busy = total - idle;
		if (have_cpu && total > total_was[n]) {
			load[n] = (double)(busy - busy_was[n]) / (double)(total - total_was[n]);
			if (load[n] < 0) {
				load[n] = 0;
			} else if (load[n] > 1) {
				load[n] = 1;
			}
		}
		busy_sum += busy;
		total_sum += total;
		busy_sum_was += busy_was[n];
		total_sum_was += total_was[n];
		busy_was[n] = busy;
		total_was[n] = total;
		n++;
	}
	fclose(f);
	if (have_cpu && total_sum > total_sum_was) {
		load_all = (double)(busy_sum - busy_sum_was) / (double)(total_sum - total_sum_was);
	}
	cores = n;
	have_cpu = n > 0;
}

static void read_network(double seconds) {
	FILE *f = fopen(proc_file("ZACOS9_PROC_NET_DEV", "/proc/net/dev"), "r");
	if (!f) {
		return;
	}
	char line[512];
	unsigned long long rx = 0, tx = 0;
	while (fgets(line, sizeof(line), f)) {
		char *colon = strchr(line, ':');
		if (!colon) {
			continue; /* the two header lines */
		}
		*colon = 0;
		const char *name = line + strspn(line, " ");
		if (strcmp(name, "lo") == 0) {
			continue;
		}
		unsigned long long v[9];
		if (sscanf(colon + 1, "%llu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2],
				&v[3], &v[4], &v[5], &v[6], &v[7], &v[8]) == 9) {
			rx += v[0];
			tx += v[8];
		}
	}
	fclose(f);
	if (have_net && seconds > 0) {
		rx_rate = rx >= rx_was ? (double)(rx - rx_was) / seconds : 0;
		tx_rate = tx >= tx_was ? (double)(tx - tx_was) / seconds : 0;
	}
	rx_was = rx;
	tx_was = tx;
	have_net = true;
}

void gauges_tick(double seconds) {
	if (gauges_cpu_shown()) {
		read_cpu();
	}
	if (gauges_network_shown()) {
		read_network(seconds);
	}
}

/* One bar per core across the icon's 20 pixels: 2 wide with a gap while
 * they fit, else 1 wide; more cores than columns share a column (the
 * busiest of them). Each bar: a grey track, filled from the bottom. */
static void draw_cpu(void) {
	memset(cpu_icon, 0, sizeof(cpu_icon));
	const int n = cores > 0 ? cores : 1;
	int columns = n, bar = 2, gap = 1;
	if (n * 3 - 1 > MBAR_ICON_W) {
		bar = 1;
		gap = n * 2 - 1 <= MBAR_ICON_W ? 1 : 0;
		if (n * (bar + gap) - gap > MBAR_ICON_W) {
			columns = MBAR_ICON_W;
		}
	}
	const int top = 1, height = MBAR_ICON_H - 2;
	const uint32_t track = 0xFFA8A8A8u, fill = pl_accent_current().shadow;
	const int width = columns * (bar + gap) - gap;
	const int x0 = (MBAR_ICON_W - width) / 2;
	for (int c = 0; c < columns; c++) {
		/* The cores this column shows, and the busiest of them. */
		const int from = c * n / columns, to = (c + 1) * n / columns;
		double busy = 0;
		for (int i = from; i < to && i < MAX_CORES; i++) {
			busy = load[i] > busy ? load[i] : busy;
		}
		const int filled = (int)(busy * height + 0.5);
		for (int x = x0 + c * (bar + gap); x < x0 + c * (bar + gap) + bar; x++) {
			for (int y = 0; y < height; y++) {
				cpu_icon[(top + y) * MBAR_ICON_W + x] = y >= height - filled ? fill : track;
			}
		}
	}
}

/* 0B, 950B, 12K, 1.2M: short enough for the bar, and always a unit at
 * the end (the fields line up on it). */
static void short_rate(double bytes, char *out, size_t size) {
	if (bytes < 1000) {
		snprintf(out, size, "%.0fB", bytes);
	} else if (bytes < 10e3) {
		snprintf(out, size, "%.1fK", bytes / 1e3);
	} else if (bytes < 1e6) {
		snprintf(out, size, "%.0fK", bytes / 1e3);
	} else if (bytes < 10e6) {
		snprintf(out, size, "%.1fM", bytes / 1e6);
	} else if (bytes < 1e9) {
		snprintf(out, size, "%.0fM", bytes / 1e6);
	} else {
		snprintf(out, size, "%.1fG", bytes / 1e9);
	}
}

/* The network title in pieces at fixed places: an arrow, then a field as
 * wide as the widest figure ("888K"), the figure's characters laid in from
 * the field's right edge: the unit in a column as wide as the widest unit,
 * each digit in a column as wide as the widest digit (centred), the point
 * in its own. So the arrows never move, nor the units, and a figure's
 * digits only as many places as it has. */
#define CELL_GAP 1   /* between characters */
#define FIELD_GAP 6  /* between the first figure and the second arrow */
#define ARROW_GAP 3  /* between an arrow and its field */

struct glyph_widths {
	int digit, point, unit, arrow;
};

static int ink_w(const struct plat_text *t) {
	return t && t->ink_l >= 0 ? t->ink_r - t->ink_l + 1 : 0;
}

static int widest(const char *const *texts, int n) {
	int w = 0;
	for (int i = 0; i < n; i++) {
		struct plat_text *t = text_render(texts[i], 100000 /* no limit */);
		const int iw = ink_w(t);
		w = iw > w ? iw : w;
		text_destroy(t);
	}
	return w;
}

static struct glyph_widths glyph_widths(void) {
	static const char *const digits[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
	static const char *const units[] = { "B", "K", "M", "G" };
	static const char *const point[] = { "." };
	static const char *const arrows[] = { "↓", "↑" };
	return (struct glyph_widths){
		.digit = widest(digits, 10),
		.point = widest(point, 1),
		.unit = widest(units, 4),
		.arrow = widest(arrows, 2),
	};
}

static void add_cell(struct mb_menu *m, const char *s, int x, int width) {
	struct plat_text *t = text_render(s, 100000 /* no limit */);
	if (!t || m->n_cells >= MBAR_CELLS) {
		text_destroy(t);
		return;
	}
	m->cells[m->n_cells] = t;
	m->cell_x[m->n_cells] = x + (width - ink_w(t)) / 2;
	m->n_cells++;
}

/* The field's width: three digits and a unit ("888K"), the widest. */
static int field_w(const struct glyph_widths *w) {
	return 3 * (w->digit + CELL_GAP) + w->unit;
}

/* The figure's characters from the field's right edge (x + field_w). */
static void add_field(struct mb_menu *m, const char *figure, int x, const struct glyph_widths *w) {
	int right = x + field_w(w);
	for (int i = (int)strlen(figure) - 1; i >= 0; i--) {
		const char c = figure[i];
		const int cw = c >= '0' && c <= '9' ? w->digit : c == '.' ? w->point : w->unit;
		right -= cw;
		const char s[2] = { c, 0 };
		add_cell(m, s, right, cw);
		right -= CELL_GAP;
	}
}

static void network_cells(struct mb_menu *m, const char *down, const char *up) {
	const struct glyph_widths w = glyph_widths();
	if (w.digit <= 0) {
		return; /* no text: the plain title */
	}
	int x = 0;
	add_cell(m, "↓", x, w.arrow);
	x += w.arrow + ARROW_GAP;
	add_field(m, down, x, &w);
	x += field_w(&w) + FIELD_GAP;
	add_cell(m, "↑", x, w.arrow);
	x += w.arrow + ARROW_GAP;
	add_field(m, up, x, &w);
	m->cells_w = x + field_w(&w);
}

/* 1.2 MB/s in the menu. */
static void long_rate(double bytes, char *out, size_t size) {
	if (bytes < 1000) {
		snprintf(out, size, _("%.0f bytes/s"), bytes);
	} else if (bytes < 1e6) {
		snprintf(out, size, _("%.1f KB/s"), bytes / 1e3);
	} else {
		snprintf(out, size, _("%.1f MB/s"), bytes / 1e6);
	}
}

static bool installed(const char *program) {
	char path[256];
	const char *dirs[] = { "/usr/bin", "/usr/local/bin", "/bin" };
	for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
		snprintf(path, sizeof(path), "%s/%s", dirs[i], program);
		FILE *f = fopen(path, "r");
		if (f) {
			fclose(f);
			return true;
		}
	}
	return false;
}

int gauges_cores(void) {
	return cores;
}

double gauges_core_load(int core) {
	return core >= 0 && core < cores ? load[core] : 0;
}

void gauges_network_rates(double *in, double *out) {
	*in = rx_rate;
	*out = tx_rate;
}

int gauges_add(struct mb_menu *menus, int *n) {
	int added = 0;
	if (gauges_cpu_shown()) {
		draw_cpu();
		struct mb_menu *m = menus_new_menu(menus, n, NULL);
		m->id = "cpu";
		m->icon = cpu_icon;
		char line[96];
		snprintf(line, sizeof(line), _("CPU: %d%% (%d cores)"), (int)(load_all * 100 + 0.5), cores);
		menus_add_item(m, line, 0, false, ACT_NONE, NULL);
		for (int i = 0; i < cores && i < 16; i++) {
			snprintf(line, sizeof(line), _("Core %d: %d%%"), i + 1, (int)(load[i] * 100 + 0.5));
			menus_add_item(m, line, 0, false, ACT_NONE, NULL);
		}
		menus_add_item(m, NULL, 0, false, ACT_NONE, NULL);
		menus_add_item(m, _("Open Pedigree…"), 0, true, ACT_LAUNCH, "zacos9-pedigree");
		added++;
	}
	if (gauges_network_shown()) {
		char down[16], up[16], title[48];
		short_rate(rx_rate, down, sizeof(down));
		short_rate(tx_rate, up, sizeof(up));
		snprintf(title, sizeof(title), "↓%s ↑%s", down, up);
		struct mb_menu *m = menus_new_menu(menus, n, title);
		m->id = "network";
		network_cells(m, down, up);
		char rate[32], line[96];
		long_rate(rx_rate, rate, sizeof(rate));
		snprintf(line, sizeof(line), _("Receiving: %s"), rate);
		menus_add_item(m, line, 0, false, ACT_NONE, NULL);
		long_rate(tx_rate, rate, sizeof(rate));
		snprintf(line, sizeof(line), _("Sending: %s"), rate);
		menus_add_item(m, line, 0, false, ACT_NONE, NULL);
		if (installed("whitegate")) {
			menus_add_item(m, NULL, 0, false, ACT_NONE, NULL);
			menus_add_item(m, _("Connections Now…"), 0, true, ACT_LAUNCH, "whitegate --show now");
		}
		added++;
	}
	return added;
}
