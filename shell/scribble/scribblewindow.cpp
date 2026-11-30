#include "scribblewindow.h"

#include <QAbstractTextDocumentLayout>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenuBar>
#include <QMouseEvent>
#include <QTabBar>
#include <QTextTable>
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextEdit>
#include <QVBoxLayout>

#include "alert.h"
#include "markdown.h"
#include "settings.h"
#include "tr.h"

/* The Font and Size menus act on every Scribble window, and are kept. */
static const int SIZES[] = { 9, 10, 12, 14, 18, 24 };

static QSettings &settings() {
	static QSettings s(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
		"/zacos9/scribble.conf", QSettings::IniFormat);
	return s;
}

static QList<ScribbleWindow *> &windows() {
	static QList<ScribbleWindow *> list;
	return list;
}

/* ---- fonts: those Font Manager lets programs use --------------------------- */

/* Latin letters and digits all one width, as a terminal's (Japanese
 * monospaced fonts aren't marked monospaced: their kana are two). */
static bool monospaced(const QString &family) {
	if (QFontDatabase::isFixedPitch(family)) {
		return true;
	}
	QFont font(family);
	font.setPixelSize(24);
	font.setStyleStrategy(QFont::NoFontMerging);
	const QFontMetricsF m(font);
	const qreal cell = m.horizontalAdvance(QLatin1Char('W'));
	if (cell <= 0) {
		return false;
	}
	for (const QChar ch : QStringLiteral("iMl0.w")) {
		if (!m.inFont(ch) || std::abs(m.horizontalAdvance(ch) - cell) > 0.5) {
			return false;
		}
	}
	return true;
}

void ScribbleWindow::fontFamilies(QStringList *regular, QStringList *monospacedFamilies) {
	regular->clear();
	monospacedFamilies->clear();
	/* The session's Fontconfig shows programs only the fonts Font Manager
	 * has on (and those the desktop needs). ZacOS 9's own pixel fonts are
	 * for its menus, and Qt lists a family once more per foundry. */
	for (const QString &family : QFontDatabase::families()) {
		/* Fontconfig's generic names (Serif, Monospace) aren't fonts of their own. */
		static const QStringList generic = { "serif", "sans serif", "sans-serif", "sans", "monospace",
			"mono", "system-ui", "cursive", "fantasy", "emoji", "math" };
		if (family.startsWith("ZacOS 9") || family.contains(" [") || QFontDatabase::isPrivateFamily(family) ||
				generic.contains(family.toLower())) {
			continue;
		}
		(monospaced(family) ? *monospacedFamilies : *regular) << family;
	}
	/* A weight named as a family of its own ("Noto Sans CJK JP Black",
	 * "Comic Neue Light") goes with its family: one item each. */
	static const QStringList weights = { "Thin", "Hairline", "ExtraLight", "UltraLight", "Light",
		"DemiLight", "SemiLight", "Regular", "Book", "Normal", "Medium", "SemiBold", "DemiBold",
		"Bold", "ExtraBold", "UltraBold", "Black", "Heavy", "ExtraBlack" };
	for (QStringList *list : { regular, monospacedFamilies }) {
		const QStringList all = *list;
		list->removeIf([&all](const QString &family) {
			const int space = family.lastIndexOf(' ');
			return space > 0 && weights.contains(family.mid(space + 1)) &&
				(all.contains(family.left(space)));
		});
		list->sort(Qt::CaseInsensitive);
	}
}

/* A family by the name the Font menu lists it under: under a Japanese
 * locale Qt names some by their Japanese names ("VL ゴシック"). */
static QString listedName(const QString &family) {
	return QFontDatabase::hasFamily(family) ? QFontInfo(QFont(family)).family() : family;
}

/* The family chosen in the Font menu. Before ZacOS 9 JA ja9 it offered
 * Sans Serif, Serif and Monospaced: those are read as the fonts the
 * desktop uses for them. */
static QString chosenFamily() {
	const QString saved = settings().value("font").toString();
	if (saved == "Serif") {
		return listedName("Noto Serif CJK JP");
	}
	if (saved == "Monospaced") {
		return listedName("VL Gothic");
	}
	if (saved.isEmpty() || saved == "Sans Serif") {
		return listedName("Noto Sans CJK JP");
	}
	return saved;
}

/* ---- the window ------------------------------------------------------------ */

