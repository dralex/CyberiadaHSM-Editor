/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The indentation of the source editors (EDIT-INDENT-1..10)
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
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QUndoStack>
#include "code_editor.h"
#include "code_highlighter.h"
#include "cyberiada_constants.h"
#include "document_mode.h"
#include "settings_manager.h"
#include "smeditor_window.h"
#include "text_document.h"
#include "text_indent.h"
#include "dialogs/multilinetextdialog.h"
#include "dialogs/preferences_dialog.h"
#include "dialogs/stateactiondialog.h"
#include "dialogs/text_scheme_panel.h"
#include "markdown_lines.h"

// the cursor in the texts of the cases; the keys of a case: Return, Tab, Shift+Tab
static const QChar CURSOR_MARK(0x00a6);
static const QChar KEY_RETURN(0x23ce);
static const QChar KEY_TAB(0x21e5);
static const QChar KEY_BACKTAB(0x21e4);

class TestIndent: public QObject {
Q_OBJECT
private slots:
    void initTestCase();
    void test_languages();
    void test_reindent_data();
    void test_reindent();
    void test_levels();
    void test_cycle();
    void test_blocks();
    void test_forms();
    void test_points();
    void test_keys_data();
    void test_keys();
    void test_only_whitespace();
    void test_list_items_data();
    void test_list_items();
    void test_list_items_fill();
    void test_undo();
    void test_read_only();
    void test_switch_off();
    void test_document();
    void test_markdown_region();
    void test_dialogs();
    void test_actions();
    void test_preferences();
    void cleanup();

private:
    QTemporaryDir settings;
};

void TestIndent::initTestCase()
{
    // the stored indent must not reach the profile the other cases share
    QVERIFY(settings.isValid());
    QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settings.path());
    SettingsManager::instance().setIndentWidth(INDENT_WIDTH_DEFAULT);
    SettingsManager::instance().setIndentTabs(false);
    SettingsManager::instance().setAutoIndent(true);
}

void TestIndent::cleanup()
{
    SettingsManager::instance().setIndentWidth(INDENT_WIDTH_DEFAULT);
    SettingsManager::instance().setIndentTabs(false);
    SettingsManager::instance().setAutoIndent(true);
}

static TextIndentRules rulesOf(const QString& mode)
{
    if (mode == MODE_MARKDOWN) return textIndentRules(textFillMarkdown);
    if (mode == MODE_TEXT) return textIndentRules(textFillPlain);
    return textIndentRules(CodeStyle::instance().findId(mode));
}

// a text with the cursor mark: the text without it and the place of the mark
static QString unmarked(const QString& marked, int* cursor)
{
    *cursor = marked.indexOf(CURSOR_MARK);
    QString text = marked;
    if (*cursor >= 0) text.remove(*cursor, 1);
    return text;
}

static QString marked(TextDocument& doc)
{
    return doc.text().insert(doc.editor()->textCursor().position(), CURSOR_MARK);
}

static void placeCursor(TextDocument& doc, int place)
{
    QTextCursor cursor = doc.editor()->textCursor();
    cursor.setPosition(place);
    doc.editor()->setTextCursor(cursor);
}

// the keys of a case into the editor: Return, Tab, Shift+Tab or a character typed
static void press(QWidget* editor, const QString& keys)
{
    for (QChar c : keys) {
        if (c == KEY_RETURN) QTest::keyClick(editor, Qt::Key_Return);
        else if (c == KEY_TAB) QTest::keyClick(editor, Qt::Key_Tab);
        else if (c == KEY_BACKTAB) QTest::keyClick(editor, Qt::Key_Backtab, Qt::ShiftModifier);
        else QTest::keyClicks(editor, QString(c));
    }
}

// EDIT-INDENT-5: the styles of the built-in language files; a language without the key is relative
void TestIndent::test_languages()
{
    QCOMPARE(rulesOf("cpp").style, textIndentBraces);
    QCOMPARE(rulesOf("c").style, textIndentBraces);
    QCOMPARE(rulesOf("csharp").style, textIndentBraces);
    QCOMPARE(rulesOf("json").style, textIndentBrackets);
    QCOMPARE(rulesOf("python").style, textIndentOffside);
    QVERIFY(rulesOf("cpp").labels.contains("public"));
    QVERIFY(rulesOf("cpp").flat.contains("namespace"));
    QVERIFY(!rulesOf("csharp").flat.contains("namespace"));
    QCOMPARE(rulesOf(MODE_MARKDOWN).style, textIndentRelative);
    QCOMPARE(rulesOf(MODE_MARKDOWN).fill, textFillMarkdown);
    QCOMPARE(textIndentRules(static_cast<const CodeLanguage*>(nullptr)).style, textIndentRelative);
    QVERIFY(!textIndentComputes(rulesOf(MODE_TEXT)));
    QVERIFY(textIndentComputes(rulesOf("json")));
}

