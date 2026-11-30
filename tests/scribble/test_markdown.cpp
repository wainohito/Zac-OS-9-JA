/*
 * Scribble's Markdown (shell/scribble/markdown.cpp and scribblewindow.cpp):
 * lists that go on after Return, the task boxes the preview checks, the
 * Format menu's marks, and a .md document opening with Edit and Preview.
 */
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextEdit>
#include <cstdio>

#include "markdown.h"
#include "scribblewindow.h"

static int fails;
static void check(bool ok, const char *what) {
	std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	fails += !ok;
}

static QString next(const QString &line, bool *end) {
	return md::continuation(line, end);
}

static void key(QWidget *w, int k, Qt::KeyboardModifiers mods = Qt::NoModifier) {
	QKeyEvent press(QEvent::KeyPress, k, mods);
	QApplication::sendEvent(w, &press);
}

int main(int argc, char **argv) {
	QApplication app(argc, argv);
	bool end = false;

	check(next("- milk", &end) == "- " && !end, "a bullet goes on");
	check(next("  * eggs", &end) == "  * " && !end, "with its indent and marker");
	check(next("2. two", &end) == "3. " && !end, "a numbered item counts up");
	check(next("9) nine", &end) == "10) ", "with its ) and past 9");
	check(next("- [x] done", &end) == "- [ ] " && !end, "a task goes on, unchecked");
	check(next("> said", &end) == "> " && !end, "a quote goes on");
	check(next("- ", &end).isEmpty() && end, "an empty item ends the list");
	check(next("- [ ] ", &end).isEmpty() && end, "an empty task too");
	check(next("plain", &end).isEmpty() && !end, "other lines: nothing");
	check(md::indentStep("- a") == "  " && md::indentStep("10. a") == "    " && md::indentStep("a").isEmpty(),
		"a level deeper is as wide as the marker");

	const QString tasks = "- [ ] one\n```\n- [ ] in code\n```\n* [x] two\n1. [ ] three\n- [] not one\n";
	check(md::taskBoxAt(tasks, 0) == 3, "the first task's box");
	check(tasks[md::taskBoxAt(tasks, 1)] == 'x', "fenced code left out: the second is * [x]");
	check(md::taskBoxAt(tasks, 2) == tasks.indexOf("[ ] three") + 1, "a numbered task counts");
	check(md::taskBoxAt(tasks, 3) == -1, "[] isn't a task");

	check(md::toggleWrap("word", "**") == "**word**" && md::toggleWrap("**word**", "**") == "word",
		"bold put in and taken out");
	check(md::setLinePrefix("## Old", "# ") == "# Old" && md::setLinePrefix("- [ ] x", "> ") == "> x",
		"a line's start replaced");
	check(md::isMarkdownPath("/a/Notes.MD") && md::isMarkdownPath("b.markdown") && !md::isMarkdownPath("c.txt"),
		"Markdown by its name");

	QTemporaryDir dir;
	const QString path = dir.path() + "/list.md";
	QFile f(path);
	f.open(QIODevice::WriteOnly);
	f.write("# To do\n\n- [ ] milk\n- [ ] eggs\n");
	f.close();
	auto *w = new ScribbleWindow;
	check(w->open(path) && w->markdown(), "a .md document opens as Markdown");
	w->showPreview(true);
	check(w->previewing() && w->preview()->toPlainText().contains("milk"), "Preview shows it");
	w->toggleTask(1);
	check(w->editor()->toPlainText().contains("- [x] eggs") && w->editor()->document()->isModified(),
		"a task's box checked from the preview, in the text");
	w->showPreview(false);

	QTextEdit *e = w->editor();
	QTextCursor c = e->textCursor();
	c.movePosition(QTextCursor::End);
	c.movePosition(QTextCursor::PreviousCharacter); /* at the end of "- [x] eggs" */
	e->setTextCursor(c);
	key(e, Qt::Key_Return);
	check(e->textCursor().block().text() == "- [ ] ", "Return in a task list: a new, unchecked task");
	key(e, Qt::Key_Return);
	check(e->textCursor().block().text().isEmpty(), "Return on an empty task ends the list");
	e->insertPlainText("- item");
	key(e, Qt::Key_Tab);
	check(e->textCursor().block().text() == "  - item", "Tab moves a list item in");
	key(e, Qt::Key_Backtab, Qt::ShiftModifier);
	check(e->textCursor().block().text() == "- item", "Shift-Tab moves it out");

	c = e->textCursor();
	c.movePosition(QTextCursor::EndOfBlock);
	c.movePosition(QTextCursor::StartOfWord, QTextCursor::KeepAnchor);
	e->setTextCursor(c);
	w->format("bold");
	check(e->textCursor().block().text() == "- **item**" && e->textCursor().selectedText() == "item",
		"Bold puts ** around the selection, still selected");
	w->format("bold");
	check(e->textCursor().block().text() == "- item", "and Bold again takes them out");
	w->format("h2");
	check(e->textCursor().block().text() == "## item", "Heading 2 replaces the list start");
	w->format("h2");
	check(e->textCursor().block().text() == "item", "and again takes it off");
	w->format("numbered");
	check(e->textCursor().block().text() == "1. item", "Numbered List");

	w->setMarkdown(false);
	w->format("bold");
	check(e->textCursor().block().text() == "1. item" && !w->markdown(), "plain text: no Format");

	QStringList regular, mono;
	ScribbleWindow::fontFamilies(&regular, &mono);
	bool zacos = false;
	for (const QString &family : regular + mono) {
		zacos |= family.startsWith("ZacOS 9");
	}
	check(!zacos, "the Font menu leaves out ZacOS 9's own pixel fonts");
	w->editor()->document()->setModified(false);
	delete w;
	return fails ? 1 : 0;
}
