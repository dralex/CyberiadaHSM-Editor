/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process tests of the color schemes of the text editors
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#include <QtTest>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QWindow>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolButton>
#include <QUndoStack>
#include "code_editor.h"
#include "code_highlighter.h"
#include "cyberiada_constants.h"
#include "document_mode.h"
#include "find_query.h"
#include "fontmanager.h"
#include "markdown_objects.h"
#include "markdown_view.h"
#include "settings_manager.h"
#include "text_document.h"
#include "text_diff_view.h"
#include "text_scheme.h"
#include "dialogs/preferences_dialog.h"
#include "dialogs/text_scheme_panel.h"

// the EDIT-COLOR laws (docs/COLOR-SCHEMES.md): the built-in schemes, the text editors
// in the current one, everything else in White, the storage
class TestColors: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_builtin_schemes();
	void test_canvas_keeps_white();
	void test_dark_code();
	void test_text_tab_follows();
	void test_change_keeps_text();
	void test_storage();
	void test_fallbacks();
	void test_rendered_page();
	void test_page();
	void test_page_schemes();
	void test_reset();
	void test_editor_font();
	void test_page_font();
	void test_editor_cursor();
	void test_block_cursor_steady();
	void test_block_cursor_colors();
	void test_block_cursor_scroll();
	void test_editor_wrap();
	void test_mode_line();

private:
	static QPushButton* button(QWidget* parent, const char* name) { return parent->findChild<QPushButton*>(name); }
	// the foreground the highlighting gives the first occurrence of the word
	static QColor colorAt(QTextDocument* doc, const QString& word);
	static QColor dark(TextSchemeRole role) { return builtinTextScheme("dark").color(role); }
	QTemporaryDir settings;
};

void TestColors::initTestCase()
{
	// the stored schemes must not reach the profile the other cases share
	QVERIFY(settings.isValid());
	QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settings.path());
	FontManager::instance().loadBundledFont();
}

void TestColors::init()
{
	QSettings s;
	s.remove("textSchemes");
	s.remove("display/editorFontFamily");
	s.remove("display/editorFontSize");
	s.remove("display/editorCursor");
	s.remove("display/editorWrap");
	s.remove("display/showModeLine");
	s.remove("editor/textWidth");
	s.remove("editor/fillAsYouType");
	SettingsManager::instance().load();
}

QColor TestColors::colorAt(QTextDocument* doc, const QString& word)
{
	QTextCursor cursor = doc->find(word);
	if (cursor.isNull()) return QColor();
	QTextBlock block = cursor.block();
	int at = cursor.selectionStart() - block.position();
	for (const QTextLayout::FormatRange& r : block.layout()->formats()) {
		if (r.start <= at && at < r.start + r.length && r.format.hasProperty(QTextFormat::ForegroundBrush)) {
			return r.format.foreground().color();
		}
	}
	return QColor();
}

// EDIT-COLOR-2: White as the canvas colors, Dark yellow on blue, every color given
void TestColors::test_builtin_schemes()
{
	const TextSchemes& builtins = builtinTextSchemes();
	QCOMPARE(builtins.size(), 2);
	QCOMPARE(builtins[0].id, QString(TEXT_SCHEME_DEFAULT));
	QCOMPARE(builtins[1].id, QString("dark"));
	QCOMPARE(builtins[0].displayName(), QString("White"));
	QCOMPARE(builtins[1].displayName(), QString("Dark"));
	QSet<QString> keys;
	for (int role = 0; role < textSchemeRolesCount; role++) {
		QVERIFY(!textSchemeRoleName(role).isEmpty());
		keys.insert(textSchemeRoleKey(role));
	}
	QCOMPARE(keys.size(), int(textSchemeRolesCount));
	for (const TextScheme& scheme : builtins) {
		QVERIFY(scheme.isBuiltin());
		for (int role = 0; role < textSchemeRolesCount; role++) QVERIFY2(scheme.colors[role].isValid(), qPrintable(scheme.id));
	}
	// the colors the canvas always had, the operators in the text one, a preprocessor line in
	// the keyword one
	const char* const canvas[codeTokenKindsCount] = {
		"#0033b3", "#007f7f", "#067d17", "#1750eb", "#8c8c8c", "#000000", "#0033b3",
		"#871094", "#9e5a00", "#067d17", "#1750eb", "#8c8c8c", "#5d6d7e", "#a31b5a"
	};
	for (int kind = 0; kind < codeTokenKindsCount; kind++) {
		QCOMPARE(builtins[0].tokenColor(CodeTokenKind(kind)), QColor(canvas[kind]));
	}
	QCOMPARE(builtins[0].color(textSchemeBackground), QColor(Qt::white));
	QCOMPARE(builtins[0].color(textSchemeText), QColor(Qt::black));
	QCOMPARE(builtins[1].color(textSchemeBackground), QColor("#000099"));
	QCOMPARE(builtins[1].color(textSchemeText), QColor("#ffff00"));
	// the block cursor in the text color over the character in the background one
	for (const TextScheme& scheme : builtins) {
		QCOMPARE(scheme.color(textSchemeBlockCursor), scheme.color(textSchemeText));
		QCOMPARE(scheme.color(textSchemeBlockCursorText), scheme.color(textSchemeBackground));
	}
	// Dark: the words and the signs white, the strings light cyan, the numbers and the
	// preprocessor green
	const struct { CodeTokenKind kind; const char* color; } code[] = {
		{ codeTokenKeyword, "#ffffff" }, { codeTokenType, "#ffffff" }, { codeTokenOperator, "#ffffff" },
		{ codeTokenString, "#55ffff" }, { codeTokenNumber, "#55ff55" }, { codeTokenPreprocessor, "#55ff55" }
	};
	for (size_t i = 0; i < sizeof(code) / sizeof(code[0]); i++) {
		QCOMPARE(builtins[1].tokenColor(code[i].kind), QColor(code[i].color));
	}
	// White is current by default
	QCOMPARE(SettingsManager::instance().currentTextScheme().id, QString(TEXT_SCHEME_DEFAULT));
}

// EDIT-COLOR-1: the canvas, the dialogs and the exports keep White whatever the scheme
void TestColors::test_canvas_keeps_white()
{
	SettingsManager::instance().setTextScheme("dark");
	const TextScheme& white = builtinTextScheme(TEXT_SCHEME_DEFAULT);
	for (int kind = 0; kind < codeTokenKindsCount; kind++) {
		QTextCharFormat fmt = CodeStyle::instance().format(CodeTokenKind(kind));
		// an operator keeps the color of the item or the widget
		if (kind == codeTokenOperator) QVERIFY(!fmt.hasProperty(QTextFormat::ForegroundBrush));
		else QCOMPARE(fmt.foreground().color(), white.tokenColor(CodeTokenKind(kind)));
	}
	QTextDocument doc;
	// a document without a layout emits no contentsChange; the items have one
	doc.documentLayout();
	CodeHighlighter highlighter(&doc, codeRoleFormalComment, CodeStyle::instance().findId("cpp"));
	doc.setPlainText("int main() { return 0; }");
	QCOMPARE(colorAt(&doc, "int"), white.tokenColor(codeTokenType));
	QCOMPARE(colorAt(&doc, "return"), white.tokenColor(codeTokenKeyword));
	QVERIFY(!colorAt(&doc, "{").isValid());
}