// EDIT-INDENT-1/5/6: the whole text re-indented, each line with those above as re-indented
void TestIndent::test_reindent_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("result");

    QTest::newRow("block") << "cpp" << "void f() {\nfoo();\n        bar();\n}"
        << "void f() {\n    foo();\n    bar();\n}";
    QTest::newRow("allman") << "cpp" << "void f()\n    {\nfoo();\n    }" << "void f()\n{\n    foo();\n}";
    QTest::newRow("switch labels") << "cpp" << "switch (a) {\n    case 1:\nfoo();\n  break;\ndefault: {\nbar();\n}\n}"
        << "switch (a) {\ncase 1:\n    foo();\n    break;\ndefault: {\n    bar();\n}\n}";
    QTest::newRow("access labels") << "cpp" << "class A : public B {\n    public:\nA();\n  private slots:\nvoid s();\n};"
        << "class A : public B {\npublic:\n    A();\nprivate slots:\n    void s();\n};";
    QTest::newRow("flat namespace") << "cpp" << "namespace {\n    int counter;\n}\nnamespace a\n{\n  int b;\n}"
        << "namespace {\nint counter;\n}\nnamespace a\n{\nint b;\n}";
    QTest::newRow("csharp namespace") << "csharp" << "namespace A\n{\nclass B\n{\n}\n}"
        << "namespace A\n{\n    class B\n    {\n    }\n}";
    QTest::newRow("extern c") << "c" << "extern \"C\" {\n    void f(void);\n}" << "extern \"C\" {\nvoid f(void);\n}";
    QTest::newRow("substatements") << "cpp" << "if (a)\nif (b)\nc();\nelse\nd();\ne();"
        << "if (a)\n    if (b)\n        c();\nelse\n    d();\ne();";
    QTest::newRow("else if") << "cpp" << "if (a) {\nx();\n} else if (b) {\ny();\n}"
        << "if (a) {\n    x();\n} else if (b) {\n    y();\n}";
    QTest::newRow("do while") << "cpp" << "do {\nx();\n} while (a);\ny();" << "do {\n    x();\n} while (a);\ny();";
    QTest::newRow("continued") << "cpp" << "foo(a) +\nb +\nc;\nint y;" << "foo(a) +\n    b +\n    c;\nint y;";
    QTest::newRow("assignment") << "cpp" << "int x = a +\nb;\nx = y\n? 1\n: 2;" << "int x = a +\n        b;\nx = y\n    ? 1\n    : 2;";
    QTest::newRow("assignment ends its line") << "cpp" << "label =\nvalue;" << "label =\n    value;";
    QTest::newRow("cascade") << "cpp" << "{\nm = tr(\"%1 %2\").arg(a)\n.arg(b);\n}" << "{\n    m = tr(\"%1 %2\").arg(a)\n        .arg(b);\n}";
    QTest::newRow("cascade in a call") << "cpp" << "return fail(error, tr(\"%1\")\n.arg(x));" << "return fail(error, tr(\"%1\")\n            .arg(x));";
    QTest::newRow("return type above") << "cpp" << "A::Side\n    A::side(int s)\n{\n}\ntemplate <typename T>\n  T f();"
        << "A::Side\nA::side(int s)\n{\n}\ntemplate <typename T>\nT f();";
    QTest::newRow("member template") << "cpp" << "class A {\ntemplate <typename T>\n        T f(T t,\nint n);\n};"
        << "class A {\n    template <typename T>\n    T f(T t,\n        int n);\n};";
    QTest::newRow("return") << "cpp" << "return a &&\nb;" << "return a &&\n       b;";
    QTest::newRow("ternary") << "cpp" << "return on ? one\n: two;" << "return on ? one\n          : two;";
    QTest::newRow("ternary chain") << "cpp" << "c = a ? x :\nb ? y\n: z;" << "c = a ? x :\n    b ? y\n      : z;";
    QTest::newRow("stream") << "cpp" << "list << a << b\n<< c;\nf(QStringList() << x\n<< y);"
        << "list << a << b\n     << c;\nf(QStringList() << x\n                << y);";
    QTest::newRow("argument continued") << "cpp" << "f(at, A |\nB);\ng(a,\nb + c +\nd);"
        << "f(at, A |\n      B);\ng(a,\n  b + c +\n  d);";
    QTest::newRow("template arguments") << "cpp" << "f(QMap<A, B> m,\nx);\nfor (QMap<A, B>::iterator i = m.begin();\ni != m.end(); i++) {\n}"
        << "f(QMap<A, B> m,\n  x);\nfor (QMap<A, B>::iterator i = m.begin();\n     i != m.end(); i++) {\n}";
    QTest::newRow("macro") << "cpp" << "class A {\n    Q_OBJECT\n    public:\nA();\n};\nQ_DECLARE_METATYPE(A)\nint b;"
        << "class A {\n    Q_OBJECT\npublic:\n    A();\n};\nQ_DECLARE_METATYPE(A)\nint b;";
    QTest::newRow("raw string") << "cpp" << "{\nauto r = R\"x(a \" ( { b)x\";\nfoo();\n}"
        << "{\n    auto r = R\"x(a \" ( { b)x\";\n    foo();\n}";
    QTest::newRow("raw string lines") << "cpp" << "{\nauto r = R\"(one {\n  two)\";\nfoo();\n}"
        << "{\n    auto r = R\"(one {\n  two)\";\n    foo();\n}";
    QTest::newRow("verbatim string") << "csharp" << "{\nvar p = @\"c:\\dir\\\";\nfoo();\n}"
        << "{\n    var p = @\"c:\\dir\\\";\n    foo();\n}";
    QTest::newRow("initializers") << "cpp" << "A::A():\nb(1),\nc(2)\n{\n}" << "A::A():\n    b(1),\n    c(2)\n{\n}";
    QTest::newRow("aligned call") << "cpp" << "foo(a,\nb,\n        c);" << "foo(a,\n    b,\n    c);";
    QTest::newRow("condition") << "cpp" << "if (a &&\nb) {\ncall(x,\ny);\n}"
        << "if (a &&\n    b) {\n    call(x,\n         y);\n}";
    QTest::newRow("opener ends") << "cpp" << "foo(\nx, y\n);" << "foo(\n    x, y\n);";
    QTest::newRow("closer aligned") << "cpp" << "foo(a,\nb\n);" << "foo(a,\n    b\n   );";
    QTest::newRow("list") << "cpp" << "int v[] = {\n1,\n2\n};\nenum E {\nA,\nB\n};"
        << "int v[] = {\n    1,\n    2\n};\nenum E {\n    A,\n    B\n};";
    QTest::newRow("lambda") << "cpp" << "connect(a, b, [this]() {\nfoo();\n});"
        << "connect(a, b, [this]() {\n    foo();\n});";
    QTest::newRow("preprocessor") << "cpp" << "void f() {\n    #ifdef X\nfoo();\n  #endif\n}"
        << "void f() {\n#ifdef X\n    foo();\n#endif\n}";
    QTest::newRow("continued directive") << "cpp" << "#define M(a) \\\n        (a)\nint b;" << "#define M(a) \\\n        (a)\nint b;";
    QTest::newRow("block comment") << "cpp" << "{\n/* one\n      two */\nx();\n}" << "{\n    /* one\n      two */\n    x();\n}";
    QTest::newRow("strings and chars") << "cpp" << "{\ns = \"{(\";\nc = '{';\n// {\nx();\n}"
        << "{\n    s = \"{(\";\n    c = '{';\n    // {\n    x();\n}";
    QTest::newRow("comment under a comment") << "cpp" << "{\n    x(); // one\n         // two\n// three\n}"
        << "{\n    x(); // one\n         // two\n    // three\n}";
    QTest::newRow("blank lines emptied") << "cpp" << "{\n   \nx();\n}" << "{\n\n    x();\n}";
    QTest::newRow("json") << "json" << "{\n\"a\": 1,\n\"b\": [1,\n2],\n\"c\": {\n\"d\": null\n}\n}"
        << "{\n    \"a\": 1,\n    \"b\": [1,\n          2],\n    \"c\": {\n        \"d\": null\n    }\n}";
    QTest::newRow("python block") << "python" << "def f(a):\nif a:\nreturn 1\n      x = 2"
        << "def f(a):\n    if a:\n        return 1\n    x = 2";
    QTest::newRow("python dedenters") << "python" << "if a:\nx()\n  elif b:\ny()\n   else:\nz()"
        << "if a:\n    x()\nelif b:\n    y()\nelse:\n    z()";
    QTest::newRow("python try") << "python" << "try:\npass\n  except E:\nx()\n finally:\ny()"
        << "try:\n    pass\nexcept E:\n    x()\nfinally:\n    y()";
    QTest::newRow("python brackets") << "python" << "x = [1,\n2]\ny = (\n3\n)\nz = 1"
        << "x = [1,\n     2]\ny = (\n    3\n)\nz = 1";
    QTest::newRow("python backslash") << "python" << "if a:\nz = 1 + \\\n2\n      w = 3" << "if a:\n    z = 1 + \\\n        2\n    w = 3";
    QTest::newRow("python docstring") << "python" << "def f():\n\"\"\"Doc\n   kept\"\"\"\n      return 1"
        << "def f():\n    \"\"\"Doc\n   kept\"\"\"\n    return 1";
    QTest::newRow("python blocks kept") << "python" << "class A:\n    def f(self):\n        x = 1\n    def g(self):\n          y = 2\n  z = 3"
        << "class A:\n    def f(self):\n        x = 1\n    def g(self):\n        y = 2\n    z = 3";
    QTest::newRow("python outer else") << "python" << "if a:\n    if b:\n        x\nelse:\n    y" << "if a:\n    if b:\n        x\nelse:\n    y";
    QTest::newRow("python delimiter") << "python" << "check(a, b and\nc, d)" << "check(a, b and\n      c, d)";
    QTest::newRow("python keyword value") << "python" << "add(x, help='one '\n'two')" << "add(x, help='one '\n            'two')";
    QTest::newRow("python header backslash") << "python" << "if a and \\\nb:\nx = 1" << "if a and \\\n        b:\n    x = 1";
    QTest::newRow("python header bracket") << "python" << "for a in (\n1, 2):\nx = a\n    y = (\n3)"
        << "for a in (\n        1, 2):\n    x = a\n    y = (\n        3)";
    QTest::newRow("python comment") << "python" << "if a:\n# note\nx = 1" << "if a:\n    # note\n    x = 1";
}

