#include "terminalwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <qtermwidget.h>

#include "settings.h"
#include "tr.h"

namespace {

QList<TerminalWindow *> &windows() {
	static QList<TerminalWindow *> list;
	return list;
}

/* The scheme a new Terminal starts with: dark text on white, as a Mac's
 * windows are. */
const char DEFAULT_SCHEME[] = "BlackOnWhite";
/* The colours chosen with Text Color… and Background Color…: written as a
 * scheme of its own, on the one chosen before. */
const char CUSTOM_SCHEME[] = "ZacOS-Custom";

QString settingsPath() {
	return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
		"/zacos9/terminal.ini";
}

QString customSchemeDir() {
	return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
		"/zacos9/terminal/color-schemes";
}

/* The View menu's names for qtermwidget's schemes; others keep their own. */
QString schemeTitle(const QString &id) {
	static const QList<QPair<const char *, const char *>> names = {
		{ "BlackOnWhite", "Black on White" },
		{ "WhiteOnBlack", "White on Black" },
		{ "BlackOnLightYellow", "Black on Light Yellow" },
		{ "BlackOnRandomLight", "Black on a Random Light Color" },
		{ "GreenOnBlack", "Green on Black" },
		{ "DarkPastels", "Dark Pastels" },
		{ "Solarized", "Solarized Dark" },
		{ "SolarizedLight", "Solarized Light" },
		{ "Linux", "Linux Console" },
		{ CUSTOM_SCHEME, "Custom" },
	};
	for (const auto &n : names) {
		if (id == n.first) {
			return tr9(n.second);
		}
	}
	return id;
}

/* Appearance > Fonts > Terminal (the same setting foot uses). */
QFont terminalFont() {
	char family[256] = "";
	char size[16] = "";
	QString name;
	if (pl_setting("terminal-font-family", family, sizeof(family)) && family[0]) {
		name = QString::fromUtf8(family);
	}
	if (name.isEmpty() || name == "monospace") {
		/* Japanese and Latin of one width each, from one font: VL Gothic
		 * (ZacOS 9 JA installs it for this), else Noto Sans Mono CJK JP. */
		/* hasFamily, not families(): under a Japanese locale Qt lists a
		 * family by its Japanese name ("VL ゴシック"). */
		name = QFontDatabase::hasFamily("VL Gothic") ? QStringLiteral("VL Gothic")
			: QFontDatabase::hasFamily("Noto Sans Mono CJK JP") ? QStringLiteral("Noto Sans Mono CJK JP")
			: QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
	}
	QFont font(name);
	font.setStyleHint(QFont::TypeWriter);
	font.setFixedPitch(true);
	double points = 11;
	if (pl_setting("terminal-font-size", size, sizeof(size)) && atof(size) >= 6 && atof(size) <= 48) {
		points = atof(size);
	}
	font.setPointSizeF(points);
	return font;
}

QString programPath(const char *name) {
	const QString beside = QCoreApplication::applicationDirPath() + "/" + name;
	return QFileInfo::exists(beside) ? beside : QStandardPaths::findExecutable(name);
}

/* A copy of `base`'s scheme with the given text and background colours. */
bool writeCustomScheme(const QString &base, const QColor &fg, const QColor &bg) {
	QString text;
	for (const QString &dir : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation,
			"qtermwidget6/color-schemes", QStandardPaths::LocateDirectory)) {
		QFile f(dir + "/" + base + ".colorscheme");
		if (f.open(QIODevice::ReadOnly)) {
			text = QString::fromUtf8(f.readAll());
			break;
		}
	}
	if (text.isEmpty()) {
		text = "[General]\nDescription=Custom\n";
	}
	const auto setColor = [&text](const QString &section, const QColor &c) {
		const QString value = QString("Color=%1,%2,%3").arg(c.red()).arg(c.green()).arg(c.blue());
		QRegularExpression re("(\\[" + QRegularExpression::escape(section) + "\\]\\s*\\n)Color=[^\\n]*");
		if (text.contains(re)) {
			text.replace(re, "\\1" + value);
		} else {
			text += "\n[" + section + "]\n" + value + "\n";
		}
	};
	for (const char *s : { "Foreground", "ForegroundIntense", "ForegroundFaint" }) {
		setColor(s, fg);
	}
	for (const char *s : { "Background", "BackgroundIntense", "BackgroundFaint" }) {
		setColor(s, bg);
	}
	text.replace(QRegularExpression("Description=[^\\n]*"), "Description=ZacOS Custom");
	QDir().mkpath(customSchemeDir());
	QSaveFile out(customSchemeDir() + "/" + CUSTOM_SCHEME + ".colorscheme");
	if (!out.open(QIODevice::WriteOnly)) {
		return false;
	}
	out.write(text.toUtf8());
	return out.commit();
}

} // namespace

