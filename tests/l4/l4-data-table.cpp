/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * L4: the table of a data description and its JSON, two tabs of one document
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

#include <functional>

#include <QtTest>
#include <QClipboard>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QUndoStack>

#include "code_editor.h"
#include "cyberiadasm_editor_document.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_model.h"
#include "data_context.h"
#include "data_description.h"
#include "data_document.h"
#include "data_properties_view.h"
#include "data_stores_model.h"
#include "data_table_model.h"
#include "data_view.h"
#include "element_library.h"
#include "markdown_view.h"
#include "platform_catalog.h"
#include "plugin_dock.h"
#include "project_view.h"
#include "smeditor_window.h"
#include "text_document.h"

static const char* const SYNC = "projects/sync/";
static const QSize WINDOW_SIZE(1400, 900);
// the marks of the project come after a pause in the edits
static const int MARK_TIMEOUT_MS = 10000;
// of the Diagnostics
static const int RULE_COLUMN = 1;

typedef DataTableModel Table;

class TestDataTable: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_open();
	void test_open_link();
	void test_open_everywhere();
	void test_same_place();
	void test_one_document();
	void test_close();
	void test_read_only();
	void test_invalid_text();
	void test_keys();
	void test_refusal();
	void test_tab();
	void test_lists();
	void test_new_rows();
	void test_remove();
	void test_copy();
	void test_programs();
	void test_names();
	void test_findings();
	void test_properties();
	void test_stores();
	void test_actions();
	void test_disk();
	void test_look();

private:
	// a copy of the project, its data.json open as a table of a shown window
	struct Opened {
		QString                 folder;
		CyberiadaSMEditorWindow window;
		DataDocument*           table = nullptr;
	};
	QString makeProject(const QString& name);
	bool open(Opened& o, const QString& name);
	static QModelIndex quantity(const DataDocument* table, const QString& id, int column = Table::columnId);
	static QModelIndex code(const DataDocument* table, const QString& quantity, const QString& name, int column = Table::columnId);
	static QString cell(const QModelIndex& index) { return index.data().toString(); }
	static QAction* action(Opened& o, const char* name) { return o.window.findChild<QAction*>(name); }
	static bool write(const QString& file, const QString& text);
	static QString read(const QString& file);
	// the open editor of the cell, types the text over its own
	static void type(DataDocument* table, const QString& text);
	// the windows over the main one, modal ones, closed; none is expected
	static int dialogs;

	QTemporaryDir home;
};

int TestDataTable::dialogs = 0;

void TestDataTable::initTestCase()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
	QTimer* watch = new QTimer(this);
	connect(watch, &QTimer::timeout, this, []() {
		if (QWidget* modal = QApplication::activeModalWidget()) {
			qWarning() << "a dialog:" << modal->windowTitle();
			dialogs++;
			modal->close();
		}
	});
	watch->start(200);
}

void TestDataTable::init()
{
	dialogs = 0;
	// as in the window: the prompts are asked, and none is expected
	qApp->setProperty("batchMode", false);
}

QString TestDataTable::makeProject(const QString& name)
{
	QDir folder(home.path());
	if (!folder.mkdir(name)) return QString();
	const QDir target(folder.filePath(name));
	for (const QFileInfo& file: QDir(SYNC).entryInfoList(QDir::Files)) {
		QFile::copy(file.filePath(), target.filePath(file.fileName()));
		QFile::setPermissions(target.filePath(file.fileName()), QFile::ReadOwner | QFile::WriteOwner);
	}
	return target.absolutePath();
}

bool TestDataTable::open(Opened& o, const QString& name)
{
	o.folder = makeProject(name);
	o.window.resize(WINDOW_SIZE);
	o.window.show();
	QString error;
	if (!o.window.openTable(o.folder + "/data.json", &error)) {
		qWarning() << error;
		return false;
	}
	o.table = o.window.currentData();
	o.window.activateWindow();
	if (o.table) o.table->view()->setFocus();
	return o.table && QTest::qWaitForWindowActive(&o.window);
}

QModelIndex TestDataTable::quantity(const DataDocument* table, const QString& id, int column)
{
	const QModelIndex row = table->table()->rowOf(Table::rowQuantity, id);
	return row.sibling(row.row(), column);
}

QModelIndex TestDataTable::code(const DataDocument* table, const QString& id, const QString& name, int column)
{
	const QModelIndex row = table->table()->rowOf(Table::rowCode, name, quantity(table, id));
	return row.sibling(row.row(), column);
}

bool TestDataTable::write(const QString& file, const QString& text)
{
	QFile f(file);
	return f.open(QIODevice::WriteOnly) && f.write(text.toUtf8()) >= 0;
}