void TestIndent::test_reindent()
{
    QFETCH(QString, mode);
    QFETCH(QString, text);
    QFETCH(QString, result);
    int lines = text.count('\n') + 1;
    TextFillEdit edit = textReindent(text, 0, lines - 1, rulesOf(mode), INDENT_WIDTH_DEFAULT, false, 0, 0);
    QString now = edit.changed ? text.left(edit.from) + edit.text + text.mid(edit.to) : text;
    QCOMPARE(now, result);
    // the result stays as it is
    QVERIFY(!textReindent(result, 0, lines - 1, rulesOf(mode), INDENT_WIDTH_DEFAULT, false, 0, 0).changed);
}

// EDIT-INDENT-1: the Python levels of a line, the column first
void TestIndent::test_levels()
{
    QString text = "def f():\n    if a:\n        x = 1\n        y";
    QCOMPARE(textIndentLevels(text, 3, rulesOf("python"), 4), QVector<int>({ 8, 4, 0 }));
    // the body of a block has its column alone; a dedenter the openers it may close
    QCOMPARE(textIndentLevels(text, 1, rulesOf("python"), 4), QVector<int>({ 4 }));
    QCOMPARE(textIndentLevels("if a:\n    if b:\n        x\n        else:", 3, rulesOf("python"), 4),
             QVector<int>({ 4, 0 }));
    QCOMPARE(textIndentLevels("{\nx", 1, rulesOf("cpp"), 4), QVector<int>({ 4 }));
    // a line in a string has no column
    QCOMPARE(textIndentColumn("s = \"\"\"a\n  b", 1, rulesOf("python"), 4), -1);
    QCOMPARE(textIndentColumn("/* a\n  b", 1, rulesOf("cpp"), 4), -1);
}

// EDIT-INDENT-1: the Tab cycle of each style: the column, the smaller indents above, the edge
void TestIndent::test_cycle()
{
    QCOMPARE(textIndentCycle("void f() {\n    if (a) {\n        x();", 2, rulesOf("cpp"), 4),
             QVector<int>({ 8, 4, 0 }));
    QCOMPARE(textIndentCycle("{\n    \"a\": {\n        \"b\": 1", 2, rulesOf("json"), 4),
             QVector<int>({ 8, 4, 0 }));
    // the body of a Python block cycles too, unlike its Indent Region levels
    QString body = "def f():\n    if a:\n        y";
    QCOMPARE(textIndentCycle(body, 2, rulesOf("python"), 4), QVector<int>({ 8, 4, 0 }));
    QCOMPARE(textIndentLevels(body, 2, rulesOf("python"), 4), QVector<int>({ 8 }));
    // in a bracket: the aligned column, then the indents written above
    QCOMPARE(textIndentCycle("def f():\n    x = call(a,\n             b", 2, rulesOf("python"), 4),
             QVector<int>({ 13, 4, 0 }));
    // a dedenter: the openers it may follow
    QCOMPARE(textIndentCycle("if a:\n    if b:\n        x\n        else:", 3, rulesOf("python"), 4),
             QVector<int>({ 4, 0 }));
    // the indents as written, not the multiples of the width
    QCOMPARE(textIndentCycle("if (a) {\n  if (b) {\n    x();", 2, rulesOf("cpp"), 4),
             QVector<int>({ 6, 2, 0 }));
    // the comments, the strings and the preprocessor lines give no level
    QCOMPARE(textIndentCycle("{\n  // c\n#if X\n    x();", 3, rulesOf("cpp"), 4), QVector<int>({ 4, 0 }));
    QCOMPARE(textIndentCycle("int x;", 0, rulesOf("cpp"), 4), QVector<int>({ 0 }));
    QVERIFY(textIndentCycle("/* a\n  b", 1, rulesOf("cpp"), 4).isEmpty());
    QVERIFY(textIndentCycle("a\nb", 1, rulesOf(MODE_MARKDOWN), 4).isEmpty());
}

// EDIT-INDENT-10: the fenced blocks of a Markdown text, the parts of a language with rules
void TestIndent::test_blocks()
{
    QStringList lines = QString("a\n```cpp\nx\n```\n   ~~~ py\ny\n").split('\n');
    QVector<MarkdownFencedBlock> blocks = markdownFencedBlocks(lines);
    QCOMPARE(blocks.size(), 2);
    QCOMPARE(blocks[0].open, 1);
    QCOMPARE(blocks[0].close, 3);
    QCOMPARE(blocks[0].indent, 0);
    QCOMPARE(blocks[0].tag, QString("cpp"));
    // unclosed: to the end; the indent of the fence
    QCOMPARE(blocks[1].open, 4);
    QCOMPARE(blocks[1].close, lines.size());
    QCOMPARE(blocks[1].indent, 3);
    QCOMPARE(blocks[1].tag, QString("py"));
    // read up to a line: a block open there runs on
    QCOMPARE(markdownFencedBlocks(lines, 2).size(), 1);
    QCOMPARE(markdownFencedBlocks(lines, 2)[0].close, lines.size());
    // a fence with a tag closes nothing, a shorter one or of another character neither
    blocks = markdownFencedBlocks(QString("````cpp\n```js\n```\n~~~~\n````").split('\n'));
    QCOMPARE(blocks.size(), 1);
    QCOMPARE(blocks[0].close, 4);
    // four spaces in or in a quote is no fence
    QVERIFY(markdownFencedBlocks(QString("    ```cpp\n> ```cpp").split('\n')).isEmpty());

    QString text = "```cpp\nx\n```\n```bash\ny\n```\n```\nz\n```\n```cpp\n```\n  ```json\n  [";
    QVector<TextIndentPart> parts = textIndentParts(text);
    QCOMPARE(parts.size(), 2);
    QCOMPARE(parts[0].first, 1);
    QCOMPARE(parts[0].last, 1);
    QCOMPARE(parts[0].rules.style, textIndentBraces);
    QCOMPARE(parts[0].rules.codeStart, 7);
    QCOMPARE(parts[0].rules.margin, 0);
    QCOMPARE(parts[1].first, 12);
    QCOMPARE(parts[1].rules.style, textIndentBrackets);
    QCOMPARE(parts[1].rules.margin, 2);
    // a line takes the rules of its block, a fence and the prose those of Markdown
    TextIndentRules markdown = rulesOf(MODE_MARKDOWN);
    QVERIFY(markdown.blocks);
    QCOMPARE(textIndentRulesAt(text, 1, markdown).style, textIndentBraces);
    QCOMPARE(textIndentRulesAt(text, 0, markdown).style, textIndentRelative);
    QCOMPARE(textIndentRulesAt(text, 2, markdown).style, textIndentRelative);
    QCOMPARE(textIndentRulesAt(text, 4, markdown).style, textIndentRelative);
    QCOMPARE(textIndentRulesAt(text, 1, rulesOf("cpp")).codeStart, 0);
    // the left edge of a block in a list item
    QString item = "1. a\n   ```cpp\n   {\n   x();";
    TextIndentRules at = textIndentRulesAt(item, 3, markdown);
    QCOMPARE(textIndentColumn(item, 3, at, 4), 7);
    QCOMPARE(textIndentCycle(item, 3, at, 4), QVector<int>({ 7, 3 }));
    QCOMPARE(textIndentColumn(item, 2, at, 4), 3);
}