ScribbleWindow::ScribbleWindow() {
	setAttribute(Qt::WA_DeleteOnClose);
	auto *central = new QWidget(this);
	auto *layout = new QVBoxLayout(central);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

	/* Edit | Preview, at the top right, for Markdown documents: tabs, so
	 * the one showing stands out (Platinum's buttons don't stay down). */
	m_modeBar = new QWidget(central);
	auto *bar = new QHBoxLayout(m_modeBar);
	bar->setContentsMargins(8, 4, 8, 0);
	bar->setSpacing(0);
	bar->addStretch(1);
	m_modeTabs = new QTabBar(m_modeBar);
	m_modeTabs->addTab(tr9("Edit"));
	m_modeTabs->addTab(tr9("Preview"));
	m_modeTabs->setDrawBase(false);
	m_modeTabs->setExpanding(false);
	m_modeTabs->setFocusPolicy(Qt::NoFocus);
	bar->addWidget(m_modeTabs);
	connect(m_modeTabs, &QTabBar::currentChanged, this, [this](int i) {
		if ((i == 1) != previewing()) {
			showPreview(i == 1);
		}
	});
	m_modeBar->hide();

	m_stack = new QStackedWidget(central);
	m_edit = new QTextEdit(m_stack);
	m_edit->setFrameShape(QFrame::NoFrame);
	m_edit->setAcceptRichText(false); /* pasted text takes the Style menu's styles, not the web's */
	m_edit->installEventFilter(this);
	m_preview = new QTextBrowser(m_stack);
	m_preview->setFrameShape(QFrame::NoFrame);
	m_preview->setOpenLinks(false);
	connect(m_preview, &QTextBrowser::anchorClicked, this, [](const QUrl &url) { QDesktopServices::openUrl(url); });
	m_preview->viewport()->installEventFilter(this);
	m_stack->addWidget(m_edit);
	m_stack->addWidget(m_preview);
	layout->addWidget(m_modeBar);
	layout->addWidget(m_stack, 1);
	setCentralWidget(central);

	resize(480, 360);
	buildMenus();
	applyFont();
	setMarkdown(false);
	connect(m_edit->document(), &QTextDocument::modificationChanged, this, [this] { updateTitle(); });
	connect(&m_speech, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		if (error == QProcess::FailedToStart && !m_speechStopped) {
			Alert::ask(tr9("Speech could not start. Install and configure speech-dispatcher."),
				tr9("OK"), QString());
		}
	});
	connect(&m_speech, &QProcess::finished, this,
		[this](int exitCode, QProcess::ExitStatus status) {
			const bool stopped = m_speechStopped;
			m_speechStopped = false;
			if (!stopped && (status != QProcess::NormalExit || exitCode != 0)) {
				QString reason = QString::fromUtf8(m_speech.readAllStandardError()).trimmed();
				if (reason.isEmpty()) {
					reason = "speech-dispatcher returned an error.";
				}
				Alert::ask(tr9("Speech failed: ") + reason, tr9("OK"), QString());
			}
		});
	updateTitle();
	windows().append(this);
	connect(this, &QObject::destroyed, [this] { windows().removeOne(this); });
}

ScribbleWindow *ScribbleWindow::newWindow() {
	auto *w = new ScribbleWindow;
	w->show();
	return w;
}

void ScribbleWindow::chooseAndOpen() {
	const QString path = QFileDialog::getOpenFileName(nullptr, tr9("Open"),
		QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
		"Text documents (*.txt *.text *.md *.markdown *.log *.conf *.ini *.csv README* *);;Styled documents (*.html *.htm);;All files (*)");
	if (path.isEmpty()) {
		return;
	}
	auto *w = new ScribbleWindow;
	if (w->open(path)) {
		w->show();
	} else {
		delete w;
	}
}

bool ScribbleWindow::open(const QString &path) {
	QString error;
	TextFile file;
	if (!readTextFile(path, &file, &error)) {
		Alert::ask(tr9("“%1” could not be opened. %2").arg(QFileInfo(path).fileName(), error),
			tr9("OK"), QString());
		return false;
	}
	m_file = file;
	m_path = QFileInfo(path).absoluteFilePath();
	/* A styled document (Style menu) is kept as HTML. */
	if (isStyledPath(m_path)) {
		m_edit->setHtml(file.text);
	} else {
		m_edit->setPlainText(file.text);
	}
	m_edit->document()->setModified(false);
	setMarkdown(md::isMarkdownPath(m_path));
	updateTitle();
	return true;
}

void ScribbleWindow::updateTitle() {
	setWindowTitle(m_path.isEmpty() ? tr9("untitled") : QFileInfo(m_path).fileName());
}

bool ScribbleWindow::isStyledPath(const QString &path) {
	return path.endsWith(".html", Qt::CaseInsensitive) || path.endsWith(".htm", Qt::CaseInsensitive);
}

/* Any bold, italic or underlined text (the Style menu's). A Markdown
 * document's coloring isn't styles: it is plain text. */
bool ScribbleWindow::hasStyles() const {
	if (m_markdown) {
		return false;
	}
	for (QTextBlock b = m_edit->document()->begin(); b.isValid(); b = b.next()) {
		for (auto it = b.begin(); !it.atEnd(); ++it) {
			const QTextCharFormat f = it.fragment().charFormat();
			if (f.fontWeight() > QFont::Normal || f.fontItalic() || f.fontUnderline()) {
				return true;
			}
		}
	}
	return false;
}

