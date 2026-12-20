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
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QUndoStack>

#include "arch_edit.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_document.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_model.h"
#include "dialogs/new_port_dialog.h"
#include "data_document.h"
#include "data_table_model.h"
#include "data_view.h"
#include "dialogs/sync_dialog.h"
#include "element_library.h"
#include "execution_context.h"
#include "platform_catalog.h"
#include "plugin_dock.h"
#include "plugin_runner.h"
#include "project_view.h"
#include "smeditor_window.h"
#include "sync_engine.h"

static const char* const SYNC = "projects/sync/";
static const char* const TIMERS = "projects/timers/";
static const char* const PORTS = "projects/ports/";
static const char* const NAMES = "projects/names/";
static const char* const MARK = "out of sync";
// the marks come after a pause in the edits
static const int MARK_TIMEOUT_MS = 10000;
// a modal dialog is answered from the event loop it runs
static const int DIALOG_DELAY_MS = 50;

class TestSync: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_with_value_data();
	void test_with_value();
	void test_supply();
	void test_apply();
	void test_tabs();
	void test_dialog();
	void test_action();
	void test_nothing();
	void test_marks();
	void test_marks_hidden();
	void test_timers();
	void test_new_timer();
	void test_new_port();
	void test_fixes();
	void test_fix_menu();

private:
	// a copy of the project
	QString makeProject(const QString& name, const QString& source = SYNC);
	static bool open(CyberiadaSMEditorWindow& window, const QString& file);
	// "component parameter now>next", of the program
	static QStringList rows(CyberiadaSMEditorWindow& window, const QString& program);
	static QString body(CyberiadaSMEditorWindow& window, const char* id);
	static QString marker(const CyberiadaSMEditorWindow& window, const QString& title, QString* tip = nullptr);
	static QAction* action(CyberiadaSMEditorWindow& window) { return window.findChild<QAction*>("actionSyncConfiguration"); }
	// what the next modal dialog is asked to do
	template <typename Dialog> static void answer(std::function<void(Dialog*)> what);

	QTemporaryDir home;
};

void TestSync::initTestCase()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
}

void TestSync::init()
{
	// no message box waits for an answer but in the tests of the window
	qApp->setProperty("batchMode", true);
}

QString TestSync::makeProject(const QString& name, const QString& source)
{
	QDir folder(home.path());
	if (!folder.mkdir(name)) return QString();
	const QDir target(folder.filePath(name));
	for (const QFileInfo& file: QDir(source).entryInfoList(QDir::Files)) {
		QFile::copy(file.filePath(), target.filePath(file.fileName()));
		QFile::setPermissions(target.filePath(file.fileName()), QFile::ReadOwner | QFile::WriteOwner);
	}
	return target.absolutePath();
}

bool TestSync::open(CyberiadaSMEditorWindow& window, const QString& file)
{
	QString error;
	const bool ok = window.openFile(file, &error);
	if (!ok) qWarning() << error;
	return ok;
}

QStringList TestSync::rows(CyberiadaSMEditorWindow& window, const QString& program)
{
	QStringList list;
	for (const SyncRow& r: window.syncRows()) {
		if (r.label == program) list << r.component + " " + r.parameterText() + " " + r.now + ">" + r.next;
	}
	return list;
}

QString TestSync::body(CyberiadaSMEditorWindow& window, const char* id)
{
	const Cyberiada::Element* e = window.getModel()->idToElement(id);
	return e ? QString::fromStdString(static_cast<const Cyberiada::Comment*>(e)->get_body()) : QString();
}

QString TestSync::marker(const CyberiadaSMEditorWindow& window, const QString& title, QString* tip)
{
	const QTreeWidget* tree = window.projectView()->tree();
	const QList<QTreeWidgetItem*> found = tree->findItems(title, Qt::MatchStartsWith | Qt::MatchRecursive);
	if (found.isEmpty()) return "no entry";
	if (tip) *tip = found.first()->toolTip(ProjectView::columnMarker);
	return found.first()->text(ProjectView::columnMarker);
}