// EDIT-INDENT-4: spaces, or a tab per stop of 4 and spaces; a line rewritten in the form; one at
// its column in the form is no edit
void TestIndent::test_forms()
{
    QCOMPARE(textIndentString(6, false), QString(6, ' '));
    QCOMPARE(textIndentString(6, true), QString("\t  "));
    QCOMPARE(textIndentString(8, true), QString("\t\t"));
    QCOMPARE(textIndentRun(2, 8, true), QString("\t\t"));
    QCOMPARE(textIndentRun(5, 7, true), QString("  "));
    QCOMPARE(textIndentRun(5, 7, false), QString("  "));
    QCOMPARE(textNextStop(5, 4), 8);
    QCOMPARE(textPreviousStop(5, 4), 4);
    QCOMPARE(textPreviousStop(4, 4), 0);
    QCOMPARE(textPreviousStop(0, 4), 0);
    QCOMPARE(textLineIndent("\t  x"), 6);

    QString tabbed = "{\n\tx();\n}";
    TextFillEdit spaces = textReindent(tabbed, 0, 2, rulesOf("cpp"), 4, false, 0, 0);
    QVERIFY(spaces.changed);
    QCOMPARE(spaces.text, QString("    x();"));
    QVERIFY(!textReindent(tabbed, 0, 2, rulesOf("cpp"), 4, true, 0, 0).changed);
    TextFillEdit deep = textReindent("{\n{\n{\nx();", 0, 3, rulesOf("cpp"), 4, true, 0, 0);
    QCOMPARE(deep.text, QString("\t{\n\t\t{\n\t\t\tx();"));
    // the width of a level is its own, the stops stay 4
    TextFillEdit two = textReindent("{\n{\nx();", 0, 2, rulesOf("cpp"), 2, true, 0, 0);
    QCOMPARE(two.text, QString("  {\n\tx();"));

    // Convert Tabs to Spaces keeps the columns, inside the lines too
    TextFillEdit untab = textUntabify("a\tb\n\tc", 0, 6, 0, 0);
    QVERIFY(untab.changed);
    QCOMPARE(untab.text, QString("a   b\n    c"));
    QVERIFY(!textUntabify("a b", 0, 3, 0, 0).changed);
    // only the tabs of the range
    QCOMPARE(textUntabify("\ta\tb", 2, 3, 0, 0).text, QString("\ta   b"));
    // the cursor after a tab stays after it
    QCOMPARE(textUntabify("\tx", 0, 2, 1, 1).cursor, 4);
}

// EDIT-INDENT-3: the indent points of the non-blank line above
void TestIndent::test_points()
{
    QCOMPARE(textIndentPoints("- a long item\n\n- b", 2), QVector<int>({ 0, 2, 4, 9 }));
    QCOMPARE(textIndentPoints("  aaa\tbb\nx", 1), QVector<int>({ 2, 8 }));
    QCOMPARE(textIndentPoints("x", 0), QVector<int>());
}

