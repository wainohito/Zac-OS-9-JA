#pragma once

#include <QMainWindow>

class QAction;
class QActionGroup;
class QMenu;
class QTermWidget;

/*
 * ZacOS 9 JA's Terminal: a QTermWidget (the terminal of Konsole and
 * QTerminal) in a Platinum window. Its scroll bar is a Qt one, drawn by the
 * ZacOS style as Mac OS 9's; the scrollback has no limit; ⌘ keys are the
 * Mac's (zacos9-wm leaves ⌘ as ⌘ for this window, so Control-C still
 * interrupts); the font is Appearance's Terminal font; colours are chosen
 * in the View menu and kept in ~/.config/zacos9/terminal.ini.
 */
class TerminalWindow : public QMainWindow {
public:
	explicit TerminalWindow(const QString &directory = QString());
	~TerminalWindow() override;

protected:
	/* ⌘ keys belong to the menus, never to the shell (as on a Mac): one
	 * that no enabled menu item took (Undo, Cut) beeps instead of reaching
	 * the program in the terminal as an Alt or escape sequence. */
	bool eventFilter(QObject *watched, QEvent *event) override;

public:

	/* A new window, a little below and to the right of the front one. */
	static TerminalWindow *open(const QString &directory = QString());
	/* Appearance's font and the chosen colours, again, in every window. */
	static void refreshAll();

private:
	void buildMenus();
	void applyLook();
	void applyColors();
	void chooseColor(bool background);
	void selectAll();
	void showContextMenu(const QPoint &pos);

	QTermWidget *m_term = nullptr;
	QAction *m_copy = nullptr;
	QMenu *m_schemeMenu = nullptr;
	QActionGroup *m_schemeGroup = nullptr;
};