template <typename Dialog> void TestSync::answer(std::function<void(Dialog*)> what)
{
	QTimer::singleShot(DIALOG_DELAY_MS, qApp, [what]() {
		QWidget* modal = QApplication::activeModalWidget();
		Dialog* dialog = qobject_cast<Dialog*>(modal);
		if (dialog) what(dialog);
		else if (modal) modal->close();
	});
}

void TestSync::test_with_value_data()
{
	QTest::addColumn<QString>("body");
	QTest::addColumn<QString>("name");
	QTest::addColumn<QString>("value");
	QTest::addColumn<QString>("expected");
	QTest::newRow("replaced") << "type/ led\n\npin/ 2\n\nactiveLow/ 1" << "pin" << "4" << "type/ led\n\npin/ 4\n\nactiveLow/ 1";
	QTest::newRow("last, the end kept") << "type/ led\n\npin/ 2\n" << "pin" << "4" << "type/ led\n\npin/ 4\n";
	QTest::newRow("windows line ends") << "type/ led\r\n\r\npin/ 2\r\n\r\nx/ 1" << "pin" << "4"
	                                   << "type/ led\r\n\r\npin/ 4\r\n\r\nx/ 1";
	QTest::newRow("a value of two lines") << "type/ led\n\nname/ a\nb\n\npin/ 2" << "name" << "c" << "type/ led\n\nname/ c\n\npin/ 2";
	QTest::newRow("appended") << "type/ led\n\npin/ 2\n" << "activeLow" << "1" << "type/ led\n\npin/ 2\n\nactiveLow/ 1\n";
	QTest::newRow("the title after the type") << "type/ led\n\npin/ 2" << "name" << "The lamp" << "type/ led\n\nname/ The lamp\n\npin/ 2";
	QTest::newRow("the title without a type") << "pin/ 2" << "name" << "The lamp" << "pin/ 2\n\nname/ The lamp";
	QTest::newRow("empty") << "" << "type" << "led" << "type/ led";
	// the name of another line inside a value is no line
	QTest::newRow("a part of a name") << "type/ led\n\npinout/ 2" << "pin" << "4" << "type/ led\n\npinout/ 2\n\npin/ 4";
}

// the text of the author around the value stays
void TestSync::test_with_value()
{
	QFETCH(QString, body);
	QFETCH(QString, name);
	QFETCH(QString, value);
	QFETCH(QString, expected);
	QCOMPARE(ExecutionContext::withValue(body, name, value), expected);
}

// EDIT-PROJ-14: a contact between the supply and the ground is on neither, the line stays
void TestSync::test_supply()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(SYNC) + "box-arch.graphml"));
	QVERIFY(rows(window, "box.graphml").contains("red activeHigh 0>1"));
	ArchEditor editor(window.getModel(), ArchElementItem::metrics());
	QString error;
	const QPointF place(900, 0);
	// through a part in series the supply is the same
	auto wire = [&editor, &error](const QString& from, const QString& to) {
		ArchWireEnd a, b;
		return ArchWireEnd::parse(from, &a) && ArchWireEnd::parse(to, &b) && editor.newWire(a, b, QPolygonF(), &error);
	};
	QVERIFY2(editor.remove("w2", &error), qPrintable(error));
	QVERIFY2(editor.newElement("resistor", "up", &place, &error), qPrintable(error));
	QVERIFY2(wire("red.2", "up.1") && wire("up.2", "vcc.1"), qPrintable(error));
	QVERIFY(rows(window, "box.graphml").contains("red activeHigh 0>1"));
	// and with another part to the ground there is no one supply
	const QPointF below(900, 200);
	QVERIFY2(editor.newElement("resistor", "down", &below, &error), qPrintable(error));
	QVERIFY2(wire("red.2", "down.1") && wire("down.2", "gnd.1"), qPrintable(error));
	QVERIFY(!rows(window, "box.graphml").contains("red activeHigh 0>1"));
}