// EDIT-INDENT-1..3: the keys in a tab of each kind
void TestIndent::test_keys_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("keys");
    QTest::addColumn<QString>("result");
    QString m(CURSOR_MARK);
    QString r(KEY_RETURN);
    QString t(KEY_TAB);
    QString b(KEY_BACKTAB);

    QTest::newRow("return in a block") << "cpp" << "void f() {" + m << r << "void f() {\n    " + m;
    QTest::newRow("return before a closer") << "cpp" << "void f() {" + m + "}" << r << "void f() {\n" + m + "}";
    QTest::newRow("return trailing spaces") << "cpp" << "{\n    x();   " + m + "\n}" << r << "{\n    x();\n    " + m + "\n}";
    QTest::newRow("return blank line") << "cpp" << "{\n    " + m + "\n}" << r << "{\n\n    " + m + "\n}";
    QTest::newRow("return splits") << "cpp" << "foo(a, " + m + "  b);" << r << "foo(a,\n    " + m + "b);";
    QTest::newRow("return in comment") << "cpp" << "/* one\n   two" + m << r << "/* one\n   two\n   " + m;
    QTest::newRow("tab anywhere") << "cpp" << "{\nfo" + m + "o();\n}" << t << "{\n    fo" + m + "o();\n}";
    QTest::newRow("tab in whitespace") << "cpp" << "{\n " + m + " foo();\n}" << t << "{\n    " + m + "foo();\n}";
    QTest::newRow("tab tabs to spaces") << "cpp" << "{\n\t" + m + "foo();\n}" << t << "{\n    " + m + "foo();\n}";
    QTest::newRow("tab placed moves") << "cpp" << "{\n    fo" + m + "o();\n}" << t << "{\nfo" + m + "o();\n}";
    QTest::newRow("tab placed wraps") << "cpp" << "{\n    fo" + m + "o();\n}" << t + t << "{\n    fo" + m + "o();\n}";
    QTest::newRow("tab cycle") << "cpp" << "void f() {\n    if (a) {\n        " + m + "x();" << t + t
        << "void f() {\n    if (a) {\n" + m + "x();";
    QTest::newRow("tab misplaced first") << "cpp" << "void f() {\n    if (a) {\n  " + m + "x();" << t
        << "void f() {\n    if (a) {\n        " + m + "x();";
    QTest::newRow("tab top level stays") << "cpp" << "int " + m + "x;" << t << "int " + m + "x;";
    QTest::newRow("json cycle") << "json" << "{\n    \"a\": 1,\n    " + m + "\"b\"" << t << "{\n    \"a\": 1,\n" + m + "\"b\"";
    QTest::newRow("shift tab") << "cpp" << "{\n    fo" + m + "o();\n}" << b << "{\nfo" + m + "o();\n}";
    QTest::newRow("electric brace") << "cpp" << "{\n    x();\n    " + m << "}" << "{\n    x();\n}" + m;
    QTest::newRow("electric open brace") << "cpp" << "if (a)\n    " + m << "{" << "if (a)\n{" + m;
    QTest::newRow("electric label") << "cpp" << "switch (a) {\n    case 1" + m << ":" << "switch (a) {\ncase 1:" + m;
    QTest::newRow("electric directive") << "cpp" << "{\n    " + m << "#" << "{\n#" + m;
    QTest::newRow("no electric scope") << "cpp" << "{\n    a" + m << "::b" << "{\n    a::b" + m;
    QTest::newRow("typed function") << "cpp" << m << "void f() {" + r + "if (a) {" + r + "x();" + r + "}" + r + "}"
        << "void f() {\n    if (a) {\n        x();\n    }\n}" + m;
    QTest::newRow("python colon") << "python" << "if a:" + m << r << "if a:\n    " + m;
    QTest::newRow("python return") << "python" << "def f():\n    return 1" + m << r << "def f():\n    return 1\n" + m;
    QTest::newRow("python dedenter") << "python" << "if a:\n    x = 1\n    else" + m << ":"
        << "if a:\n    x = 1\nelse:" + m;
    QTest::newRow("python cycle") << "python" << "def f():\n    if a:\n        x = 1\n        " + m + "y"
        << t << "def f():\n    if a:\n        x = 1\n    " + m + "y";
    QTest::newRow("python cycle twice") << "python" << "def f():\n    if a:\n        x = 1\n        " + m + "y"
        << t + t << "def f():\n    if a:\n        x = 1\n" + m + "y";
    QTest::newRow("python cycle back") << "python" << "def f():\n    if a:\n        x = 1\n        " + m + "y"
        << t + t + t << "def f():\n    if a:\n        x = 1\n        " + m + "y";
    QTest::newRow("python body cycle") << "python" << "if a:\n    " + m + "x" << t << "if a:\n" + m + "x";
    QTest::newRow("python misplaced first") << "python" << "if a:\n  " + m + "x" << t + t << "if a:\n" + m + "x";
    QTest::newRow("json return") << "json" << "{" + m << r << "{\n    " + m;
    QTest::newRow("json closer") << "json" << "[\n    1,\n    " + m << "]" << "[\n    1,\n]" + m;
    QTest::newRow("markdown quote") << MODE_MARKDOWN << "> quoted" + m << r << "> quoted\n" + m;
    QTest::newRow("markdown hard break") << MODE_MARKDOWN << "two  " + m << r << "two  \n" + m;
    QTest::newRow("markdown blank") << MODE_MARKDOWN << "- a\n  " + m << r << "- a\n\n  " + m;
    QTest::newRow("markdown nest") << MODE_MARKDOWN << "- a\n" + m + "- b" << t << "- a\n  " + m + "- b";
    QTest::newRow("markdown unnest") << MODE_MARKDOWN << "- a\n  " + m + "- b" << b << "- a\n" + m + "- b";
    QTest::newRow("block return") << MODE_MARKDOWN << "```cpp\nvoid f() {" + m + "\n```" << r
        << "```cpp\nvoid f() {\n    " + m + "\n```";
    QTest::newRow("block tab") << MODE_MARKDOWN << "Text\n```c++17\nvoid f() {\n" + m + "x();\n}\n```" << t
        << "Text\n```c++17\nvoid f() {\n    " + m + "x();\n}\n```";
    QTest::newRow("block cycle") << MODE_MARKDOWN << "```cpp\nvoid f() {\n    " + m + "x();\n}\n```" << t
        << "```cpp\nvoid f() {\n" + m + "x();\n}\n```";
    QTest::newRow("block electric") << MODE_MARKDOWN << "```cpp\n{\n    x();\n    " + m + "\n```" << "}"
        << "```cpp\n{\n    x();\n}" + m + "\n```";
    QTest::newRow("block in item") << MODE_MARKDOWN << "1. Build it:\n   ```python\n   def f():" + m + "\n   ```" << r
        << "1. Build it:\n   ```python\n   def f():\n       " + m + "\n   ```";
    QTest::newRow("block in item edge") << MODE_MARKDOWN << "1. Build it:\n   ~~~py\n" + m + "def f():\n   ~~~" << t
        << "1. Build it:\n   ~~~py\n   " + m + "def f():\n   ~~~";
    QTest::newRow("block unclosed") << MODE_MARKDOWN << "```json\n{" + m << r << "```json\n{\n    " + m;
    QTest::newRow("block fence return") << MODE_MARKDOWN << "  ```cpp" + m + "\n  ```" << r << "  ```cpp\n  " + m + "\n  ```";
    QTest::newRow("block after close") << MODE_MARKDOWN << "```cpp\n{\n```\n" + m << r << "```cpp\n{\n```\n\n" + m;
    QTest::newRow("block untagged") << MODE_MARKDOWN << "```\n{" + m + "\n```" << r << "```\n{\n" + m + "\n```";
    QTest::newRow("block unknown") << MODE_MARKDOWN << "```bash\nf() {" + m + "\n```" << r << "```bash\nf() {\n" + m + "\n```";
    QTest::newRow("block quoted") << MODE_MARKDOWN << "> ```cpp\n> {" + m << r << "> ```cpp\n> {\n" + m;
    QTest::newRow("prose heading") << MODE_MARKDOWN << "```cpp\n{\n```\n    " + m << "#" << "```cpp\n{\n```\n    #" + m;
    QTest::newRow("prose colon") << MODE_MARKDOWN << "    case 1" + m << ":" << "    case 1:" + m;
    QTest::newRow("plain return") << MODE_TEXT << "  indented" + m << r << "  indented\n  " + m;
    QTest::newRow("plain hanging") << MODE_TEXT << "first" + m + "\n    second" << r << "first\n    " + m + "\n    second";
    QTest::newRow("plain align") << MODE_TEXT << "aaa bbb\nx" + m << t << "aaa bbb\nx   " + m;
    QTest::newRow("plain past points") << MODE_TEXT << "aaa\n    " + m + "b" << t << "aaa\n        " + m + "b";
    QTest::newRow("plain back") << MODE_TEXT << "aaa bbb\n      " + m + "c" << b << "aaa bbb\n    " + m + "c";
}

void TestIndent::test_keys()
{
    QFETCH(QString, mode);
    QFETCH(QString, text);
    QFETCH(QString, keys);
    QFETCH(QString, result);
    TextDocument doc(mode);
    int cursor = 0;
    doc.setText(unmarked(text, &cursor));
    placeCursor(doc, cursor);
    press(doc.editor(), keys);
    QCOMPARE(marked(doc), result);
}

// EDIT-INDENT-1/3: only spaces and tabs are inserted, the other characters as typed
void TestIndent::test_only_whitespace()
{
    const QString typed = "void f() {\nif (a) {\nx = \"{\";\n}\n/* c\n*/\n}\n";
    for (const QString& mode : QStringList({ "cpp", "python", "json", MODE_MARKDOWN, MODE_TEXT })) {
        TextDocument doc(mode);
        press(doc.editor(), QString(typed).replace('\n', KEY_RETURN));
        QString written = doc.text();
        written.remove(' ');
        written.remove('\t');
        QString expected = typed;
        expected.remove(' ');
        QCOMPARE(written, expected);
    }
}