bool ScribbleWindow::save() {
	if (m_path.isEmpty()) {
		return saveAs();
	}
	if (!isStyledPath(m_path) && hasStyles()) {
		/* SimpleText kept styles beside the text; a plain file can't. */
		const QString styled = QFileInfo(m_path).path() + '/' + QFileInfo(m_path).completeBaseName() + ".html";
		switch (Alert::choose(QString::fromUtf8("“%1” has styled text, which a plain text file can't keep. "
				"Save it as a styled document, “%2”?").arg(QFileInfo(m_path).fileName(), QFileInfo(styled).fileName()),
				tr9("Save Styled"), tr9("Cancel"), tr9("Plain Text"))) {
		case Alert::Ok:
			m_path = styled;
			updateTitle();
			break;
		case Alert::Cancel:
			return false;
		case Alert::Other:
			break;
		}
	}
	m_file.text = isStyledPath(m_path) ? m_edit->toHtml() : m_edit->toPlainText();
	QString error;
	if (!writeTextFile(m_path, m_file, &error)) {
		Alert::ask(tr9("“%1” could not be saved. %2").arg(QFileInfo(m_path).fileName(), error),
			tr9("OK"), QString());
		return false;
	}
	m_edit->document()->setModified(false);
	return true;
}

bool ScribbleWindow::saveAs() {
	const QString start = m_path.isEmpty() ?
		QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
			(m_markdown ? "/untitled.md" : "/untitled.txt") : m_path;
	const QString path = QFileDialog::getSaveFileName(this, tr9("Save As"), start);
	if (path.isEmpty()) {
		return false;
	}
	m_path = QFileInfo(path).absoluteFilePath();
	if (md::isMarkdownPath(m_path) && !m_markdown) {
		setMarkdown(true);
	}
	updateTitle();
	return save();
}

void ScribbleWindow::closeEvent(QCloseEvent *e) {
	stopSpeaking();
	if (m_edit->document()->isModified() && !m_edit->toPlainText().isEmpty()) {
		const QString name = m_path.isEmpty() ? tr9("untitled") : QFileInfo(m_path).fileName();
		switch (Alert::choose(tr9("Save changes to the document “%1” before closing?").arg(name),
				tr9("Save"), tr9("Cancel"), tr9("Don't Save"))) {
		case Alert::Ok:
			if (!save()) {
				e->ignore();
				return;
			}
			break;
		case Alert::Cancel:
			e->ignore();
			return;
		default:
			break;
		}
	}
	e->accept();
}

/* ---- Markdown: the two views ----------------------------------------------- */

void ScribbleWindow::setMarkdown(bool on) {
	m_markdown = on;
	m_modeBar->setVisible(on);
	if (on && !m_highlighter) {
		m_highlighter = new md::Highlighter(m_edit->document());
		m_highlighter->setBaseFont(m_edit->font());
	} else if (!on && m_highlighter) {
		delete m_highlighter;
		m_highlighter = nullptr;
	}
	if (!on) {
		showPreview(false);
	}
	/* Format in place of Style: a Markdown file keeps its marks, not styles. */
	m_styleMenu->menuAction()->setVisible(!on);
	for (QAction *a : m_styleMenu->actions()) {
		a->setEnabled(!on);
	}
	m_formatMenu->menuAction()->setVisible(on);
	for (QAction *a : m_formatMenu->actions()) {
		a->setEnabled(on);
	}
	m_markdownAction->setChecked(on);
	m_previewAction->setEnabled(on);
}

bool ScribbleWindow::previewing() const {
	return m_stack->currentWidget() == m_preview;
}

void ScribbleWindow::showPreview(bool on) {
	on = on && m_markdown;
	if (on) {
		renderPreview();
	}
	m_stack->setCurrentWidget(on ? static_cast<QWidget *>(m_preview) : m_edit);
	{
		const QSignalBlocker quiet(m_modeTabs);
		m_modeTabs->setCurrentIndex(on ? 1 : 0);
	}
	m_previewAction->setChecked(on);
	(on ? static_cast<QWidget *>(m_preview) : m_edit)->setFocus();
}

void ScribbleWindow::renderPreview() {
	const int scrolled = m_preview->verticalScrollBar()->value();
	m_preview->document()->setDefaultFont(m_edit->font());
	if (!m_path.isEmpty()) {
		/* Pictures beside the document. */
		const QString dir = QFileInfo(m_path).path();
		m_preview->setSearchPaths({ dir });
		m_preview->document()->setBaseUrl(QUrl::fromLocalFile(dir + '/'));
	}
	m_preview->setMarkdown(m_edit->toPlainText());
	stylePreview();
	m_preview->verticalScrollBar()->setValue(scrolled);
}

/* Qt's Markdown marks code as fixed pitch but leaves the family to the
 * default font: code in a monospaced one, on grey; quotes in grey. */
