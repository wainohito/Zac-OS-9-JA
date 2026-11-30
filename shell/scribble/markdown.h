#pragma once

/*
 * ZacOS 9 JA: Scribble's Markdown. A document ending in .md (or .markdown,
 * or one the View menu says to treat as Markdown) is written in the Edit
 * view, colored as it is typed, and read in the Preview view (Qt's own
 * Markdown: CommonMark with GitHub's tables and task lists). The helpers
 * here work on plain text, so tests can call them.
 */

#include <QRegularExpression>
#include <QString>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace md {

bool isMarkdownPath(const QString &path);

/* After Return at the end of `line`: what the next line starts with, to
 * go on with a list or a quote ("- ", "3. " after "2. ", "- [ ] " after a
 * task, "> "); empty for other lines. *end is set when the line is only
 * that start, with nothing after it: Return there ends the list (the
 * caller clears the line instead of adding one). */
QString continuation(const QString &line, bool *end);

/* The whitespace that makes a list line one level deeper (as wide as its
 * marker: two spaces for "- ", three for "1. "); empty if it isn't one. */
QString indentStep(const QString &line);

/* Where the box of the n-th task ("- [ ] " or "- [x] ", counted from 0,
 * fenced code left out) is in `text`: the index of its ' ' or 'x', or -1. */
int taskBoxAt(const QString &text, int n);

/* The text with `marker` (** for bold) around it, or without it if it had
 * it already on both sides. */
QString toggleWrap(const QString &text, const QString &marker);

/* A line with its heading, quote or list start replaced by `prefix` ("# ",
 * "> ", "- ", "1. ", "- [ ] "); "" leaves just the text. */
QString setLinePrefix(const QString &line, const QString &prefix);
/* The start of a line that setLinePrefix() replaces ("## ", "- [ ] "), or "". */
QString linePrefix(const QString &line);

/* Colors a Markdown document as it is typed: headings bold and larger,
 * bold, italics, code in a monospaced font, links, list markers and
 * quotes; the marks themselves (#, **, `) stay, in grey. */
class Highlighter : public QSyntaxHighlighter {
public:
	explicit Highlighter(QTextDocument *doc);
	void setBaseFont(const QFont &font);

protected:
	void highlightBlock(const QString &text) override;

private:
	QFont m_font;
	QTextCharFormat m_mark, m_code, m_link, m_listMark, m_quote;
};

} // namespace md