QString TestDataTable::read(const QString& file)
{
	QFile f(file);
	return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

void TestDataTable::type(DataDocument* table, const QString& text)
{
	QLineEdit* line = qobject_cast<QLineEdit*>(table->view()->openEditor());
	QVERIFY(line);
	line->selectAll();
	QTest::keyClicks(line, text);
}

// EDIT-DATA-9: the dock and the menu open the table, the batch open the JSON; the other tab by the
// Document menu
void TestDataTable::test_open()
{
	Opened o;
	QVERIFY(open(o, "open"));
	QCOMPARE(o.window.documentCount(), 1);
	QCOMPARE(o.table->mode(), QString(MODE_DATA));
	QVERIFY(o.window.windowTitle().contains("data.json [table]"));
	QVERIFY(action(o, "actionOpenAsText")->isEnabled());
	QVERIFY(!action(o, "actionOpenAsTable")->isEnabled());

	// the text of the same file, not a second reading of it
	QString error;
	QVERIFY2(o.window.openFile(o.folder + "/data.json", &error), qPrintable(error));
	QCOMPARE(o.window.documentCount(), 2);
	QCOMPARE(o.window.currentText(), o.table->text());
	QVERIFY(action(o, "actionOpenAsTable")->isEnabled());
	QVERIFY(!action(o, "actionOpenAsText")->isEnabled());
	QVERIFY2(o.window.openTable(o.folder + "/data.json", &error), qPrintable(error));
	QCOMPARE(o.window.documentCount(), 2);
	QCOMPARE(o.window.currentData(), o.table);

	// Project > Data Description and the entry of the dock
	o.window.setCurrentDocument(o.table->text());
	o.window.updateProject();
	const QList<QTreeWidgetItem*> entry = o.window.projectView()->tree()->findItems("The values", Qt::MatchStartsWith | Qt::MatchRecursive);
	QCOMPARE(entry.size(), 1);
	emit o.window.projectView()->tree()->itemActivated(entry.first(), 0);
	QTRY_COMPARE(o.window.currentData(), o.table);

	// a JSON that is no data description has no table
	const QString other = o.folder + "/other.json";
	QVERIFY(write(other, "{\"a\": 1}\n"));
	QVERIFY(o.window.openTable(other, &error));
	QVERIFY(o.window.currentText());
	QVERIFY(!action(o, "actionOpenAsTable")->isEnabled());
	QVERIFY(!o.window.openAsTable(&error));
	QCOMPARE(dialogs, 0);
}

// EDIT-DATA-9, EDIT-MD-10: a link of a page opens the table, from its source and from the rendered
// page, at the quantity its anchor names
void TestDataTable::test_open_link()
{
	const QString folder = makeProject("link");
	QVERIFY(!folder.isEmpty());
	const QString page = folder + "/page.md", other = folder + "/other.json", broken = folder + "/broken.json";
	QVERIFY(write(page, "[the values](data.json), [the most](data.json#n_max)\n"));
	QVERIFY(write(other, "{\"a\": 1}\n"));
	QVERIFY(write(broken, "{\"format\": \"Cyberiada-Data-0.1\",\n"));
	CyberiadaSMEditorWindow window;
	QString error;
	QVERIFY2(window.openFile(page, &error), qPrintable(error));
	TextDocument* text = window.currentText();
	QVERIFY(text);

	text->openLink("data.json");
	QTRY_VERIFY(window.currentData());
	DataDocument* table = window.currentData();
	QCOMPARE(window.documentCount(), 2);

	// the open table comes forward, at the quantity
	window.setCurrentDocument(text);
	text->openLink("data.json#n_max");
	QTRY_COMPARE(window.currentData(), table);
	QCOMPARE(window.documentCount(), 2);
	QCOMPARE(table->view()->currentIndex().row(), quantity(table, "n_max").row());

	// a quantity it has not: the table only
	window.setCurrentDocument(text);
	text->openLink("data.json#nowhere");
	QTRY_COMPARE(window.currentData(), table);

	// the rendered page
	window.setCurrentDocument(text);
	text->setReadOnlyFlag(true);
	QVERIFY(text->showsRendered());
	MarkdownView* view = text->page()->findChild<MarkdownView*>();
	QVERIFY(view);
	emit view->anchorClicked(QUrl("data.json"));
	QTRY_COMPARE(window.currentData(), table);

	// another JSON and one that is not valid open as texts
	for (const QString& file : { other, broken }) {
		window.setCurrentDocument(text);
		text->openLink(QFileInfo(file).fileName());
		QTRY_VERIFY(window.currentText() && window.currentText()->filePath() == file);
		QVERIFY(!window.currentData());
	}
	QCOMPARE(dialogs, 0);
}

// EDIT-DATA-9: the command line, a listed file and a finding open the table alone, the findings of
// its error the text
void TestDataTable::test_open_everywhere()
{
	const QString folder = makeProject("everywhere");
	const QString file = folder + "/data.json", broken = folder + "/broken.json";
	QVERIFY(write(broken, "{\"format\": \"Cyberiada-Data-0.1\",\n"));
	CyberiadaSMEditorWindow window;
	QString error;
	QVERIFY2(window.openFiles(QStringList() << file, &error), qPrintable(error));
	DataDocument* table = window.currentData();
	QVERIFY(table);
	QCOMPARE(window.documentCount(), 1);

	// from its JSON too, which stays open
	QVERIFY(window.openAsText(&error));
	QCOMPARE(window.documentCount(), 2);
	window.slotFileActivated(file);
	QCOMPARE(window.currentData(), table);
	QCOMPARE(window.documentCount(), 2);
	QVERIFY(window.closeDocument(table->text(), true));

	// the text closed is not opened again
	window.actionNewMarkdown->trigger();
	window.slotFileActivated(file);
	QCOMPARE(window.currentData(), table);
	QCOMPARE(window.documentCount(), 2);

	// a finding of a file that is not open
	const QString text = read(file);
	const int place = text.indexOf("\"value\": 8") + QString("\"value\": ").size();
	const int line = text.left(place).count('\n') + 1, column = place - text.lastIndexOf('\n', place);
	QVERIFY(window.closeDocument(table, true));
	window.slotFindingActivated(file, QString(), line, column);
	table = window.currentData();
	QVERIFY(table);
	QCOMPARE(table->view()->currentIndex(), quantity(table, "n_max", Table::columnValue));
	const int tabs = window.documentCount();
	window.slotFindingActivated(broken, QString(), 1, 2);
	QVERIFY(window.currentText() && window.currentText()->filePath() == broken);
	QCOMPARE(window.documentCount(), tabs + 1);

	// the inner opening keeps the text: Compare, the batch verb
	QVERIFY2(window.openFile(file, &error), qPrintable(error));
	QCOMPARE(window.currentText(), table->text());
	QCOMPARE(dialogs, 0);
}

// the other tab opens at the cell, the table at the cursor
void TestDataTable::test_same_place()
{
	Opened o;
	QVERIFY(open(o, "place"));
	o.table->view()->showCell(quantity(o.table, "n_max", Table::columnUnit));
	action(o, "actionOpenAsText")->trigger();
	TextDocument* text = o.window.currentText();
	QVERIFY(text);
	const QTextCursor cursor = text->editor()->textCursor();
	QVERIFY(cursor.block().text().contains("n_max"));
	QVERIFY(cursor.block().text().mid(cursor.positionInBlock()).startsWith("\"1\""));
	// in the entry of a code name
	const int place = text->text().indexOf("\"ms\"");
	const int line = text->text().left(place).count('\n') + 1;
	text->goToLine(line, place - text->text().lastIndexOf('\n', place));
	action(o, "actionOpenAsTable")->trigger();
	QCOMPARE(o.window.currentData(), o.table);
	QCOMPARE(o.table->view()->currentIndex(), code(o.table, "t_wait", "WAIT_MS", Table::columnUnit));
	QVERIFY(o.table->view()->isExpanded(quantity(o.table, "t_wait")));
}

// one mark, one history, one save
void TestDataTable::test_one_document()
{
	Opened o;
	QVERIFY(open(o, "one"));
	QString error;
	QVERIFY(o.window.openAsText(&error));
	TextDocument* text = o.window.currentText();
	const QString before = text->text();
	o.window.setCurrentDocument(o.table);
	QVERIFY(o.table->table()->setData(quantity(o.table, "n_max", Table::columnValue), "9"));
	QCOMPARE(text->text(), QString(before).replace("\"value\": 8", "\"value\": 9"));
	QVERIFY(!text->isClean() && !o.table->isClean());
	QCOMPARE(text->undoStack(), o.table->undoStack());
	QCOMPARE(o.table->undoStack()->count(), 1);
	QVERIFY(action(o, "actionSave")->isEnabled());

	// typed in the JSON, shown in the table
	o.window.setCurrentDocument(text);
	QTextCursor cursor = text->editor()->document()->find("\"value\": 9");
	cursor.insertText("\"value\": 12");
	o.window.setCurrentDocument(o.table);
	QCOMPARE(cell(quantity(o.table, "n_max", Table::columnValue)), QString("12"));
	// undone from the table, at once
	action(o, "actionUndo")->trigger();
	QCOMPARE(cell(quantity(o.table, "n_max", Table::columnValue)), QString("9"));
	action(o, "actionSave")->trigger();
	QVERIFY(text->isClean() && o.table->isClean());
	QCOMPARE(read(o.folder + "/data.json"), text->text());
	action(o, "actionUndo")->trigger();
	QCOMPARE(text->text(), before);
	QVERIFY(!text->isClean());

	// what is being typed in a cell is saved too
	o.table->view()->showCell(quantity(o.table, "n_max", Table::columnValue));
	QTest::keyClick(o.table->view(), Qt::Key_5);
	QVERIFY(action(o, "actionSave")->isEnabled());
	action(o, "actionSave")->trigger();
	QVERIFY(read(o.folder + "/data.json").contains("\"value\": 5"));
	QVERIFY(o.table->isClean());
	QCOMPARE(dialogs, 0);
}

// closing one of the two asks nothing, the last one is asked of
void TestDataTable::test_close()
{
	Opened o;
	QVERIFY(open(o, "close"));
	QString error;
	QVERIFY(o.window.openAsText(&error));
	QPointer<TextDocument> text(o.window.currentText());
	QVERIFY(o.table->table()->setData(quantity(o.table, "n_max", Table::columnValue), "9"));
	// the text goes, its table stays with the change
	QVERIFY(o.window.closeDocument(text));
	QCOMPARE(dialogs, 0);
	QCOMPARE(o.window.documentCount(), 1);
	QVERIFY(text);
	QCOMPARE(o.window.currentData(), o.table);
	QVERIFY(!o.table->isClean());
	action(o, "actionUndo")->trigger();
	QVERIFY(o.table->isClean());
	action(o, "actionRedo")->trigger();
	// and comes back
	QVERIFY(o.window.openAsText(&error));
	QCOMPARE(o.window.currentText(), text.data());
	QVERIFY(o.window.closeDocument(o.table));
	o.table = nullptr;
	QCOMPARE(dialogs, 0);
	QCOMPARE(o.window.documentCount(), 1);
	// the last one: the dialog is closed by the watch, the tab stays
	QVERIFY(!o.window.closeDocument(text));
	QCOMPARE(dialogs, 1);
	QVERIFY(o.window.closeDocument(text, true));
	QVERIFY(!text);
}

void TestDataTable::test_read_only()
{
	Opened o;
	QVERIFY(open(o, "readonly"));
	QString error;
	QVERIFY(o.window.openAsText(&error));
	TextDocument* text = o.window.currentText();
	o.window.setCurrentDocument(o.table);
	o.window.setDocumentReadOnly(o.table, true);
	QVERIFY(text->readOnlyFlag() && o.table->readOnlyFlag());
	const QModelIndex value = quantity(o.table, "n_max", Table::columnValue);
	QVERIFY(!(value.flags() & Qt::ItemIsEditable));
	o.table->view()->showCell(value);
	QTest::keyClick(o.table->view(), Qt::Key_5);
	QVERIFY(!o.table->view()->openEditor());
	QVERIFY(!o.table->canRemove());
	o.window.setDocumentReadOnly(text, false);
	QVERIFY(value.flags() & Qt::ItemIsEditable);
}

// the last rows stay, read-only, with the way to the error
void TestDataTable::test_invalid_text()
{
	Opened o;
	QVERIFY(open(o, "invalid"));
	QString error;
	QVERIFY(o.window.openAsText(&error));
	TextDocument* text = o.window.currentText();
	DataErrorBar* bar = o.table->page()->findChild<DataErrorBar*>();
	QVERIFY(bar && bar->isHidden());
	QTextCursor cursor = text->editor()->document()->find("\"value\": 8");
	const int line = cursor.blockNumber() + 1;
	cursor.insertText("\"value\": 8,,");
	o.window.setCurrentDocument(o.table);
	QVERIFY(!bar->isHidden());
	QVERIFY(bar->findChild<QLabel*>()->text().contains(QString("line %1").arg(line)));
	const QModelIndex value = quantity(o.table, "n_max", Table::columnValue);
	QCOMPARE(cell(value), QString("8"));
	QVERIFY(!(value.flags() & Qt::ItemIsEditable));
	// the undo of the break works here
	QVERIFY(action(o, "actionUndo")->isEnabled());
	bar->findChild<QPushButton*>()->click();
	QTRY_COMPARE(o.window.currentText(), text);
	QCOMPARE(text->currentLine(), line);
	o.window.setCurrentDocument(o.table);
	action(o, "actionUndo")->trigger();
	QVERIFY(bar->isHidden());
	QVERIFY(quantity(o.table, "n_max", Table::columnValue).flags() & Qt::ItemIsEditable);

	// a file that is no JSON opens as its text
	const QString broken = o.folder + "/broken.json";
	QVERIFY(write(broken, "{\"format\": \"Cyberiada-Data-0.1\",\n"));
	QVERIFY(o.window.openTable(broken, &error));
	QVERIFY(o.window.currentText());
}

// EDIT-DATA-11: typing, Enter and a double click edit the cell, Esc leaves it; F2 is not taken
void TestDataTable::test_keys()
{
	Opened o;
	QVERIFY(open(o, "keys"));
	DataView* view = o.table->view();
	view->showCell(quantity(o.table, "t_wait", Table::columnValue));
	// a character starts the value, Enter takes it
	QTest::keyClick(view, Qt::Key_3);
	QLineEdit* line = qobject_cast<QLineEdit*>(view->openEditor());
	QVERIFY(line);
	QCOMPARE(line->text(), QString("3"));
	QTest::keyClicks(line, " +- 0.5");
	QTest::keyClick(line, Qt::Key_Return);
	QVERIFY(!view->openEditor());
	QCOMPARE(cell(quantity(o.table, "t_wait", Table::columnValue)), QString::fromUtf8("3 ± 0.5"));
	QVERIFY(o.table->text()->text().contains("\"value\": 3, \"uncertainty\": 0.5}"));
	QCOMPARE(view->currentIndex(), quantity(o.table, "t_wait", Table::columnValue));
	QVERIFY(view->hasFocus());
	// Enter opens it with its text, Esc leaves it
	QTest::keyClick(view, Qt::Key_Return);
	line = qobject_cast<QLineEdit*>(view->openEditor());
	QVERIFY(line);
	QCOMPARE(line->text(), QString::fromUtf8("3 ± 0.5"));
	type(o.table, "7");
	QTest::keyClick(line, Qt::Key_Escape);
	QVERIFY(!view->openEditor());
	QCOMPARE(cell(quantity(o.table, "t_wait", Table::columnValue)), QString::fromUtf8("3 ± 0.5"));
	QCOMPARE(o.table->undoStack()->count(), 1);
	// the same text is no step
	QTest::keyClick(view, Qt::Key_Return);
	QTest::keyClick(view->openEditor(), Qt::Key_Return);
	QCOMPARE(o.table->undoStack()->count(), 1);
	QTest::keyClick(view, Qt::Key_F2);
	QVERIFY(!view->openEditor());
	// a double click does not fold the row
	view->expand(quantity(o.table, "t_wait"));
	const QPoint place = view->visualRect(quantity(o.table, "t_wait", Table::columnTitle)).center();
	QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, place);
	QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, place);
	QVERIFY(view->openEditor());
	QVERIFY(view->isExpanded(quantity(o.table, "t_wait")));
	type(o.table, "The pause");
	// the focus elsewhere takes it too
	o.window.SMView->setFocus();
	QCOMPARE(cell(quantity(o.table, "t_wait", Table::columnTitle)), QString("The pause"));
	// a renamed id is renamed in its code names
	view->setFocus();
	view->showCell(quantity(o.table, "t_wait"));
	QTest::keyClick(view, Qt::Key_Return);
	type(o.table, "t_pause");
	QTest::keyClick(view->openEditor(), Qt::Key_Return);
	QCOMPARE(view->currentIndex(), quantity(o.table, "t_pause"));
	QVERIFY(code(o.table, "t_pause", "WAIT_MS").isValid());
	QVERIFY(o.table->text()->text().contains("\"WAIT_MS\": {\"quantity\": \"t_pause\""));
	QCOMPARE(dialogs, 0);
}

