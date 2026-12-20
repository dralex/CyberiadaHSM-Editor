/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * L4: the sync of the programs with the architecture and the data (EDIT-PROJ-7, EDIT-PROJ-14)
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
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUndoStack>

#include "cyberiada_constants.h"
#include "cyberiadasm_editor_document.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_state_item.h"
#include "cyberiadasm_model.h"
#include "dialogs/alias_dialog.h"
#include "document_mode.h"
#include "element_library.h"
#include "find_bar.h"
#include "interface_view.h"
#include "l4_runner.h"
#include "platform_catalog.h"
#include "settings_manager.h"
#include "smeditor_window.h"

static const char* const PROJECT = "projects/interface/";
static const char* const PROGRAM = "instrument.graphml";
static const char* const LOGGER = "logger.graphml";
static const char* const BENCH = "bench-arch.graphml";
// a dialog and a menu are answered from the event loop they run
static const int DIALOG_DELAY_MS = 50;

class TestInterface: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void cleanup();
	void test_program();
	void test_dock();
	void test_dock_kinds();
	void test_filter_data();
	void test_filter();
	void test_follow();
	void test_machine();
	void test_insert();
	void test_insert_text();
	void test_refused();
	void test_add_alias();
	void test_change_alias();
	void test_unknown();
	void test_uses();
	void test_inspection();
	void test_undescribed();
	void test_architecture();
	void test_architecture_selection();
	void test_architecture_programs();
	void test_implicit();

private:
	// the window with a copy of the project, the dock in front
	void open(const QString& file);
	InterfaceView* view() { return window->interfaceView(); }
	// the rows as shown: the depth, the text, "| uses", "*" for a name in use
	QStringList listing();
	QTreeWidgetItem* row(const QString& name) { return view()->itemOf(name); }
	QTreeWidgetItem* group(const QString& title);
	QStringList actions();
	void choose(const QString& name);
	void request(const QString& name, InterfaceView::Request request);
	void doubleClick(const QString& name);
	void select(const QString& id);
	QString trigger(const QString& transition);
	QString aliases();
	static void settle() { QCoreApplication::processEvents(); QCoreApplication::processEvents(); }
	template <typename Widget> static void answer(std::function<void(Widget*)> what);

	QTemporaryDir home;
	int copies = 0;
	QString folder;
	QScopedPointer<CyberiadaSMEditorWindow> window;
};

template <typename Widget> void TestInterface::answer(std::function<void(Widget*)> what)
{
	QTimer::singleShot(DIALOG_DELAY_MS, qApp, [what]() {
		QWidget* shown = QApplication::activePopupWidget() ? QApplication::activePopupWidget()
		                                                   : QApplication::activeModalWidget();
		Widget* widget = qobject_cast<Widget*>(shown);
		if (widget) what(widget);
		else if (shown) shown->close();
	});
}

void TestInterface::initTestCase()
{
	QVERIFY(home.isValid());
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
}

void TestInterface::init()
{
	// no message box waits for an answer
	qApp->setProperty("batchMode", true);
	folder = QDir(home.path()).filePath(QString::number(copies++));
	QVERIFY(QDir().mkpath(folder));
	for (const QFileInfo& file: QDir(PROJECT).entryInfoList(QDir::Files)) {
		const QString copy = QDir(folder).filePath(file.fileName());
		QVERIFY(QFile::copy(file.filePath(), copy));
		QVERIFY(QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner));
	}
	// the l4 binaries share one config: a case that failed leaves the defaults
	SettingsManager::instance().setShowInterface(true);
	SettingsManager::instance().setShowStructureTree(true);
	window.reset(new CyberiadaSMEditorWindow());
	window->resize(1200, 900);
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window.data()));
}

void TestInterface::cleanup()
{
	window.reset();
}

void TestInterface::open(const QString& file)
{
	QString error;
	const QString path = QFileInfo(file).isAbsolute() || file.contains('/') ? file : QDir(folder).filePath(file);
	QVERIFY2(window->openFile(path, &error), qPrintable(error));
	settle();
	window->interfaceDock->raise();
	settle();
}