// one undo step a program, the lines of the author kept, nothing saved
void TestSync::test_apply()
{
	const QString folder = makeProject("apply");
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, folder + "/box.graphml"));
	QList<SyncRow> chosen;
	for (const SyncRow& r: window.syncRows()) {
		if (r.label == "box.graphml" && (r.component == "ok" || r.component == "go" || r.component == "spare")) chosen << r;
	}
	QCOMPARE(chosen.size(), 4);
	QString error;
	QVERIFY2(window.applySync(chosen, &error), qPrintable(error));
	QCOMPARE(body(window, "m0c2"), QString("type/ button\n\nname/ The OK button\n\nlongMs/ 800\n\npin/ 7"));
	QCOMPARE(window.getModel()->idToElement("m0c3")->get_name(), Cyberiada::Name("CGML_COMPONENT left"));
	// an unused part is added when it is asked for
	const QStringList left = rows(window, "box.graphml");
	QVERIFY(!left.contains("spare (new) >led") && left.contains("green (new) >led"));
	QCOMPARE(window.currentTab()->undoStack()->index(), 1);
	QVERIFY(window.currentTab()->hasEdits());
	window.currentTab()->undoStack()->undo();
	QCOMPARE(rows(window, "box.graphml").size(), 12);
	QVERIFY(!window.currentTab()->hasEdits());
}

// a program of no tab is opened; the changed tab in use stays the active one
void TestSync::test_tabs()
{
	const QString folder = makeProject("tabs");
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, folder + "/logger.graphml"));
	auto ticked = [&window]() {
		QList<SyncRow> list;
		for (const SyncRow& r: window.syncRows()) {
			if (r.ticked()) list << r;
		}
		return list;
	};
	QString error;
	QVERIFY2(window.applySync(ticked(), &error), qPrintable(error));
	QCOMPARE(QFileInfo(window.currentTab()->filePath()).fileName(), QString("logger.graphml"));
	QCOMPARE(window.documentCount(), 2);
	QVERIFY(ticked().isEmpty());

	// from another tab the first changed program is shown
	CyberiadaSMEditorWindow other;
	QVERIFY(open(other, folder + "/box-arch.graphml"));
	QVERIFY2(other.applySync(other.syncRows(), &error), qPrintable(error));
	QCOMPARE(QFileInfo(other.currentTab()->filePath()).fileName(), QString("box.graphml"));
}

void TestSync::test_dialog()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(SYNC) + "CYBERIADA.md"));
	const QList<SyncRow> all = window.syncRows();
	SyncDialog dialog(all);
	QTreeWidget* table = dialog.table();
	QPushButton* apply = dialog.findChild<QPushButton*>("syncApply");
	QCOMPARE(table->topLevelItemCount(), all.size());
	QStringList unticked, refused, programs;
	for (int i = 0; i < table->topLevelItemCount(); i++) {
		QTreeWidgetItem* item = table->topLevelItem(i);
		if (!item->text(SyncDialog::columnFile).isEmpty()) programs << item->text(SyncDialog::columnFile);
		if (!(item->flags() & Qt::ItemIsUserCheckable)) {
			refused << item->text(SyncDialog::columnComponent);
			QVERIFY(item->data(SyncDialog::columnFile, Qt::CheckStateRole).isNull());
			QVERIFY(item->text(SyncDialog::columnSource).contains("field-arch.graphml gives 19200"));
		} else if (item->checkState(SyncDialog::columnFile) == Qt::Unchecked) {
			unticked << item->text(SyncDialog::columnComponent);
		}
	}
	// a program is named once, above its rows
	QCOMPARE(programs, QStringList() << "box.graphml" << "logger.graphml");
	QCOMPARE(unticked, QStringList() << "spare");
	QCOMPARE(refused, QStringList() << "serial");
	QCOMPARE(dialog.chosen().size(), all.size() - 2);
	QVERIFY(apply->isEnabled());
	for (int i = 0; i < table->topLevelItemCount(); i++) {
		if (table->topLevelItem(i)->flags() & Qt::ItemIsUserCheckable) {
			table->topLevelItem(i)->setCheckState(SyncDialog::columnFile, Qt::Unchecked);
		}
	}
	QVERIFY(dialog.chosen().isEmpty() && !apply->isEnabled());
}