// a value that cannot be taken keeps its cell open with the reason
void TestDataTable::test_refusal()
{
	Opened o;
	QVERIFY(open(o, "refusal"));
	DataView* view = o.table->view();
	const QString before = o.table->text()->text();
	view->showCell(quantity(o.table, "t_wait", Table::columnValue));
	QTest::keyClick(view, Qt::Key_Return);
	type(o.table, "much");
	QWidget* editor = view->openEditor();
	QTest::keyClick(editor, Qt::Key_Return);
	QCOMPARE(view->openEditor(), editor);
	QVERIFY(!editor->toolTip().isEmpty());
	QCOMPARE(o.table->text()->text(), before);
	// the reason goes with the next character
	QTest::keyClick(editor, Qt::Key_Backspace);
	QVERIFY(editor->toolTip().isEmpty());
	// Save keeps it open too, the file is written without it
	QTest::keyClick(editor, Qt::Key_Return);
	action(o, "actionSave")->trigger();
	QCOMPARE(view->openEditor(), editor);
	// a click elsewhere leaves the cell as it was
	o.window.SMView->setFocus();
	QVERIFY(!view->openEditor());
	QCOMPARE(cell(quantity(o.table, "t_wait", Table::columnValue)), QString("2.5"));
	// an id that is taken
	view->setFocus();
	view->showCell(quantity(o.table, "t_wait"));
	QTest::keyClick(view, Qt::Key_Return);
	type(o.table, "n_max");
	QTest::keyClick(view->openEditor(), Qt::Key_Return);
	QVERIFY(view->openEditor()->toolTip().contains("n_max"));
	QTest::keyClick(view->openEditor(), Qt::Key_Escape);
	QCOMPARE(o.table->text()->text(), before);
}