QStringList TestInterface::listing()
{
	QStringList list;
	for (QTreeWidgetItemIterator i(view()->tree()); *i; ++i) {
		QString text;
		for (QTreeWidgetItem* up = (*i)->parent(); up; up = up->parent()) text += "  ";
		text += (*i)->text(InterfaceView::columnName);
		const QString uses = (*i)->text(InterfaceView::columnUses);
		if (!uses.isEmpty()) text += " | " + uses;
		if ((*i)->font(InterfaceView::columnName).bold()) text += " *";
		list << text;
	}
	return list;
}

QTreeWidgetItem* TestInterface::group(const QString& title)
{
	for (QTreeWidgetItemIterator i(view()->tree()); *i; ++i) {
		if ((*i)->text(InterfaceView::columnName) == title && (*i)->childCount()) return *i;
	}
	return nullptr;
}

QStringList TestInterface::actions()
{
	QStringList list;
	for (const QAction* a: view()->actions()) {
		if (a->isVisible() && a->isEnabled()) list << a->text();
	}
	return list;
}

void TestInterface::choose(const QString& name)
{
	QVERIFY2(row(name), qPrintable(name + " is not listed:\n" + listing().join('\n')));
	view()->tree()->setCurrentItem(row(name));
}

void TestInterface::request(const QString& name, InterfaceView::Request request)
{
	choose(name);
	QVERIFY2(view()->action(request)->isVisible(), qPrintable(name));
	view()->action(request)->trigger();
	settle();
}

void TestInterface::doubleClick(const QString& name)
{
	choose(name);
	QTreeWidget* tree = view()->tree();
	tree->scrollToItem(row(name));
	const QPoint at = tree->visualItemRect(row(name)).center();
	QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
	QTest::mouseDClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
	settle();
}

void TestInterface::select(const QString& id)
{
	CyberiadaSMEditorScene* scene = window->getScene();
	scene->clearSelection();
	if (!id.isEmpty()) {
		QGraphicsItem* item = scene->getMap().value(id.toStdString());
		QVERIFY2(item, qPrintable(id));
		item->setSelected(true);
	}
	settle();
}

QString TestInterface::trigger(const QString& transition)
{
	const Cyberiada::Element* element = window->getModel()->idToElement(transition);
	if (!element || element->get_type() != Cyberiada::elementTransition) return "no transition";
	return QString::fromStdString(static_cast<const Cyberiada::Transition*>(element)->get_action().get_trigger());
}

QString TestInterface::aliases()
{
	const Cyberiada::Element* element = window->getModel()->idToElement("c5");
	if (!element) return "no comment";
	return QString::fromStdString(static_cast<const Cyberiada::Comment*>(element)->get_body()).simplified();
}

static const char* const PROGRAM_ROWS[] = {
	"Aliases",
	"  START \u2192 ok.CLICK | 1 use *",
	"  MEASURE \u2192 blink.ELAPSED | 1 use *",
	"  SPARE \u2192 ok.LONG",
	"Parts",
	"  ok | button",
	"    ok.DOWN",
	"    ok.UP",
	"    ok.CLICK | as START *",
	"    ok.LONG | as SPARE",
	"    ok.pressed() -> int | 1 use *",
	"  lamp | led",
	"    lamp.on() | 2 uses *",
	"    lamp.off() | 1 use *",
	"    lamp.set(value)",
	"  blink | countdown",
	"    blink.ELAPSED | as MEASURE, 1 use *",
	"    blink.start(ms) | 2 uses *",
	"Platform | ArduinoUno",
	"  timer",
	"    TIME_TICK | 1 use *",
	"    TIMER_ELAPSED",
	"    hal_timer_start(ms) | 2 uses *",
	"  serial",
	"    serial.print(s)",
	"  led13 | led",
	"    led13.on()",
	"    led13.off()",
	"    led13.set(value)",
	"Typed in | serial, events/",
	"  STOP | 1 use *",
	"  RESET",
	"Unknown",
	"  TIMER_ELAPSE | TIMER_ELAPSED? *"
};