// Project > Sync Configuration..., Ctrl+Shift+Y
void TestSync::test_action()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("action");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, "diagrams/hierarchy.graphml"));
	QVERIFY(action(window) && !action(window)->isEnabled());
	QCOMPARE(action(window)->shortcut(), QKeySequence("Ctrl+Shift+Y"));
	QVERIFY(open(window, folder + "/box.graphml"));
	QVERIFY(action(window)->isEnabled());

	bool shown = false;
	answer<SyncDialog>([&shown](SyncDialog* dialog) { shown = true; dialog->reject(); });
	action(window)->trigger();
	QVERIFY(shown);
	QVERIFY(!window.currentTab()->hasEdits());
	answer<SyncDialog>([](SyncDialog* dialog) { dialog->findChild<QPushButton*>("syncApply")->click(); });
	action(window)->trigger();
	QVERIFY(window.currentTab()->hasEdits());
	QCOMPARE(rows(window, "box.graphml"), QStringList() << "spare (new) >led");
}

void TestSync::test_nothing()
{
	qApp->setProperty("batchMode", false);
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, "projects/box/box.graphml"));
	QString told;
	answer<QMessageBox>([&told](QMessageBox* box) { told = box->text(); box->close(); });
	action(window)->trigger();
	QVERIFY(told.contains("agree"));
}

// the dock without a question: an edit, an undo, a change on the disk (EDIT-PROJ-2)
void TestSync::test_marks()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("marks");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, folder + "/box.graphml"));
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The game"), QString(MARK), MARK_TIMEOUT_MS);
	QString tip;
	marker(window, "The game", &tip);
	QVERIFY2(tip.contains("ok: pin/ 8 is out of sync, box-arch.graphml gives 7"), qPrintable(tip));
	QVERIFY(!tip.contains("spare"));
	QCOMPARE(marker(window, "The logger"), QString(MARK));
	QCOMPARE(marker(window, "The box"), QString());

	QList<SyncRow> own;
	for (const SyncRow& r: window.syncRows()) {
		if (r.ticked() && r.label == "box.graphml") own << r;
	}
	QString error;
	QVERIFY2(window.applySync(own, &error), qPrintable(error));
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The game"), QString(), MARK_TIMEOUT_MS);
	window.currentTab()->undoStack()->undo();
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The game"), QString(MARK), MARK_TIMEOUT_MS);

	// the two architectures of the logger agree, its constants and its part are there
	QFile bench(folder + "/bench-arch.graphml"), field(folder + "/field-arch.graphml"), logger(folder + "/logger.graphml");
	QVERIFY(bench.open(QIODevice::ReadOnly) && field.open(QIODevice::WriteOnly) && logger.open(QIODevice::ReadWrite));
	field.write(bench.readAll());
	QByteArray text = logger.readAll();
	text.replace("WAIT_MS", "1").replace("LIMIT", "1").replace("tick.on();", "");
	logger.resize(0);
	logger.seek(0);
	logger.write(text);
	field.close();
	logger.close();
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The logger"), QString(), MARK_TIMEOUT_MS);
}

// a hidden dock costs nothing, shown it is brought up to date
void TestSync::test_marks_hidden()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("hidden");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, folder + "/box.graphml"));
	QVERIFY(window.projectDock->isVisible());
	window.actionProject->trigger();
	QVERIFY(!window.projectDock->isVisible());
	// past the pause
	QTest::qWait(1000);
	QCOMPARE(marker(window, "The game"), QString());
	window.actionProject->trigger();
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The game"), QString(MARK), MARK_TIMEOUT_MS);
}

