#pragma once

/*
 * What Software Update needs to know, kept apart from its window so it
 * can be tested: ZacOS 9's newest release on GitHub, the Debian updates
 * apt would install, and Debian version order.
 */

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <vector>

/* The GitHub repository releases come from ("owner/name");
 * ZACOS9_UPDATE_REPO overrides it, for tests and forks. */
QString updateRepo();
/* https://api.github.com/repos/<repo>/releases/latest; ZACOS9_UPDATE_URL
 * overrides the whole URL (tests serve a file). */
QString updateReleaseUrl();
/* The same release without GitHub's API: the repository's Atom feed and
 * the release page's own asset list. GitHub's API has a 60-request hour
 * for a whole address, shared between everyone behind it, and some
 * networks refuse api.github.com while github.com works, so Software
 * Update falls back to these when the API answers with an error. */
QString updateAtomUrl();
QString updateAssetsUrl(const QString &tag);
QString updateSumsUrl(const QString &tag);

struct ReleasePackage {
	QString name;   /* zacos9_0.2.0_amd64.deb */
	QString url;
	QString sha256; /* the asset's digest from GitHub, hex; empty if none given */
};

struct Release {
	QString version;   /* the tag without a leading "v": "0.1.0" */
	QString tag;       /* the tag as GitHub spells it: "v0.1.0" */
	QString name;      /* the release's title, or the tag */
	QString notes;     /* its description (Markdown, as written) */
	/* The release's packages for this machine's architecture: zacos9
	 * first, then zacos9-session and zacos9-greeter when the release has
	 * them (1.18.28 and later; older releases have only zacos9). */
	std::vector<ReleasePackage> packages;
	/* ZacOS 9 JA: the WhiteGate firewall's package, if the release has
	 * one for this architecture (whitegate_<version>_<arch>.deb). It is
	 * not part of the set: Software Update adds it to bring an installed
	 * WhiteGate up to date, or installs it alone (zacos9-update --whitegate). */
	ReleasePackage whitegate;
	QString whitegateVersion;
	/* ZacOS 9 JA: Old Dog's emulators (zacos9-emulators_<version>_<arch>.deb),
	 * installed alone when Old Dog finds none (zacos9-update --emulators).
	 * The version is the file name's: GitHub turns the package version's
	 * "~" into ".". */
	ReleasePackage emulators;
	QString emulatorsVersion;
	/* ZacOS 9 JA: the Inspectan tamper check, if the release has it for
	 * this architecture: inspectan_<version>_<arch>.deb first, then its
	 * window inspectan-gui_<version>_all.deb of the same version. Like
	 * WhiteGate, not part of the set: Software Update brings an installed
	 * Inspectan up to date, or installs it alone (zacos9-update --inspectan). */
	std::vector<ReleasePackage> inspectan;
	QString inspectanVersion;
	/* ZacOS 9 JA: Olaireky, the traffic viewer (olaireky_<version>_<arch>.deb,
	 * from its own repository, wainohito/olaireky). Not part of the set:
	 * Software Update brings an installed Olaireky up to date, and adds it
	 * to a system that never had it (see olairekyComesAlong), or installs
	 * it alone (zacos9-update --olaireky). */
	ReleasePackage olaireky;
	QString olairekyVersion;
	bool valid = false;
};

/* A "releases/latest" reply. `arch` is dpkg's ("amd64"). Not valid if
 * the JSON is wrong, or there is no zacos9_*_<arch>.deb among its assets. */
Release parseRelease(const QByteArray &json, const QString &arch);

/* The newest entry of GitHub's release Atom feed: version, tag, title
 * and notes (the feed carries the notes as HTML, converted here to the
 * plain text the What's New window draws). It has no packages: they come
 * from parseReleaseAssets(), below. Not valid if the feed is malformed or
 * its newest tag is not a Debian version. */
Release parseReleaseAtom(const QByteArray &xml);
/* A release page's expanded asset list (HTML): the same packages the
 * API would name for this architecture, in parseRelease()'s order, with
 * their download URLs. Empty if the page names no zacos9 package. */
std::vector<ReleasePackage> parseReleaseAssets(const QByteArray &html, const QString &arch);
/* The same page as a whole release: the set as above, and the packages
 * attached apart from it (WhiteGate, Inspectan, Olaireky, the emulators).
 * It has no version, tag or notes; those come from the feed. */
Release parseReleasePage(const QByteArray &html, const QString &arch);
/* ZacOS 9 JA: Olaireky on systems from before it was part of ZacOS 9 JA.
 * The setting "olaireky" remembers it per user: "had" once Olaireky was
 * seen installed, "offered" once the login offer was shown. A system that
 * never had it is offered it once at login (zacos9-update --whatsnew), and
 * gets it with the next ZacOS 9 update if it still hasn't; one the user
 * removed isn't put back. */
/* The setting's new value, given the installed Olaireky (or empty). */
QString olairekyMark(const QString &have, const QString &mark);
/* Whether to offer Olaireky at login. */
bool olairekyOffer(const QString &have, const QString &mark);
/* Whether Olaireky `version` from the release comes along with a ZacOS 9
 * update: to bring an installed one up to date, or to a user who never
 * had it. */
bool olairekyComesAlong(const QString &version, const QString &have, const QString &mark);
/* A release's SHA256SUMS ("hash  name" lines): the hash for `name`, in
 * lower case, or empty. */
QString releaseSha256(const QByteArray &sums, const QString &name);

struct DebianUpdate {
	QString package, from, to;
};

/* A ZacOS Extra installed on this computer, from dpkg's record. */
struct InstalledExtra {
	QString package; /* zacos9-extra-steam */
	QString extra;   /* steam */
	QString version; /* what dpkg says is installed */
};

/* `apt-get -s upgrade` output: its "Inst" lines (new packages it would
 * add have no "from"). */
std::vector<DebianUpdate> parseAptSimulation(const QString &out);

/* What the Debian half of a check says beside its updates: empty if
 * both `apt-get update` (refreshCode) and the simulation (simulateCode,
 * failing with `error` from apt) worked; otherwise why "no updates"
 * can't be believed. -1 is "didn't start" or "was killed". */
QString debianCheckProblem(int refreshCode, int simulateCode, const QString &error);

/* `dpkg-query -W -f='${Package}\t${Status}\t${Version}\n'` output: the
 * ZacOS extras that are installed, not those removed with config files
 * left, with their versions. */
std::vector<InstalledExtra> parseInstalledExtras(const QString &dpkgQuery);
/* The same, asked of dpkg. */
std::vector<InstalledExtra> installedExtras();

/* Debian version order, by dpkg itself: true if a is newer than b. */
bool versionNewer(const QString &a, const QString &b);
/* The installed version of a package, or empty. */
QString installedVersion(const QString &package);
/* dpkg's architecture name ("amd64"). */
QString debArchitecture();

/* Post-restart What's New: shown once per version, from
 * <notes dir>/<installed version>.txt. ZACOS9_WHATSNEW_DIR overrides the
 * notes directory, for tests. */
QString whatsnewNotesDir();
QString whatsnewNotesFile(const QString &version);
QString whatsnewSeenFile();
/* True when `installed` is newer than `seen` (empty `seen` counts as
 * older; empty `installed` never shows). */
bool whatsnewShouldShow(const QString &installed, const QString &seen);

/* Whether this is a ZacOS 9 session. The autostart entries and the daily
 * check's user timer are installed for every desktop, and some sessions
 * ignore OnlyShowIn; the LXQt or IceWM login must not get ZacOS's What's
 * New window or its Software Update window. */
bool zacosSessionAllowed(const QByteArray &desktop);