static const char* const BENCH_ROWS[] = {
	"ok | button",
	"  ok.DOWN",
	"  ok.UP",
	"  ok.CLICK | START in instrument *",
	"  ok.LONG | SPARE in instrument",
	"  ok.pressed() -> int | 1 in instrument *",
	"lamp | led",
	"  lamp.on() | 2 in instrument *",
	"  lamp.off() | 1 in instrument *",
	"  lamp.set(value)",
	"uno | runs instrument",
	"  blink | countdown",
	"    blink.ELAPSED | MEASURE, 1 in instrument *",
	"    blink.start(ms) | 2 in instrument *",
	"second | runs logger",
	"  pulse | countdown",
	"    pulse.ELAPSED | TICK in logger *",
	"    pulse.start(ms) | 2 in logger *",
	"Platform | ArduinoUno",
	"  timer",
	"    TIME_TICK | 1 in instrument, 1 in logger *",
	"    TIMER_ELAPSED",
	"    hal_timer_start(ms) | 2 in instrument, 1 in logger *",
	"  serial",
	"    serial.print(s)",
	"  led13 | led",
	"    led13.on()",
	"    led13.off()",
	"    led13.set(value)"
};

template <size_t N> static QString joined(const char* const (&rows)[N])
{
	QStringList list;
	for (size_t i = 0; i < N; i++) list << QString::fromUtf8(rows[i]);
	return list.join('\n');
}

// EDIT-PROJ-16: the groups in their order, the uses, the names in use bold, the others gray, the
// empty groups left out; the icons and the tooltips
void TestInterface::test_program()
{
	open(PROGRAM);
	QCOMPARE(listing().join('\n'), joined(PROGRAM_ROWS));
	QVERIFY(!row("ok.CLICK")->icon(InterfaceView::columnName).isNull());
	QVERIFY(row("ok.CLICK")->icon(InterfaceView::columnName).cacheKey() !=
	        row("ok.pressed")->icon(InterfaceView::columnName).cacheKey());
	QCOMPARE(row("ok.DOWN")->foreground(InterfaceView::columnName).color(),
	         view()->palette().color(QPalette::Disabled, QPalette::Text));
	QCOMPARE(row("ok.DOWN")->toolTip(InterfaceView::columnName), QString("pressed"));
	QCOMPARE(row("blink.start")->toolTip(InterfaceView::columnName),
	         QString("blink.start(unsigned long ms)\n2 uses"));
	// the actions of a row by its kind
	choose("START");
	QCOMPARE(actions(), QStringList() << "Show Uses" << "Rename..." << "Change Event..." << "Delete");
	choose("ok.CLICK");
	QCOMPARE(actions(), QStringList() << "Show Uses" << "Add Alias...");
	choose("ok.DOWN");
	QCOMPARE(actions(), QStringList() << "Add Alias...");
	choose("lamp.on");
	QCOMPARE(actions(), QStringList() << "Show Uses");
	choose("TIMER_ELAPSE");
	QCOMPARE(actions(), QStringList() << "Show Uses" << "Add Alias..." << "Change to TIMER_ELAPSED");
}