// EDIT-COLOR-2, EDIT-TEXT-7: the code of a text tab in the Dark colors
void TestColors::test_dark_code()
{
	SettingsManager::instance().setTextScheme("dark");
	TextDocument text("cpp");
	text.setText("#include <stdio.h>\n"
	             "#define LED 13 /* pin */\n"
	             "char c = 'x';\n"
	             "int main() { return printf(\"%c\", c + 1); }");
	QTextDocument* doc = text.editor()->document();
	QCOMPARE(colorAt(doc, "#include"), QColor("#55ff55"));
	QCOMPARE(colorAt(doc, "<stdio.h>"), QColor("#55ff55"));
	QCOMPARE(colorAt(doc, "LED"), QColor("#55ff55"));
	QCOMPARE(colorAt(doc, "13"), QColor("#55ff55"));
	QCOMPARE(colorAt(doc, "/* pin */"), dark(TextSchemeRole(textSchemeFirstToken + codeTokenComment)));
	QCOMPARE(colorAt(doc, "'x'"), QColor("#55ffff"));
	QCOMPARE(colorAt(doc, "\"%c\""), QColor("#55ffff"));
	QCOMPARE(colorAt(doc, "char"), QColor("#ffffff"));
	QCOMPARE(colorAt(doc, "return"), QColor("#ffffff"));
	QCOMPARE(colorAt(doc, "= "), QColor("#ffffff"));
	QCOMPARE(colorAt(doc, "() {"), QColor("#ffffff"));
	QCOMPARE(colorAt(doc, "+ 1"), QColor("#ffffff"));
	QCOMPARE(colorAt(doc, " 1)"), QColor());
	QCOMPARE(colorAt(doc, "1)"), QColor("#55ff55"));
	// the names in the text color
	QVERIFY(!colorAt(doc, "main").isValid());
	QCOMPARE(text.editor()->palette().color(QPalette::Text), QColor("#ffff00"));
}

// EDIT-COLOR-1: the source editor, its margin and its highlighting by the current scheme
void TestColors::test_text_tab_follows()
{
	SettingsManager& sm = SettingsManager::instance();
	TextDocument text("cpp");
	text.setText("int main() { return 0; }");
	CodeEditor* editor = text.editor();
	const TextScheme& white = builtinTextScheme(TEXT_SCHEME_DEFAULT);
	QCOMPARE(editor->palette().color(QPalette::Base), QColor(Qt::white));
	QCOMPARE(colorAt(editor->document(), "return"), white.tokenColor(codeTokenKeyword));

	sm.setTextScheme("dark");
	QCOMPARE(editor->palette().color(QPalette::Base), dark(textSchemeBackground));
	QCOMPARE(editor->palette().color(QPalette::Text), dark(textSchemeText));
	QCOMPARE(editor->palette().color(QPalette::Highlight), dark(textSchemeSelection));
	QCOMPARE(editor->palette().color(QPalette::HighlightedText), dark(textSchemeSelectionText));
	QCOMPARE(editor->palette().color(QPalette::AlternateBase), dark(textSchemeLineNumbersBackground));
	QCOMPARE(editor->palette().color(QPalette::PlaceholderText), dark(textSchemeLineNumbers));
	QCOMPARE(colorAt(editor->document(), "return"), QColor("#ffffff"));
	QCOMPARE(colorAt(editor->document(), "int"), QColor("#ffffff"));

	// another mode keeps the scheme
	QVERIFY(text.setMode(MODE_MARKDOWN));
	text.setText("# Title\n\n*stress*");
	QCOMPARE(colorAt(editor->document(), "Title"), dark(TextSchemeRole(textSchemeFirstToken + codeTokenHeading)));
	QCOMPARE(colorAt(editor->document(), "stress"), dark(TextSchemeRole(textSchemeFirstToken + codeTokenEmphasis)));

	// a tab opened later takes it too
	TextDocument later("cpp");
	later.setText("int x;");
	QCOMPARE(later.editor()->palette().color(QPalette::Base), dark(textSchemeBackground));
	QCOMPARE(colorAt(later.editor()->document(), "int"), QColor("#ffffff"));

	sm.setTextScheme(TEXT_SCHEME_DEFAULT);
	QCOMPARE(editor->palette().color(QPalette::Base), QColor(Qt::white));
	QCOMPARE(colorAt(editor->document(), "Title"), white.tokenColor(codeTokenHeading));
}

// EDIT-COLOR-5: a change re-colours an open tab; the text, the history and the marks stay
void TestColors::test_change_keeps_text()
{
	SettingsManager& sm = SettingsManager::instance();
	TextDocument text("cpp");
	text.setText("int a; int b;");
	QTextCursor cursor(text.editor()->document());
	cursor.movePosition(QTextCursor::End);
	cursor.insertText(" int c;");
	const QString before = text.text();
	const int steps = text.undoStack()->count();
	const bool clean = text.isClean();
	FindQuery query;
	query.text = "int";
	text.setFindQuery(query, false);
	QCOMPARE(text.findMatches().size(), 3);
	const int current = text.findCurrent();

	sm.setTextScheme("dark");
	QCoreApplication::processEvents();
	QCOMPARE(text.text(), before);
	QCOMPARE(text.undoStack()->count(), steps);
	QCOMPARE(text.isClean(), clean);
	QCOMPARE(text.findMatches().size(), 3);
	QCOMPARE(text.findCurrent(), current);
	const QList<QTextEdit::ExtraSelection> marks = text.editor()->extraSelections();
	QCOMPARE(marks.size(), 3);
	for (int i = 0; i < marks.size(); i++) {
		QCOMPARE(marks[i].format.background().color(),
		         QColor(i == current ? FIND_CURRENT_COLOR : FIND_MATCH_COLOR));
		QCOMPARE(marks[i].format.foreground().color(), QColor(Qt::black));
	}

	// a color of the current scheme changed
	TextSchemes schemes = sm.getTextSchemes();
	schemes[1].colors[textSchemeFirstToken + codeTokenType] = QColor("#ff0000");
	sm.setTextSchemes(schemes);
	QCOMPARE(colorAt(text.editor()->document(), "int"), QColor("#ff0000"));
	QCOMPARE(text.text(), before);
}