// EDIT-INDENT-11: Return in the text of a Markdown list item starts the next one, on an empty
// item ends the list; no marker in a quote, a code block, a comment, a Plain text tab
void TestIndent::test_list_items_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("keys");
    QTest::addColumn<QString>("result");
    QString m(CURSOR_MARK);
    QString r(KEY_RETURN);
    QString md(MODE_MARKDOWN);

    QTest::newRow("bullet") << md << "- one" + m << r << "- one\n- " + m;
    QTest::newRow("star") << md << "* one" + m << r << "* one\n* " + m;
    QTest::newRow("plus") << md << "+ one" + m << r << "+ one\n+ " + m;
    QTest::newRow("number") << md << "3. three" + m << r << "3. three\n4. " + m;
    QTest::newRow("paren to ten") << md << "9) nine" + m << r << "9) nine\n10) " + m;
    QTest::newRow("spaces kept") << md << "-   wide" + m << r << "-   wide\n-   " + m;
    QTest::newRow("number spaces") << md << "1.  one" + m << r << "1.  one\n2.  " + m;
    QTest::newRow("code in item") << md << "-      code" + m << r << "-      code\n- " + m;
    QTest::newRow("task done") << md << "- [x] done" + m << r << "- [x] done\n- [ ] " + m;
    QTest::newRow("task open") << md << "* [ ] todo" + m << r << "* [ ] todo\n* [ ] " + m;
    QTest::newRow("typed") << md << m << "- a" + r + "b" + r << "- a\n- b\n- " + m;
    QTest::newRow("split") << md << "- t" + m + "wo" << r << "- t\n- " + m + "wo";
    QTest::newRow("wrapped") << md << "- long text\n  wrapped" + m << r << "- long text\n  wrapped\n- " + m;
    QTest::newRow("nested") << md << "- one\n  * nested" + m << r << "- one\n  * nested\n  * " + m;
    QTest::newRow("nested number") << md << "- a\n  1. b" + m << r << "- a\n  1. b\n  2. " + m;
    QTest::newRow("after a paragraph") << md << "Text\n- two" + m << r << "Text\n- two\n- " + m;
    QTest::newRow("empty ends") << md << "- one\n- " + m << r << "- one\n" + m;
    QTest::newRow("empty number ends") << md << "1. one\n2. " + m << r << "1. one\n" + m;
    QTest::newRow("empty task ends") << md << "- one\n- [ ] " + m << r << "- one\n" + m;
    QTest::newRow("empty nested ends") << md << "- one\n  - " + m << r << "- one\n" + m;
    QTest::newRow("twice ends") << md << "- one" + m << r + r << "- one\n" + m;
    QTest::newRow("before marker") << md << m + "- one" << r << "\n" + m + "- one";
    QTest::newRow("before nested marker") << md << "- a\n  " + m + "- b" << r << "- a\n\n  " + m + "- b";
    QTest::newRow("second paragraph") << md << "- one\n\n  more" + m << r << "- one\n\n  more\n  " + m;
    QTest::newRow("paragraph number") << md << "Text\n2. two" + m << r << "Text\n2. two\n" + m;
    QTest::newRow("setext underline") << md << "Title\n-" + m << r << "Title\n-\n" + m;
    QTest::newRow("thematic break") << md << "- - -" + m << r << "- - -\n" + m;
    QTest::newRow("quote") << md << "> - quoted" + m << r << "> - quoted\n" + m;
    QTest::newRow("fenced code") << md << "```\n- code" + m + "\n```" << r << "```\n- code\n" + m + "\n```";
    QTest::newRow("fenced empty item") << md << "```\n- " + m + "\n```" << r << "```\n- \n" + m + "\n```";
    QTest::newRow("indented code") << md << "Text\n\n    - code" + m << r << "Text\n\n    - code\n    " + m;
    QTest::newRow("comment") << md << "<!--\n- x" + m + "\n-->" << r << "<!--\n- x\n" + m + "\n-->";
    QTest::newRow("plain text") << QString(MODE_TEXT) << "- one" + m << r << "- one\n" + m;
}

void TestIndent::test_list_items()
{
    test_keys();
}

// the warnings of Qt while a key is handled
static QStringList* caughtWarnings = nullptr;
static void catchWarning(QtMsgType type, const QMessageLogContext&, const QString& message)
{
    if (type == QtWarningMsg && caughtWarnings) *caughtWarnings << message;
}

// EDIT-INDENT-11, EDIT-MD-21: with Fill as you type the item Return leaves is filled, the new
// item after it; an ended list fills nothing, no position past the text looked at
void TestIndent::test_list_items_fill()
{
    SettingsManager& sm = SettingsManager::instance();
    const int width = 20;
    sm.setTextWidth(width);
    sm.setFillAsYouType(true);
    TextDocument doc(MODE_MARKDOWN);
    doc.setText("- aaa bbb ccc ddd eee fff");
    placeCursor(doc, doc.text().length());
    QTest::keyClick(doc.editor(), Qt::Key_Return);
    QCOMPARE(doc.text(), QString("- aaa bbb ccc ddd\n  eee fff\n- "));
    // the paragraph above past the width stays as it is
    const QString paragraph = "Words that go past the width\n\n";
    doc.setText(paragraph + "- ");
    placeCursor(doc, doc.text().length());
    QStringList warnings;
    caughtWarnings = &warnings;
    QtMessageHandler previous = qInstallMessageHandler(catchWarning);
    QTest::keyClick(doc.editor(), Qt::Key_Return);
    qInstallMessageHandler(previous);
    caughtWarnings = nullptr;
    QCOMPARE(doc.text(), paragraph);
    QCOMPARE(warnings, QStringList());
    sm.setTextWidth(TEXT_WIDTH_DEFAULT);
    sm.setFillAsYouType(false);
}

// EDIT-INDENT-2/4: one step each, Undo puts the text and the cursor back; no step for no edit
void TestIndent::test_undo()
{
    TextDocument doc("cpp");
    doc.setText("{\nfoo();\n}");
    placeCursor(doc, 4);
    int steps = doc.undoStack()->count();
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("{\n    foo();\n}"));
    QCOMPARE(doc.undoStack()->count(), steps + 1);
    QCOMPARE(doc.undoStack()->undoText(), QString("indent"));
    // a line at its column goes on to the next level, a step of its own
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("{\nfoo();\n}"));
    QCOMPARE(doc.undoStack()->count(), steps + 2);
    doc.undoStack()->undo();
    QCOMPARE(doc.text(), QString("{\n    foo();\n}"));
    doc.undoStack()->undo();
    QCOMPARE(doc.text(), QString("{\nfoo();\n}"));
    QCOMPARE(doc.editor()->textCursor().position(), 4);
    // a line of one level is no step
    TextDocument top("cpp");
    top.setText("int x;");
    int none = top.undoStack()->count();
    QTest::keyClick(top.editor(), Qt::Key_Tab);
    QCOMPARE(top.text(), QString("int x;"));
    QCOMPARE(top.undoStack()->count(), none);

    // nothing to move left: no step, the redo stays
    QTest::keyClick(doc.editor(), Qt::Key_Backtab, Qt::ShiftModifier);
    QVERIFY(doc.undoStack()->canRedo());

    // Return and its indent are one step
    TextDocument ret("cpp");
    ret.setText("{");
    placeCursor(ret, 1);
    int before = ret.undoStack()->count();
    QTest::keyClick(ret.editor(), Qt::Key_Return);
    QCOMPARE(ret.text(), QString("{\n    "));
    QCOMPARE(ret.undoStack()->count(), before + 1);
    ret.undoStack()->undo();
    QCOMPARE(ret.text(), QString("{"));
    QCOMPARE(ret.editor()->textCursor().position(), 1);

    // an electric re-indent goes with its character
    TextDocument brace("cpp");
    brace.setText("{\n    x();\n    ");
    placeCursor(brace, brace.text().length());
    QTest::keyClicks(brace.editor(), "}");
    QCOMPARE(brace.text(), QString("{\n    x();\n}"));
    brace.undoStack()->undo();
    QCOMPARE(brace.text(), QString("{\n    x();\n    "));
}

// EDIT-INDENT-4: nothing is indented in a read-only text
void TestIndent::test_read_only()
{
    TextDocument doc("cpp");
    doc.setText("{\nfoo();\n}");
    doc.setReadOnlyFlag(true);
    placeCursor(doc, 4);
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QTest::keyClick(doc.editor(), Qt::Key_Return);
    QCOMPARE(doc.text(), QString("{\nfoo();\n}"));
    QVERIFY(!doc.canIndent());
    QVERIFY(!doc.canUntabify());
    QVERIFY(!doc.indentText(false));
}