#include "l4_runner.h"
// EDIT-PROJ-15: the timers both ways, an architecture edited as one undo step, its entry marked
void TestSync::test_timers()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("timers", TIMERS);
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, folder + "/lamp.graphml"));
	QCOMPARE(rows(window, "lamp.graphml"), QStringList() << "blink name Old title>Blinking" << "pause (new) >countdown"
	                                                     << "idle (new) >countdown");
	QCOMPARE(rows(window, "fan.graphml"), QStringList() << "delay (renamed) delay>wait");
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The bench"), QString(MARK), MARK_TIMEOUT_MS);
	QString tip;
	marker(window, "The bench", &tip);
	QVERIFY2(tip.contains("the board bench of bench-arch.graphml has no part R1 (countdown)"), qPrintable(tip));
	QCOMPARE(marker(window, "The fan program"), QString(MARK));

	QList<SyncRow> own;
	for (const SyncRow& r: window.syncRows()) {
		if (r.label != "lamp-arch.graphml") continue;
		QCOMPARE(r.file(), folder + "/lamp-arch.graphml");
		QCOMPARE(r.ticked(), r.component == "count");
		if (r.problem.isEmpty()) own << r;
	}
	// an unused one is added when it is asked for
	QCOMPARE(own.size(), 2);
	QString error;
	QVERIFY2(window.applySync(own, &error), qPrintable(error));
	QCOMPARE(QFileInfo(window.currentTab()->filePath()).fileName(), QString("lamp-arch.graphml"));
	QCOMPARE(window.currentTab()->undoStack()->count(), 1);
	QVERIFY(window.currentTab()->hasEdits());
	const Cyberiada::ArchElement* uno = static_cast<const Cyberiada::ArchElement*>(window.getModel()->idToElement("uno"));
	QCOMPARE(QString::fromStdString(uno->get_record("count.name")), QString("Counting"));
	QCOMPARE(QString::fromStdString(uno->get_record("count.description")), QString("the seconds"));
	// the line of the author stays in the program
	QVERIFY(uno->has_record("spare.type") && !uno->has_record("count.note"));
	QCOMPARE(rows(window, "lamp-arch.graphml"), QStringList() << "R1 (new) >countdown");

	// a read-only architecture keeps its rows without a tick
	window.currentTab()->undoStack()->undo();
	window.getModel()->setReadOnlyFlag(true);
	int refused = 0;
	for (const SyncRow& r: window.syncRows()) {
		if (r.label != "lamp-arch.graphml" || r.component != "count") continue;
		QCOMPARE(r.problem, QString("the architecture is read-only"));
		refused++;
	}
	QCOMPARE(refused, 1);
}

// EDIT-ARCH-32: + asks for the id, the proposed one open for editing; Delete leaves the board
void TestSync::test_new_timer()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("new-timer", TIMERS);
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, folder + "/lamp-arch.graphml"));
	CyberiadaSMEditorScene* scene = window.getScene();
	const Cyberiada::ArchElement* uno = static_cast<const Cyberiada::ArchElement*>(window.getModel()->idToElement("uno"));
	QString proposed;
	answer<QInputDialog>([&proposed](QInputDialog* dialog) {
		proposed = dialog->textValue();
		dialog->setTextValue("beat");
		dialog->accept();
	});
	emit scene->archPartRequested("uno", QString(), QString());
	QTRY_COMPARE(scene->selectedArchPart(), QString("uno.beat"));
	QCOMPARE(proposed, QString("countdown1"));
	// a rename by F2 or a double click
	answer<QInputDialog>([&proposed](QInputDialog* dialog) {
		proposed = dialog->textValue();
		dialog->setTextValue("tick");
		dialog->accept();
	});
	scene->requestArchRename("uno.beat");
	QTRY_COMPARE(scene->selectedArchPart(), QString("uno.tick"));
	QCOMPARE(proposed, QString("beat"));
	window.actionDeleteElement->trigger();
	uno = static_cast<const Cyberiada::ArchElement*>(window.getModel()->idToElement("uno"));
	QVERIFY(uno && !uno->has_record("tick.type") && uno->has_record("blink.type"));
	QCOMPARE(scene->selectedArchPart(), QString());
	QCOMPARE(scene->selectedIds(), QStringList() << "uno");
	QCOMPARE(window.currentTab()->undoStack()->count(), 3);
	// cancelled: nothing
	answer<QInputDialog>([](QInputDialog* dialog) { dialog->reject(); });
	emit scene->archPartRequested("uno", QString(), QString());
	QTest::qWait(2 * DIALOG_DELAY_MS);
	QCOMPARE(window.currentTab()->undoStack()->count(), 3);
}