// EDIT-COLOR-6: a built-in scheme by its changed colors, a user one by all, nothing when unchanged
void TestColors::test_storage()
{
	SettingsManager& sm = SettingsManager::instance();
	QVERIFY(QSettings().allKeys().filter("textSchemes/").isEmpty());
	TextSchemes schemes = sm.getTextSchemes();
	QCOMPARE(schemes.size(), 2);
	schemes[1].colors[textSchemeFirstToken + codeTokenKeyword] = QColor("#123456");
	TextScheme mine = schemes[1];
	mine.id = TEXT_SCHEME_USER_PREFIX "1";
	mine.name = "Mine";
	schemes << mine;
	QSignalSpy spy(&sm, &SettingsManager::textSchemeChanged);
	sm.setTextSchemes(schemes);
	QCOMPARE(spy.count(), 1);
	sm.setTextScheme(mine.id);
	QCOMPARE(spy.count(), 2);
	QCOMPARE(sm.currentTextScheme().name, QString("Mine"));

	QSettings s;
	const QStringList keys = s.allKeys().filter("textSchemes/");
	QCOMPARE(s.value("textSchemes/current").toString(), mine.id);
	QCOMPARE(s.value("textSchemes/list/size").toInt(), 2);
	QCOMPARE(s.value("textSchemes/list/1/id").toString(), QString("dark"));
	QCOMPARE(s.value("textSchemes/list/1/keyword").toString(), QString("#123456"));
	QCOMPARE(keys.filter("textSchemes/list/1/").size(), 2);
	QCOMPARE(s.value("textSchemes/list/2/name").toString(), QString("Mine"));
	QCOMPARE(keys.filter("textSchemes/list/2/").size(), 2 + int(textSchemeRolesCount));

	sm.load();
	QVERIFY(sm.getTextSchemes() == schemes);
	QCOMPARE(sm.getTextScheme(), mine.id);

	// the built-in colors again: nothing stored, the user scheme gone, White current
	sm.setTextSchemes(builtinTextSchemes());
	QVERIFY(QSettings().allKeys().filter("textSchemes/list").isEmpty());
	QCOMPARE(sm.currentTextScheme().id, QString(TEXT_SCHEME_DEFAULT));
}

// EDIT-COLOR-6: an unknown current scheme is White; a bad color is the built-in one's
void TestColors::test_fallbacks()
{
	SettingsManager& sm = SettingsManager::instance();
	{
		QSettings s;
		s.setValue("textSchemes/current", "nothing");
		s.beginWriteArray("textSchemes/list");
		s.setArrayIndex(0);
		s.setValue("id", "dark");
		s.setValue("text", "not a color");
		s.setValue("keyword", "#010203");
		s.setArrayIndex(1);
		s.setValue("id", TEXT_SCHEME_USER_PREFIX "7");
		s.setValue("name", "Half");
		s.setValue("background", "#102030");
		// without a name, and neither built in nor a user one
		s.setArrayIndex(2);
		s.setValue("id", TEXT_SCHEME_USER_PREFIX "8");
		s.setArrayIndex(3);
		s.setValue("id", "other");
		s.setValue("name", "Other");
		// stored before the operators and the preprocessor lines had colors
		s.setArrayIndex(4);
		s.setValue("id", TEXT_SCHEME_USER_PREFIX "9");
		s.setValue("name", "Old");
		s.setValue("text", "#203040");
		s.setValue("keyword", "#304050");
		s.setValue("background", "#405060");
		s.setValue("link", "#506070");
		s.setValue("preprocessor", "not a color");
		s.endArray();
	}
	sm.load();
	QCOMPARE(sm.currentTextScheme().id, QString(TEXT_SCHEME_DEFAULT));
	QCOMPARE(sm.getTextSchemes().size(), 4);
	const TextScheme* changed = findTextScheme(sm.getTextSchemes(), "dark");
	QVERIFY(changed);
	QCOMPARE(changed->color(textSchemeText), dark(textSchemeText));
	QCOMPARE(changed->tokenColor(codeTokenKeyword), QColor("#010203"));
	const TextScheme* half = findTextScheme(sm.getTextSchemes(), TEXT_SCHEME_USER_PREFIX "7");
	QVERIFY(half);
	QCOMPARE(half->name, QString("Half"));
	QCOMPARE(half->color(textSchemeBackground), QColor("#102030"));
	QCOMPARE(half->color(textSchemeText), builtinTextScheme(TEXT_SCHEME_DEFAULT).color(textSchemeText));
	// a later role of a user scheme as it drew before, of a built-in one as built in
	const TextScheme* old = findTextScheme(sm.getTextSchemes(), TEXT_SCHEME_USER_PREFIX "9");
	QVERIFY(old);
	QCOMPARE(old->tokenColor(codeTokenOperator), QColor("#203040"));
	QCOMPARE(old->tokenColor(codeTokenPreprocessor), QColor("#304050"));
	// stored before the block cursor had colors: the inverted block over a plain text
	QCOMPARE(old->color(textSchemeBlockCursor), QColor("#203040"));
	QCOMPARE(old->color(textSchemeBlockCursorText), QColor("#405060"));
	QCOMPARE(half->color(textSchemeBlockCursorText), QColor("#102030"));
	QCOMPARE(changed->color(textSchemeBlockCursor), dark(textSchemeBlockCursor));
	// stored before the quantities were framed: as a link
	QCOMPARE(old->color(textSchemeQuantity), QColor("#506070"));
	QCOMPARE(changed->color(textSchemeQuantity), dark(textSchemeQuantity));
	QCOMPARE(half->tokenColor(codeTokenOperator), half->color(textSchemeText));
	QCOMPARE(changed->tokenColor(codeTokenOperator), dark(TextSchemeRole(textSchemeFirstToken + codeTokenOperator)));
	QCOMPARE(changed->tokenColor(codeTokenPreprocessor), QColor("#55ff55"));
}

// EDIT-COLOR-7: the rendered page black on white under Dark, the source in Dark
void TestColors::test_rendered_page()
{
	SettingsManager::instance().setTextScheme("dark");
	TextDocument text(MODE_MARKDOWN);
	text.setText("> a quote\n\ntext");
	text.setReadOnlyFlag(true);
	QVERIFY(text.showsRendered());
	MarkdownView* view = text.page()->findChild<MarkdownView*>();
	QVERIFY(view);
	QCOMPARE(view->palette().color(QPalette::Base), QColor(Qt::white));
	QCOMPARE(view->palette().color(QPalette::Text), QColor(Qt::black));
	QTextDocument page;
	setMarkdownColors(&page, Qt::black, Qt::white);
	QCOMPARE(markdownQuoteColor(view->document()), markdownQuoteColor(&page));
	QCOMPARE(text.editor()->palette().color(QPalette::Base), dark(textSchemeBackground));
}