TerminalWindow::TerminalWindow(const QString &directory) {
	setAttribute(Qt::WA_DeleteOnClose);
	/* The window and the program are "Terminal", in every language, as the
	 * Zac menu and the menu bar call it. */
	setWindowTitle(QStringLiteral("Terminal"));
	windows().append(this);

	QTermWidget::addCustomColorSchemeDir(customSchemeDir());
	m_term = new QTermWidget(0, this);
	m_term->setScrollBarPosition(QTermWidget::ScrollBarRight);
	m_term->setHistorySize(-1); /* no limit */
	m_term->setMargin(4);
	m_term->setKeyboardCursorShape(QTermWidget::KeyboardCursorShape::BlockCursor);
	m_term->setBlinkingCursor(true);
	m_term->setMotionAfterPasting(2); /* back to the prompt */
	const QString shell = qEnvironmentVariable("SHELL", "/bin/bash");
	m_term->setShellProgram(shell);
	m_term->setWorkingDirectory(directory.isEmpty() ? QDir::homePath() : directory);
	QStringList env = QProcess::systemEnvironment();
	env << "TERM=xterm-256color" << "COLORTERM=truecolor" << "TERM_PROGRAM=ZacOS-Terminal";
	m_term->setEnvironment(env);
	m_term->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_term, &QWidget::customContextMenuRequested, this,
		[this](const QPoint &pos) { showContextMenu(pos); });
	connect(m_term, &QTermWidget::finished, this, &QWidget::close);
	setCentralWidget(m_term);

	buildMenus();
	applyLook();
	/* The widget that takes the keys is qtermwidget's own display, inside. */
	m_term->installEventFilter(this);
	for (QWidget *child : m_term->findChildren<QWidget *>()) {
		child->installEventFilter(this);
	}
	m_term->startShellProgram();
	m_term->setFocus();
	resize(m_term->sizeHint().isValid() ? QSize(640, 420) : QSize(640, 420));
}

TerminalWindow::~TerminalWindow() {
	windows().removeAll(this);
}

bool TerminalWindow::eventFilter(QObject *watched, QEvent *event) {
	if (event->type() == QEvent::KeyPress) {
		auto *key = static_cast<QKeyEvent *>(event);
		const int k = key->key();
		const bool modifierOnly = k == Qt::Key_Meta || k == Qt::Key_Super_L || k == Qt::Key_Super_R ||
			k == Qt::Key_Shift || k == Qt::Key_Control || k == Qt::Key_Alt;
		if ((key->modifiers() & Qt::MetaModifier) && !modifierOnly) {
			/* A shortcut of an enabled menu item never gets here: Qt runs it
			 * first. What does is a ⌘ key with nothing to do. */
			QApplication::beep();
			return true;
		}
	}
	return QMainWindow::eventFilter(watched, event);
}

TerminalWindow *TerminalWindow::open(const QString &directory) {
	auto *w = new TerminalWindow(directory);
	w->show();
	return w;
}