// EDIT-INDENT-7: with the switch off Return breaks plainly, nothing is electric, Tab inserts
// the whitespace to the next stop, Shift+Tab stays
void TestIndent::test_switch_off()
{
    SettingsManager& sm = SettingsManager::instance();
    // EDIT-INDENT-11: a new item is one undo step, the cursor back at its place
    TextDocument list(MODE_MARKDOWN);
    list.setText("- one");
    placeCursor(list, 5);
    QTest::keyClick(list.editor(), Qt::Key_Return);
    QCOMPARE(list.text(), QString("- one\n- "));
    list.undoStack()->undo();
    QCOMPARE(list.text(), QString("- one"));
    QCOMPARE(list.editor()->textCursor().position(), 5);
    sm.setAutoIndent(false);
    // off: a plain break, no marker
    QTest::keyClick(list.editor(), Qt::Key_Return);
    QCOMPARE(list.text(), QString("- one\n"));
    TextDocument doc("cpp");
    doc.setText("{");
    placeCursor(doc, 1);
    QTest::keyClick(doc.editor(), Qt::Key_Return);
    QCOMPARE(doc.text(), QString("{\n"));
    QTest::keyClicks(doc.editor(), "ab");
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("{\nab  "));
    sm.setIndentTabs(true);
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("{\nab  \t"));
    QTest::keyClicks(doc.editor(), "}");
    QCOMPARE(doc.text(), QString("{\nab  \t}"));
    sm.setIndentTabs(false);
    doc.setText("        x");
    placeCursor(doc, 9);
    QTest::keyClick(doc.editor(), Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(doc.text(), QString("    x"));
    // Indent Region stays
    QVERIFY(doc.canIndent());
    doc.setText("{\nx;\n}");
    QVERIFY(doc.indentText(false));
    QCOMPARE(doc.text(), QString("{\n    x;\n}"));
}

// EDIT-INDENT-6/9: Indent Region and Convert Tabs to Spaces of a text tab: the selection, the
// whole text, the lines; one named step; the modes
void TestIndent::test_document()
{
    TextDocument doc("cpp");
    doc.setText("{\nx();\ny();\nz();\n}");
    QVERIFY(doc.canIndent());
    QTextCursor cursor = doc.editor()->textCursor();
    cursor.setPosition(2);
    cursor.setPosition(8, QTextCursor::KeepAnchor);
    doc.editor()->setTextCursor(cursor);
    QVERIFY(doc.indentText(false));
    QCOMPARE(doc.text(), QString("{\n    x();\n    y();\nz();\n}"));
    QCOMPARE(doc.undoStack()->undoText(), QString("indent region"));
    // the selection kept at its characters
    QCOMPARE(doc.editor()->textCursor().anchor(), 2);
    QCOMPARE(doc.editor()->textCursor().position(), 16);
    QVERIFY(doc.indentLines(4, 4, false));
    QCOMPARE(doc.text(), QString("{\n    x();\n    y();\n    z();\n}"));
    QVERIFY(!doc.indentLines(4, 9, false));
    // a Tab with a selection re-indents its lines
    doc.setText("{\nx();\ny();\n}");
    cursor = doc.editor()->textCursor();
    cursor.setPosition(2);
    cursor.setPosition(9, QTextCursor::KeepAnchor);
    doc.editor()->setTextCursor(cursor);
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("{\n    x();\n    y();\n}"));

    TextDocument plain(MODE_TEXT);
    QVERIFY(!plain.canIndent());
    QVERIFY(plain.canUntabify());
    QVERIFY(!plain.indentText(false));
    TextDocument tabs(MODE_MARKDOWN);
    QVERIFY(tabs.canIndent());
    QVERIFY(tabs.canUntabify());
    tabs.setText("a\tb\n\tc");
    QVERIFY(tabs.indentText(true));
    QCOMPARE(tabs.text(), QString("a   b\n    c"));
    QCOMPARE(tabs.undoStack()->undoText(), QString("convert tabs"));
    tabs.setText("\ta\n\tb");
    QVERIFY(tabs.indentLines(2, 2, true));
    QCOMPARE(tabs.text(), QString("\ta\n    b"));
    // a Markdown selection shifts by a width
    tabs.setText("a\nb");
    cursor = tabs.editor()->textCursor();
    cursor.setPosition(0);
    cursor.setPosition(3, QTextCursor::KeepAnchor);
    tabs.editor()->setTextCursor(cursor);
    QTest::keyClick(tabs.editor(), Qt::Key_Tab);
    QCOMPARE(tabs.text(), QString("    a\n    b"));
    QTest::keyClick(tabs.editor(), Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(tabs.text(), QString("a\nb"));
}

// EDIT-INDENT-6/10: Indent Region of a Markdown tab: its code blocks by their languages, the
// rest kept, one step, the cursor at its character
void TestIndent::test_markdown_region()
{
    const QString prose = "Some (text\n\twith {a tab\n";
    const QString cpp = "```cpp\nvoid f() {\nx();\n}\n```\n";
    const QString py = "1. Item\n   ```python\n   def f():\n   return 1\n   ```\n";
    const QString other = "```\n  odd {\n```\n~~~bash\nf() {\nx\n~~~\n";
    TextDocument doc(MODE_MARKDOWN);
    doc.setText(prose + cpp + py + other);
    // the cursor on x of x();
    placeCursor(doc, prose.length() + QString("```cpp\nvoid f() {\n").length());
    int steps = doc.undoStack()->count();
    QVERIFY(doc.indentText(false));
    const QString cppDone = "```cpp\nvoid f() {\n    x();\n}\n```\n";
    const QString pyDone = "1. Item\n   ```python\n   def f():\n       return 1\n   ```\n";
    QCOMPARE(doc.text(), prose + cppDone + pyDone + other);
    QCOMPARE(doc.undoStack()->count(), steps + 1);
    QCOMPARE(doc.undoStack()->undoText(), QString("indent region"));
    QCOMPARE(doc.editor()->textCursor().position(), prose.length() + QString("```cpp\nvoid f() {\n    ").length());
    // all in place: no step
    QVERIFY(doc.indentText(false));
    QCOMPARE(doc.undoStack()->count(), steps + 1);
    doc.undoStack()->undo();
    QCOMPARE(doc.text(), prose + cpp + py + other);

    // the lines of the selection only, from 1
    QVERIFY(doc.indentLines(1, 10, false));
    QCOMPARE(doc.text(), prose + cppDone + py + other);
    QVERIFY(!doc.indentLines(1, 99, false));
    // a text without blocks stays
    doc.setText(prose);
    QVERIFY(doc.indentText(false));
    QCOMPARE(doc.text(), prose);

    // a Tab over a block and the prose moves the lines as Markdown; within the block as C++
    doc.setText("a\n```cpp\n{\nx;\n```");
    QTextCursor cursor = doc.editor()->textCursor();
    cursor.setPosition(0);
    cursor.setPosition(doc.text().length(), QTextCursor::KeepAnchor);
    doc.editor()->setTextCursor(cursor);
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("    a\n    ```cpp\n    {\n    x;\n    ```"));
    doc.setText("a\n```cpp\n{\nx;\n```");
    cursor.setPosition(QString("a\n```cpp\n").length());
    cursor.setPosition(QString("a\n```cpp\n{\nx;").length(), QTextCursor::KeepAnchor);
    doc.editor()->setTextCursor(cursor);
    QTest::keyClick(doc.editor(), Qt::Key_Tab);
    QCOMPARE(doc.text(), QString("a\n```cpp\n{\n    x;\n```"));
}