// Tab takes the value and edits the next cell that is edited, Shift+Tab the one before
void TestDataTable::test_tab()
{
	Opened o;
	QVERIFY(open(o, "tab"));
	DataView* view = o.table->view();
	view->showCell(quantity(o.table, "t_wait", Table::columnSymbol));
	QTest::keyClick(view, Qt::Key_Return);
	type(o.table, "t_p");
	QTest::keyClick(view->openEditor(), Qt::Key_Tab);
	QCOMPARE(view->currentIndex(), quantity(o.table, "t_wait", Table::columnTitle));
	QVERIFY(view->openEditor());
	type(o.table, "The pause");
	QTest::keyClick(view->openEditor(), Qt::Key_Backtab);
	QCOMPARE(view->currentIndex(), quantity(o.table, "t_wait", Table::columnSymbol));
	QVERIFY(o.table->text()->text().contains("{\"title\": \"The pause\", \"tex\": \"t_p\""));
	QTest::keyClick(view->openEditor(), Qt::Key_Escape);
	// over the programs, which no one edits, into the next quantity
	view->showCell(quantity(o.table, "t_wait", Table::columnKind));
	QTest::keyClick(view, Qt::Key_Return);
	QTest::keyClick(view->openEditor(), Qt::Key_Tab);
	QCOMPARE(view->currentIndex(), quantity(o.table, "n_max"));
}