void ScribbleWindow::stylePreview() {
	QStringList regular, mono;
	fontFamilies(&regular, &mono);
	const QString monoFamily = QFontDatabase::hasFamily("VL Gothic") ? QStringLiteral("VL Gothic")
		: !mono.isEmpty() ? mono.first() : QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
	const QColor codeBack(0xee, 0xee, 0xee), quote(0x55, 0x66, 0x77);
	QTextCursor c(m_preview->document());
	c.beginEditBlock();
	for (QTextBlock b = m_preview->document()->begin(); b.isValid(); b = b.next()) {
		QTextBlockFormat bf = b.blockFormat();
		const bool codeBlock = bf.hasProperty(QTextFormat::BlockCodeFence) ||
			bf.hasProperty(QTextFormat::BlockCodeLanguage);
		const bool quoted = bf.intProperty(QTextFormat::BlockQuoteLevel) > 0;
		if (codeBlock) {
			bf.setBackground(codeBack);
			c.setPosition(b.position());
			c.setBlockFormat(bf);
		}
		for (auto it = b.begin(); !it.atEnd(); ++it) {
			const QTextFragment frag = it.fragment();
			QTextCharFormat f = frag.charFormat();
			bool changed = false;
			if (codeBlock || f.fontFixedPitch()) {
				f.setFontFamilies({ monoFamily });
				if (!codeBlock) {
					f.setBackground(codeBack);
				}
				changed = true;
			}
			if (quoted) {
				f.setForeground(quote);
				changed = true;
			}
			if (changed) {
				c.setPosition(frag.position());
				c.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
				c.setCharFormat(f);
			}
		}
	}
	/* Tables with their lines, as on paper. Qt's Markdown (6.8) starts a
	 * table's first cell with an empty paragraph when fenced code comes
	 * just before it, which pushes the heading down a line: taken out. */
	QList<QTextTable *> tables;
	for (QTextBlock b = m_preview->document()->begin(); b.isValid(); b = b.next()) {
		QTextTable *table = QTextCursor(b).currentTable();
		if (table && !tables.contains(table)) {
			tables << table;
		}
	}
	for (QTextTable *table : tables) {
		for (int r = 0; r < table->rows(); r++) {
			for (int col = 0; col < table->columns(); col++) {
				const QTextTableCell cell = table->cellAt(r, col);
				const QTextBlock first = cell.firstCursorPosition().block();
				if (first.text().isEmpty() && first.position() + 1 < cell.lastCursorPosition().position()) {
					QTextCursor empty(first);
					empty.deleteChar();
				}
				/* Each cell has borders of its own (none, from the
				 * Markdown), which win over the table's. */
				QTextTableCellFormat cf = cell.format().toTableCellFormat();
				cf.setBorder(1);
				cf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
				cf.setBorderBrush(QColor(0x99, 0x99, 0x99));
				table->cellAt(r, col).setFormat(cf);
				if (r == 0) {
					/* The heading row bold (the paragraph taken out above
					 * had its boldness). */
					QTextCursor head = cell.firstCursorPosition();
					head.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
					QTextCharFormat bold;
					bold.setFontWeight(QFont::Bold);
					head.mergeCharFormat(bold);
				}
			}
		}
		{
			QTextTableFormat tf = table->format();
			tf.setBorder(1);
			tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
			tf.setBorderBrush(QColor(0x99, 0x99, 0x99));
			tf.setBorderCollapse(true);
			tf.setCellPadding(4);
			tf.setCellSpacing(0);
			table->setFormat(tf);
		}
	}
	c.endEditBlock();
}

void ScribbleWindow::toggleTask(int n) {
	const QString text = m_edit->toPlainText();
	const int at = md::taskBoxAt(text, n);
	if (at < 0) {
		return;
	}
	/* Through the editor, so Undo takes it back and the document is
	 * changed (and asks to be saved). */
	QTextCursor c(m_edit->document());
	c.setPosition(at);
	c.setPosition(at + 1, QTextCursor::KeepAnchor);
	c.insertText(text[at] == ' ' ? QStringLiteral("x") : QStringLiteral(" "));
	if (previewing()) {
		renderPreview();
	}
}

/* A click left of a list item's text in the preview: its task box, if it
 * has one (Qt draws the box there). */
bool ScribbleWindow::previewClick(const QPoint &pos) {
	const QTextBlock block = m_preview->cursorForPosition(pos).block();
	if (!block.isValid() || block.blockFormat().marker() == QTextBlockFormat::MarkerType::NoMarker ||
			!block.layout() || block.layout()->lineCount() == 0) {
		return false;
	}
	const QRectF rect = m_preview->document()->documentLayout()->blockBoundingRect(block);
	const QPointF at = QPointF(pos) + QPointF(m_preview->horizontalScrollBar()->value(),
		m_preview->verticalScrollBar()->value());
	const QTextLine first = block.layout()->lineAt(0);
	const qreal textLeft = rect.left() + first.x();
	if (at.x() > textLeft + 1 || at.x() < textLeft - 3 * first.height() ||
			at.y() < rect.top() || at.y() > rect.top() + first.y() + first.height()) {
		return false;
	}
	int n = 0;
	for (QTextBlock b = m_preview->document()->begin(); b.isValid() && b != block; b = b.next()) {
		if (b.blockFormat().marker() != QTextBlockFormat::MarkerType::NoMarker) {
			n++;
		}
	}
	toggleTask(n);
	return true;
}

