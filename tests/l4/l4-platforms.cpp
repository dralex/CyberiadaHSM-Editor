/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The platform catalog, the execution context and their places in the window (docs/ARCH.md)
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
#include <QAbstractItemView>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QTemporaryDir>

#include "arch_layout.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_properties_widget.h"
#include "dialogs/new_project_dialog.h"
#include "element_library.h"
#include "execution_context.h"
#include "platform_catalog.h"
#include "project_maker.h"
#include "smeditor_window.h"

static void writeFile(const QString& path, const QByteArray& text)
{
	QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(text);
}

static QByteArray readFile(const QString& path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(no file)");
}

class TestPlatforms: public QObject {
	Q_OBJECT

private slots:
	void init();
	void cleanup();
	void test_search_path();
	void test_project_hal();
	void test_platform_of();
	void test_declared_builtin();
	void test_program_properties();
	void test_arch_properties();
	void test_dialog_lists();
	void test_new_project();
	void test_arch_tools();

private:
	// the rows under the group as "name: value", (no group ...) without it
	static QStringList rows(CyberiadaSMPropertiesWidget& view, const QString& group);
};

void TestPlatforms::init()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
}

void TestPlatforms::cleanup()
{
	PlatformCatalog::instance().setCustomPath(QStringList());
	PlatformCatalog::instance().setPluginPath(QList<PlatformFolder>());
	qunsetenv(PLATFORM_PATH_VARIABLE);
}

QStringList TestPlatforms::rows(CyberiadaSMPropertiesWidget& view, const QString& group)
{
	QList<QtProperty*> pending = view.properties();
	while (!pending.isEmpty()) {
		QtProperty* p = pending.takeFirst();
		if (p->propertyName() != group) {
			pending << p->subProperties();
			continue;
		}
		QStringList result;
		for (QtProperty* row: p->subProperties()) {
			result << row->propertyName() + ": " + row->valueText();
			for (QtProperty* inner: row->subProperties()) {
				result << "  " + inner->propertyName() + ": " + inner->valueText();
			}
		}
		return result;
	}
	return QStringList() << "(no group " + group + ")";
}

void TestPlatforms::test_search_path()
{
	QTemporaryDir dir;
	writeFile(dir.filePath("env/ArduinoUno/platform.json"), "{\"id\": \"ArduinoUno\", \"language\": \"first\"}");
	writeFile(dir.filePath("plugin/ArduinoUno/platform.json"), "{\"id\": \"ArduinoUno\", \"language\": \"second\"}");
	writeFile(dir.filePath("plugin/Other/platform.json"), "{\"id\": \"Other\", \"ignore\": []}");
	PlatformCatalog& catalog = PlatformCatalog::instance();
	catalog.setCustomPath(QStringList());
	qputenv(PLATFORM_PATH_VARIABLE, QFile::encodeName(dir.filePath("env")));
	catalog.setPluginPath(QList<PlatformFolder>() << PlatformFolder{"plugin p", dir.filePath("plugin")});
	QCOMPARE(catalog.ids(), QStringList() << "ArduinoUno" << "Other");
	QVERIFY(catalog.platform("ArduinoUno"));
	QCOMPARE(catalog.platform("ArduinoUno")->language, QString("first"));
	QCOMPARE(catalog.platform("ArduinoUno")->folder.origin, QString("env 1"));
	// no field: the default line; an empty list: nothing
	QCOMPARE(catalog.platform("ArduinoUno")->ignore, QStringList() << PLATFORM_IGNORE_DEFAULT);
	QVERIFY(catalog.platform("Other")->ignore.isEmpty());
	// an id is no path
	QVERIFY(!catalog.description("../plugin/Other"));
	QVERIFY(!catalog.description(""));
	QVERIFY(!catalog.description("None"));
	// --platform-path replaces both
	catalog.setCustomPath(QStringList() << "platforms/good");
	QCOMPARE(catalog.ids(), QStringList() << "ArduinoUno" << "Console" << "MicrobitV1");
	QCOMPARE(catalog.platform("ArduinoUno")->language, QString("C"));
	// a broken one is found and not used
	catalog.setCustomPath(QStringList() << "platforms/broken");
	QVERIFY(catalog.description("Syntax"));
	QVERIFY(!catalog.platform("Syntax"));
	QCOMPARE(catalog.description("Syntax")->findings.first().line, 3);
}