// a list takes its choice at once; what the kind does not allow is removed and not edited
void TestDataTable::test_lists()
{
	Opened o;
	QVERIFY(open(o, "lists"));
	DataView* view = o.table->view();
	view->showCell(quantity(o.table, "n_max", Table::columnKind));
	QTest::keyClick(view, Qt::Key_Return);
	DataListEdit* list = qobject_cast<DataListEdit*>(view->openEditor());
	QVERIFY(list);
	QCOMPARE(list->currentText(), QString("method"));
	QVERIFY(list->findText("observed") >= 0);
	list->setCurrentIndex(list->findText("observed"));
	emit list->activated(list->currentIndex());
	QVERIFY(!view->openEditor());
	QCOMPARE(cell(quantity(o.table, "n_max", Table::columnKind)), QString("observed"));
	const QModelIndex value = quantity(o.table, "n_max", Table::columnValue);
	QCOMPARE(cell(value), QString());
	QVERIFY(!(value.flags() & Qt::ItemIsEditable));
	QVERIFY(!o.table->text()->text().contains("\"value\": 8"));
	QCOMPARE(o.table->undoStack()->count(), 1);
	action(o, "actionUndo")->trigger();
	QCOMPARE(cell(quantity(o.table, "n_max", Table::columnValue)), QString("8"));
	// the choices of a unit are shown as it is typed
	view->showCell(quantity(o.table, "t_wait", Table::columnUnit));
	QTest::keyClick(view, Qt::Key_Return);
	QLineEdit* unit = qobject_cast<QLineEdit*>(view->openEditor());
	QVERIFY(unit && unit->completer());
	type(o.table, "ms");
	QTest::keyClick(unit, Qt::Key_Return);
	QCOMPARE(cell(code(o.table, "t_wait", "WAIT_MS", Table::columnValue)), QString("3L"));
}

// the last rows ask for a name
void TestDataTable::test_new_rows()
{
	Opened o;
	QVERIFY(open(o, "new"));
	DataView* view = o.table->view();
	const Table* model = o.table->table();
	// the group In the programs comes after it
	view->showCell(model->rowOf(Table::rowNewQuantity, QString()));
	QTest::keyClick(view, Qt::Key_Return);
	QLineEdit* line = qobject_cast<QLineEdit*>(view->openEditor());
	QVERIFY(line);
	QCOMPARE(line->text(), QString());
	QTest::keyClicks(line, "U");
	QTest::keyClick(line, Qt::Key_Tab);
	// the row made is current and its next cell is open
	QCOMPARE(view->currentIndex(), quantity(o.table, "U", Table::columnSymbol));
	QVERIFY(view->openEditor());
	QTest::keyClick(view->openEditor(), Qt::Key_Escape);
	QCOMPARE(model->rowOf(Table::rowNewQuantity, QString()).row(), 3);
	QCOMPARE(o.table->undoStack()->count(), 1);
	// a code name of it
	const QModelIndex u = quantity(o.table, "U");
	view->showCell(model->index(model->rowCount(u) - 1, Table::columnId, u));
	QTest::keyClick(view, Qt::Key_Return);
	line = qobject_cast<QLineEdit*>(view->openEditor());
	QVERIFY(line);
	QTest::keyClicks(line, "u_mv");
	QTest::keyClick(line, Qt::Key_Return);
	QCOMPARE(view->currentIndex(), code(o.table, "U", "u_mv"));
	QCOMPARE(o.table->undoStack()->count(), 2);
	// Esc in the row of a new one makes nothing
	view->showCell(model->rowOf(Table::rowNewQuantity, QString()));
	QTest::keyClick(view, Qt::Key_X);
	QTest::keyClick(view->openEditor(), Qt::Key_Escape);
	QCOMPARE(o.table->undoStack()->count(), 2);
	QVERIFY(!o.table->canRemove());
}