// EDIT-COLOR-3: the group beside the font, the swatches, the preview, Apply, Cancel, Ok
void TestColors::test_page()
{
	SettingsManager& sm = SettingsManager::instance();
	TextDocument text("cpp");
	text.setText("int main() { return 0; }");
	{
		PreferencesDialog dialog;
		TextSchemePanel* panel = dialog.textSchemePanel();
		QVERIFY(panel);
		QWidget* tab = dialog.findChild<QWidget*>("textTab");
		QVERIFY(tab && tab->isAncestorOf(panel) && tab->isAncestorOf(dialog.findChild<QWidget*>("fontFamilyComboBox")));
		QComboBox* list = panel->findChild<QComboBox*>("textSchemeList");
		QCOMPARE(list->count(), 2);
		QCOMPARE(list->itemText(0), QString("White"));
		QCOMPARE(list->itemText(1), QString("Dark"));
		QCOMPARE(panel->shownId(), QString(TEXT_SCHEME_DEFAULT));
		for (int role = 0; role < textSchemeRolesCount; role++) {
			QVERIFY(panel->findChild<QToolButton*>("textSchemeSwatch-" + textSchemeRoleKey(role)));
		}

		// the preview follows the scheme shown and its edits
		list->setCurrentIndex(1);
		QCOMPARE(panel->shownId(), QString("dark"));
		QCOMPARE(panel->preview()->palette().color(QPalette::Base), dark(textSchemeBackground));
		QCOMPARE(colorAt(panel->preview()->document(), "int"), QColor("#ffffff"));
		QCOMPARE(colorAt(panel->preview()->document(), "<stdio.h>"), QColor("#55ff55"));
		panel->setColor(textSchemeFirstToken + codeTokenKeyword, QColor("#ff0000"));
		QCOMPARE(colorAt(panel->preview()->document(), "return"), QColor("#ff0000"));
		QCOMPARE(panel->findChild<QToolButton*>("textSchemeSwatch-keyword")->toolTip(), QString("#ff0000"));

		// Cancel: nothing changes
		dialog.reject();
	}
	QCOMPARE(sm.getTextScheme(), QString(TEXT_SCHEME_DEFAULT));
	QVERIFY(sm.getTextSchemes() == builtinTextSchemes());
	QCOMPARE(text.editor()->palette().color(QPalette::Base), QColor(Qt::white));
	{
		PreferencesDialog dialog;
		TextSchemePanel* panel = dialog.textSchemePanel();
		QVERIFY(panel->showScheme("dark"));
		panel->setColor(textSchemeFirstToken + codeTokenKeyword, QColor("#ff0000"));
		dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();
		QCOMPARE(sm.getTextScheme(), QString("dark"));
		QCOMPARE(sm.currentTextScheme().tokenColor(codeTokenKeyword), QColor("#ff0000"));
		QCOMPARE(QSettings().value("textSchemes/list/1/keyword").toString(), QString("#ff0000"));
		// the open tab follows at once
		QCOMPARE(text.editor()->palette().color(QPalette::Base), dark(textSchemeBackground));
		QCOMPARE(colorAt(text.editor()->document(), "return"), QColor("#ff0000"));

		// Ok makes the scheme shown current
		QVERIFY(panel->showScheme(TEXT_SCHEME_DEFAULT));
		dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
		QCOMPARE(sm.getTextScheme(), QString(TEXT_SCHEME_DEFAULT));
		QCOMPARE(text.editor()->palette().color(QPalette::Base), QColor(Qt::white));
	}
	// a new dialog shows the stored schemes
	PreferencesDialog again;
	QVERIFY(again.textSchemePanel()->showScheme("dark"));
	QCOMPARE(findTextScheme(again.textSchemePanel()->schemes(), "dark")->tokenColor(codeTokenKeyword), QColor("#ff0000"));
}

// EDIT-COLOR-4: Copy, Rename and Delete of a user scheme, Restore of a built-in one
void TestColors::test_page_schemes()
{
	TextSchemePanel panel;
	QPushButton* rename = button(&panel, "textSchemeRename");
	QPushButton* remove = button(&panel, "textSchemeDelete");
	QPushButton* restore = button(&panel, "textSchemeRestore");
	QComboBox* list = panel.findChild<QComboBox*>("textSchemeList");
	QVERIFY(rename && remove && restore && list && button(&panel, "textSchemeCopy"));
	QVERIFY(!rename->isEnabled() && !remove->isEnabled() && !restore->isEnabled());

	// a name not empty and no other scheme's in any case
	QVERIFY(panel.showScheme("dark"));
	QVERIFY(!panel.copyScheme("  "));
	QVERIFY(!panel.copyScheme("white"));
	QVERIFY(panel.copyScheme(" Mine "));
	const QString mine = TEXT_SCHEME_USER_PREFIX "1";
	QCOMPARE(panel.shownId(), mine);
	QCOMPARE(list->count(), 3);
	QCOMPARE(list->currentText(), QString("Mine"));
	const TextScheme* copy = findTextScheme(panel.schemes(), mine);
	QVERIFY(copy && copy->sameColors(builtinTextScheme("dark")));
	QVERIFY(rename->isEnabled() && remove->isEnabled() && !restore->isEnabled());
	QVERIFY(!panel.copyScheme("MINE"));

	QVERIFY(!panel.renameScheme("Dark"));
	QVERIFY(panel.renameScheme("mine"));
	QVERIFY(panel.renameScheme("Ours"));
	QCOMPARE(list->currentText(), QString("Ours"));

	// a built-in one is not renamed; Restore while its colors differ
	QVERIFY(panel.showScheme("dark"));
	QVERIFY(!panel.renameScheme("Other"));
	QVERIFY(!rename->isEnabled() && !remove->isEnabled() && !restore->isEnabled());
	panel.setColor(textSchemeBackground, QColor("#000000"));
	QVERIFY(restore->isEnabled());
	restore->click();
	QVERIFY(findTextScheme(panel.schemes(), "dark")->sameColors(builtinTextScheme("dark")));
	QVERIFY(!restore->isEnabled());

	// Delete gives way to White; the id is free again
	QVERIFY(panel.showScheme(mine));
	remove->click();
	QCOMPARE(panel.shownId(), QString(TEXT_SCHEME_DEFAULT));
	QCOMPARE(list->count(), 2);
	QVERIFY(!findTextScheme(panel.schemes(), mine));
	QVERIFY(panel.copyScheme("Again"));
	QCOMPARE(panel.shownId(), mine);
	QVERIFY(findTextScheme(panel.schemes(), mine)->sameColors(builtinTextScheme(TEXT_SCHEME_DEFAULT)));
}

