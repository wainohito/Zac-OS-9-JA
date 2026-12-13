/*
 * ui-text (lib/text.c). ZacOS 9 JA draws every letter from the outline face
 * by default, redrawn at the screen's own pixels at 2x and 3x as well;
 * ui-text=bitmap brings back the bitmap letters and the 1x picture
 * enlarged at whole scales, as upstream ZacOS 9 draws by default.
 * ZACOS9_UI_TEXT stands in for desktop.conf here.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "text.h"

static int fails;

static void check(bool ok, const char *what) {
	printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	fails += !ok;
}

static int ink_width(const struct plat_text *t) {
	return t && t->ink_l >= 0 ? t->ink_r - t->ink_l + 1 : 0;
}

int main(void) {
	/* No setting: outline letters (ZacOS 9 JA). */
	unsetenv("ZACOS9_UI_TEXT");
	check(pl_text_hires(), "outline letters by default");
	check(pl_redraw_quarters(8) == 8 && pl_redraw_quarters(12) == 12,
		"2x and 3x are redrawn at the screen's pixels by default");

	/* ui-text=bitmap: the bitmap letters, as upstream draws them. */
	setenv("ZACOS9_UI_TEXT", "bitmap", 1);
	check(!pl_text_hires(), "ui-text=bitmap turns outline text off");
	check(pl_redraw_quarters(8) == 0 && pl_redraw_quarters(12) == 0,
		"with bitmap letters 2x and 3x enlarge the 1x picture");
	check(pl_redraw_quarters(6) == 6, "1.5x is redrawn at the screen's pixels either way");
	check(pl_redraw_quarters(4) == 0, "1x is drawn as it is");
	struct plat_text *bitmap = text_render("File", 10000);
	check(ink_width(bitmap) == 21, "the bitmap File is the HIG's 21 px");

	/* ui-text=outline. */
	setenv("ZACOS9_UI_TEXT", "outline", 1);
	check(pl_text_hires(), "ui-text=outline turns outline text on");
	check(pl_redraw_quarters(8) == 8 && pl_redraw_quarters(12) == 12,
		"2x and 3x are redrawn at the screen's pixels");
	check(pl_redraw_quarters(4) == 0, "1x is still drawn as it is");
	struct plat_text *outline = text_render("File", 10000);
	check(ink_width(outline) > 0, "outline text has ink");
	struct plat_text *twice = text_render_scaled(outline, 8);
	check(twice != NULL, "outline text can be drawn again at 2x");
	if (twice) {
		const int w1 = ink_width(outline), w2 = ink_width(twice);
		check(w2 >= 2 * w1 - 3 && w2 <= 2 * w1 + 3, "at 2x it is about twice as wide");
		text_destroy(twice);
	}
	struct plat_text *kana = text_render("ファイル", 10000);
	check(ink_width(kana) > 0, "kana are drawn");

	/* A button's label (text_render_fit): set tighter, then smaller, to
	 * fit; cut only when even 85% doesn't fit. */
	const int full = ink_width(kana);
	struct plat_text *fits = text_render_fit("ファイル", full, PL_FONT_SYSTEM);
	check(fits && fits->fit_scale == 0 && ink_width(fits) == full,
		"a label that fits is drawn as it is");
	text_destroy(fits);
	struct plat_text *tight = text_render_fit("ファイル", full - 3, PL_FONT_SYSTEM);
	check(tight && ink_width(tight) <= full - 3 && tight->fit_scale > 0 &&
		strstr(tight->utf8, "…") == NULL, "a label a little too wide is set tighter, not cut");
	if (tight) {
		struct plat_text *tight2 = text_render_scaled(tight, 8);
		check(tight2 && ink_width(tight2) <= 2 * (full - 3) + 3,
			"at 2x it is drawn as tight as at 1x");
		text_destroy(tight2);
	}
	text_destroy(tight);
	struct plat_text *cut = text_render_fit("ファイル", full / 2, PL_FONT_SYSTEM);
	check(cut && strstr(cut->utf8, "…") != NULL, "a label far too wide is still cut");
	text_destroy(cut);

	text_destroy(kana);
	text_destroy(outline);
	text_destroy(bitmap);
	return fails ? 1 : 0;
}