// EDIT-ARCH-33, EDIT-ARCH-34: a component added at once, New Port with the uses of the pin and what
// it is used by; a gray one is not deleted with its board, one of the platform not renamed
void TestSync::test_new_port()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("new-port", PORTS);
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, folder + "/glow-arch.graphml"));
	CyberiadaSMEditorScene* scene = window.getScene();
	auto uno = [&window]() { return static_cast<const Cyberiada::ArchElement*>(window.getModel()->idToElement("uno")); };
	QUndoStack* undo = window.currentTab()->undoStack();
	scene->archSelect(QStringList() << "uno.led13");
	QString error;
	QVERIFY(!window.archDeleteSelected(&error));
	QVERIFY(uno());
	emit scene->archPartRequested("uno", "led13", QString());
	QTRY_COMPARE(undo->count(), 1);
	QVERIFY(uno()->has_record("led13.type"));
	QCOMPARE(scene->selectedArchPart(), QString("uno.led13"));
	// no dialog: the next one is New Port
	scene->requestArchRename("uno.led13");

	QString note, proposed, refused;
	QStringList uses;
	answer<NewPortDialog>([&](NewPortDialog* dialog) {
		proposed = dialog->id();
		note = dialog->findChild<QLabel*>("portNote")->text();
		for (QRadioButton* button : dialog->findChildren<QRadioButton*>()) {
			uses << button->objectName();
			if (button->objectName() == "pwm-out") button->setChecked(true);
		}
		const QPushButton* cancel = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel);
		QPushButton* add = nullptr;
		for (QPushButton* button : dialog->findChildren<QPushButton*>()) if (button != cancel) add = button;
		QLineEdit* id = dialog->findChild<QLineEdit*>("portId");
		id->setText("lamp");
		add->click();
		refused = dialog->errorText();
		id->setText("motor");
		add->click();
	});
	ArchEditor editor(window.getModel(), ArchElementItem::metrics());
	QVERIFY(editor.remove("uno.glow", &error));
	emit scene->archPartRequested("uno", QString(), "D5");
	QTRY_COMPARE(scene->selectedArchPart(), QString("uno.motor"));
	QCOMPARE(proposed, QString("d5"));
	QCOMPARE(uses, QStringList() << "digital-in" << "pwm-out");
	QVERIFY(note.contains("lamp.anode"));
	QVERIFY(!refused.isEmpty());
	QCOMPARE(QString::fromStdString(uno()->get_record("motor.type")), QString("pwm-out"));
	QCOMPARE(QString::fromStdString(uno()->get_record("motor.pin")), QString("D5"));
	QCOMPARE(undo->count(), 3);
	QVERIFY(window.archDeleteSelected(&error));
	QVERIFY(uno() && !uno()->has_record("motor.type") && window.getModel()->idToElement("w1"));
}