void TestPlatforms::test_project_hal()
{
	QTemporaryDir dir;
	PlatformCatalog& catalog = PlatformCatalog::instance();
	writeFile(dir.filePath("hal/ArduinoUno.json"),
			  "{\"components\": {\"timer\": {}, \"errors\": {}}, \"drivers\": {\"led\": {\"events\": {\"OUT\": {}}}}}");
	QVERIFY(QDir().mkpath(dir.filePath("diagrams/deep")));
	// of the folder of the diagram or of its parent, no further
	const QStringList files = { "a.graphml", "diagrams/a.graphml" };
	for (const QString& file: files) {
		const PlatformDescription p = catalog.forFile("ArduinoUno", dir.filePath(file));
		QCOMPARE(QFileInfo(p.hal).fileName(), QString("ArduinoUno.json"));
		// the module and the driver of the name of the platform's are replaced in place
		QCOMPARE(p.modules.size(), 3);
		QCOMPARE(p.modules.at(0).name, QString("timer"));
		QVERIFY(p.modules.at(0).project && p.modules.at(0).events.isEmpty());
		QCOMPARE(p.modules.at(2).name, QString("errors"));
		QVERIFY(p.driver("led")->raises("OUT"));
		QVERIFY(!p.driver("button")->project);
	}
	QVERIFY(catalog.forFile("ArduinoUno", dir.filePath("diagrams/deep/a.graphml")).hal.isEmpty());
	QVERIFY(catalog.forFile("ArduinoUno", QString()).hal.isEmpty());
	// the description itself is as it was
	QVERIFY(catalog.platform("ArduinoUno")->driver("led")->events.isEmpty());
	// a broken HAL: its finding, the platform without it
	writeFile(dir.filePath("hal/MicrobitV1.json"), "{\n  \"drivers\": [}\n");
	const PlatformDescription broken = catalog.forFile("MicrobitV1", dir.filePath("a.graphml"));
	QVERIFY(broken.readable && broken.hal.isEmpty());
	QCOMPARE(broken.findings.size(), 1);
	QCOMPARE(broken.findings.first().line, 2);
	writeFile(dir.filePath("hal/Console.json"), "{\"platform\": \"ArduinoUno\"}");
	QCOMPARE(catalog.forFile("Console", dir.filePath("a.graphml")).findings.size(), 1);
}

void TestPlatforms::test_platform_of()
{
	CyberiadaSMModel model(nullptr);
	QVERIFY(model.loadDocument("projects/box/box.graphml"));
	const QString file = model.documentPath();
	QVERIFY(ExecutionContext::platformOf(model.rootDocument(), file).readable);
	QVERIFY(ExecutionContext::platformOf(model.rootDocument(), file).driver("speaker"));
	// of another language: a program of another tool
	QModelIndex root = model.elementToIndex(model.rootDocument());
	QVERIFY(model.updateMetainformation(root, METAINFORMATION_KEY_PLATFORM_LANGUAGE, "arduino-cpp"));
	QVERIFY(!ExecutionContext::platformOf(model.rootDocument(), file).readable);
	QVERIFY(model.removeMetainformation(root, METAINFORMATION_KEY_PLATFORM_LANGUAGE));
	QVERIFY(ExecutionContext::platformOf(model.rootDocument(), file).readable);
	QVERIFY(model.updateMetainformation(root, METAINFORMATION_KEY_PLATFORM, "None"));
	QVERIFY(!ExecutionContext::platformOf(model.rootDocument(), file).readable);
}

void TestPlatforms::test_declared_builtin()
{
	CyberiadaSMModel model(nullptr);
	QVERIFY(model.loadDocument("projects/box/box.graphml"));
	const PlatformDescription platform = ExecutionContext::platformOf(model.rootDocument(), model.documentPath());
	const ExecutionContext context = ExecutionContext::ofProgram(platform, model.rootDocument()->get_state_machines().front());
	// the module and the constants are no instances; the built-in of the program is one
	QStringList ids;
	for (const ContextInstance& i: context.instances()) ids << i.id;
	QCOMPARE(ids, QStringList() << "led13" << "ok" << "lamp" << "beeper" << "display" << "blink");
	// a software part has no element
	QVERIFY(context.instance("blink") && context.instance("blink")->driver.software);
	const ContextInstance* led = context.instance("led13");
	QVERIFY(led && led->builtin && !led->element.isEmpty());
	QCOMPARE(led->values, NamedValues() << qMakePair(QString("pin"), QString("13"))
										<< qMakePair(QString("activeLow"), QString("1")));
	QCOMPARE(context.instance("ok")->title, QString("The OK button"));
	QVERIFY(!context.instance("constants"));
}