// EDIT-COLOR-8: Reset restores the built-in schemes, drops the user ones, White current
void TestColors::test_reset()
{
	SettingsManager& sm = SettingsManager::instance();
	TextSchemes schemes = sm.getTextSchemes();
	schemes[1].colors[textSchemeText] = QColor("#ffffff");
	TextScheme mine = schemes[1];
	mine.id = TEXT_SCHEME_USER_PREFIX "1";
	mine.name = "Mine";
	schemes << mine;
	sm.setTextSchemes(schemes);
	sm.setTextScheme(mine.id);
	PreferencesDialog dialog;
	QCOMPARE(dialog.textSchemePanel()->shownId(), mine.id);
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Reset)->click();
	QVERIFY(sm.getTextSchemes() == builtinTextSchemes());
	QCOMPARE(sm.getTextScheme(), QString(TEXT_SCHEME_DEFAULT));
	QVERIFY(QSettings().allKeys().filter("textSchemes/list").isEmpty());
	QCOMPARE(dialog.textSchemePanel()->shownId(), QString(TEXT_SCHEME_DEFAULT));
	QCOMPARE(dialog.textSchemePanel()->findChild<QComboBox*>("textSchemeList")->count(), 2);
}

// EDIT-MODE-27: the editors in their own font, bundled 12 pt by default, apart from the diagram font
void TestColors::test_editor_font()
{
	SettingsManager& sm = SettingsManager::instance();
	FontManager& fm = FontManager::instance();
	QCOMPARE(sm.getEditorFontFamily(), QString());
	QCOMPARE(sm.getEditorFontSize(), FONT_SIZE);
	QCOMPARE(fm.editorFont().family(), fm.bundledFamily());
	QCOMPARE(fm.editorFont().pointSize(), FONT_SIZE);
	TextDocument text("cpp");
	text.setText("\tint x;");
	CodeEditor* editor = text.editor();
	QCOMPARE(editor->font().family(), fm.bundledFamily());
	QCOMPARE(editor->font().pointSize(), FONT_SIZE);

	// a change re-fonts the open tab, its tab stop in the new metrics; the diagram font stays
	const QFont diagram = fm.font(fontRoleStateAction);
	QSignalSpy diagramSpy(&fm, &FontManager::fontsChanged);
	QSignalSpy spy(&sm, &SettingsManager::editorFontChanged);
	const int size = FONT_SIZE * 2;
	sm.setEditorFontSize(size);
	QCOMPARE(spy.count(), 1);
	QCOMPARE(diagramSpy.count(), 0);
	QCOMPARE(editor->font().pointSize(), size);
	QCOMPARE(editor->tabStopDistance(), qreal(editor->fontMetrics().horizontalAdvance(' ') * 4));
	QCOMPARE(fm.font(fontRoleStateAction), diagram);
	sm.setEditorFontSize(FONT_SIZE_MAX + 1);
	QCOMPARE(sm.getEditorFontSize(), size);

	// another monospaced family, when the system has one
	QString other;
	QFontDatabase fonts;
	for (const QString& family : fonts.families()) {
		if (family != fm.bundledFamily() && fonts.isFixedPitch(family)) {
			other = family;
			break;
		}
	}
	if (!other.isEmpty()) {
		sm.setEditorFontFamily(other);
		QCOMPARE(editor->font().family(), other);
	}

	// a new editor takes it, as a side of a text diff tab does
	CodeEditor fresh;
	QCOMPARE(fresh.font(), editor->font());
	// the rendered page keeps its own font
	MarkdownView page;
	QVERIFY(page.font() != editor->font());

	QSettings s;
	QCOMPARE(s.value("display/editorFontSize").toInt(), size);
	QCOMPARE(s.value("display/editorFontFamily").toString(), other);
	sm.load();
	QCOMPARE(sm.getEditorFontSize(), size);
	QCOMPARE(sm.getEditorFontFamily(), other);
}

// EDIT-MODE-27, EDIT-COLOR-3: the font row of Text editors, its preview, Apply, Cancel, Reset
void TestColors::test_page_font()
{
	SettingsManager& sm = SettingsManager::instance();
	FontManager& fm = FontManager::instance();
	TextDocument text("cpp");
	{
		PreferencesDialog dialog;
		QCOMPARE(dialog.findChild<QLabel*>("fontFamilyLabel")->text(), QString("Diagram font"));
		QCOMPARE(dialog.findChild<QLabel*>("textSchemeTitle")->text(), QString("Text editors"));
		TextSchemePanel* panel = dialog.textSchemePanel();
		QFontComboBox* family = panel->findChild<QFontComboBox*>("textEditorFontFamily");
		QSpinBox* size = panel->findChild<QSpinBox*>("textEditorFontSize");
		QVERIFY(family && size);
		QCOMPARE(family->currentFont().family(), fm.bundledFamily());
		QCOMPARE(size->value(), FONT_SIZE);
		QCOMPARE(panel->preview()->font().pointSize(), FONT_SIZE);

		// the preview follows, the open tab not before Apply
		size->setValue(FONT_SIZE + 4);
		QCOMPARE(panel->preview()->font().pointSize(), FONT_SIZE + 4);
		QCOMPARE(text.editor()->font().pointSize(), FONT_SIZE);
		dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();
		QCOMPARE(sm.getEditorFontSize(), FONT_SIZE + 4);
		QCOMPARE(text.editor()->font().pointSize(), FONT_SIZE + 4);
		// the bundled family is stored empty
		QCOMPARE(sm.getEditorFontFamily(), QString());

		// Cancel changes nothing
		size->setValue(FONT_SIZE_MAX);
		dialog.reject();
	}
	QCOMPARE(sm.getEditorFontSize(), FONT_SIZE + 4);
	QCOMPARE(text.editor()->font().pointSize(), FONT_SIZE + 4);

	// Reset of the Preferences: the bundled font at 12 pt
	PreferencesDialog dialog;
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Reset)->click();
	QCOMPARE(sm.getEditorFontSize(), FONT_SIZE);
	QCOMPARE(sm.getEditorFontFamily(), QString());
	QCOMPARE(text.editor()->font().pointSize(), FONT_SIZE);
	QCOMPARE(dialog.textSchemePanel()->findChild<QSpinBox*>("textEditorFontSize")->value(), FONT_SIZE);
}

// the colour of a pixel of the editor's window as it was last painted, not drawn again
static QRgb shownPixel(CodeEditor& editor, const QPoint& viewportPoint)
{
	QCoreApplication::processEvents();
	QPoint at = editor.viewport()->mapTo(&editor, viewportPoint);
	return editor.windowHandle()->screen()->grabWindow(editor.winId(), at.x(), at.y(), 1, 1).toImage().pixel(0, 0);
}

// the viewport as the window shows it, and as a full repaint draws it: equal when no stale
// pixels are left
static int staleViewportPixels(CodeEditor& editor)
{
	QCoreApplication::processEvents();
	QWidget* viewport = editor.viewport();
	QPoint at = viewport->mapTo(&editor, QPoint(0, 0));
	QImage shown = editor.windowHandle()->screen()->grabWindow(editor.winId(), at.x(), at.y(), viewport->width(),
	                                                            viewport->height()).toImage().convertToFormat(QImage::Format_RGB32);
	QImage painted = viewport->grab().toImage().convertToFormat(QImage::Format_RGB32);
	if (shown.size() != painted.size()) return shown.width() * shown.height();
	int stale = 0;
	for (int y = 0; y < shown.height(); y++) {
		for (int x = 0; x < shown.width(); x++) {
			if (shown.pixel(x, y) != painted.pixel(x, y)) stale++;
		}
	}
	return stale;
}