bool ScribbleWindow::eventFilter(QObject *watched, QEvent *event) {
	if (watched == m_edit && event->type() == QEvent::KeyPress && m_markdown) {
		if (markdownKey(static_cast<QKeyEvent *>(event))) {
			return true;
		}
	}
	if (watched == m_preview->viewport() && event->type() == QEvent::MouseButtonRelease) {
		auto *e = static_cast<QMouseEvent *>(event);
		if (e->button() == Qt::LeftButton && previewClick(e->position().toPoint())) {
			return true;
		}
	}
	return QMainWindow::eventFilter(watched, event);
}

/* Return goes on with a list or quote; Return on an empty item ends it.
 * Tab and Shift-Tab move list items in and out. (While the input method
 * is composing, Return goes to it, not here.) */
bool ScribbleWindow::markdownKey(QKeyEvent *e) {
	const Qt::KeyboardModifiers mods = e->modifiers() & ~Qt::KeypadModifier;
	QTextCursor c = m_edit->textCursor();
	if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && mods == Qt::NoModifier &&
			!c.hasSelection()) {
		const QString line = c.block().text();
		bool end = false;
		const QString next = md::continuation(line.left(c.positionInBlock()), &end);
		if (end && c.positionInBlock() == line.size()) {
			c.beginEditBlock();
			c.movePosition(QTextCursor::StartOfBlock);
			c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
			c.removeSelectedText();
			c.endEditBlock();
			m_edit->setTextCursor(c);
			return true;
		}
		if (next.isEmpty()) {
			return false;
		}
		c.insertText("\n" + next);
		m_edit->setTextCursor(c);
		m_edit->ensureCursorVisible();
		return true;
	}
	if ((e->key() == Qt::Key_Tab && mods == Qt::NoModifier) || e->key() == Qt::Key_Backtab) {
		const bool in = e->key() == Qt::Key_Tab;
		QTextBlock first = m_edit->document()->findBlock(c.selectionStart());
		const QTextBlock last = m_edit->document()->findBlock(c.selectionEnd());
		if (md::indentStep(first.text()).isEmpty()) {
			return false; /* not a list: Tab is a tab */
		}
		QTextCursor edit(m_edit->document());
		edit.beginEditBlock();
		for (QTextBlock b = first; b.isValid(); b = b.next()) {
			const QString step = md::indentStep(b.text());
			if (!step.isEmpty()) {
				edit.setPosition(b.position());
				if (in) {
					edit.insertText(step);
				} else {
					int spaces = 0;
					while (spaces < b.text().size() && spaces < step.size() && b.text()[spaces] == ' ') {
						spaces++;
					}
					edit.setPosition(b.position() + spaces, QTextCursor::KeepAnchor);
					edit.removeSelectedText();
				}
			}
			if (b == last) {
				break;
			}
		}
		edit.endEditBlock();
		return true;
	}
	return false;
}

/* ---- Markdown: the Format menu ---------------------------------------------- */

void ScribbleWindow::format(const QString &what) {
	if (!m_markdown) {
		return;
	}
	if (previewing()) {
		showPreview(false);
	}
	if (what == "h1" || what == "h2" || what == "h3") {
		prefixLines(QString(what.mid(1).toInt(), '#') + ' ');
	} else if (what == "body") {
		prefixLines(QString());
	} else if (what == "quote") {
		prefixLines("> ");
	} else if (what == "bullet") {
		prefixLines("- ");
	} else if (what == "numbered") {
		prefixLines("1. ");
	} else if (what == "task") {
		prefixLines("- [ ] ");
	} else if (what == "bold") {
		wrapSelection("**");
	} else if (what == "italic") {
		wrapSelection("*");
	} else if (what == "strike") {
		wrapSelection("~~");
	} else if (what == "code") {
		wrapSelection("`");
	} else if (what == "link") {
		insertLink();
	} else if (what == "codeblock") {
		QTextCursor c = m_edit->textCursor();
		const QString selected = c.selectedText().replace(QChar::ParagraphSeparator, '\n');
		c.beginEditBlock();
		if (c.hasSelection()) {
			c.insertText("```\n" + selected + "\n```");
		} else {
			insertBlock("```\n");
			c = m_edit->textCursor();
			const int inside = c.position();
			c.insertText("\n```\n");
			c.setPosition(inside);
		}
		c.endEditBlock();
		m_edit->setTextCursor(c);
	} else if (what == "table") {
		const QString h = tr9("Heading");
		insertBlock(QString("| %1 | %1 |\n| --- | --- |\n|  |  |\n").arg(h));
	} else if (what == "rule") {
		insertBlock("---\n");
	}
	m_edit->setFocus();
}