// Delete: the selected quantities and code names, one step
void TestDataTable::test_remove()
{
	Opened o;
	QVERIFY(open(o, "remove"));
	DataView* view = o.table->view();
	const QString before = o.table->text()->text();
	view->showCell(code(o.table, "n_max", "LIMIT"));
	QVERIFY(action(o, "actionDeleteElement")->isEnabled());
	QTest::keyClick(view, Qt::Key_Delete);
	QVERIFY(!code(o.table, "n_max", "LIMIT").isValid());
	QVERIFY(quantity(o.table, "n_max").isValid());
	action(o, "actionUndo")->trigger();
	QCOMPARE(o.table->text()->text(), before);
	// a quantity with its code names
	view->showCell(quantity(o.table, "t_wait"));
	action(o, "actionDeleteElement")->trigger();
	QVERIFY(!quantity(o.table, "t_wait").isValid());
	QVERIFY(!o.table->text()->text().contains("t_wait"));
	QVERIFY(o.table->data()->isValid());
	QCOMPARE(o.table->undoStack()->count(), 1);
	action(o, "actionUndo")->trigger();
	QCOMPARE(o.table->text()->text(), before);
	// a field has no row to remove
	const QModelIndex n = quantity(o.table, "n_max");
	view->showCell(o.table->table()->index(0, 0, n));
	QVERIFY(!action(o, "actionDeleteElement")->isEnabled());
	QCOMPARE(dialogs, 0);
}

void TestDataTable::test_copy()
{
	Opened o;
	QVERIFY(open(o, "copy"));
	DataView* view = o.table->view();
	view->showCell(code(o.table, "t_wait", "WAIT_MS", Table::columnValue));
	action(o, "actionCopy")->trigger();
	QCOMPARE(QApplication::clipboard()->text(), QString("2500L"));
	view->collapseAll();
	view->setCurrentIndex(quantity(o.table, "t_wait"));
	view->selectionModel()->select(quantity(o.table, "n_max"), QItemSelectionModel::Select | QItemSelectionModel::Rows);
	action(o, "actionCopy")->trigger();
	const QStringList lines = QApplication::clipboard()->text().split('\n');
	QCOMPARE(lines.size(), 2);
	QVERIFY(lines.last().startsWith("n_max\tn_m\tThe most ticks\t8\t1\tmethod"));
}

// EDIT-DATA-13: the icons of the programs, a click opens the program at its element
void TestDataTable::test_programs()
{
	Opened o;
	QVERIFY(open(o, "programs"));
	DataView* view = o.table->view();
	view->showCell(code(o.table, "t_wait", "WAIT_MS"));
	const QModelIndex cell = code(o.table, "t_wait", "WAIT_MS", Table::columnPrograms);
	DataPrograms programs = cell.data(DataTreeModel::ProgramsRole).value<DataPrograms>();
	QCOMPARE(programs.size(), 2);
	QCOMPARE(programs.first().label, QString("box.graphml"));
	QVERIFY(programs.first().outOfSync);
	QCOMPARE(programs.first().text(), QString("box.graphml: WAIT_MS 1500L, out of sync: 2500L here"));
	// those of the quantity are those of its code names
	QCOMPARE(quantity(o.table, "t_wait", Table::columnPrograms).data(DataTreeModel::ProgramsRole).value<DataPrograms>().size(), 2);

	// the value of the program is the one now
	QVERIFY(o.table->table()->setData(quantity(o.table, "t_wait", Table::columnValue), "1.5"));
	programs = code(o.table, "t_wait", "WAIT_MS", Table::columnPrograms).data(DataTreeModel::ProgramsRole).value<DataPrograms>();
	QVERIFY(!programs.first().outOfSync);

	const QRect place = view->visualRect(code(o.table, "t_wait", "WAIT_MS", Table::columnPrograms));
	QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(place.left() + 8, place.center().y()));
	QTRY_VERIFY(o.window.currentDocument());
	QCOMPARE(QFileInfo(o.window.currentTab()->filePath()).fileName(), QString("box.graphml"));
	QCOMPARE(o.window.SMView->selectionModel()->selectedIndexes().size(), 1);
	const QModelIndex selected = o.window.SMView->selectionModel()->selectedIndexes().first();
	const Cyberiada::Element* element = o.window.getModel()->indexToElement(selected);
	QVERIFY(element);
	QCOMPARE(QString::fromStdString(element->get_id()), programs.first().element);

	// the line is the data's: an edit of the program keeps it, with a note (EDIT-PROJ-19)
	Cyberiada::Element* constants = o.window.getModel()->idToElement(programs.first().element);
	const QString body = QString::fromStdString(static_cast<Cyberiada::Comment*>(constants)->get_body());
	QVERIFY(body.contains("1500L"));
	QSignalSpy kept(o.window.getModel(), &CyberiadaSMModel::linesKept);
	o.window.getModel()->updateCommentBody(selected, QString(body).replace("1500L", "1700L") + "\n\nOWN/ 1");
	QCOMPARE(kept.count(), 1);
	QCOMPARE(kept.first().at(1).toStringList(), QStringList() << "WAIT_MS/ 1500L");
	const QString now = QString::fromStdString(static_cast<Cyberiada::Comment*>(constants)->get_body());
	QVERIFY(now.contains("WAIT_MS/ 1500L") && now.contains("OWN/ 1"));
	// an edit of the program shows in the table
	o.window.setCurrentDocument(o.table);
	o.table->table()->setData(quantity(o.table, "t_wait", Table::columnValue), "1.7");
	QVERIFY(o.window.openFile(programs.first().file));
	o.window.getModel()->updateCommentBody(selected, now);
	o.window.setCurrentDocument(o.table);
	QTRY_VERIFY_WITH_TIMEOUT(code(o.table, "t_wait", "WAIT_MS", Table::columnPrograms).data(DataTreeModel::ProgramsRole)
	                         .value<DataPrograms>().first().outOfSync, MARK_TIMEOUT_MS);
	QCOMPARE(dialogs, 0);
}