// EDIT-MODE-29: the block leaves no trail when the text scrolls under it - by the arrow keys
// past the bottom and the top, by the page keys, by the wheel, sideways
void TestColors::test_block_cursor_scroll()
{
	SettingsManager& sm = SettingsManager::instance();
	sm.setEditorBlockCursor(true);
	CodeEditor editor;
	QStringList lines;
	for (int i = 0; i < 120; i++) lines << QString("line %1 of a text long enough to scroll sideways too").arg(i);
	editor.setPlainText(lines.join('\n'));
	editor.resize(300, 200);
	editor.show();
	QApplication::setActiveWindow(&editor);
	QVERIFY(QTest::qWaitForWindowActive(&editor));
	editor.setFocus();
	QTRY_VERIFY(editor.hasFocus());
	QTextCursor cursor = editor.textCursor();
	cursor.setPosition(3);
	editor.setTextCursor(cursor);
	QCOMPARE(staleViewportPixels(editor), 0);
	// each key painted before the next, as a held key repeats
	auto press = [&editor](Qt::Key key, int times) {
		for (int i = 0; i < times; i++) {
			QTest::keyClick(&editor, key);
			QTest::qWait(10);
		}
	};
	press(Qt::Key_Down, 30);
	QVERIFY(editor.verticalScrollBar()->value() > 0);
	QCOMPARE(staleViewportPixels(editor), 0);
	press(Qt::Key_Up, 30);
	QCOMPARE(staleViewportPixels(editor), 0);
	press(Qt::Key_PageDown, 2);
	QCOMPARE(staleViewportPixels(editor), 0);
	editor.verticalScrollBar()->setValue(editor.verticalScrollBar()->value() + 3);
	QCOMPARE(staleViewportPixels(editor), 0);
	press(Qt::Key_End, 1);
	QVERIFY(editor.horizontalScrollBar()->value() > 0);
	QCOMPARE(staleViewportPixels(editor), 0);
	press(Qt::Key_Home, 1);
	QCOMPARE(staleViewportPixels(editor), 0);
	// the long lines wrapped: the rows scroll the same way
	editor.setWrapLines(true);
	press(Qt::Key_Down, 30);
	QCOMPARE(staleViewportPixels(editor), 0);
	press(Qt::Key_Up, 30);
	QCOMPARE(staleViewportPixels(editor), 0);
	sm.setEditorBlockCursor(false);
}

// EDIT-MODE-29: the block steady through the blink of the system, one space of the font wide,
// shown with the focus only; its old place repainted plain
void TestColors::test_block_cursor_steady()
{
	SettingsManager& sm = SettingsManager::instance();
	sm.setEditorBlockCursor(true);
	CodeEditor editor;
	editor.setPlainText("abc def");
	editor.resize(400, 160);
	editor.show();
	QApplication::setActiveWindow(&editor);
	QVERIFY(QTest::qWaitForWindowActive(&editor));
	editor.setFocus();
	QTRY_VERIFY(editor.hasFocus());
	QCOMPARE(editor.cursorWidth(), 0);
	QRect block = editor.blockCursorRect();
	QCOMPARE(block.width(), QFontMetrics(editor.font()).horizontalAdvance(' '));
	QPoint middle = block.center();
	QRgb shown = shownPixel(editor, middle);
	// more than a blink of the system: the block stays
	int flash = QApplication::cursorFlashTime();
	QVERIFY(flash > 0);
	for (int i = 0; i < 4; i++) {
		QTest::qWait(flash / 3);
		QCOMPARE(shownPixel(editor, middle), shown);
	}
	// without the focus it is gone: the pixel of the character itself
	editor.clearFocus();
	QTRY_VERIFY(!editor.hasFocus());
	QVERIFY(editor.blockCursorRect().isEmpty());
	QTRY_VERIFY(shownPixel(editor, middle) != shown);
	QRgb plain = shownPixel(editor, middle);
	editor.setFocus();
	QTRY_COMPARE(shownPixel(editor, middle), shown);
	// moved: the old place plain again, the block at the new one
	QTextCursor cursor = editor.textCursor();
	cursor.setPosition(4);
	editor.setTextCursor(cursor);
	QTRY_COMPARE(shownPixel(editor, middle), plain);
	QVERIFY(editor.blockCursorRect().left() > block.left());
	// a larger font: still one character
	sm.setEditorFontSize(FONT_SIZE * 2);
	QCOMPARE(editor.blockCursorRect().width(), QFontMetrics(editor.font()).horizontalAdvance(' '));
	// the line is Qt's
	sm.setEditorBlockCursor(false);
	QCOMPARE(editor.cursorWidth(), 1);
	QVERIFY(editor.blockCursorRect().isEmpty());
}

// a rect of the viewport as its window shows it
static QImage shownRect(CodeEditor& editor, const QRect& rect)
{
	QCoreApplication::processEvents();
	QWidget* window = editor.window();
	QPoint at = editor.viewport()->mapTo(window, rect.topLeft());
	return window->windowHandle()->screen()->grabWindow(window->winId(), at.x(), at.y(), rect.width(), rect.height())
	    .toImage().convertToFormat(QImage::Format_RGB32);
}

// the pixels of the image not in the color: the ink of a glyph on it
static QSet<int> inkPixels(const QImage& image, const QColor& paper)
{
	QSet<int> ink;
	for (int y = 0; y < image.height(); y++) {
		for (int x = 0; x < image.width(); x++) {
			if (QColor(image.pixel(x, y)) != paper) ink.insert(y * image.width() + x);
		}
	}
	return ink;
}

static void focusShown(CodeEditor& editor)
{
	editor.resize(400, 160);
	editor.show();
	QApplication::setActiveWindow(&editor);
	QVERIFY(QTest::qWaitForWindowActive(&editor));
	editor.setFocus();
	QTRY_VERIFY(editor.hasFocus());
}