/* The selected lines (or the cursor's) get `prefix` in place of the heading,
 * quote or list start they had; when all had it already, they lose it.
 * Numbered lists count up. */
void ScribbleWindow::prefixLines(const QString &prefix) {
	QTextCursor c = m_edit->textCursor();
	QTextBlock first = m_edit->document()->findBlock(c.selectionStart());
	const QTextBlock last = m_edit->document()->findBlock(c.selectionEnd());
	const bool numbered = prefix == "1. ";
	static const QRegularExpression number(R"(^\s*\d{1,9}[.)]\s+$)");
	bool all = true;
	for (QTextBlock b = first; b.isValid(); b = b.next()) {
		const QString had = md::linePrefix(b.text());
		if (numbered ? !number.match(had).hasMatch() : had != prefix) {
			all = false;
		}
		if (b == last) {
			break;
		}
	}
	QTextCursor edit(m_edit->document());
	edit.beginEditBlock();
	int n = 1;
	for (QTextBlock b = first; b.isValid(); b = b.next()) {
		const QString line = b.text();
		const QString want = all || prefix.isEmpty() ? QString()
			: numbered ? QString::number(n++) + ". " : prefix;
		const QString replaced = md::setLinePrefix(line, want);
		edit.setPosition(b.position());
		edit.setPosition(b.position() + line.size(), QTextCursor::KeepAnchor);
		edit.insertText(replaced);
		if (b == last) {
			break;
		}
	}
	edit.endEditBlock();
}

void ScribbleWindow::wrapSelection(const QString &marker) {
	QTextCursor c = m_edit->textCursor();
	if (!c.hasSelection()) {
		c.insertText(marker + marker);
		c.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, marker.size());
		m_edit->setTextCursor(c);
		return;
	}
	const int start = c.selectionStart();
	const QString text = c.selectedText();
	/* Selected inside its marks (as Bold leaves it): take those out. */
	const QString all = m_edit->toPlainText();
	const int m = marker.size();
	if (start >= m && all.mid(start - m, m) == marker && all.mid(c.selectionEnd(), m) == marker) {
		c.beginEditBlock();
		QTextCursor around(m_edit->document());
		around.setPosition(c.selectionEnd());
		around.setPosition(c.selectionEnd() + m, QTextCursor::KeepAnchor);
		around.removeSelectedText();
		around.setPosition(start - m);
		around.setPosition(start, QTextCursor::KeepAnchor);
		around.removeSelectedText();
		c.endEditBlock();
		c.setPosition(start - m);
		c.setPosition(start - m + text.size(), QTextCursor::KeepAnchor);
		m_edit->setTextCursor(c);
		return;
	}
	const QString wrapped = md::toggleWrap(text, marker);
	c.insertText(wrapped);
	/* The words stay selected, inside their marks. */
	const bool added = wrapped.size() > text.size();
	c.setPosition(start + (added ? marker.size() : 0));
	c.setPosition(start + (added ? marker.size() : 0) + (added ? text.size() : wrapped.size()),
		QTextCursor::KeepAnchor);
	m_edit->setTextCursor(c);
}

void ScribbleWindow::insertLink() {
	QTextCursor c = m_edit->textCursor();
	const QString text = c.selectedText();
	const int start = c.selectionStart();
	const QString url = "https://";
	c.insertText("[" + text + "](" + url + ")");
	if (text.isEmpty()) {
		c.setPosition(start + 1); /* type the words first */
	} else {
		c.setPosition(start + text.size() + 3);
		c.setPosition(start + text.size() + 3 + url.size(), QTextCursor::KeepAnchor);
	}
	m_edit->setTextCursor(c);
}

/* `text` on lines of its own: after a line break if the cursor is in a line. */
void ScribbleWindow::insertBlock(const QString &text) {
	QTextCursor c = m_edit->textCursor();
	c.clearSelection();
	if (!c.block().text().isEmpty()) {
		c.movePosition(QTextCursor::EndOfBlock);
		c.insertText("\n");
	}
	c.insertText(text);
	m_edit->setTextCursor(c);
}

/* ---- speech, find, fonts ---------------------------------------------------- */

void ScribbleWindow::speakSelection() {
	if (m_speech.state() != QProcess::NotRunning) {
		Alert::ask(tr9("Speech is already in progress. Choose Stop Speaking first."), tr9("OK"), QString());
		return;
	}
	QString text = m_edit->textCursor().selectedText();
	text.replace(QChar::ParagraphSeparator, '\n');
	text.replace(QChar::LineSeparator, '\n');
	if (text.trimmed().isEmpty()) {
		Alert::ask(tr9("Select some text to speak."), tr9("OK"), QString());
		return;
	}
	if (text.size() > 16000) {
		Alert::ask(tr9("The selection is too long to speak at once."), tr9("OK"), QString());
		return;
	}
	m_speechStopped = false;
	/* The Speech control panel's voice and rate. */
	const char *argv[10];
	char buf[128];
	const int n = pl_speech_args(argv, buf, sizeof(buf));
	QStringList args{ "--wait" };
	for (int i = 1; i < n; i++) {
		args << QString::fromUtf8(argv[i]);
	}
	m_speech.start("spd-say", args << text);
}