// EDIT-DATA-17: the names of the programs, grey, bound by their Kind cell
void TestDataTable::test_names()
{
	Opened o;
	QVERIFY(open(o, "names"));
	DataTableModel* model = o.table->table();
	const QModelIndex group = model->rowOf(Table::rowNames, "#programs");
	QVERIFY(group.isValid());
	const QModelIndex n = model->rowOf(Table::rowProgramName, "n", group);
	QVERIFY(n.isValid());
	const QModelIndex kind = n.sibling(n.row(), Table::columnKind);
	QCOMPARE(cell(kind), QString("\u2192 new n"));
	QVERIFY(kind.flags() & Qt::ItemIsEditable);
	QVERIFY(!(n.sibling(n.row(), Table::columnTitle).flags() & Qt::ItemIsEditable));
	QVERIFY(!model->setData(n.sibling(n.row(), Table::columnTitle), "int"));
	const DataPrograms places = n.sibling(n.row(), Table::columnPrograms).data(DataTreeModel::ProgramsRole).value<DataPrograms>();
	QCOMPARE(places.size(), 2);
	// declared nowhere: no type of the program
	QCOMPARE(places.first().text(), QString("box.graphml: n"));
	// bound to a quantity of the data: a code name of it, one undo step
	QVERIFY(model->setData(kind, "t_wait"));
	QVERIFY(code(o.table, "t_wait", "n").isValid());
	QCOMPARE(cell(code(o.table, "t_wait", "n", Table::columnSymbol)), QString("variable"));
	QVERIFY(!model->rowOf(Table::rowProgramName, "n", model->rowOf(Table::rowNames, "#programs")).isValid());
	action(o, "actionUndo")->trigger();
	QVERIFY(!code(o.table, "t_wait", "n").isValid());
	QVERIFY(model->rowOf(Table::rowProgramName, "n", model->rowOf(Table::rowNames, "#programs")).isValid());
	QCOMPARE(dialogs, 0);
}

// EDIT-DATA-1: F7 marks the cells until the next edit, a finding goes to its cell
void TestDataTable::test_findings()
{
	Opened o;
	QVERIFY(open(o, "findings"));
	QVERIFY(o.table->table()->setData(code(o.table, "n_max", "LIMIT", Table::columnTitle), "int8_t"));
	QVERIFY(o.table->table()->setData(quantity(o.table, "n_max", Table::columnValue), "1000"));
	QVERIFY(action(o, "actionCheck")->isEnabled());
	action(o, "actionCheck")->trigger();
	const QList<PluginDiagnostic> findings = o.window.checkData(o.table->text());
	const PluginDiagnostic* own = nullptr;
	for (const PluginDiagnostic& f: findings) {
		if (f.file.isEmpty() && f.message.startsWith("LIMIT")) own = &f;
	}
	QVERIFY(own);
	const QModelIndex marked = o.table->table()->indexAt(o.table->text()->editor()->document()->findBlockByNumber(own->line - 1).position() + own->column - 1);
	QVERIFY(marked.data(Qt::ToolTipRole).toString().contains(own->message));
	QVERIFY(marked.data(Qt::BackgroundRole).isValid() || marked.data(Qt::ForegroundRole).isValid());
	// the row of the diagnostics, in the table and in the JSON
	o.window.slotFindingActivated(o.table->filePath(), QString(), own->line, own->column);
	QCOMPARE(o.window.currentData(), o.table);
	QCOMPARE(o.table->view()->currentIndex(), marked);
	QString error;
	QVERIFY(o.window.openAsText(&error));
	o.window.slotFindingActivated(o.table->filePath(), QString(), own->line, own->column);
	QCOMPARE(o.window.currentText(), o.table->text());
	QCOMPARE(o.table->text()->currentLine(), own->line);
	o.window.setCurrentDocument(o.table);
	QVERIFY(o.table->table()->setData(quantity(o.table, "n_max", Table::columnTitle), "Ticks"));
	QVERIFY(marked.data(Qt::ToolTipRole).toString().isEmpty());

	// the rows stay with the document when the tab of the check closes
	action(o, "actionCheck")->trigger();
	TextDocument* text = o.table->text();
	QVERIFY(o.window.closeDocument(o.table));
	QTreeWidget* list = o.window.pluginDock()->diagnostics();
	text->goToLine(1, 1);
	const QList<QTreeWidgetItem*> row = list->findItems("DATA-7", Qt::MatchExactly, RULE_COLUMN);
	QCOMPARE(row.size(), 1);
	emit list->itemActivated(row.first(), 0);
	QTRY_COMPARE(text->currentLine(), own->line);
}

// EDIT-DATA-13: the Properties of both tabs show the file, whatever is selected
void TestDataTable::test_properties()
{
	Opened o;
	QVERIFY(open(o, "properties"));
	DataPropertiesView* properties = o.window.dataProperties();
	QVERIFY(properties->isVisible());
	DataStoresModel* stores = properties->stores();
	QVERIFY(stores);
	o.table->view()->showCell(quantity(o.table, "n_max"));
	QCOMPARE(properties->stores(), stores);
	QString error;
	QVERIFY(o.window.openAsText(&error));
	QVERIFY(properties->isVisible());
	QCOMPARE(properties->stores(), stores);
	// the diagrams have their own, a plain JSON none
	QVERIFY(o.window.openFile(o.folder + "/box.graphml", &error));
	QVERIFY(!properties->isVisible());
	QVERIFY(o.window.findChild<QWidget*>("propertiesWidget")->isVisible());
	QVERIFY(write(o.folder + "/other.json", "{}\n"));
	QVERIFY(o.window.openFile(o.folder + "/other.json", &error));
	QVERIFY(!properties->isVisible());
	// a text that becomes a data description gets them
	TextDocument* other = o.window.currentText();
	other->editor()->setPlainText("{\"format\": \"Cyberiada-Data-0.1\", \"quantities\": {}}\n");
	QTRY_VERIFY(properties->isVisible());
	QVERIFY(action(o, "actionOpenAsTable")->isEnabled());
	QVERIFY(o.window.closeDocument(other, true));
	QCOMPARE(dialogs, 0);
}