// EDIT-PROJ-19: the fixes of the findings of the names of a program
void TestSync::test_fixes()
{
	QCOMPARE(PluginDock::fixText("DATA-10", QString()), QString("Write the Constants"));
	QCOMPARE(PluginDock::fixText("DATA-11", "u_mv"), QString("Declare u_mv in Global Initialization"));
	QCOMPARE(PluginDock::fixText("PROG-6", "x_total"), QString("Describe x_total in the Data"));
	QVERIFY(PluginDock::fixText("PROG-3", "x").isEmpty() && PluginDock::fixText("PROG-6", QString()).isEmpty());
	const QString folder = makeProject("fixes", NAMES);
	const QString file = folder + "/meter.graphml";
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, file));
	QStringList subjects;
	for (const PluginDiagnostic& d : window.checkDiagram()) subjects << d.rule + " " + d.subject;
	QVERIFY(subjects.contains("PROG-6 x_total") && subjects.contains("PROG-6 SAMPLE_M") && subjects.contains("DATA-11 u_mv"));
	QVERIFY(subjects.contains("DATA-10 "));
	QString error;
	// the type of the data, one undo step
	const int steps = window.currentTab()->undoStack()->count();
	QVERIFY2(window.fixFinding("DATA-11", "u_mv", file, "idle", &error), qPrintable(error));
	QVERIFY(body(window, "cinit").endsWith("int twice(int v) { int r = TWICE(v); return r; }\nlong u_mv;"));
	QCOMPARE(window.currentTab()->undoStack()->count(), steps + 1);
	// the lines of the program, then nothing to write
	QVERIFY2(window.fixFinding("DATA-10", QString(), file, "cconst", &error), qPrintable(error));
	QVERIFY(body(window, "cconst").contains("K_UV_DEFAULT/ 4883L") && body(window, "cconst").contains("SAMPLE_MS/ 10U"));
	QVERIFY(!window.fixFinding("DATA-10", QString(), file, "cconst", &error));
	subjects.clear();
	for (const PluginDiagnostic& d : window.checkDiagram()) subjects << d.rule + " " + d.subject;
	QVERIFY(!subjects.contains("DATA-11 u_mv") && !subjects.contains("DATA-10 "));
	// a program without the comment gets one
	QVERIFY(window.getModel()->deleteElement(window.getModel()->elementToIndex(window.getModel()->idToElement("cinit"))));
	QVERIFY2(window.fixFinding("DATA-11", "u_mv", file, "idle", &error), qPrintable(error));
	bool made = false;
	for (const Cyberiada::Element* e : window.getModel()->rootDocument()->get_state_machines().front()->get_children()) {
		made = made || (e->get_name() == "Global Initialization" &&
		                static_cast<const Cyberiada::Comment*>(e)->get_body() == "long u_mv;");
	}
	QVERIFY(made);
	// the table of the data at the row of the name
	QVERIFY2(window.fixFinding("PROG-6", "x_total", file, "idle", &error), qPrintable(error));
	DataDocument* table = window.currentData();
	QVERIFY(table);
	const QModelIndex current = table->view()->currentIndex();
	QCOMPARE(table->table()->row(current)->key, QString("x_total"));
	QCOMPARE(current.column(), int(DataTableModel::columnKind));
	QVERIFY(!window.fixFinding("PROG-6", "nothing", file, "idle", &error));
}

// the menu of a finding with a fix asks the window for it
void TestSync::test_fix_menu()
{
	const QString folder = makeProject("menu", NAMES);
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, folder + "/meter.graphml"));
	window.checkDiagram();
	QTreeWidget* list = window.pluginDock()->findChild<QTreeWidget*>();
	QVERIFY(list);
	QTreeWidgetItem* item = nullptr;
	for (int i = 0; i < list->topLevelItemCount() && !item; i++) {
		if (list->topLevelItem(i)->text(1) == "PROG-6") item = list->topLevelItem(i);
	}
	QVERIFY(item);
	QSignalSpy fix(window.pluginDock(), &PluginDock::fixRequested);
	QTimer::singleShot(DIALOG_DELAY_MS, qApp, []() {
		QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
		if (!menu) return;
		menu->setActiveAction(menu->actions().value(0));
		QTest::keyClick(menu, Qt::Key_Return);
	});
	const QPoint at = list->visualItemRect(item).center();
	emit list->customContextMenuRequested(at);
	QTRY_COMPARE(fix.count(), 1);
	QCOMPARE(fix.first().at(0).toString(), QString("PROG-6"));
	QCOMPARE(fix.first().at(1).toString(), QString("x_total"));
	QCOMPARE(QFileInfo(fix.first().at(2).toString()).fileName(), QString("meter.graphml"));
}

L4_TEST_MAIN("sync", TestSync)
#include "l4-sync.moc"
