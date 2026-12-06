/*
 * ZacOS 9 JA: Inspectan's menu in the menu bar (shell/menubar/inspmenu.c):
 * the agent's JSON read; nothing on the bar until the agent says something
 * and after it has gone; the shield filling as the check goes on, the
 * percentage beside it only while checking; the title made again only when
 * what it shows changes; Stop Checking only while checking.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menubar.h"
#include "menudraw.h"

/* The menu calls inspmenu.c and gauges.c make, recorded. */
void sibling_program(const char *program, char *out, size_t size) {
	snprintf(out, size, "%s", program);
}

static int rebuilds;
void menubar_apps_changed(void) {
	rebuilds++;
}

struct mb_menu *menus_new_menu(struct mb_menu *menus, int *n, const char *title) {
	struct mb_menu *m = &menus[(*n)++];
	memset(m, 0, sizeof(*m));
	m->title = title ? strdup(title) : NULL;
	return m;
}
struct mb_item *menus_add_item(struct mb_menu *m, const char *label, char key, bool enabled,
		enum action action, const char *arg) {
	(void)key;
	struct mb_item *it = &m->items[m->n++];
	memset(it, 0, sizeof(*it));
	it->label = label ? strdup(label) : NULL;
	it->enabled = enabled;
	it->action = action;
	it->arg = arg ? strdup(arg) : NULL;
	return it;
}

static int fails;
static void check(bool ok, const char *what) {
	printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	fails += !ok;
}

static int count_colour(const uint32_t *icon, uint32_t colour) {
	int n = 0;
	for (int i = 0; i < MBAR_ICON_W * MBAR_ICON_H; i++) {
		n += icon[i] == colour;
	}
	return n;
}

static const struct mb_item *item_with(const struct mb_menu *m, const char *arg) {
	for (int i = 0; i < m->n; i++) {
		if (m->items[i].arg && strcmp(m->items[i].arg, arg) == 0) {
			return &m->items[i];
		}
	}
	return NULL;
}

static struct mb_menu bar[MAX_RIGHT];
static int built(void) {
	int n = 0;
	inspmenu_add(bar, &n);
	return n;
}

#define BLUE 0xFF3B82F6u /* the shield's fill while checking */

int main(void) {
	struct insp_status s;
	check(inspmenu_parse("{\"elapsed_ms\":4200,\"init\":true,\"label\":\"\\\"変更\\\" を検証中\","
			"\"percent\":48.5,\"phase\":\"running\",\"problems\":0}", &s),
		"the agent's JSON is read");
	check(strcmp(s.phase, "running") == 0 && s.percent == 48.5 && s.elapsed_ms == 4200 && s.first,
		"phase, percentage, time and first check");
	check(strcmp(s.label, "\"変更\" を検証中") == 0, "the step, quotes unescaped, UTF-8 kept");
	check(!inspmenu_parse("{}", &s) && !inspmenu_parse("not json", &s) && !inspmenu_parse(NULL, &s),
		"anything without a phase is not taken");
	check(inspmenu_parse("{\"phase\":\"running\",\"percent\":180}", &s) && s.percent == 100,
		"the percentage is kept to 0..100");

	check(built() == 0, "nothing on the bar before the agent says anything");

	inspmenu_status("{\"elapsed_ms\":1000,\"init\":false,\"label\":\"x\",\"percent\":10.2,"
		"\"phase\":\"running\",\"problems\":0}");
	check(rebuilds == 1, "the first state puts it on the bar");
	check(built() == 1 && bar[0].icon != NULL, "a shield while checking");
	const int low = count_colour(bar[0].icon, BLUE);
	check(bar[0].cells_w == 0 || bar[0].n_cells == 3, "\"10%\" beside it: three characters");
	check(item_with(&bar[0], "inspectan-agent open") != NULL, "Open Inspectan…");
	check(item_with(&bar[0], "inspectan-agent cancel") != NULL, "Stop Checking while checking");
	check(bar[0].items[0].label && strstr(bar[0].items[0].label, "10") && !bar[0].items[0].enabled,
		"the first item says how far, and can't be chosen");

	inspmenu_status("{\"elapsed_ms\":1500,\"percent\":10.4,\"phase\":\"running\",\"problems\":0}");
	check(rebuilds == 1, "the same percentage: the title isn't made again");

	inspmenu_status("{\"elapsed_ms\":9000,\"percent\":90,\"phase\":\"running\",\"problems\":0}");
	check(rebuilds == 2, "a new percentage: made again");
	built();
	check(count_colour(bar[0].icon, BLUE) > low, "the shield fills as the check goes on");

	inspmenu_status("{\"elapsed_ms\":9500,\"percent\":100,\"phase\":\"ok\",\"problems\":0}");
	built();
	check(rebuilds == 3, "the result: made again");
	check(bar[0].n_cells == 0 && bar[0].cells_w == 0, "no percentage with the result");
	check(count_colour(bar[0].icon, 0xFFFFFFFFu) > 0 && count_colour(bar[0].icon, BLUE) == 0,
		"a white tick on green");
	check(item_with(&bar[0], "inspectan-agent cancel") == NULL, "no Stop Checking once done");

	inspmenu_status("{\"elapsed_ms\":9500,\"percent\":100,\"phase\":\"problems\",\"problems\":2}");
	built();
	check(strstr(bar[0].items[0].label, "2") != NULL, "how many problems");

	inspmenu_gone();
	check(rebuilds == 5 && built() == 0, "gone from the bar when the agent exits");

	printf("%s\n", fails ? "FAILED" : "all passed");
	return fails ? 1 : 0;
}
