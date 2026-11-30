#include "markdown.h"

#include <QFontDatabase>
#include <QStringList>

namespace md {

namespace {

/* A list item's start: indent, marker, spaces, then a task box, if any. */
const QRegularExpression &bulletRe() {
	static const QRegularExpression re(R"(^(\s*)([-*+])(\s+)(\[[ xX]\]\s+)?(.*)$)");
	return re;
}
const QRegularExpression &orderedRe() {
	static const QRegularExpression re(R"(^(\s*)(\d{1,9})([.)])(\s+)(\[[ xX]\]\s+)?(.*)$)");
	return re;
}
const QRegularExpression &quoteRe() {
	static const QRegularExpression re(R"(^(\s*>\s?)(.*)$)");
	return re;
}
const QRegularExpression &fenceRe() {
	static const QRegularExpression re(R"(^\s{0,3}(```|~~~))");
	return re;
}

} // namespace

bool isMarkdownPath(const QString &path) {
	const QString p = path.toLower();
	return p.endsWith(".md") || p.endsWith(".markdown") || p.endsWith(".mdown") || p.endsWith(".mkd");
}

QString continuation(const QString &line, bool *end) {
	*end = false;
	QRegularExpressionMatch m = bulletRe().match(line);
	if (m.hasMatch()) {
		if (m.captured(5).trimmed().isEmpty()) {
			*end = true;
			return QString();
		}
		return m.captured(1) + m.captured(2) + ' ' + (m.captured(4).isEmpty() ? QString() : QStringLiteral("[ ] "));
	}
	m = orderedRe().match(line);
	if (m.hasMatch()) {
		if (m.captured(6).trimmed().isEmpty()) {
			*end = true;
			return QString();
		}
		return m.captured(1) + QString::number(m.captured(2).toLongLong() + 1) + m.captured(3) + ' ' +
			(m.captured(5).isEmpty() ? QString() : QStringLiteral("[ ] "));
	}
	m = quoteRe().match(line);
	if (m.hasMatch()) {
		if (m.captured(2).trimmed().isEmpty()) {
			*end = true;
			return QString();
		}
		return m.captured(1);
	}
	return QString();
}

QString indentStep(const QString &line) {
	QRegularExpressionMatch m = bulletRe().match(line);
	if (m.hasMatch()) {
		return QString(m.captured(2).size() + m.captured(3).size(), ' ');
	}
	m = orderedRe().match(line);
	if (m.hasMatch()) {
		return QString(m.captured(2).size() + m.captured(3).size() + m.captured(4).size(), ' ');
	}
	return QString();
}

int taskBoxAt(const QString &text, int n) {
	static const QRegularExpression task(R"(^\s*(?:[-*+]|\d{1,9}[.)])\s+\[([ xX])\](?:\s|$))");
	int start = 0, seen = 0;
	bool fenced = false;
	while (start <= text.size()) {
		int end = text.indexOf('\n', start);
		if (end < 0) {
			end = text.size();
		}
		const QString line = text.mid(start, end - start);
		if (fenceRe().match(line).hasMatch()) {
			fenced = !fenced;
		} else if (!fenced) {
			const QRegularExpressionMatch m = task.match(line);
			if (m.hasMatch()) {
				if (seen == n) {
					return start + m.capturedStart(1);
				}
				seen++;
			}
		}
		start = end + 1;
	}
	return -1;
}

QString toggleWrap(const QString &text, const QString &marker) {
	if (text.size() >= 2 * marker.size() && text.startsWith(marker) && text.endsWith(marker)) {
		return text.mid(marker.size(), text.size() - 2 * marker.size());
	}
	return marker + text + marker;
}

QString linePrefix(const QString &line) {
	static const QRegularExpression re(
		R"(^(\s*(?:#{1,6}\s+|>\s?|(?:[-*+]|\d{1,9}[.)])\s+(?:\[[ xX]\]\s+)?)))");
	const QRegularExpressionMatch m = re.match(line);
	return m.hasMatch() ? m.captured(1) : QString();
}

QString setLinePrefix(const QString &line, const QString &prefix) {
	return prefix + line.mid(linePrefix(line).size());
}

/* ---- coloring ---------------------------------------------------------- */

enum { InCode = 1 };

Highlighter::Highlighter(QTextDocument *doc) : QSyntaxHighlighter(doc) {
	m_mark.setForeground(QColor(0x99, 0x99, 0x99));
	m_code.setFontFamilies({ QFontDatabase::systemFont(QFontDatabase::FixedFont).family() });
	m_code.setForeground(QColor(0x8a, 0x2b, 0x1f));
	m_code.setBackground(QColor(0xee, 0xee, 0xee));
	m_link.setForeground(QColor(0x1e, 0x4f, 0xc8));
	m_link.setFontUnderline(true);
	m_listMark.setForeground(QColor(0x33, 0x55, 0xaa));
	m_listMark.setFontWeight(QFont::Bold);
	m_quote.setForeground(QColor(0x55, 0x66, 0x77));
	m_quote.setFontItalic(true);
}

void Highlighter::setBaseFont(const QFont &font) {
	m_font = font;
	rehighlight();
}

void Highlighter::highlightBlock(const QString &text) {
	/* Fenced code: everything up to the closing fence. */
	const bool fence = fenceRe().match(text).hasMatch();
	if (previousBlockState() == InCode) {
		setFormat(0, text.size(), m_code);
		setCurrentBlockState(fence ? 0 : InCode);
		return;
	}
	if (fence) {
		setFormat(0, text.size(), m_code);
		setCurrentBlockState(InCode);
		return;
	}
	setCurrentBlockState(0);

	/* A heading: the whole line bold and larger, its #s grey. */
	static const QRegularExpression heading(R"(^(\s{0,3}#{1,6})(\s+|$))");
	QRegularExpressionMatch m = heading.match(text);
	if (m.hasMatch()) {
		const int level = m.captured(1).trimmed().size();
		QTextCharFormat f;
		f.setFontWeight(QFont::Bold);
		const qreal base = m_font.pointSizeF() > 0 ? m_font.pointSizeF() : 12;
		f.setFontPointSize(base * (level == 1 ? 1.5 : level == 2 ? 1.3 : level == 3 ? 1.15 : 1.0));
		setFormat(0, text.size(), f);
		QTextCharFormat mark = f;
		mark.setForeground(m_mark.foreground());
		setFormat(0, m.capturedLength(1), mark);
		return;
	}
	/* A quote, a list marker, a task box, a rule. */
	m = quoteRe().match(text);
	if (m.hasMatch()) {
		setFormat(0, text.size(), m_quote);
		setFormat(0, m.capturedLength(1), m_mark);
	}
	m = bulletRe().match(text);
	if (!m.hasMatch()) {
		m = orderedRe().match(text);
	}
	if (m.hasMatch() && !quoteRe().match(text).hasMatch()) {
		static const QRegularExpression start(R"(^\s*(?:[-*+]|\d{1,9}[.)])\s+(?:\[[ xX]\]\s+)?)");
		const QRegularExpressionMatch s = start.match(text);
		setFormat(0, s.capturedLength(), m_listMark);
	}
	static const QRegularExpression rule(R"(^\s{0,3}([-*_])(\s*\1){2,}\s*$)");
	if (rule.match(text).hasMatch()) {
		setFormat(0, text.size(), m_mark);
		return;
	}

	/* Inline: code first (nothing inside it is markup), then links, bold,
	 * italics. */
	QVector<bool> taken(text.size(), false);
	static const QRegularExpression code("(`+)([^`]|[^`].*?[^`])\\1");
	for (auto it = code.globalMatch(text); it.hasNext();) {
		const QRegularExpressionMatch c = it.next();
		setFormat(c.capturedStart(), c.capturedLength(), m_code);
		QTextCharFormat mark = m_code;
		mark.setForeground(m_mark.foreground());
		setFormat(c.capturedStart(), c.capturedLength(1), mark);
		setFormat(c.capturedEnd() - c.capturedLength(1), c.capturedLength(1), mark);
		for (int i = c.capturedStart(); i < c.capturedEnd(); i++) {
			taken[i] = true;
		}
	}
	const auto free = [&taken](int from, int to) {
		for (int i = from; i < to; i++) {
			if (taken[i]) {
				return false;
			}
		}
		return true;
	};
	static const QRegularExpression link(R"(!?\[([^\]]*)\]\(([^)\s]*)(\s+"[^"]*")?\))");
	for (auto it = link.globalMatch(text); it.hasNext();) {
		const QRegularExpressionMatch l = it.next();
		if (!free(l.capturedStart(), l.capturedEnd())) {
			continue;
		}
		setFormat(l.capturedStart(), l.capturedLength(), m_mark);
		setFormat(l.capturedStart(1), l.capturedLength(1), m_link);
		/* Its URL is part of the mark, not a link of its own below. */
		for (int i = l.capturedStart(2); i < l.capturedEnd(2); i++) {
			taken[i] = true;
		}
	}
	static const QRegularExpression autolink(R"(<https?://[^>\s]+>|https?://[^\s<>()]+)");
	for (auto it = autolink.globalMatch(text); it.hasNext();) {
		const QRegularExpressionMatch l = it.next();
		if (free(l.capturedStart(), l.capturedEnd())) {
			setFormat(l.capturedStart(), l.capturedLength(), m_link);
		}
	}
	const auto emphasis = [&](const QRegularExpression &re, int markLength, bool bold) {
		for (auto it = re.globalMatch(text); it.hasNext();) {
			const QRegularExpressionMatch e = it.next();
			if (!free(e.capturedStart(), e.capturedEnd())) {
				continue;
			}
			for (int i = e.capturedStart(); i < e.capturedEnd(); i++) {
				QTextCharFormat f = format(i);
				if (bold) {
					f.setFontWeight(QFont::Bold);
				} else {
					f.setFontItalic(true);
				}
				const bool isMark = i < e.capturedStart() + markLength || i >= e.capturedEnd() - markLength;
				if (isMark) {
					f.setForeground(m_mark.foreground());
				}
				setFormat(i, 1, f);
			}
		}
	};
	static const QRegularExpression bold(R"((\*\*|__)(?=\S)(.+?)(?<=\S)\1)");
	static const QRegularExpression italic(R"((?<![*\w])(\*|_)(?=[^\s*_])(.+?)(?<=[^\s*_])\1(?![*\w]))");
	static const QRegularExpression strike(R"(~~(?=\S)(.+?)(?<=\S)~~)");
	emphasis(bold, 2, true);
	emphasis(italic, 1, false);
	for (auto it = strike.globalMatch(text); it.hasNext();) {
		const QRegularExpressionMatch e = it.next();
		for (int i = e.capturedStart(); i < e.capturedEnd(); i++) {
			QTextCharFormat f = format(i);
			f.setFontStrikeOut(true);
			setFormat(i, 1, f);
		}
	}
}

} // namespace md
