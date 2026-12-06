/*
 * Software Update's checks: a GitHub "releases/latest" reply (which .deb
 * it picks, which tags it refuses), apt's upgrade simulation, and Debian
 * version order through dpkg itself. No network; nothing is installed.
 */
#include <QCoreApplication>
#include <QTextStream>

#include "updatecheck.h"

static int fails;

static void check(bool ok, const QString &what) {
	QTextStream(stdout) << (ok ? "ok    " : "FAIL  ") << what << "\n";
	fails += !ok;
}

static const char RELEASE[] = R"({
  "tag_name": "v0.2.0",
  "name": "ZacOS 9 0.2.0",
  "body": "Global menus.",
  "assets": [
    { "name": "zacos9-dbgsym_0.2.0_amd64.deb",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9-dbgsym_0.2.0_amd64.deb" },
    { "name": "zacos9_0.2.0_arm64.deb",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9_0.2.0_arm64.deb" },
    { "name": "zacos9_0.2.0_amd64.deb",
      "digest": "sha256:ABCDEF0123",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9_0.2.0_amd64.deb" },
    { "name": "zacos9-session_0.2.0_amd64.deb",
      "digest": "sha256:1111",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9-session_0.2.0_amd64.deb" },
    { "name": "zacos9-greeter_0.2.0_amd64.deb",
      "digest": "sha256:2222",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9-greeter_0.2.0_amd64.deb" },
    { "name": "zacos9-claris-emailer_amd64.deb",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9-claris-emailer_amd64.deb" },
    { "name": "zacos9-claris-emailer_0.1.0_amd64.deb",
      "digest": "sha256:3333",
      "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/zacos9-claris-emailer_0.1.0_amd64.deb" }
  ]
})";

int main(int argc, char *argv[]) {
	QCoreApplication app(argc, argv);

	/* ---- releases ---- */
	Release r = parseRelease(RELEASE, "amd64");
	check(r.valid, "a release with an amd64 package is valid");
	check(r.version == "0.2.0", "the version is the tag without its v");
	check(r.packages.size() == 4,
		"the release keeps zacos9, session, greeter and the Claris Emailer package for amd64");
	check(r.packages.size() == 4 &&
		r.packages[0].name == "zacos9_0.2.0_amd64.deb" &&
		r.packages[1].name == "zacos9-session_0.2.0_amd64.deb" &&
		r.packages[2].name == "zacos9-greeter_0.2.0_amd64.deb" &&
		r.packages[3].name == "zacos9-claris-emailer_0.1.0_amd64.deb",
		"the metapackage comes first, then the packages it needs, then Claris Emailer");
	check(r.packages.size() == 4 && r.packages[0].sha256 == "abcdef0123" &&
		r.packages[1].sha256 == "1111" && r.packages[2].sha256 == "2222" &&
		r.packages[3].sha256 == "3333",
		"each digest is kept, lower case, without sha256:, and the stable alias is skipped");
	check(r.name == "ZacOS 9 0.2.0" && r.notes == "Global menus.", "title and notes are kept");
	check(r.whitegate.url.isEmpty() && r.whitegateVersion.isEmpty(), "no WhiteGate package: none kept");

	/* ZacOS 9 JA: the firewall is attached to the release, apart from the set. */
	Release wg = parseRelease(R"({"tag_name":"v0.3.0","assets":[
		{"name":"whitegate_0.1.1_i386.deb","browser_download_url":"https://example.com/whitegate_0.1.1_i386.deb"},
		{"name":"zacos9_0.3.0_amd64.deb","browser_download_url":"https://example.com/zacos9_0.3.0_amd64.deb"},
		{"name":"whitegate_0.1.1_amd64.deb","digest":"sha256:ABC",
		 "browser_download_url":"https://example.com/whitegate_0.1.1_amd64.deb"}]})", "amd64");
	check(wg.valid && wg.packages.size() == 1, "WhiteGate isnt one of the releases set");
	check(wg.whitegate.name == "whitegate_0.1.1_amd64.deb" && wg.whitegateVersion == "0.1.1" &&
		wg.whitegate.sha256 == "abc", "WhiteGate for this architecture is kept, with its version and digest");
	check(parseRelease(R"({"tag_name":"v0.3.0","assets":[
		{"name":"zacos9_0.3.0_amd64.deb","browser_download_url":"https://example.com/zacos9_0.3.0_amd64.deb"},
		{"name":"whitegate_0.1.1_amd64.deb","browser_download_url":"http://example.com/whitegate_0.1.1_amd64.deb"}]})",
		"amd64").whitegate.url.isEmpty(), "WhiteGate only over https");

	/* ZacOS 9 JA: Inspectan and its window, a pair of the same version. */
	const Release in = parseRelease(R"({"tag_name":"v1.18.47+ja1","assets":[
		{"name":"zacos9_1.18.47+ja1_amd64.deb","browser_download_url":"https://example.com/zacos9_1.18.47+ja1_amd64.deb"},
		{"name":"inspectan_0.1.0-1_arm64.deb","browser_download_url":"https://example.com/inspectan_0.1.0-1_arm64.deb"},
		{"name":"inspectan-gui_0.1.0-1_all.deb","digest":"sha256:DEF",
		 "browser_download_url":"https://example.com/inspectan-gui_0.1.0-1_all.deb"},
		{"name":"inspectan_0.1.0-1_amd64.deb","digest":"sha256:ABC",
		 "browser_download_url":"https://example.com/inspectan_0.1.0-1_amd64.deb"}]})", "amd64");
	check(in.valid && in.packages.size() == 1, "Inspectan isn't one of the release's set");
	check(in.inspectan.size() == 2 && in.inspectanVersion == "0.1.0-1" &&
		in.inspectan[0].name == "inspectan_0.1.0-1_amd64.deb" && in.inspectan[0].sha256 == "abc" &&
		in.inspectan[1].name == "inspectan-gui_0.1.0-1_all.deb" && in.inspectan[1].sha256 == "def",
		"Inspectan for this architecture comes first, then its window, with their digests");
	check(parseRelease(R"({"tag_name":"v1","assets":[
		{"name":"zacos9_1_amd64.deb","browser_download_url":"https://example.com/zacos9_1_amd64.deb"},
		{"name":"inspectan_0.1.0-1_amd64.deb","browser_download_url":"https://example.com/inspectan_0.1.0-1_amd64.deb"},
		{"name":"inspectan-gui_0.0.9-1_all.deb","browser_download_url":"https://example.com/inspectan-gui_0.0.9-1_all.deb"}]})",
		"amd64").inspectan.empty(), "Inspectan without its window of the same version isn't offered");
	check(parseRelease(R"({"tag_name":"v1","assets":[
		{"name":"zacos9_1_amd64.deb","browser_download_url":"https://example.com/zacos9_1_amd64.deb"},
		{"name":"inspectan_0.1.0-1_amd64.deb","browser_download_url":"http://example.com/inspectan_0.1.0-1_amd64.deb"},
		{"name":"inspectan-gui_0.1.0-1_all.deb","browser_download_url":"https://example.com/inspectan-gui_0.1.0-1_all.deb"}]})",
		"amd64").inspectan.empty(), "Inspectan only over https");

	/* ZacOS 9 JA: Old Dog's emulators, attached apart from the set too; the
	 * file name's version has "." for the package version's "~". */
	Release emu = parseRelease(R"({"tag_name":"v0.3.0","assets":[
		{"name":"zacos9-emulators_0.git20260830.892eeb7.source.tar.gz","browser_download_url":"https://example.com/src.tar.gz"},
		{"name":"zacos9_0.3.0_amd64.deb","browser_download_url":"https://example.com/zacos9_0.3.0_amd64.deb"},
		{"name":"zacos9-emulators_0.git20260830.892eeb7_amd64.deb","digest":"sha256:DEF",
		 "browser_download_url":"https://example.com/zacos9-emulators_0.git20260830.892eeb7_amd64.deb"}]})", "amd64");
	check(emu.valid && emu.packages.size() == 1, "the emulators aren't one of the release's set");
	check(emu.emulators.name == "zacos9-emulators_0.git20260830.892eeb7_amd64.deb" &&
		emu.emulatorsVersion == "0.git20260830.892eeb7" && emu.emulators.sha256 == "def",
		"the emulators' package is kept, not their source, with its version and digest");
	check(wg.emulators.url.isEmpty(), "no emulator package: none kept");

	Release old = parseRelease(R"({"tag_name":"v1.0.0","assets":[
		{"name":"zacos9_1.0.0_amd64.deb","browser_download_url":"https://example.com/zacos9_1.0.0_amd64.deb"}]})",
		"amd64");
	check(old.valid && old.packages.size() == 1,
		"a release before the split has only the metapackage");
	check(!parseRelease(R"({"tag_name":"v1.0.0","assets":[
		{"name":"zacos9-session_1.0.0_amd64.deb","browser_download_url":"https://example.com/zacos9-session_1.0.0_amd64.deb"}]})",
		"amd64").valid, "a release without the metapackage is refused");

	check(!parseRelease(RELEASE, "i386").valid, "no package for this architecture: not valid");
	check(!parseRelease("not json", "amd64").valid, "broken JSON: not valid");
	check(!parseRelease(R"({"tag_name":"v1.0; rm -rf /","assets":[]})", "amd64").valid,
		"a tag that isn't a Debian version is refused");
	check(!parseRelease(R"({"tag_name":"v1.0","assets":[{"name":"zacos9_1.0_amd64.deb",
		"browser_download_url":"http://example.com/zacos9_1.0_amd64.deb"}]})", "amd64").valid,
		"a package that isn't served over https is refused");

	/* ---- apt's simulation ---- */
	const QString sim =
		"Reading package lists...\n"
		"Inst libfoo1 [1.2-1] (1.2-2 Debian-Security:13/stable-security [amd64])\n"
		"Inst linux-image-6.12.9-amd64 (6.12.9-1 Debian:13.1/stable [amd64])\n"
		"Conf libfoo1 (1.2-2 Debian-Security:13/stable-security [amd64])\n";
	const auto ups = parseAptSimulation(sim);
	check(ups.size() == 2, "two Inst lines, two updates (Conf lines aren't counted)");
	check(ups.size() == 2 && ups[0].package == "libfoo1" && ups[0].from == "1.2-1" &&
		ups[0].to == "1.2-2", "an upgrade has its old and new versions");
	check(ups.size() == 2 && ups[1].from.isEmpty() && ups[1].to == "6.12.9-1",
		"a new package has no old version");
	check(parseAptSimulation("0 upgraded, 0 newly installed.\n").empty(), "nothing to do: no updates");

	/* ---- whether "no Debian updates" can be believed ---- */
	check(debianCheckProblem(0, 0, QString()).isEmpty(), "fresh lists and a simulation that worked: believed");
	check(debianCheckProblem(1, 0, QString()).contains("last time"),
		"lists that couldn't be fetched: as of the last time");
	check(debianCheckProblem(0, 100, "E: Could not open lock file") ==
		"Couldn’t look for Debian updates: E: Could not open lock file.",
		"a simulation that failed: why, from apt");
	check(debianCheckProblem(-1, -1, QString()) == "Couldn’t look for Debian updates: apt didn’t finish.",
		"apt that didn't start: a failure, not an empty list");

	/* ---- installed ZacOS extras ---- */
	const auto extras = parseInstalledExtras(
		"zacos9-extra-steam\tinstall ok installed\t0.1.1\n"
		"zacos9-extra-nightmode\tdeinstall ok config-files\t0.1.6\n"
		"zacos9\tinstall ok installed\t1.7.1\n"
		"zacos9-extra-hue\tinstall ok installed\t0.1.2\n");
	check(extras.size() == 2 && extras[0].package == "zacos9-extra-steam" &&
		extras[0].extra == "steam" && extras[0].version == "0.1.1" &&
		extras[1].extra == "hue" && extras[1].version == "0.1.2",
		"only installed ZacOS extras are updated, with their versions");
	check(parseInstalledExtras("").empty(), "no extras: nothing to update");

	/* ---- Debian version order ---- */
	check(versionNewer("0.2.0", "0.0.1"), "0.2.0 is newer than 0.0.1");
	check(!versionNewer("0.0.1", "0.0.1"), "the same version isn't newer");
	check(versionNewer("0.10.0", "0.9.0"), "0.10.0 is newer than 0.9.0 (not a string comparison)");
	check(!versionNewer("0.2.0~rc1", "0.2.0"), "a ~rc comes before its release");
	check(versionNewer("0.1", ""), "anything is newer than not installed");
	check(!versionNewer("", "0.1"), "nothing is never newer");

	/* ---- What's New, once per version ---- */
	check(whatsnewShouldShow("1.7.0", ""), "a version with nothing seen shows");
	check(whatsnewShouldShow("1.7.0", "1.6.3"), "a newer version shows");
	check(!whatsnewShouldShow("1.6.3", "1.6.3"), "the seen version doesn't show again");
	check(!whatsnewShouldShow("1.6.3", "1.7.0"), "an older install than seen doesn't show");
	check(!whatsnewShouldShow("", ""), "nothing installed never shows");
	check(whatsnewNotesFile("1.7.0").endsWith("/1.7.0.txt"), "the notes file is named for the version");
	check(zacosSessionAllowed("ZacOS9"), "a ZacOS 9 session shows the notes");
	check(zacosSessionAllowed("ZacOS9:GNOME"), "a colon-separated desktop list finds ZacOS 9");
	check(!zacosSessionAllowed("LXQt"), "an LXQt session does not show ZacOS notes");
	check(!zacosSessionAllowed(""), "an unidentified session does not show them");

	QTextStream(stdout) << (fails ? "FAILED\n" : "all passed\n");
	return fails ? 1 : 0;
}