// EDIT-INDENT-8: the code dialogs indent by the document language, the header no code; the
// other dialogs do not
void TestIndent::test_dialogs()
{
    const CodeLanguage* cpp = CodeStyle::instance().findId("cpp");
    StateActionDialog entry("entry", cpp);
    QPlainTextEdit* edit = entry.findChild<QPlainTextEdit*>();
    QVERIFY(edit);
    edit->setPlainText("entry/");
    edit->moveCursor(QTextCursor::End);
    QTest::keyClick(edit, Qt::Key_Return);
    QTest::keyClicks(edit, "if (a) {");
    QTest::keyClick(edit, Qt::Key_Return);
    QTest::keyClicks(edit, "x();");
    QTest::keyClick(edit, Qt::Key_Return);
    QTest::keyClicks(edit, "}");
    QCOMPARE(edit->toPlainText(), QString("entry/\nif (a) {\n    x();\n}"));
    // the header stays
    edit->moveCursor(QTextCursor::Start);
    QTest::keyClick(edit, Qt::Key_Tab);
    QCOMPARE(edit->toPlainText(), QString("entry/\nif (a) {\n    x();\n}"));

    StateActionDialog transition(StateActionDialog::Mode::Transition, cpp);
    edit = transition.findChild<QPlainTextEdit*>();
    edit->setPlainText("TICK [a > 1] / foo(a,");
    edit->moveCursor(QTextCursor::End);
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(edit->toPlainText(), QString("TICK [a > 1] / foo(a,\n                   "));

    const CodeLanguage* python = CodeStyle::instance().findId("python");
    MultilineTextDialog formal("Edit text", "Body", "if a:", codeRoleFormalComment, python);
    edit = formal.findChild<QPlainTextEdit*>();
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(edit->toPlainText(), QString("if a:\n    "));

    MultilineTextDialog informal("Edit text", "Body", "- item", codeRoleMarkup, nullptr, nullptr,
                                 codeMarkupMarkdown, autoreplaceMarkdown);
    edit = informal.findChild<QPlainTextEdit*>();
    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(edit->toPlainText(), QString("- item\n"));
}

// EDIT-INDENT-6/7: the Edit entries, the key of Indent Region, the enabling per tab, Indent
// Automatically the setting both ways
void TestIndent::test_actions()
{
    SettingsManager& sm = SettingsManager::instance();
    CyberiadaSMEditorWindow window;
    QList<QAction*> edit = window.menuEdit->actions();
    QVERIFY(edit.indexOf(window.actionFillAsYouType) < edit.indexOf(window.actionIndentRegion));
    QVERIFY(edit.indexOf(window.actionIndentRegion) < edit.indexOf(window.actionUntabify));
    QVERIFY(edit.indexOf(window.actionUntabify) < edit.indexOf(window.actionAutoIndent));
    QVERIFY(edit.indexOf(window.actionAutoIndent) < edit.indexOf(window.actionInsertImage));
    QCOMPARE(window.actionIndentRegion->shortcuts(), QList<QKeySequence>() << QKeySequence("Ctrl+Alt+\\"));
    QVERIFY(window.actionAutoIndent->isCheckable() && window.actionAutoIndent->isChecked());
    QVERIFY(!window.actionIndentRegion->isEnabled());
    QVERIFY(!window.actionUntabify->isEnabled());
    QVERIFY(!window.actionAutoIndent->isEnabled());

    QVERIFY(window.openFile("texts/blink.cpp"));
    QVERIFY(window.actionIndentRegion->isEnabled());
    QVERIFY(window.actionUntabify->isEnabled());
    QVERIFY(window.actionAutoIndent->isEnabled());
    window.actionReadOnly->trigger();
    QVERIFY(!window.actionIndentRegion->isEnabled());
    QVERIFY(!window.actionUntabify->isEnabled());
    window.actionReadOnly->trigger();
    TextDocument* text = window.currentText();
    QString before = text->text();
    text->setText("{\nx;\n}");
    window.actionIndentRegion->trigger();
    QCOMPARE(text->text(), QString("{\n    x;\n}"));
    text->setText("\tx;");
    window.actionUntabify->trigger();
    QCOMPARE(text->text(), QString("    x;"));
    Q_UNUSED(before);

    // a Markdown tab re-indents its code blocks; Plain text has no column
    window.setCurrentDocument(window.newTextDocument(MODE_MARKDOWN));
    QVERIFY(window.actionIndentRegion->isEnabled());
    QVERIFY(window.actionUntabify->isEnabled());
    window.currentText()->setText("```cpp\n{\nx;\n}\n```");
    window.actionIndentRegion->trigger();
    QCOMPARE(window.currentText()->text(), QString("```cpp\n{\n    x;\n}\n```"));
    window.setCurrentDocument(window.newTextDocument(MODE_TEXT));
    QVERIFY(!window.actionIndentRegion->isEnabled());
    QVERIFY(window.actionUntabify->isEnabled());

    window.actionAutoIndent->trigger();
    QVERIFY(!sm.getAutoIndent());
    sm.setAutoIndent(true);
    QVERIFY(window.actionAutoIndent->isChecked());
}

// EDIT-INDENT-7: the row of the Text editors page, its range, Apply storing it, Reset
void TestIndent::test_preferences()
{
    SettingsManager& sm = SettingsManager::instance();
    PreferencesDialog dialog;
    TextSchemePanel* panel = dialog.textSchemePanel();
    QSpinBox* width = panel->findChild<QSpinBox*>("textEditorIndentWidth");
    QComboBox* with = panel->findChild<QComboBox*>("textEditorIndentWith");
    QCheckBox* automatic = panel->findChild<QCheckBox*>("textEditorAutoIndent");
    QVERIFY(width && with && automatic);
    QCOMPARE(width, panel->indentWidthBox());
    QCOMPARE(with, panel->indentWithBox());
    QCOMPARE(automatic, panel->autoIndentBox());
    QCOMPARE(width->minimum(), INDENT_WIDTH_MIN);
    QCOMPARE(width->maximum(), INDENT_WIDTH_MAX);
    QCOMPARE(width->value(), INDENT_WIDTH_DEFAULT);
    QCOMPARE(with->currentData().toBool(), false);
    QVERIFY(automatic->isChecked());
    width->setValue(2);
    with->setCurrentIndex(with->findData(true));
    automatic->setChecked(false);
    dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply)->click();
    QCOMPARE(sm.getIndentWidth(), 2);
    QVERIFY(sm.getIndentTabs());
    QVERIFY(!sm.getAutoIndent());
    QSettings stored;
    QCOMPARE(stored.value("editor/indentWidth").toInt(), 2);
    QCOMPARE(stored.value("editor/indentWith").toString(), QString(EDITOR_INDENT_TABS));
    QVERIFY(!stored.value("editor/autoIndent").toBool());
    dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Reset)->click();
    QCOMPARE(sm.getIndentWidth(), INDENT_WIDTH_DEFAULT);
    QVERIFY(!sm.getIndentTabs());
    QVERIFY(sm.getAutoIndent());
    QCOMPARE(width->value(), INDENT_WIDTH_DEFAULT);
    QVERIFY(automatic->isChecked());
    sm.setIndentWidth(INDENT_WIDTH_MAX * 2);
    QCOMPARE(sm.getIndentWidth(), INDENT_WIDTH_MAX);
}

#include "l4_runner.h"
L4_TEST_MAIN("indent", TestIndent)

#include "l4-indent.moc"