void TestPlatforms::test_program_properties()
{
	CyberiadaSMModel model(nullptr);
	CyberiadaSMEditorScene scene(&model);
	CyberiadaSMPropertiesWidget view;
	view.setModel(&model);
	view.setScene(&scene);
	QVERIFY(model.loadDocument("projects/box/box.graphml"));
	scene.loadScene();
	view.slotElementSelected(model.elementToIndex(model.rootDocument()));
	const QStringList context = rows(view, "Execution Context");
	QVERIFY(context.contains("timer: module"));
	QVERIFY(context.contains("  TIMER_ELAPSED: event"));
	QVERIFY(context.contains("ok: button, pin 7"));
	QVERIFY(context.contains("  ok.CLICK: event"));
	QVERIFY(context.contains("  ok.pressed(): method, returns int"));
	// a module's method is of its object; a software part is listed as any instance
	QVERIFY(context.contains("serial: module, events typed in"));
	QVERIFY(context.contains("  serial.print(const char * s): method"));
	QVERIFY(context.contains("blink: countdown"));
	QVERIFY(context.contains("  blink.start(unsigned long ms): method"));
	QVERIFY(context.contains("  beeper.tone(unsigned hz): method"));
	// not described: no section
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/broken");
	view.slotElementSelected(QModelIndex());
	view.slotElementSelected(model.elementToIndex(model.rootDocument()));
	QCOMPARE(rows(view, "Execution Context"), QStringList() << "(no group Execution Context)");
}

void TestPlatforms::test_arch_properties()
{
	CyberiadaSMModel model(nullptr);
	CyberiadaSMEditorScene scene(&model);
	CyberiadaSMPropertiesWidget view;
	view.setModel(&model);
	view.setScene(&scene);
	QVERIFY(model.loadDocument("diagrams/arch-voltmeter.graphml"));
	scene.loadScene();
	view.slotElementSelected(model.elementToIndex(model.rootDocument()));
	QVERIFY(rows(view, "Execution Context").contains("in15: pin, pin 15"));
	view.slotElementSelected(model.elementToIndex(model.idToElement("buttonA")));
	QCOMPARE(rows(view, "In the Programs").first(), QString("buttonA: button, pin 2, activeHigh 0"));
	QVERIFY(rows(view, "In the Programs").contains("  buttonA.CLICK: event"));
	// a passive element is of no driver
	view.slotElementSelected(model.elementToIndex(model.idToElement("R1")));
	QCOMPARE(rows(view, "In the Programs"), QStringList() << "(no group In the Programs)");
}

