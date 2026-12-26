/* Many scripts in one program (the installer's language list): each letter
 * comes from a font that has it, however many fonts that takes. text.c once
 * remembered 8 and drew every later script as boxes; and a session hides
 * these fonts from programs (zacos9-fonts.conf, the argument), but not from
 * the desktop's own text. Skips a script this computer has no font for. */
#include <fontconfig/fontconfig.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "text.h"

/* Whether any font installed has it, a session's hidden ones too. */
static int has_font(FcChar32 cp) {
	static FcConfig *every;
	if (!every) {
		every = FcConfigCreate();
		FcConfigParseAndLoad(every, (const FcChar8 *)"/etc/fonts/fonts.conf", FcTrue);
		FcConfigBuildFonts(every);
	}
	FcCharSet *set = FcCharSetCreate();
	FcCharSetAddChar(set, cp);
	FcPattern *pat = FcPatternCreate();
	FcPatternAddCharSet(pat, FC_CHARSET, set);
	FcPatternAddBool(pat, FC_SCALABLE, FcTrue);
	FcObjectSet *os = FcObjectSetBuild(FC_FAMILY, NULL);
	FcFontSet *fonts = FcFontList(every, pat, os);
	const int n = fonts ? fonts->nfont : 0;
	if (fonts) {
		FcFontSetDestroy(fonts);
	}
	FcObjectSetDestroy(os);
	FcPatternDestroy(pat);
	FcCharSetDestroy(set);
	return n > 0;
}

/* A picture's checksum. */
static unsigned sum(const char *utf8) {
	struct plat_text *t = text_render_font(utf8, 1000, PL_FONT_VIEWS);
	if (!t) {
		return 0;
	}
	unsigned h = 2166136261u ^ (unsigned)t->width;
	for (int i = 0; i < t->stride * t->height; i++) {
		h = (h ^ t->mask[i]) * 16777619u;
	}
	text_destroy(t);
	return h;
}

/* The same letter drawn first thing in a program of its own. */
static unsigned sum_alone(const char *utf8) {
	int fd[2];
	unsigned h = 0;
	if (pipe(fd) != 0) {
		return 0;
	}
	const pid_t pid = fork();
	if (pid == 0) {
		h = sum(utf8);
		_exit(write(fd[1], &h, sizeof(h)) == sizeof(h) ? 0 : 1);
	}
	close(fd[1]);
	if (read(fd[0], &h, sizeof(h)) != sizeof(h)) {
		h = 0;
	}
	close(fd[0]);
	waitpid(pid, NULL, 0);
	return h;
}

int main(int argc, char **argv) {
	static const struct { FcChar32 cp; const char *letter, *name; } S[] = {
		{ 0x995, "\u0995", "Bengali" }, { 0x915, "\u0915", "Devanagari" }, { 0xA15, "\u0A15", "Gurmukhi" },
		{ 0xA95, "\u0A95", "Gujarati" }, { 0xB15, "\u0B15", "Oriya" }, { 0xB95, "\u0B95", "Tamil" },
		{ 0xC15, "\u0C15", "Telugu" }, { 0xC95, "\u0C95", "Kannada" }, { 0xD15, "\u0D15", "Malayalam" },
		{ 0xD9A, "\u0D9A", "Sinhala" }, { 0xE01, "\u0E01", "Thai" }, { 0xF40, "\u0F40", "Tibetan" },
		{ 0x1000, "\u1000", "Burmese" }, { 0x1200, "\u1200", "Ethiopic" }, { 0x1780, "\u1780", "Khmer" },
		{ 0x13A0, "\u13A0", "Cherokee" },
	};
	/* Only the fonts ZacOS 9 brings, a font for each script: with others
	 * (FreeSerif, Unifont) a few would do for all. */
	char conf[] = "/tmp/zacos9-text-scripts-XXXXXX";
	const int fd = mkstemp(conf);
	FILE *f = fd >= 0 ? fdopen(fd, "w") : NULL;
	if (!f) {
		return 1;
	}
	fputs("<?xml version=\"1.0\"?><!DOCTYPE fontconfig SYSTEM \"fonts.dtd\"><fontconfig>"
		"<dir>/usr/share/fonts/truetype/noto</dir><dir>/usr/share/fonts/truetype/dejavu</dir>"
		"<dir>/usr/share/fonts/opentype/noto</dir><cachedir prefix=\"xdg\">fontconfig</cachedir>"
		"</fontconfig>\n", f);
	fclose(f);
	setenv("FONTCONFIG_FILE", argc > 1 ? argv[1] : conf, 1);

	int fails = 0, tried = 0;
	unsigned alone[sizeof(S) / sizeof(S[0])];
	const unsigned box = sum_alone("\U000EFFFD"); /* private use: no font has it */
	for (size_t i = 0; i < sizeof(S) / sizeof(S[0]); i++) {
		alone[i] = sum_alone(S[i].letter); /* before this program knows any font */
	}
	for (size_t i = 0; i < sizeof(S) / sizeof(S[0]); i++) {
		if (!has_font(S[i].cp)) {
			printf("skip %s: no font here\n", S[i].name);
			continue;
		}
		tried++;
		/* Letters of the same box would be equal: compare with one too. */
		const bool ok = alone[i] && alone[i] != box && sum(S[i].letter) == alone[i];
		printf("%s %s\n", ok ? "ok" : "FAIL", S[i].name);
		fails += !ok;
	}
	unlink(conf);
	printf("%d scripts, %d failure(s)\n", tried, fails);
	return fails ? 1 : 0;
}