void TestDataTable::test_stores()
{
	Opened o;
	QVERIFY(open(o, "stores"));
	DataStoresModel* model = o.window.dataProperties()->stores();
	const QModelIndex stores = model->rowOf(DataStoresModel::rowStores, "stores");
	QVERIFY(stores.isValid());
	// the store of no entry is the csv of the folder data
	const QModelIndex local = model->rowOf(DataStoresModel::rowStore, "local", stores);
	QVERIFY(local.isValid());
	QVERIFY(QDir(o.folder).mkdir("data"));
	QVERIFY(write(o.folder + "/data/box-2026-12-17T10-00-00.csv", "# Cyberiada-Record-0.1\n"));
	// + new store
	const QModelIndex fresh = model->index(model->rowCount(stores) - 1, DataStoresModel::columnName, stores);
	QVERIFY(model->setData(fresh, "bench"));
	QString error;
	QVERIFY(model->rowOf(DataStoresModel::rowStore, "bench", stores).isValid());
	QVERIFY2(model->makeDefault("bench", &error), qPrintable(error));
	QVERIFY(!model->canMakeDefault("bench"));
	QCOMPARE(o.table->undoStack()->count(), 2);
	QVERIFY(o.table->data()->model().storesInUse().size() > 1);
	QVERIFY(!o.table->isClean());
	// what is typed there is saved as a cell of the table is
	DataView* view = o.window.dataProperties()->view();
	const QModelIndex bench = model->rowOf(DataStoresModel::rowStore, "bench", stores);
	const QModelIndex path = model->rowOf(DataStoresModel::rowPath, "path", bench);
	QVERIFY(path.isValid());
	view->showCell(path.sibling(path.row(), DataStoresModel::columnValue));
	view->setFocus();
	QTest::keyClick(view, Qt::Key_Return);
	DataFolderEdit* folder = qobject_cast<DataFolderEdit*>(view->openEditor());
	QVERIFY(folder);
	folder->line()->selectAll();
	QTest::keyClicks(folder->line(), "records");
	// the only change
	o.table->undoStack()->setClean();
	QVERIFY(action(o, "actionSave")->isEnabled());
	action(o, "actionSave")->trigger();
	QVERIFY(!view->openEditor());
	QVERIFY(read(o.folder + "/data.json").contains("\"records\""));
	// the last steps undone one by one
	while (o.table->undoStack()->canUndo()) action(o, "actionUndo")->trigger();
	QCOMPARE(o.table->text()->text(), read(QString(SYNC) + "data.json"));
}

// what a table does not do is off
void TestDataTable::test_actions()
{
	Opened o;
	QVERIFY(open(o, "actions"));
	o.table->view()->showCell(quantity(o.table, "t_wait"));
	for (const char* name: {"actionCopy", "actionDeleteElement", "actionCheck", "actionCompare", "actionSaveAs", "actionReadOnly"}) {
		QVERIFY2(action(o, name)->isEnabled(), name);
	}
	for (const char* name: {"actionCut", "actionPaste", "actionExport", "actionRefresh", "actionSave", "actionUndo"}) {
		QVERIFY2(!action(o, name)->isEnabled(), name);
	}
	QString error;
	QVERIFY(!o.window.setDocumentMode(o.table, MODE_HSM, &error));
	QVERIFY(!error.isEmpty());
	// its text is compared
	QVERIFY(o.table->table()->setData(quantity(o.table, "n_max", Table::columnValue), "9"));
	DiffOrigin saved;
	saved.kind = DiffOrigin::originSaved;
	saved.tab = o.table;
	saved.path = o.table->filePath();
	saved.label = "saved";
	QVERIFY2(o.window.compareText(o.table->text(), saved, &error), qPrintable(error));
}

// the file changed on disk: the bar over both tabs, the reload shows in the table
void TestDataTable::test_disk()
{
	Opened o;
	QVERIFY(open(o, "disk"));
	QString text = read(o.folder + "/data.json");
	// a clean one follows the disk by Reload
	QVERIFY(write(o.folder + "/data.json", text.replace("\"value\": 8", "\"value\": 80")));
	o.window.checkDisk();
	QVERIFY(o.table->diskBarShown());
	QCOMPARE(o.table->text()->diskBarShown(), true);
	QString error;
	QVERIFY2(o.window.answerDiskBar("reload", &error), qPrintable(error));
	QVERIFY(!o.table->diskBarShown());
	QCOMPARE(cell(quantity(o.table, "n_max", Table::columnValue)), QString("80"));
	QCOMPARE(dialogs, 0);
}

// for the eye: build/tests/data-table.png
void TestDataTable::test_look()
{
	Opened o;
	QVERIFY(open(o, "look"));
	QVERIFY(o.table->table()->setData(code(o.table, "n_max", "LIMIT", Table::columnTitle), "int8_t"));
	QVERIFY(o.table->table()->setData(quantity(o.table, "n_max", Table::columnValue), "1000"));
	o.table->view()->expandAll();
	action(o, "actionCheck")->trigger();
	o.table->view()->showCell(code(o.table, "t_wait", "WAIT_MS", Table::columnValue));
	o.window.dataProperties()->view()->expandAll();
	// the dock as high as its rows
	QDockWidget* dock = o.window.findChild<QDockWidget*>("propertiesDock");
	if (dock) o.window.resizeDocks(QList<QDockWidget*>() << dock, QList<int>() << WINDOW_SIZE.height() / 3, Qt::Vertical);
	QTest::qWait(100);
	QVERIFY(o.window.grab().save(QT_TESTCASE_BUILDDIR "/tests/data-table.png"));
}

#include "l4_runner.h"
L4_TEST_MAIN("data-table", TestDataTable)
#include "l4-data-table.moc"