void TestPlatforms::test_dialog_lists()
{
	NewProjectDialog dialog(QDir::tempPath());
	CyberiadaSMEditorWindow::addBoardItems(dialog.boards());
	QVERIFY(CyberiadaSMEditorWindow::addPlatformItems(dialog.platforms(), dialog.boards()));
	// nothing chosen at first: the field reads (none)
	QCOMPARE(dialog.project().platform, QString());
	QCOMPARE(dialog.project().board, QString());
	QCOMPARE(dialog.platforms()->lineEdit()->placeholderText(), QString("(none)"));
	QVERIFY(!dialog.findChild<QLabel*>("projectNoPlatforms"));
	// each with the title of its board, the id as the data
	QStringList texts, ids;
	for (int i = 0; i < dialog.platforms()->count(); i++) {
		texts << dialog.platforms()->itemText(i);
		ids << dialog.platforms()->itemData(i).toString();
	}
	QCOMPARE(texts, QStringList() << QString::fromUtf8("ArduinoUno · Arduino Uno R3") << QString::fromUtf8("Console · no board")
			 << QString::fromUtf8("MicrobitV1 · BBC micro:bit v1"));
	QCOMPARE(ids, QStringList() << "ArduinoUno" << "Console" << "MicrobitV1");
	// the board follows the platform, chosen or typed, and is the only one listed
	auto boards = [&dialog]() {
		QStringList listed;
		for (int i = 0; i < dialog.boards()->count(); i++) listed << dialog.boards()->itemData(i).toString();
		return listed;
	};
	const QStringList all = QStringList() << "" << "arduino-uno-r3" << "bbc-microbit-v1";
	QCOMPARE(boards(), all);
	dialog.platforms()->setCurrentIndex(0);
	QCOMPARE(dialog.project().platform, QString("ArduinoUno"));
	QCOMPARE(dialog.project().board, QString("arduino-uno-r3"));
	QCOMPARE(boards(), QStringList() << "" << "arduino-uno-r3");
	QCOMPARE(dialog.boards()->currentText(), QString("Arduino Uno R3"));
	QVERIFY(!dialog.boards()->itemIcon(1).isNull());
	QVERIFY(dialog.grab().save(QT_TESTCASE_BUILDDIR "/tests/new-project-board.png"));
	// (none) stays to choose: an architecture without the board
	dialog.boards()->setCurrentIndex(0);
	QCOMPARE(dialog.project().platform, QString("ArduinoUno"));
	QCOMPARE(dialog.project().board, QString());
	dialog.platforms()->setEditText("MicrobitV1");
	QCOMPARE(dialog.project().board, QString("bbc-microbit-v1"));
	QCOMPARE(boards(), QStringList() << "" << "bbc-microbit-v1");
	dialog.platforms()->setEditText("Console");
	QCOMPARE(dialog.project().board, QString());
	QCOMPARE(boards(), QStringList() << "");
	// another one leaves the board as chosen, among all of them
	dialog.platforms()->setCurrentIndex(0);
	dialog.platforms()->setEditText("My Board");
	QCOMPARE(dialog.project().platform, QString("My Board"));
	QCOMPARE(dialog.project().board, QString("arduino-uno-r3"));
	QCOMPARE(boards(), all);
	// a typed platform keeps the board free
	dialog.boards()->setCurrentIndex(dialog.boards()->findData("bbc-microbit-v1"));
	QCOMPARE(dialog.project().platform, QString("My Board"));
	// the field cleared: the board stays and chooses no platform again
	dialog.platforms()->setEditText("MicrobitV1");
	dialog.platforms()->setEditText(QString());
	QCOMPARE(dialog.project().platform, QString());
	QCOMPARE(dialog.project().board, QString("bbc-microbit-v1"));
	QCOMPARE(boards(), all);
	// a board chosen with no platform: the one platform naming it, also the entry shown before
	dialog.boards()->setCurrentIndex(dialog.boards()->findData("arduino-uno-r3"));
	QCOMPARE(dialog.project().platform, QString("ArduinoUno"));
	QCOMPARE(dialog.platforms()->currentText(), QString::fromUtf8("ArduinoUno · Arduino Uno R3"));
	QCOMPARE(boards(), QStringList() << "" << "arduino-uno-r3");
	QCOMPARE(dialog.project().board, QString("arduino-uno-r3"));
	dialog.platforms()->setEditText(QString());
	dialog.boards()->setCurrentIndex(0);
	QCOMPARE(dialog.project().platform, QString());
	dialog.boards()->setCurrentIndex(dialog.boards()->findData("bbc-microbit-v1"));
	QCOMPARE(dialog.project().platform, QString("MicrobitV1"));
	QVERIFY(dialog.grab().save(QT_TESTCASE_BUILDDIR "/tests/new-project-platforms.png"));
	// the same by the keys in the popup, the list filled again while it tells the choice
	dialog.platforms()->setEditText(QString());
	dialog.boards()->setCurrentIndex(0);
	dialog.show();
	dialog.boards()->showPopup();
	QTest::keyClick(dialog.boards()->view(), Qt::Key_Down);
	QTest::keyClick(dialog.boards()->view(), Qt::Key_Down);
	QTest::keyClick(dialog.boards()->view(), Qt::Key_Return);
	QCOMPARE(dialog.project().platform, QString("MicrobitV1"));
	QCOMPARE(dialog.project().board, QString("bbc-microbit-v1"));
	QCOMPARE(boards(), QStringList() << "" << "bbc-microbit-v1");
	dialog.hide();
	// none described: an empty list and the line under it
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/none");
	NewProjectDialog empty(QDir::tempPath());
	CyberiadaSMEditorWindow::addBoardItems(empty.boards());
	QVERIFY(!CyberiadaSMEditorWindow::addPlatformItems(empty.platforms(), empty.boards()));
	QCOMPARE(empty.platforms()->count(), 0);
	empty.setPlatformNote(CyberiadaSMEditorWindow::noPlatformsText());
	QVERIFY(empty.findChild<QLabel*>("projectNoPlatforms"));
	QVERIFY(empty.grab().save(QT_TESTCASE_BUILDDIR "/tests/new-project-no-platforms.png"));
	// a board alone chooses no platform then
	empty.boards()->setCurrentIndex(empty.boards()->findData("arduino-uno-r3"));
	QCOMPARE(empty.project().platform, QString());
}

