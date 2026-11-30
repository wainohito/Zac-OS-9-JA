# Font Manager (ZacOS 9 JA)

Which installed fonts programs see in a ZacOS session, face by face. The
control panel is `zacos9-fontsettings` (`shell/fontsettings`), also opened
by Appearance ▸ Fonts ▸ Font Manager….

## How the session's fonts are chosen

`share/fontconfig/zacos9-fonts.conf` (the session's `FONTCONFIG_FILE`)
rejects every font, then accepts back:

1. what the desktop draws with, always: ZacOS 9 System and Views, DejaVu
   Sans, Noto Sans CJK JP at weights 80 and 200 (Regular and Bold; its
   other weights are also named "Regular", so it goes by weight), and VL
   Gothic, the Terminal's default (`fonts-vlgothic`, a dependency);
2. `~/.config/zacos9/fonts-chosen.conf`, written by the panel from
   `fonts-chosen.json` — each chosen face by its **file and index**
   (a face carries several family and style names: Noto Sans CJK KR Thin
   is also "Noto Sans CJK KR" "Regular", so a family-and-style pattern
   would accept faces not chosen);
3. `fonts-own.conf`, the user's own fonts dropped in the Fonts folder
   (the Sniffer writes it).

`fonts-chosen.json` holds `used` (the chosen faces, `Family\tStyle`) and
`seen` (every face the panel has shown). A face installed since is not in
`seen`: the panel marks it New, and it is off until checked. A face no
longer installed is dropped from both, so one installed again is new.

At login, before any program starts, `zacos9-session` runs
`zacos9-fontsettings --update`: it forgets removed faces and writes the
Fontconfig file again. The first time (no JSON) the choice is the families
`zacos9-fonts.conf` used to accept (SHIPPED in `fontchoice.cpp`, the same
list as `fontMacFamilies()`), plus those Appearance's former Add Installed
Fonts wrote to `fonts-installed.conf`; every face installed then counts as
seen.

## The panel

Two tabs, Regular Fonts and Monospaced Fonts (Fontconfig's mono, dual or
charcell spacing, "Mono" in the name, or — for a single-face file —
measured: Latin letters one width, kana and kanji twice that). Each lists
package ▸ family ▸ style with tri-state checkboxes; a package or family
with a new face comes first and open. The required faces show as Needed
and stay checked. Choosing a style shows a sample in it (its file is added
to the panel's own font list for that). Every change is saved at once;
closing the panel marks what it showed as seen.

## Tests

`font-settings` (faces from a folder of the test's own: the first choice,
a face installed later is new and off, a removed one forgotten and new
again, the Fontconfig file by file and index, the required faces) and
`fonts-for-programs` (the session's rule with the first choice).