// EDIT-PROJ-16, EDIT-UI-6: a tab behind the tree, read when it comes to the front; its View entry;
// the tab of the dock in front kept by a switch of the tabs
void TestInterface::test_dock()
{
	QString error;
	QVERIFY(window->openFile(QDir(folder).filePath(PROGRAM), &error));
	settle();
	QVERIFY(window->tabifiedDockWidgets(window->treeDock).contains(window->interfaceDock));
	// the tree in front at first, the list not read
	QVERIFY(!window->treeDock->visibleRegion().isEmpty());
	QVERIFY(window->interfaceDock->visibleRegion().isEmpty());
	QCOMPARE(view()->tree()->topLevelItemCount(), 0);
	window->interfaceDock->raise();
	settle();
	QCOMPARE(listing().join('\n'), joined(PROGRAM_ROWS));
	QVERIFY(window->menuView->actions().contains(window->actionInterface));
	QCOMPARE(window->actionInterface->text(), QString("Interface"));
	// a Markdown tab has no such dock, the program has it in front again
	QVERIFY(window->openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	settle();
	QVERIFY(window->interfaceDock->isHidden() && !window->actionInterface->isEnabled());
	QVERIFY(window->openFile(QDir(folder).filePath(PROGRAM), &error));
	settle();
	QVERIFY(window->interfaceDock->isVisible() && window->actionInterface->isEnabled());
	QVERIFY(!window->interfaceDock->visibleRegion().isEmpty());
	// the close button unchecks the entry and keeps the choice
	SettingsManager& sm = SettingsManager::instance();
	window->interfaceDock->close();
	settle();
	QVERIFY(window->interfaceDock->isHidden() && !sm.getShowInterface());
	QVERIFY(!window->treeDock->visibleRegion().isEmpty());
	window->actionInterface->trigger();
	settle();
	QVERIFY(window->interfaceDock->isVisible() && sm.getShowInterface());
	QVERIFY(!window->interfaceDock->visibleRegion().isEmpty());
	// the tree shown again by its entry comes to the front
	window->actionStructureTree->trigger();
	settle();
	QVERIFY(window->treeDock->isHidden());
	window->actionStructureTree->trigger();
	settle();
	QVERIFY(!window->treeDock->visibleRegion().isEmpty());
}

// EDIT-PROJ-16: an HSM, an inspection and an architecture tab have the dock, an FA tab not
void TestInterface::test_dock_kinds()
{
	QCOMPARE(bool(modeTraits(MODE_HSM).docks & modeDockInterface), true);
	QCOMPARE(bool(modeTraits(MODE_INSPECTION).docks & modeDockInterface), true);
	QCOMPARE(bool(modeTraits(MODE_ARCH).docks & modeDockInterface), true);
	QCOMPARE(bool(modeTraits(MODE_FA).docks & modeDockInterface), false);
	QCOMPARE(bool(modeTraits(MODE_MARKDOWN).docks & modeDockInterface), false);
	open(PROGRAM);
	window->actionModeFA->trigger();
	settle();
	QVERIFY(window->interfaceDock->isHidden() && !window->actionInterface->isEnabled());
}

void TestInterface::test_filter_data()
{
	QTest::addColumn<QString>("text");
	QTest::addColumn<QStringList>("rows");
	QTest::newRow("a name, any case") << "click" << (QStringList() << "Aliases" << "  START \u2192 ok.CLICK | 1 use *"
		<< "Parts" << "  ok | button" << "    ok.CLICK | as START *");
	QTest::newRow("an alias") << "MEASURE" << (QStringList() << "Aliases" << "  MEASURE \u2192 blink.ELAPSED | 1 use *"
		<< "Parts" << "  blink | countdown" << "    blink.ELAPSED | as MEASURE, 1 use *");
	QTest::newRow("a part") << "lamp" << (QStringList() << "Parts" << "  lamp | led" << "    lamp.on() | 2 uses *"
		<< "    lamp.off() | 1 use *" << "    lamp.set(value)");
	QTest::newRow("a description") << "ran out" << (QStringList() << "Platform | ArduinoUno" << "  timer"
		<< "    TIMER_ELAPSED");
	QTest::newRow("nothing") << "nothing like it" << QStringList();
}

// EDIT-PROJ-16: the rows of the name, the part, the alias or the description; the groups closed by
// the user stay closed
void TestInterface::test_filter()
{
	QFETCH(QString, text);
	QFETCH(QStringList, rows);
	open(PROGRAM);
	view()->filter()->setText(text);
	QCOMPARE(listing(), rows);
	view()->filter()->clear();
	QCOMPARE(listing().join('\n'), joined(PROGRAM_ROWS));
	group("Platform")->setExpanded(false);
	window->getModel()->undoStack()->push(new QUndoCommand());
	settle();
	view()->filter()->setText("x");
	view()->filter()->clear();
	QVERIFY(!group("Platform")->isExpanded() && group("Parts")->isExpanded());
}

// EDIT-PROJ-17: a selected transition makes the row of its trigger current, an alias its own
void TestInterface::test_follow()
{
	open(PROGRAM);
	select("t1");
	QCOMPARE(view()->tree()->currentItem(), row("START"));
	select("t3");
	QCOMPARE(view()->tree()->currentItem(), row("blink.ELAPSED"));
	select("t2");
	QCOMPARE(view()->tree()->currentItem(), row("STOP"));
	// another element leaves the row
	select("idle");
	QCOMPARE(view()->tree()->currentItem(), row("STOP"));
}

// EDIT-PROJ-16: the machine of the selected element, else the first
void TestInterface::test_machine()
{
	open("projects/sync/logger.graphml");
	// the first use of the event in the machine listed
	auto first = [this]() { return view()->interface().row("TIME_TICK")->uses.value(0).first; };
	QCOMPARE(first(), QString("m0s0"));
	select("m1s0");
	QCOMPARE(first(), QString("m1s0"));
	select(QString());
	QCOMPARE(first(), QString("m0s0"));
}

// EDIT-PROJ-17: the trigger of the selected transition, its guard and its action kept; a new internal
// transition of a state; each one undo step
void TestInterface::test_insert()
{
	open(PROGRAM);
	QUndoStack* undo = window->getModel()->undoStack();
	select("t1");
	doubleClick("ok.LONG");
	QCOMPARE(trigger("t1"), QString("ok.LONG"));
	const Cyberiada::Transition* t1 = static_cast<const Cyberiada::Transition*>(window->getModel()->idToElement("t1"));
	QCOMPARE(QString::fromStdString(t1->get_action().get_guard()), QString("ok.pressed()"));
	QVERIFY(QString::fromStdString(t1->get_action().get_behavior()).contains("hal_timer_start(100);"));
	QCOMPARE(undo->index(), 1);
	// the list follows the edit
	QCOMPARE(row("ok.LONG")->text(InterfaceView::columnUses), QString("as SPARE, 1 use"));
	select("idle");
	doubleClick("RESET");
	const Cyberiada::State* idle = static_cast<const Cyberiada::State*>(window->getModel()->idToElement("idle"));
	QCOMPARE(QString::fromStdString(idle->get_actions().back().get_trigger()), QString("RESET"));
	QCOMPARE(undo->index(), 2);
	// Enter does the same
	select("t2");
	choose("SPARE");
	view()->tree()->setFocus();
	QTest::keyClick(view()->tree(), Qt::Key_Return);
	settle();
	QCOMPARE(trigger("t2"), QString("SPARE"));
	undo->undo();
	settle();
	QCOMPARE(trigger("t2"), QString("STOP"));
}

// EDIT-PROJ-17: the name at the cursor of a text being edited, which keeps its focus; a method with
// the cursor between its parentheses
void TestInterface::test_insert_text()
{
	open(PROGRAM);
	CyberiadaSMEditorScene* scene = window->getScene();
	window->activateWindow();
	QApplication::setActiveWindow(window.data());
	EditableTextItem* text = nullptr;
	for (QGraphicsItem* item: scene->getMap().value("t2")->childItems()) {
		if (!text) text = dynamic_cast<EditableTextItem*>(item);
	}
	QVERIFY(text);
	select("t2");
	window->getScene()->views().first()->setFocus();
	text->startEditing();
	QTextCursor cursor = text->textCursor();
	cursor.movePosition(QTextCursor::End);
	text->setTextCursor(cursor);
	settle();
	QVERIFY(scene->textEdited());
	QCOMPARE(view()->tree()->focusPolicy(), Qt::NoFocus);
	// a selection is replaced
	cursor.movePosition(QTextCursor::Start, QTextCursor::KeepAnchor);
	text->setTextCursor(cursor);
	doubleClick("SPARE");
	QVERIFY(scene->textEdited());
	text->insertName("/ ");
	doubleClick("lamp.off");
	QVERIFY(scene->textEdited());
	// without arguments the cursor after the parentheses
	QCOMPARE(text->textCursor().position(), text->toPlainText().length());
	text->insertName("; ");
	doubleClick("blink.start");
	QVERIFY(scene->textEdited());
	QCOMPARE(text->toPlainText(), QString("SPARE/ lamp.off(); blink.start()"));
	QCOMPARE(text->textCursor().position(), text->toPlainText().length() - 1);
	text->insertName("500");
	text->clearFocus();
	settle();
	QVERIFY(!scene->textEdited());
	QCOMPARE(view()->tree()->focusPolicy(), Qt::StrongFocus);
	const Cyberiada::Transition* t2 = static_cast<const Cyberiada::Transition*>(window->getModel()->idToElement("t2"));
	QCOMPARE(trigger("t2"), QString("SPARE"));
	QCOMPARE(QString::fromStdString(t2->get_action().get_behavior()), QString("lamp.off(); blink.start(500)"));
}

// EDIT-PROJ-17: nothing is done without a place for the name, the note tells why
void TestInterface::test_refused()
{
	open(PROGRAM);
	QUndoStack* undo = window->getModel()->undoStack();
	select(QString());
	doubleClick("ok.DOWN");
	QCOMPARE(window->interfaceMessage(), QString("select a transition or a state for the event"));
	select("t0");
	doubleClick("ok.DOWN");
	QCOMPARE(window->interfaceMessage(), QString("a transition of an initial vertex and of a choice has no event"));
	select("t1");
	doubleClick("lamp.on");
	QCOMPARE(window->interfaceMessage(), QString("a method is inserted into a text that is being edited"));
	QCOMPARE(undo->count(), 0);
	doubleClick("ok.UP");
	QCOMPARE(window->interfaceMessage(), QString());
	QCOMPARE(undo->count(), 1);
}

// EDIT-PROJ-17: Add Alias... with the reason under the fields while typing, the triggers taking it
void TestInterface::test_add_alias()
{
	open(PROGRAM);
	QUndoStack* undo = window->getModel()->undoStack();
	QStringList reasons;
	bool box = true;
	QString boxText;
	answer<AliasDialog>([&](AliasDialog* dialog) {
		QLineEdit* name = dialog->findChild<QLineEdit*>("aliasName");
		QPushButton* add = dialog->findChild<QPushButton*>();
		for (QPushButton* b: dialog->findChildren<QPushButton*>()) {
			if (b->text() == "Add") add = b;
		}
		QCheckBox* use = dialog->findChild<QCheckBox*>("aliasUse");
		box = use->isEnabled();
		boxText = use->text();
		reasons << dialog->findChild<QComboBox*>("aliasEvent")->currentText() + " " + QString::number(add->isEnabled());
		for (const char* typed: { "1ST", "ANY", "START", "TIME_TICK", "STOP", "PRESS" }) {
			name->setText(typed);
			reasons << dialog->problemText() + " " + QString::number(add->isEnabled());
		}
		add->click();
	});
	request("ok.DOWN", InterfaceView::requestAlias);
	QCOMPARE(reasons, QStringList() << "ok.DOWN 0"
	         << "'1ST' is not a C identifier 0"
	         << "the name 'ANY' is reserved 0"
	         << "'START' is an alias of ok.CLICK 0"
	         << "'TIME_TICK' is an event of timer 0"
	         << "'STOP' is listed in events/ of serial 0"
	         << " 1");
	QVERIFY(!box);
	QCOMPARE(boxText, QString("No trigger has the event"));
	QCOMPARE(aliases(), QString("type/ aliases START/ ok.CLICK MEASURE/ blink.ELAPSED SPARE/ ok.LONG PRESS/ ok.DOWN"));
	QCOMPARE(undo->index(), 1);
	QCOMPARE(row("ok.DOWN")->text(InterfaceView::columnUses), QString("as PRESS"));
	// the trigger of the event takes the alias
	answer<AliasDialog>([&](AliasDialog* dialog) {
		boxText = dialog->findChild<QCheckBox*>("aliasUse")->text();
		dialog->findChild<QLineEdit*>("aliasName")->setText("TICKED");
		dialog->accept();
	});
	request("blink.ELAPSED", InterfaceView::requestAlias);
	QCOMPARE(boxText, QString("Use it in the trigger of the event"));
	QCOMPARE(trigger("t3"), QString("TICKED(now)"));
	QCOMPARE(undo->index(), 2);
	undo->undo();
	QCOMPARE(trigger("t3"), QString("blink.ELAPSED(now)"));
}

// EDIT-PROJ-17: Rename (F2) in the triggers too, Change Event... leaves them, Delete (Del) puts the
// event back
void TestInterface::test_change_alias()
{
	open(PROGRAM);
	QUndoStack* undo = window->getModel()->undoStack();
	answer<AliasDialog>([](AliasDialog* dialog) {
		QVERIFY(!dialog->findChild<QComboBox*>("aliasEvent")->isEnabled());
		dialog->findChild<QLineEdit*>("aliasName")->setText("GO");
		dialog->accept();
	});
	choose("START");
	view()->tree()->setFocus();
	QTest::keyClick(view()->tree(), Qt::Key_F2);
	settle();
	QCOMPARE(trigger("t1"), QString("GO"));
	QVERIFY(aliases().contains("GO/ ok.CLICK"));
	answer<AliasDialog>([](AliasDialog* dialog) {
		QVERIFY(!dialog->findChild<QLineEdit*>("aliasName")->isEnabled());
		dialog->findChild<QComboBox*>("aliasEvent")->setEditText("ok.UP");
		dialog->accept();
	});
	request("SPARE", InterfaceView::requestEvent);
	QVERIFY(aliases().contains("SPARE/ ok.UP"));
	choose("MEASURE");
	view()->tree()->setFocus();
	QTest::keyClick(view()->tree(), Qt::Key_Delete);
	settle();
	QVERIFY(!aliases().contains("MEASURE"));
	const Cyberiada::State* busy = static_cast<const Cyberiada::State*>(window->getModel()->idToElement("busy"));
	QCOMPARE(QString::fromStdString(busy->get_actions().at(1).get_trigger()), QString("blink.ELAPSED"));
	QCOMPARE(undo->index(), 3);
	// the canvas keeps its selection: Delete was the list's
	QVERIFY(window->getModel()->idToElement("busy"));
}

// EDIT-PROJ-17: an unknown name changed to the nearest event, or given as an alias
void TestInterface::test_unknown()
{
	open(PROGRAM);
	request("TIMER_ELAPSE", InterfaceView::requestReplace);
	QVERIFY(!group("Unknown"));
	QCOMPARE(row("TIMER_ELAPSED")->text(InterfaceView::columnUses), QString("1 use"));
	window->getModel()->undoStack()->undo();
	settle();
	answer<AliasDialog>([](AliasDialog* dialog) {
		QCOMPARE(dialog->name(), QString("TIMER_ELAPSE"));
		QCOMPARE(dialog->event(), QString("TIMER_ELAPSED"));
		dialog->accept();
	});
	request("TIMER_ELAPSE", InterfaceView::requestAlias);
	QVERIFY(!group("Unknown"));
	QVERIFY(aliases().contains("TIMER_ELAPSE/ TIMER_ELAPSED"));
	QCOMPARE(row("TIMER_ELAPSED")->text(InterfaceView::columnUses), QString("as TIMER_ELAPSE"));
}

// EDIT-PROJ-17: Show Uses: the find bar on the names, the case and the whole words matched
void TestInterface::test_uses()
{
	open(PROGRAM);
	FindBar* bar = window->findChild<FindBar*>();
	QVERIFY(bar);
	request("ok.CLICK", InterfaceView::requestUses);
	QVERIFY(bar->isVisible());
	QCOMPARE(bar->field()->text(), QString("ok\\.CLICK|START"));
	QVERIFY(bar->caseButton()->isChecked() && bar->wordsButton()->isChecked() && bar->regexpButton()->isChecked());
	QCOMPARE(bar->counterText(), QString("1 of 1"));
	request("lamp.on", InterfaceView::requestUses);
	QCOMPARE(bar->field()->text(), QString("lamp.on"));
	QVERIFY(!bar->regexpButton()->isChecked());
	QCOMPARE(bar->counterText(), QString("1 of 2"));
}

// EDIT-PROJ-17: an inspection tab lists and shows the uses, it edits nothing
void TestInterface::test_inspection()
{
	QString error;
	QVERIFY2(window->openFile(QDir(folder).filePath(PROGRAM), &error, false, false, false, true), qPrintable(error));
	settle();
	window->interfaceDock->raise();
	settle();
	QCOMPARE(listing().join('\n'), joined(PROGRAM_ROWS));
	choose("START");
	QCOMPARE(actions(), QStringList() << "Show Uses");
	choose("ok.DOWN");
	QCOMPARE(actions(), QStringList());
	select("t1");
	doubleClick("STOP");
	QCOMPARE(trigger("t1"), QString("START"));
	QCOMPARE(window->findChild<FindBar*>()->field()->text(), QString("STOP"));
	doubleClick("ok.DOWN");
	QCOMPARE(window->interfaceMessage(), QString("ok.DOWN is not in use"));
}

// EDIT-PROJ-16: without a described platform the aliases and the names of the triggers
void TestInterface::test_undescribed()
{
	const QString path = QDir(folder).filePath(PROGRAM);
	QFile file(path);
	QVERIFY(file.open(QIODevice::ReadOnly));
	QByteArray bytes = file.readAll();
	file.close();
	bytes.replace("platform/ ArduinoUno", "platform/ Nowhere");
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write(bytes);
	file.close();
	open(PROGRAM);
	QCOMPARE(listing(), QStringList() << "Aliases" << "  START \u2192 ok.CLICK | 1 use *"
	         << "  MEASURE \u2192 blink.ELAPSED | 1 use *" << "  SPARE \u2192 ok.LONG"
	         << "Used" << "  TIMER_ELAPSE | 1 use *" << "  TIME_TICK | 1 use *" << "  STOP | 1 use *"
	         << "  blink.ELAPSED | as MEASURE, 1 use *");
}

// EDIT-PROJ-18: what the boards and the devices offer, the uses and the aliases of the programs they
// run, read only
void TestInterface::test_architecture()
{
	open(BENCH);
	QCOMPARE(listing().join('\n'), joined(BENCH_ROWS));
	choose("ok.CLICK");
	QCOMPARE(actions(), QStringList() << "Show Uses");
	choose("ok.DOWN");
	QCOMPARE(actions(), QStringList());
	// a program open in a tab is read as edited
	QString error;
	QVERIFY(window->openFile(QDir(folder).filePath(PROGRAM), &error));
	settle();
	QVERIFY(window->getModel()->updateTrigger(window->getModel()->elementToIndex(
	            window->getModel()->idToElement("t2")), 0, "ok.DOWN"));
	QVERIFY(window->openFile(QDir(folder).filePath(BENCH), &error));
	settle();
	QCOMPARE(row("ok.DOWN")->text(InterfaceView::columnUses), QString("1 in instrument"));
}

// EDIT-PROJ-18: a selected block or part of a board makes its group current, a click on a group
// selects its block
void TestInterface::test_architecture_selection()
{
	open(BENCH);
	CyberiadaSMEditorScene* scene = window->getScene();
	select("lamp");
	QCOMPARE(view()->tree()->currentItem(), group("lamp"));
	scene->archSelect(QStringList("uno.blink"));
	settle();
	QCOMPARE(view()->tree()->currentItem(), group("blink"));
	QTreeWidget* tree = view()->tree();
	auto click = [tree](QTreeWidgetItem* item) {
		tree->scrollToItem(item);
		QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(item).center());
		settle();
	};
	click(group("ok"));
	QCOMPARE(scene->selectedIds(), QStringList("ok"));
	click(group("pulse"));
	QCOMPARE(scene->selectedArchPart(), QString("second.pulse"));
}