void TestPlatforms::test_new_project()
{
	QTemporaryDir dir;
	NewProject what;
	what.folder = dir.path();
	what.name = "lamp";
	what.platform = "ArduinoUno";
	what.git = false;
	QString error;
	QVERIFY2(ProjectMaker(what).make(&error), qPrintable(error));
	QCOMPARE(readFile(dir.filePath("lamp/.gitignore")), QByteArray("build/\narduino/\n"));
	CyberiadaSMModel model(nullptr);
	QVERIFY(model.loadDocument(dir.filePath("lamp/lamp.graphml")));
	QCOMPARE(QString::fromStdString(model.rootDocument()->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)),
			 QString("C"));
	// a platform of no description: the text alone, the default line
	what.name = "other";
	what.platform = "Unknown";
	QVERIFY2(ProjectMaker(what).make(&error), qPrintable(error));
	QCOMPARE(readFile(dir.filePath("other/.gitignore")), QByteArray("build/\n"));
	QVERIFY(model.loadDocument(dir.filePath("other/other.graphml")));
	QVERIFY(model.rootDocument()->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE).empty());
}

void TestPlatforms::test_arch_tools()
{
	CyberiadaSMEditorWindow window;
	window.resize(1200, 800);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
	QVERIFY(window.openFile("diagrams/arch-min.graphml"));
	auto shown = [&window](const QString& type) {
		QAction* a = window.findChild<QAction*>("actionArchElement-" + type);
		return a && a->isVisible();
	};
	// the board of the platform, what it drives, the symbols, what the document has
	QVERIFY(shown("arduino-uno-r3") && shown("button") && shown("led") && shown("lcd1602-i2c"));
	QVERIFY(shown("power") && shown("ground") && shown("pin") && shown("system"));
	QVERIFY(shown("resistor") && shown("socket"));
	QVERIFY(!shown("bbc-microbit-v1") && !shown("battery") && !shown("speaker"));
	// one of More... is in the toolbar while it is in hand
	QAction* more = window.findChild<QAction*>("actionArchMore");
	QAction* battery = nullptr;
	for (QAction* a: more->menu()->actions()) {
		if (a->text().endsWith("(battery)")) battery = a;
	}
	QVERIFY(battery);
	battery->trigger();
	QVERIFY(shown("battery"));
	QCOMPARE(window.getScene()->archToolElementType(), QString("battery"));
	// without a described platform: the whole library
	QVERIFY(window.openFile("diagrams/arch-systems.graphml"));
	QVERIFY(shown("bbc-microbit-v1") && shown("speaker") && shown("battery"));
	// a block diagram: no circuit element, no junction, in More... neither (EDIT-ARCH-38)
	QVERIFY(window.openFile("projects/blocks/box-blocks.graphml"));
	QVERIFY(window.currentTab()->modeMarker().startsWith(" [arch, block]"));
	QVERIFY(shown("arduino-uno-r3") && shown("button") && shown("led") && shown("pin") && shown("speaker"));
	QVERIFY(!shown("power") && !shown("ground") && !shown("resistor") && !shown("socket") && !shown("battery"));
	QVERIFY(!window.findChild<QAction*>("actionArchJunction")->isVisible());
	QVERIFY(window.findChild<QAction*>("actionArchWire")->isVisible());
	emit more->menu()->aboutToShow();
	for (QAction* a: more->menu()->actions()) {
		if (a->text().endsWith("(resistor)") || a->text().endsWith("(ground)")) QVERIFY(!a->isVisible());
		if (a->text().endsWith("(led)")) QVERIFY(a->isVisible());
	}
	// back in a circuit, they are again
	QVERIFY(window.openFile("diagrams/arch-min.graphml"));
	QVERIFY(window.findChild<QAction*>("actionArchJunction")->isVisible() && shown("resistor"));
	QCOMPARE(window.currentTab()->modeMarker(), QString(" [arch]"));
}

#include "l4_runner.h"
L4_TEST_MAIN("platforms", TestPlatforms)
#include "l4-platforms.moc"