// EDIT-MODE-29, EDIT-COLOR-1/2/5: the block in the Block cursor color of the scheme, its
// character in the Text under the cursor color in its place; filled at the end of a line; a
// changed color, Dark, a text tab by the current scheme; an editor without a scheme (a text diff
// side) in its palette's text and base
void TestColors::test_block_cursor_colors()
{
	SettingsManager& sm = SettingsManager::instance();
	sm.setEditorBlockCursor(true);
	const QColor fill("#ff0000"), glyph("#00ff00"), white(Qt::white);
	TextScheme scheme = builtinTextScheme(TEXT_SCHEME_DEFAULT);
	scheme.colors[textSchemeBlockCursor] = fill;
	scheme.colors[textSchemeBlockCursorText] = glyph;
	CodeEditor editor;
	editor.setPlainText("Mab");
	editor.setScheme(scheme);
	focusShown(editor);
	QRect block = editor.blockCursorRect();
	QVERIFY(!block.isEmpty());
	QImage on = shownRect(editor, block);
	QSet<int> ink = inkPixels(on, fill);
	QVERIFY(!ink.isEmpty());
	// the glyph a mix of the two colors, none of the text's black
	for (int at : ink) {
		QRgb pixel = on.pixel(at % on.width(), at / on.width());
		QVERIFY2(qBlue(pixel) == 0 && qGreen(pixel) > 0, qPrintable(QColor(pixel).name()));
	}
	// the same pixels as the character without the block
	editor.clearFocus();
	QTRY_COMPARE(inkPixels(shownRect(editor, block), fill).size(), block.width() * block.height());
	QCOMPARE(inkPixels(shownRect(editor, block), white), ink);
	// the end of the line: the block alone
	editor.setFocus();
	QTRY_VERIFY(editor.hasFocus());
	editor.moveCursor(QTextCursor::End);
	block = editor.blockCursorRect();
	QTRY_VERIFY(inkPixels(shownRect(editor, block), fill).isEmpty());
	// a changed color, Dark
	scheme.colors[textSchemeBlockCursor] = QColor("#0000ff");
	editor.setScheme(scheme);
	QTRY_VERIFY(inkPixels(shownRect(editor, block), QColor("#0000ff")).isEmpty());
	editor.setScheme(builtinTextScheme("dark"));
	QTRY_VERIFY(inkPixels(shownRect(editor, block), dark(textSchemeBlockCursor)).isEmpty());

	// a text tab by the current scheme
	sm.setTextScheme("dark");
	TextDocument text(MODE_TEXT);
	text.setText("a");
	CodeEditor* tab = text.editor();
	text.page()->resize(400, 160);
	text.page()->show();
	QApplication::setActiveWindow(text.page());
	QVERIFY(QTest::qWaitForWindowActive(text.page()));
	tab->setFocus();
	QTRY_VERIFY(tab->hasFocus());
	tab->moveCursor(QTextCursor::End);
	QTRY_VERIFY(inkPixels(shownRect(*tab, tab->blockCursorRect()), dark(textSchemeBlockCursor)).isEmpty());
	text.page()->hide();

	// without a scheme: the palette's text and base
	CodeEditor bare;
	QPalette p = bare.palette();
	p.setColor(QPalette::Text, QColor("#123456"));
	bare.setPalette(p);
	bare.setPlainText("a");
	focusShown(bare);
	bare.moveCursor(QTextCursor::End);
	QTRY_VERIFY(inkPixels(shownRect(bare, bare.blockCursorRect()), QColor("#123456")).isEmpty());
	sm.setEditorBlockCursor(false);
}

// EDIT-MODE-29: the cursor a line by default, a block one space of the font wide in every
// source editor at once, one character after a font change too; stored; the page row with its
// preview before Apply, Apply and Reset
void TestColors::test_editor_cursor()
{
	SettingsManager& sm = SettingsManager::instance();
	TextDocument text(MODE_MARKDOWN);
	TextDocument code("cpp");
	QVERIFY(!sm.getEditorBlockCursor());
	QCOMPARE(text.editor()->cursorWidth(), 1);
	sm.setEditorBlockCursor(true);
	// the block is the editor's own (test_block_cursor_steady), Qt's cursor hidden
	QVERIFY(text.editor()->blockCursor() && code.editor()->blockCursor());
	QCOMPARE(text.editor()->cursorWidth(), 0);
	QCOMPARE(code.editor()->cursorWidth(), 0);
	QCOMPARE(QSettings().value("display/editorCursor").toString(), QString(EDITOR_CURSOR_BLOCK));
	// read back; a new editor starts with it
	sm.load();
	QVERIFY(sm.getEditorBlockCursor());
	CodeEditor fresh;
	QVERIFY(fresh.blockCursor());
	sm.setEditorBlockCursor(false);
	QCOMPARE(text.editor()->cursorWidth(), 1);
	QCOMPARE(QSettings().value("display/editorCursor").toString(), QString(EDITOR_CURSOR_LINE));

	PreferencesDialog dialog;
	TextSchemePanel* panel = dialog.textSchemePanel();
	QComboBox* cursor = panel->findChild<QComboBox*>("textEditorCursor");
	QVERIFY(cursor);
	QCOMPARE(cursor->count(), 2);
	QCOMPARE(cursor->itemText(0), QString("Line"));
	QVERIFY(!cursor->currentData().toBool());
	// the preview shows the choice, the open tabs not before Apply
	cursor->setCurrentIndex(cursor->findData(true));
	QVERIFY(panel->preview()->blockCursor());
	QVERIFY(!text.editor()->blockCursor());
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();
	QVERIFY(sm.getEditorBlockCursor() && text.editor()->blockCursor());
	// Reset of the Preferences: the line
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Reset)->click();
	QVERIFY(!sm.getEditorBlockCursor() && !text.editor()->blockCursor());
	QVERIFY(!cursor->currentData().toBool());
}

// EDIT-MODE-30: the long lines scrolled by default; wrapped at any character with a fringe sign
// on each row that continues, the number once; a text diff side never wrapped; stored; the
// page row with its preview, Apply and Reset
void TestColors::test_editor_wrap()
{
	SettingsManager& sm = SettingsManager::instance();
	TextDocument text(MODE_MARKDOWN);
	text.setText(QString("short\n") + QString(400, QChar('x')) + "\nend\n");
	text.page()->resize(400, 300);
	text.page()->show();
	QVERIFY(QTest::qWaitForWindowExposed(text.page()));
	CodeEditor* editor = text.editor();
	QCOMPARE(editor->lineWrapMode(), QPlainTextEdit::NoWrap);
	QCOMPARE(editor->fringeWidth(), 0);
	QVERIFY(editor->continuationRows().isEmpty());
	sm.setEditorWrap(true);
	QCOMPARE(QSettings().value("display/editorWrap").toString(), QString(EDITOR_LINES_WRAP));
	QVERIFY(editor->wrapLines());
	QCOMPARE(editor->lineWrapMode(), QPlainTextEdit::WidgetWidth);
	QCOMPARE(editor->wordWrapMode(), QTextOption::WrapAnywhere);
	QVERIFY(editor->fringeWidth() > 0);
	// the long line takes several rows, all but its last marked; the short ones none
	QTextBlock longLine = editor->document()->findBlockByNumber(1);
	int rows = longLine.layout()->lineCount();
	QVERIFY(rows > 1);
	QCOMPARE(editor->continuationRows().size(), rows - 1);
	QCOMPARE(text.lineCount(), 4);
	// a text diff side keeps its rows
	DiffTextPane side;
	QCOMPARE(side.lineWrapMode(), QPlainTextEdit::NoWrap);
	QVERIFY(!side.wrapLines());
	sm.setEditorWrap(false);
	QCOMPARE(editor->lineWrapMode(), QPlainTextEdit::NoWrap);
	QCOMPARE(editor->fringeWidth(), 0);
	text.page()->hide();

	PreferencesDialog dialog;
	TextSchemePanel* panel = dialog.textSchemePanel();
	QComboBox* wrap = panel->findChild<QComboBox*>("textEditorWrap");
	QVERIFY(wrap);
	QCOMPARE(wrap->count(), 2);
	QCOMPARE(wrap->itemText(0), QString("Scroll"));
	QVERIFY(!wrap->currentData().toBool());
	wrap->setCurrentIndex(wrap->findData(true));
	QVERIFY(panel->preview()->wrapLines());
	QVERIFY(!editor->wrapLines());
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();
	QVERIFY(sm.getEditorWrap() && editor->wrapLines());
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Reset)->click();
	QVERIFY(!sm.getEditorWrap() && !editor->wrapLines());
	QVERIFY(!wrap->currentData().toBool());
}