void ScribbleWindow::stopSpeaking() {
	if (m_speech.state() != QProcess::NotRunning) {
		m_speechStopped = true;
		m_speech.kill();
	}
}

void ScribbleWindow::find(bool again) {
	if (!again || m_findText.isEmpty()) {
		bool ok = false;
		const QString text = QInputDialog::getText(this, tr9("Find"), tr9("Find what:"), QLineEdit::Normal,
			m_findText, &ok);
		if (!ok || text.isEmpty()) {
			return;
		}
		m_findText = text;
	}
	/* From the selection on, then round from the top, as SimpleText did. */
	if (!m_edit->find(m_findText)) {
		QTextCursor start = m_edit->textCursor();
		m_edit->moveCursor(QTextCursor::Start);
		if (!m_edit->find(m_findText)) {
			m_edit->setTextCursor(start);
			pl_beep();
		}
	}
}

void ScribbleWindow::applyFont() {
	const QString family = chosenFamily();
	const int size = settings().value("size", 12).toInt();
	QFont font;
	if (QFontDatabase::hasFamily(family)) {
		font = QFont(family);
	} else if (settings().value("font").toString() == "Monospaced") {
		font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
	} else {
		font = QFont(QStringLiteral("sans-serif"));
	}
	font.setPointSize(size);
	m_edit->setFont(font);
	m_edit->setTabStopDistance(4 * QFontMetricsF(font).horizontalAdvance(' '));
	if (m_highlighter) {
		m_highlighter->setBaseFont(font);
	}
	if (previewing()) {
		renderPreview();
	}
	for (QAction *a : findChildren<QAction *>("font")) {
		a->setChecked(a->data().toString() == family);
	}
}

