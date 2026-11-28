#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileSystemWatcher>
#include <QStandardPaths>
#include <QTimer>

#include "platinumshell.h"
#include "settings.h"
#include "terminalwindow.h"
#include "tr.h"

int main(int argc, char **argv) {
	qputenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1");
	QApplication app(argc, argv);
	zacos9_i18n_init();
	QApplication::setApplicationName(QStringLiteral("Terminal"));
	QApplication::setDoubleClickInterval(pl_double_click_ms());
	/* The app ID zacos9-wm knows: ⌘ stays ⌘ in this window. */
	QGuiApplication::setDesktopFileName("zacos9-terminal");
	QCommandLineParser parser;
	parser.setApplicationDescription("ZacOS 9 JA Terminal");
	parser.addHelpOption();
	QCommandLineOption dirOption({ "d", "directory" }, "Start the shell in this folder.", "folder");
	parser.addOption(dirOption);
	parser.process(app);
	platinumShellInit();

	/* Appearance's Terminal font: windows follow a change at once. */
	const QString conf = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
		"/zacos9/desktop.conf";
	QFileSystemWatcher watcher;
	watcher.addPath(conf);
	watcher.addPath(QFileInfo(conf).path());
	QTimer settle;
	settle.setSingleShot(true);
	settle.setInterval(200);
	QObject::connect(&settle, &QTimer::timeout, [&] {
		if (!watcher.files().contains(conf) && QFileInfo::exists(conf)) {
			watcher.addPath(conf); /* saved by replacing the file */
		}
		TerminalWindow::refreshAll();
	});
	QObject::connect(&watcher, &QFileSystemWatcher::fileChanged, &settle, qOverload<>(&QTimer::start));
	QObject::connect(&watcher, &QFileSystemWatcher::directoryChanged, &settle, qOverload<>(&QTimer::start));

	TerminalWindow::open(parser.value(dirOption));
	return app.exec();
}