// EDIT-MODE-31: the parts of the mode line by the mode, the position with a tab, the state after
// an edit, an undo to clean and read-only, the selection count, the fill part and its click, the
// error bar above it, none on a diff side and the scheme preview, the scheme colors, the setting
void TestColors::test_mode_line()
{
	SettingsManager& sm = SettingsManager::instance();
	QVERIFY(sm.getShowModeLine());
	TextDocument doc(MODE_MARKDOWN);
	CodeEditor* editor = doc.editor();
	QWidget* bar = editor->findChild<QWidget*>("modeLine");
	QVERIFY(bar);
	QVERIFY(editor->modeLineShown());
	QVERIFY(editor->modeLineHeight() > 0);
	QCOMPARE(editor->modeLineText(), QString("--   untitled   (1,1)   Markdown   Fill 90"));
	// a tab counts to the next stop of 4, as the text width does
	QTest::keyClicks(editor, "ab\tc");
	QCOMPARE(doc.currentColumn(), 6);
	QCOMPARE(editor->modeLineText(), QString("**   untitled   (1,6)   Markdown   Fill 90"));
	while (doc.undoStack()->canUndo()) doc.undoStack()->undo();
	QCOMPARE(editor->modeLineText(), QString("--   untitled   (1,1)   Markdown   Fill 90"));
	// a selection: its characters, a line break one
	doc.setText("one\ntwo");
	editor->selectAll();
	QCOMPARE(editor->modeLineText(), QString("--   untitled   (2,4)   Markdown   Fill 90   7 selected"));
	doc.setReadOnlyFlag(true);
	QVERIFY(editor->modeLineText().startsWith("%%   "));
	doc.setReadOnlyFlag(false);
	doc.setLocked(true);
	QVERIFY(editor->modeLineText().startsWith("%%   "));
	doc.setLocked(false);
	QVERIFY(editor->modeLineText().startsWith("--   "));

	// the fill part: dim while off, a click switches it, the width follows
	QRect fill = editor->modeLineFillRect();
	QVERIFY(fill.isValid());
	QVERIFY(editor->modeLineToolTip(fill.center()).contains("off"));
	QVERIFY(editor->modeLineToolTip(QPoint(1, 1)).isEmpty());
	editor->modeLineClicked(QPoint(1, 1));
	QVERIFY(!sm.getFillAsYouType());
	doc.page()->resize(800, 300);
	doc.page()->show();
	QVERIFY(QTest::qWaitForWindowExposed(doc.page()));
	QVERIFY(bar->isVisible());
	QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, editor->modeLineFillRect().center());
	QVERIFY(sm.getFillAsYouType());
	QVERIFY(editor->modeLineToolTip(editor->modeLineFillRect().center()).contains("on"));
	sm.setTextWidth(72);
	QVERIFY(editor->modeLineText().contains("Fill 72"));
	sm.setFillAsYouType(false);
	sm.setTextWidth(TEXT_WIDTH_DEFAULT);
	// the colors of the line numbers in every scheme
	for (const char* id : { "white", "dark" }) {
		sm.setTextScheme(id);
		QImage image = bar->grab().toImage();
		QCOMPARE(QColor(image.pixel(image.width() - 2, image.height() / 2)),
				 builtinTextScheme(id).color(textSchemeLineNumbersBackground));
		QCOMPARE(QColor(image.pixel(image.width() / 2, 0)), builtinTextScheme(id).color(textSchemeLineNumbers));
	}
	sm.setTextScheme(TEXT_SCHEME_DEFAULT);
	// under the text and the error bar
	QCOMPARE(bar->geometry().top(), editor->viewport()->geometry().bottom() + 1 + editor->errorBarHeight());
	editor->setError(1, "a message");
	QVERIFY(editor->errorBarHeight() > 0);
	QCOMPARE(bar->geometry().top(), editor->viewport()->geometry().bottom() + 1 + editor->errorBarHeight());
	editor->setError(0, QString());
	doc.page()->hide();

	// the mode of each tab; no fill but in Markdown and Plain text
	TextDocument plain(MODE_TEXT);
	QCOMPARE(plain.editor()->modeLineText(), QString("--   untitled   (1,1)   Plain text   Fill 90"));
	TextDocument cpp("cpp");
	QCOMPARE(cpp.editor()->modeLineText(), QString("--   untitled   (1,1)   C++"));
	QVERIFY(!cpp.editor()->modeLineFillRect().isValid());
	TextDocument json(LANGUAGE_JSON);
	QCOMPARE(json.editor()->modeLineText(), QString("--   untitled   (1,1)   JSON"));
	QVERIFY(json.setMode(MODE_MARKDOWN));
	QCOMPARE(json.editor()->modeLineText(), QString("--   untitled   (1,1)   Markdown   Fill 90"));
	// a text diff side and the scheme preview have none
	DiffTextPane side;
	QVERIFY(!side.modeLineShown());
	QCOMPARE(side.modeLineHeight(), 0);
	PreferencesDialog dialog;
	QVERIFY(!dialog.textSchemePanel()->preview()->modeLineShown());

	// View > Mode Line: the setting hides it in every editor, stored, Reset shows it
	sm.setShowModeLine(false);
	QVERIFY(!editor->modeLineShown());
	QCOMPARE(editor->modeLineHeight(), 0);
	QVERIFY(editor->modeLineText().isEmpty());
	QVERIFY(!QSettings().value("display/showModeLine").toBool());
	dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Reset)->click();
	QVERIFY(sm.getShowModeLine());
	QVERIFY(editor->modeLineShown());
}

#include "l4_runner.h"
L4_TEST_MAIN("colors", TestColors)
#include "l4-colors.moc"