void ScribbleWindow::buildMenus() {
	/* Exported to ZacOS 9's menu bar, as other programs' are. */
	QMenu *file = menuBar()->addMenu(tr9("File"));
	file->addAction(tr9("New"), QKeySequence::New, [] { newWindow(); });
	file->addAction(tr9("Open..."), QKeySequence::Open, [] { chooseAndOpen(); })->setMenuRole(QAction::NoRole);
	file->addSeparator();
	file->addAction(tr9("Close"), QKeySequence::Close, this, [this] { close(); });
	file->addAction(tr9("Save"), QKeySequence::Save, this, [this] { save(); });
	file->addAction(tr9("Save As..."), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), this, [this] { saveAs(); });
	file->addSeparator();
	QAction *quit = file->addAction(tr9("Quit"), QKeySequence::Quit, [] {
		/* Each window asks about its own changes; Cancel stops the quit. */
		for (ScribbleWindow *w : QList<ScribbleWindow *>(windows())) {
			if (!w->close()) {
				return;
			}
		}
	});
	quit->setMenuRole(QAction::NoRole);

	QMenu *edit = menuBar()->addMenu(tr9("Edit"));
	edit->addAction(tr9("Undo"), QKeySequence::Undo, m_edit, &QTextEdit::undo);
	edit->addAction(tr9("Redo"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), m_edit, &QTextEdit::redo);
	edit->addSeparator();
	edit->addAction(tr9("Cut"), QKeySequence::Cut, m_edit, &QTextEdit::cut);
	edit->addAction(tr9("Copy"), QKeySequence::Copy, this, [this] {
		(previewing() ? static_cast<QTextEdit *>(m_preview) : m_edit)->copy();
	});
	edit->addAction(tr9("Paste"), QKeySequence::Paste, m_edit, &QTextEdit::paste);
	edit->addAction(tr9("Clear"), this, [this] { m_edit->textCursor().removeSelectedText(); });
	edit->addAction(tr9("Select All"), QKeySequence::SelectAll, this, [this] {
		(previewing() ? static_cast<QTextEdit *>(m_preview) : m_edit)->selectAll();
	});
	edit->addSeparator();
	edit->addAction(tr9("Find..."), QKeySequence::Find, this, [this] { find(false); });
	edit->addAction(tr9("Find Again"), QKeySequence(Qt::CTRL | Qt::Key_G), this, [this] { find(true); });

	/* ZacOS 9 JA: Markdown, and its two views. */
	QMenu *view = menuBar()->addMenu(tr9("View"));
	m_markdownAction = view->addAction(tr9("Markdown"), this, [this](bool on) { setMarkdown(on); });
	m_markdownAction->setCheckable(true);
	view->addSeparator();
	m_previewAction = view->addAction(tr9("Preview"), QKeySequence(Qt::CTRL | Qt::Key_R), this,
		[this] { showPreview(!previewing()); });
	m_previewAction->setCheckable(true);

	QMenu *speech = menuBar()->addMenu(tr9("Speech"));
	speech->addAction(tr9("Speak Selection"), this, [this] { speakSelection(); });
	speech->addAction(tr9("Stop Speaking"), this, [this] { stopSpeaking(); });

	/* SimpleText's Style menu, for the selection (or what's typed next). */
	QMenu *style = m_styleMenu = menuBar()->addMenu(tr9("Style"));
	const auto restyle = [this](std::function<void(QTextCharFormat &, const QTextCharFormat &)> change) {
		QTextCharFormat now = m_edit->currentCharFormat(), f;
		change(f, now);
		m_edit->mergeCurrentCharFormat(f);
	};
	style->addAction(tr9("Plain Text"), QKeySequence(Qt::CTRL | Qt::Key_T), this, [restyle] {
		restyle([](QTextCharFormat &f, const QTextCharFormat &) {
			f.setFontWeight(QFont::Normal);
			f.setFontItalic(false);
			f.setFontUnderline(false);
		});
	});
	style->addSeparator();
	style->addAction(tr9("Bold"), QKeySequence::Bold, this, [restyle] {
		restyle([](QTextCharFormat &f, const QTextCharFormat &now) {
			f.setFontWeight(now.fontWeight() > QFont::Normal ? QFont::Normal : QFont::Bold);
		});
	});
	style->addAction(tr9("Italic"), QKeySequence::Italic, this, [restyle] {
		restyle([](QTextCharFormat &f, const QTextCharFormat &now) { f.setFontItalic(!now.fontItalic()); });
	});
	style->addAction(tr9("Underline"), QKeySequence::Underline, this, [restyle] {
		restyle([](QTextCharFormat &f, const QTextCharFormat &now) { f.setFontUnderline(!now.fontUnderline()); });
	});

	/* ZacOS 9 JA: Markdown's Format menu, in place of Style for a Markdown
	 * document: marks put in or taken out around the selection or on its
	 * lines. */
	QMenu *fmt = m_formatMenu = menuBar()->addMenu(tr9("Formatting"));
	const auto item = [this, fmt](const char *label, const QString &what, QKeySequence key = QKeySequence()) {
		fmt->addAction(tr9(label), key, this, [this, what] { format(what); });
	};
	item("Heading 1", "h1", QKeySequence(Qt::CTRL | Qt::Key_1));
	item("Heading 2", "h2", QKeySequence(Qt::CTRL | Qt::Key_2));
	item("Heading 3", "h3", QKeySequence(Qt::CTRL | Qt::Key_3));
	item("Body Text", "body", QKeySequence(Qt::CTRL | Qt::Key_0));
	fmt->addSeparator();
	item("Bold", "bold", QKeySequence::Bold);
	item("Italic", "italic", QKeySequence::Italic);
	item("Strikethrough", "strike");
	item("Code", "code", QKeySequence(Qt::CTRL | Qt::Key_E));
	item("Link…", "link", QKeySequence(Qt::CTRL | Qt::Key_K));
	fmt->addSeparator();
	item("Quote", "quote");
	item("Bulleted List", "bullet");
	item("Numbered List", "numbered");
	item("Checkbox", "task");
	fmt->addSeparator();
	item("Code Block", "codeblock");
	item("Table", "table");
	item("Horizontal Rule", "rule");

	/* ZacOS 9 JA: the fonts Font Manager lets programs use, regular ones
	 * then monospaced ones. */
	QMenu *fontMenu = menuBar()->addMenu(tr9("Font"));
	auto *fonts = new QActionGroup(fontMenu);
	QStringList regular, mono;
	fontFamilies(&regular, &mono);
	const QString chosen = chosenFamily();
	const auto addFont = [fonts, chosen](QMenu *menu, const QString &family) {
		QAction *a = menu->addAction(family, [family] {
			settings().setValue("font", family);
			for (ScribbleWindow *w : windows()) {
				w->applyFont();
			}
		});
		a->setObjectName("font");
		a->setData(family);
		a->setCheckable(true);
		a->setChecked(family == chosen);
		fonts->addAction(a);
	};
	for (const QString &family : regular) {
		addFont(fontMenu, family);
	}
	/* Monospaced ones in a submenu, so a long list of fonts still fits. */
	if (!mono.isEmpty()) {
		fontMenu->addSeparator();
		QMenu *monoMenu = fontMenu->addMenu(tr9("Monospaced Fonts"));
		for (const QString &family : mono) {
			addFont(monoMenu, family);
		}
	}
	QMenu *sizeMenu = menuBar()->addMenu(tr9("Size"));
	auto *sizes = new QActionGroup(sizeMenu);
	for (int size : SIZES) {
		QAction *a = sizeMenu->addAction(QString(tr9("%1 Point")).arg(size), [size] {
			settings().setValue("size", size);
			for (ScribbleWindow *w : windows()) {
				w->applyFont();
			}
		});
		a->setCheckable(true);
		a->setChecked(settings().value("size", 12).toInt() == size);
		sizes->addAction(a);
	}
}