void TerminalWindow::refreshAll() {
	for (TerminalWindow *w : windows()) {
		w->applyLook();
	}
}

void TerminalWindow::buildMenus() {
	const auto cmd = [](int key) { return QKeySequence(Qt::META | key); };

	QMenu *file = menuBar()->addMenu(tr9("File"));
	file->addAction(tr9("New Window"), cmd(Qt::Key_N), this, [this] {
		TerminalWindow::open(m_term->workingDirectory());
	});
	file->addSeparator();
	file->addAction(tr9("Font Settings…"), this, [] {
		QProcess::startDetached(programPath("zacos9-appearance"), { "fonts" });
	});
	file->addSeparator();
	file->addAction(tr9("Close Window"), cmd(Qt::Key_W), this, &QWidget::close);
	file->addAction(tr9("Quit"), cmd(Qt::Key_Q), qApp, &QApplication::closeAllWindows);

	QMenu *edit = menuBar()->addMenu(tr9("Edit"));
	QAction *undo = edit->addAction(tr9("Undo"));
	undo->setShortcut(cmd(Qt::Key_Z));
	undo->setEnabled(false);
	edit->addSeparator();
	QAction *cut = edit->addAction(tr9("Cut"));
	cut->setShortcut(cmd(Qt::Key_X));
	cut->setEnabled(false); /* a terminal's text can't be taken away */
	m_copy = edit->addAction(tr9("Copy"), cmd(Qt::Key_C), this, [this] {
		if (m_term->selectedText().isEmpty()) {
			QApplication::beep();
			return;
		}
		m_term->copyClipboard();
	});
	/* Always on, so ⌘C is never passed to the shell; with nothing selected
	 * it beeps. */
	edit->addAction(tr9("Paste"), cmd(Qt::Key_V), m_term, &QTermWidget::pasteClipboard);
	edit->addAction(tr9("Select All"), cmd(Qt::Key_A), this, [this] { selectAll(); });
	edit->addSeparator();
	edit->addAction(tr9("Find…"), cmd(Qt::Key_F), m_term, &QTermWidget::toggleShowSearchBar);
	edit->addAction(tr9("Clear Scrollback"), cmd(Qt::Key_K), m_term, &QTermWidget::clear);

	QMenu *view = menuBar()->addMenu(tr9("View"));
	m_schemeMenu = view->addMenu(tr9("Color Scheme"));
	m_schemeGroup = new QActionGroup(this);
	m_schemeGroup->setExclusive(true);
	QStringList schemes = QTermWidget::availableColorSchemes();
	schemes.removeAll(CUSTOM_SCHEME);
	schemes.removeAll("historic");
	std::sort(schemes.begin(), schemes.end(), [](const QString &a, const QString &b) {
		return schemeTitle(a).localeAwareCompare(schemeTitle(b)) < 0;
	});
	schemes.prepend(CUSTOM_SCHEME);
	for (const QString &id : schemes) {
		QAction *a = m_schemeMenu->addAction(schemeTitle(id));
		a->setCheckable(true);
		a->setData(id);
		m_schemeGroup->addAction(a);
		if (id == CUSTOM_SCHEME) {
			m_schemeMenu->addSeparator();
		}
	}
	connect(m_schemeGroup, &QActionGroup::triggered, this, [](QAction *a) {
		QSettings st(settingsPath(), QSettings::IniFormat);
		st.setValue("scheme", a->data().toString());
		TerminalWindow::refreshAll();
	});
	view->addAction(tr9("Text Color…"), this, [this] { chooseColor(false); });
	view->addAction(tr9("Background Color…"), this, [this] { chooseColor(true); });
	view->addSeparator();
	view->addAction(tr9("Bigger"), cmd(Qt::Key_Equal), m_term, &QTermWidget::zoomIn);
	view->addAction(tr9("Smaller"), cmd(Qt::Key_Minus), m_term, &QTermWidget::zoomOut);

	/* The menus live in the menu bar (another program), so a shortcut on a
	 * menu item alone is never seen when ⌘ is pressed in this window: the
	 * window takes every item with a shortcut as its own action too. */
	for (QMenu *menu : { file, edit, view }) {
		for (QAction *a : menu->actions()) {
			if (!a->shortcut().isEmpty()) {
				a->setShortcutContext(Qt::WindowShortcut);
				addAction(a);
			}
		}
	}
}

