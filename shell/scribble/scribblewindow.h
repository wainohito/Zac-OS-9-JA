#pragma once

#include <QMainWindow>
#include <QProcess>

#include "textfile.h"

class QAction;
class QMenu;
class QTabBar;
class QStackedWidget;
class QTextBrowser;
class QTextEdit;
class QWidget;
namespace md {
class Highlighter;
}

/*
 * A Scribble document window (Mac OS 9's SimpleText): one text file, its
 * menus in ZacOS 9's menu bar. Closing it with changes asks to save them.
 *
 * ZacOS 9 JA: a Markdown document (.md, or View ▸ Markdown) has two views,
 * Edit and Preview, switched with ⌘R or the buttons at the window's top,
 * and a Format menu in place of Style. In Edit, it is colored as typed, a
 * list or quote goes on after Return (Return on an empty item ends it), Tab
 * and Shift-Tab move a list item in and out. In Preview, clicking a task's
 * box checks or unchecks it in the text. The Font menu lists the fonts Font
 * Manager has on, monospaced ones in a submenu.
 */
class ScribbleWindow : public QMainWindow {
public:
	ScribbleWindow();
	/* Opens `path` in this (new) window; false, with an alert, if it can't. */
	bool open(const QString &path);
	/* New window: untitled, or for a file chosen. */
	static ScribbleWindow *newWindow();
	static void chooseAndOpen();
	bool save();
	bool saveAs();

	/* For tests. */
	QTextEdit *editor() const { return m_edit; }
	QTextBrowser *preview() const { return m_preview; }
	bool markdown() const { return m_markdown; }
	bool previewing() const;
	void setMarkdown(bool on);
	void showPreview(bool on);
	/* Toggles the n-th task box from the preview, as a click on it does. */
	void toggleTask(int n);
	/* The Format menu's commands, by name ("bold", "h2", "bullet", …). */
	void format(const QString &what);
	/* The Font menu's families: regular ones, then monospaced ones. */
	static void fontFamilies(QStringList *regular, QStringList *monospaced);

protected:
	void closeEvent(QCloseEvent *e) override;
	bool eventFilter(QObject *watched, QEvent *event) override;

private:
	void buildMenus();
	void updateTitle();
	void find(bool again);
	void applyFont();
	void speakSelection();
	void stopSpeaking();
	void renderPreview();
	void stylePreview();
	bool markdownKey(QKeyEvent *e);
	void prefixLines(const QString &prefix);
	void wrapSelection(const QString &marker);
	void insertLink();
	void insertBlock(const QString &text);
	bool previewClick(const QPoint &pos);

	QTextEdit *m_edit = nullptr;
	QTextBrowser *m_preview = nullptr;
	QStackedWidget *m_stack = nullptr;
	QWidget *m_modeBar = nullptr;
	QTabBar *m_modeTabs = nullptr;
	md::Highlighter *m_highlighter = nullptr;
	QMenu *m_styleMenu = nullptr, *m_formatMenu = nullptr;
	QAction *m_markdownAction = nullptr, *m_previewAction = nullptr;
	bool m_markdown = false;
	static bool isStyledPath(const QString &path);
	bool hasStyles() const;
	QString m_path;
	TextFile m_file;
	QString m_findText;
	QProcess m_speech;
	bool m_speechStopped = false;
};