// EDIT-PROJ-18: a double click opens the program with the find bar on the name, of several programs a
// menu asks which
void TestInterface::test_architecture_programs()
{
	open(BENCH);
	FindBar* bar = window->findChild<FindBar*>();
	doubleClick("pulse.ELAPSED");
	QCOMPARE(window->currentTab()->title(), QString("logger.graphml"));
	QCOMPARE(bar->field()->text(), QString("TICK"));
	QCOMPARE(bar->counterText(), QString("1 of 1"));
	QString error;
	QVERIFY(window->openFile(QDir(folder).filePath(BENCH), &error));
	settle();
	QStringList offered;
	answer<QMenu>([&offered](QMenu* menu) {
		for (QAction* a: menu->actions()) offered << a->text();
		menu->setActiveAction(menu->actions().last());
		QTest::keyClick(menu, Qt::Key_Return);
	});
	doubleClick("TIME_TICK");
	QCOMPARE(offered, QStringList() << "instrument" << "logger");
	QCOMPARE(window->currentTab()->title(), QString("logger.graphml"));
	QCOMPARE(bar->field()->text(), QString("TIME_TICK"));
	QVERIFY(window->openFile(QDir(folder).filePath(BENCH), &error));
	settle();
	doubleClick("ok.DOWN");
	QCOMPARE(window->interfaceMessage(), QString("no program uses ok.DOWN"));
	QCOMPARE(window->currentTab()->title(), QString("bench-arch.graphml"));
}

// EDIT-PROJ-18: the implicit view has its own program
void TestInterface::test_implicit()
{
	QVERIFY(QFile::copy(QDir(folder).filePath(PROGRAM), QDir(folder).filePath("alone.graphml")));
	open("alone.graphml");
	window->findChild<QAction*>("actionProjectArchitecture")->trigger();
	settle();
	QVERIFY(window->currentTab()->isImplicit());
	window->interfaceDock->raise();
	settle();
	QVERIFY2(row("ok.CLICK"), qPrintable(listing().join('\n')));
	QCOMPARE(row("ok.CLICK")->text(InterfaceView::columnUses), QString("START in alone"));
	doubleClick("lamp.on");
	QCOMPARE(window->currentTab()->title(), QString("alone.graphml"));
	QCOMPARE(window->findChild<FindBar*>()->field()->text(), QString("lamp.on"));
}

L4_TEST_MAIN("interface", TestInterface)
#include "l4-interface.moc"