void TerminalWindow::applyLook() {
	m_term->setTerminalFont(terminalFont());
	applyColors();
}

void TerminalWindow::applyColors() {
	QSettings st(settingsPath(), QSettings::IniFormat);
	QString scheme = st.value("scheme", DEFAULT_SCHEME).toString();
	const bool customExists = QFileInfo::exists(customSchemeDir() + "/" + CUSTOM_SCHEME + ".colorscheme");
	if ((scheme == CUSTOM_SCHEME && !customExists) ||
			(scheme != CUSTOM_SCHEME && !QTermWidget::availableColorSchemes().contains(scheme))) {
		scheme = DEFAULT_SCHEME;
	}
	m_term->setColorScheme(scheme);
	for (QAction *a : m_schemeGroup->actions()) {
		a->setChecked(a->data().toString() == scheme);
		if (a->data().toString() == CUSTOM_SCHEME) {
			a->setEnabled(customExists);
		}
	}
}

/* Text Color… and Background Color…: the scheme in use, with that colour
 * changed, becomes the Custom scheme. */
void TerminalWindow::chooseColor(bool background) {
	QSettings st(settingsPath(), QSettings::IniFormat);
	const QString scheme = st.value("scheme", DEFAULT_SCHEME).toString();
	const QString base = scheme == CUSTOM_SCHEME ? st.value("custom-base", DEFAULT_SCHEME).toString() : scheme;
	const QPalette pal = m_term->palette();
	QColor fg = st.value("custom-text", pal.color(QPalette::WindowText)).value<QColor>();
	QColor bg = st.value("custom-background", pal.color(QPalette::Window)).value<QColor>();
	if (scheme != CUSTOM_SCHEME) {
		/* Start from what the window shows now. */
		fg = pal.color(QPalette::WindowText);
		bg = pal.color(QPalette::Window);
	}
	const QColor picked = QColorDialog::getColor(background ? bg : fg, this,
		background ? tr9("Background Color") : tr9("Text Color"));
	if (!picked.isValid()) {
		return;
	}
	(background ? bg : fg) = picked;
	if (!writeCustomScheme(base, fg, bg)) {
		return;
	}
	st.setValue("custom-base", base);
	st.setValue("custom-text", fg);
	st.setValue("custom-background", bg);
	st.setValue("scheme", CUSTOM_SCHEME);
	st.sync();
	TerminalWindow::refreshAll();
}

/* All the text, the scrollback included. */
void TerminalWindow::selectAll() {
	const int last = m_term->historyLinesCount() + m_term->screenLinesCount() - 1;
	m_term->setSelectionStart(0, 0);
	m_term->setSelectionEnd(last, m_term->screenColumnsCount());
	m_term->update();
}

void TerminalWindow::showContextMenu(const QPoint &pos) {
	QMenu menu(this);
	QAction *copy = menu.addAction(tr9("Copy"), m_term, &QTermWidget::copyClipboard);
	copy->setEnabled(!m_term->selectedText().isEmpty());
	menu.addAction(tr9("Paste"), m_term, &QTermWidget::pasteClipboard);
	menu.addAction(tr9("Select All"), this, [this] { selectAll(); });
	menu.addSeparator();
	menu.addAction(tr9("Clear Scrollback"), m_term, &QTermWidget::clear);
	menu.exec(m_term->mapToGlobal(pos));
}
