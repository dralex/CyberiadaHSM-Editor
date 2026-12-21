/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process element library test (see docs/TESTING.md, L4)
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
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSvgRenderer>
#include <QTemporaryDir>

#include "cyberiada_constants.h"
#include "element_library.h"
#include "interface_language.h"
#include "json_text.h"
#include "project_root.h"
#include "settings_manager.h"

// the shipped library, from the tests folder (the working directory)
static const char* const SHIPPED = "../elements";

static void writeFile(const QString& path, const QByteArray& text)
{
	QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write(text);
}

static QByteArray definitionText(const QString& id, const QString& title)
{
	return QString("{\"format\": \"%1\", \"element\": \"%2\", \"kind\": \"passive\", \"title\": \"%3\","
				   " \"ports\": {\"1\": {\"kind\": \"pin\"}}}\n").arg(ELEMENT_FORMAT, id, title).toUtf8();
}

static QStringList origins(const QList<ElementFolder>& folders)
{
	QStringList result;
	for (const ElementFolder& folder: folders) result.append(folder.origin);
	return result;
}

class TestElements: public QObject {
	Q_OBJECT

private slots:
	void init();
	void cleanup();
	void test_object_keys();
	void test_project_root();
	void test_search_path();
	void test_shipped();
	void test_block_diagram();
	void test_override();
	void test_cache();
	void test_language();
	void test_unknown();
};

void TestElements::init()
{
	ElementLibrary& library = ElementLibrary::instance();
	library.setProjectFolder(QString());
	library.setCustomPath(QStringList());
	library.setLanguage(UI_LANGUAGE_SOURCE);
	library.rescan();
}

void TestElements::cleanup()
{
	qunsetenv(ELEMENT_PATH_VARIABLE);
	qunsetenv(DATA_HOME_VARIABLE);
}

// the keys in the order of the text; an array or an object reached through one has none
void TestElements::test_object_keys()
{
	const QString text = "{\"b\": 1, \"a\": {\"z\": [{\"q\": 1}], \"y\": 2, \"x\\\"q\": 3, \"\\u0041\": 4},"
						 " \"c\": {}}";
	QCOMPARE(jsonObjectKeys(text, QStringList()), QStringList() << "b" << "a" << "c");
	QCOMPARE(jsonObjectKeys(text, QStringList() << "a"), QStringList() << "z" << "y" << "x\"q" << "A");
	QVERIFY(jsonObjectKeys(text, QStringList() << "a" << "z").isEmpty());
	QVERIFY(jsonObjectKeys(text, QStringList() << "c").isEmpty());
	QVERIFY(jsonObjectKeys(text, QStringList() << "missing").isEmpty());
	QVERIFY(jsonObjectKeys("[{\"a\": 1}]", QStringList()).isEmpty());
}

// the nearest CYBERIADA.md up from the file, not above the work tree; outside git the
// file's own folder only
void TestElements::test_project_root()
{
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString root = QDir(dir.path()).absolutePath();
	QVERIFY(QDir().mkpath(root + "/repo/.git"));
	writeFile(root + "/CYBERIADA.md", "# above the work tree\n");
	writeFile(root + "/repo/CYBERIADA.md", "# repo\n");
	writeFile(root + "/repo/sub/CYBERIADA.md", "# sub\n");
	writeFile(root + "/repo/sub/deep/x.graphml", "");
	writeFile(root + "/repo/other/y.graphml", "");
	writeFile(root + "/plain/z.graphml", "");
	writeFile(root + "/wt/.git", "gitdir: elsewhere\n");
	writeFile(root + "/wt/CYBERIADA.md", "# a worktree\n");
	writeFile(root + "/wt/a/f.graphml", "");
	QCOMPARE(projectRoot(root + "/repo/sub/deep/x.graphml"), root + "/repo/sub");
	QCOMPARE(projectRoot(root + "/repo/other/y.graphml"), root + "/repo");
	QCOMPARE(projectRoot(root + "/repo/CYBERIADA.md"), root + "/repo");
	QCOMPARE(projectRoot(root + "/wt/a/f.graphml"), root + "/wt");
	QCOMPARE(projectRoot(root + "/plain/z.graphml"), QString());
	QCOMPARE(projectRoot(root + "/CYBERIADA.md"), root);
	QCOMPARE(projectRoot(QString()), QString());
}

// the project first; --element-path replaces the rest, else the variable, the user, the system
void TestElements::test_search_path()
{
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString root = QDir(dir.path()).absolutePath();
	qputenv(ELEMENT_PATH_VARIABLE, QString(root + "/a" + QDir::listSeparator() + QDir::listSeparator() +
										   root + "/b").toLocal8Bit());
	qputenv(DATA_HOME_VARIABLE, QString(root + "/data").toLocal8Bit());
	ElementLibrary& library = ElementLibrary::instance();
	library.setProjectFolder(root + "/project");
	QList<ElementFolder> path = library.searchPath();
	QCOMPARE(origins(path), QStringList() << "project" << "env 1" << "env 2" << "user" << "system" << "system");
	QCOMPARE(path[0].path, root + "/project/elements");
	QCOMPARE(path[1].path, root + "/a");
	QCOMPARE(path[2].path, root + "/b");
	QCOMPARE(path[3].path, QDir(SettingsManager::userDataFolder()).filePath(ELEMENT_FOLDER));
	QVERIFY(path[3].path.startsWith(root + "/data"));
	QVERIFY(path[4].path.endsWith(ELEMENT_SYSTEM_FOLDER));

	library.setCustomPath(QStringList() << root + "/c" << root + "/d");
	path = library.searchPath();
	QCOMPARE(origins(path), QStringList() << "project" << "element-path 1" << "element-path 2");
	QCOMPARE(path[2].path, root + "/d");

	library.setProjectFolder(QString());
	QCOMPARE(origins(library.searchPath()), QStringList() << "element-path 1" << "element-path 2");
}

// every shipped definition reads clean, the ports in the order of the file, the symbols valid
void TestElements::test_shipped()
{
	ElementLibrary& library = ElementLibrary::instance();
	library.setCustomPath(QStringList() << SHIPPED);
	const QStringList ids = library.ids();
	QCOMPARE(ids.size(), QDir(SHIPPED).entryList(QStringList() << "*.json", QDir::Files).size());
	for (const QString& id: ids) {
		const ElementDefinition* def = library.definition(id);
		QVERIFY2(def && def->readable, qPrintable(id));
		QVERIFY2(def->findings.isEmpty(), qPrintable(id + ": " + def->findings.value(0).message));
		QCOMPARE(def->folder.origin, QString("element-path 1"));
		if (def->kind == "board") continue;
		QSvgRenderer* symbol = library.symbol(*def);
		QVERIFY2(symbol && symbol->isValid(), qPrintable(id));
		QCOMPARE(symbol->viewBoxF(), QRectF(0, 0, 24, 24));
	}
	QStringList names;
	for (const ElementPort& port: library.definition("lcd1602-i2c")->ports) names.append(port.name);
	QCOMPARE(names, QStringList() << "VCC" << "GND" << "SDA" << "SCL");
	const ElementDefinition* uno = library.definition("arduino-uno-r3");
	QCOMPARE(uno->port("A1")->number, 15);
	QVERIFY(uno->port("A4")->capabilities.contains("i2c-sda"));
	// the alias is drawn after the name, the name stays the key
	QCOMPARE(uno->port("A4")->alias, QString("SDA"));
	QCOMPARE(uno->portLabel("A5"), QString("A5 / SCL"));
	QCOMPARE(uno->portLabel("D2"), QString("D2"));
	QCOMPARE(uno->portLabel("none"), QString("none"));
	QVERIFY(!uno->port("A4 / SDA"));
	QCOMPARE(library.definition("bbc-microbit-v1")->portLabel("P20"), QString("P20 / SDA"));
	QCOMPARE(uno->headers.value(0).name, QString("digital"));
	QCOMPARE(uno->internal.value(0).name, QString("led13"));
	QVERIFY(!library.symbol(*uno));
	QCOMPARE(library.definition("resistor")->parameter("tolerance")->defaultValue.toInt(), 5);
	QVERIFY(library.definition("resistor")->parameter("R")->defaultValue.isUndefined());
}

// as a block diagram draws them: the ports of the signals, a bus as one port, a board without its
// supply pins and with its bus ports after the pins of their header (ELEMENTS.md, Presentation)
void TestElements::test_block_diagram()
{
	ElementLibrary& library = ElementLibrary::instance();
	library.setCustomPath(QStringList() << SHIPPED);
	auto names = [&library](const QString& id) {
		QStringList found;
		for (const ElementPort& port: library.definition(id)->blockDiagram().ports) found << port.name;
		return found;
	};
	QCOMPARE(names("led"), QStringList() << "anode");
	QCOMPARE(names("button"), QStringList() << "1");
	QCOMPARE(names("speaker"), QStringList() << "IN" << "VCC");
	QCOMPARE(names("pin"), QStringList() << "1");
	QCOMPARE(names("pc"), QStringList() << "USB");
	QCOMPARE(names("boundary"), QStringList() << "1");
	QCOMPARE(names("lcd1602-i2c"), QStringList() << "I2C");
	const ElementDefinition lcd = library.definition("lcd1602-i2c")->blockDiagram();
	const ElementPort* i2c = lcd.port("I2C");
	QVERIFY(i2c);
	QCOMPARE(i2c->kind, QString("i2c"));
	QCOMPARE(i2c->members, QStringList() << "SDA" << "SCL");
	QVERIFY(i2c->shared);
	// a circuit element as it is
	QCOMPARE(names("resistor"), QStringList() << "1" << "2");
	const ElementDefinition uno = library.definition("arduino-uno-r3")->blockDiagram();
	QVERIFY(!uno.port("5V") && !uno.port("GND") && uno.port("USB") && uno.port("D13"));
	QCOMPARE(uno.port("I2C")->members, QStringList() << "A4" << "A5");
	QCOMPARE(uno.port("SPI")->members, QStringList() << "D11" << "D12" << "D13");
	QCOMPARE(uno.port("UART")->members, QStringList() << "D0" << "D1");
	QCOMPARE(uno.headers.value(1).pins.last(), QString("I2C"));
	for (const ElementHeader& header: uno.headers) {
		QVERIFY(!header.pins.contains("5V") && !header.pins.contains("GND"));
	}
	const ElementDefinition microbit = library.definition("bbc-microbit-v1")->blockDiagram();
	QCOMPARE(microbit.port("I2C")->members, QStringList() << "P20" << "P19");
	QVERIFY(!microbit.port("UART"));
}

// a project definition wins; the shipped one is shadowed
void TestElements::test_override()
{
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	writeFile(dir.filePath("elements/button.json"), definitionText("button", "Mine"));
	ElementLibrary& library = ElementLibrary::instance();
	library.setCustomPath(QStringList() << SHIPPED);
	library.setProjectFolder(dir.path());
	const ElementDefinition* button = library.definition("button");
	QVERIFY(button);
	QCOMPARE(button->title, QString("Mine"));
	QCOMPARE(button->folder.origin, QString("project"));
	QList<ElementFile> hidden = library.shadowed("button");
	QCOMPARE(hidden.size(), 1);
	QCOMPARE(hidden[0].folder.origin, QString("element-path 1"));
	QCOMPARE(library.definition("resistor")->folder.origin, QString("element-path 1"));
	// another project reads again
	library.setProjectFolder(QString());
	QCOMPARE(library.definition("button")->title, QString("Button"));
}

// a definition is read once, again after rescan; so is a missing id
void TestElements::test_cache()
{
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	writeFile(dir.filePath("x.json"), definitionText("x", "One"));
	ElementLibrary& library = ElementLibrary::instance();
	library.setCustomPath(QStringList() << dir.path());
	const ElementDefinition* x = library.definition("x");
	QVERIFY(x);
	QCOMPARE(x->ports.value(0).side, QString("left"));
	writeFile(dir.filePath("x.json"), definitionText("x", "Two"));
	writeFile(dir.filePath("y.json"), definitionText("y", "Y"));
	QCOMPARE(library.definition("x"), x);
	QCOMPARE(library.definition("x")->title, QString("One"));
	QCOMPARE(library.ids(), QStringList() << "x" << "y");
	library.rescan();
	QCOMPARE(library.definition("x")->title, QString("Two"));
	QVERIFY(library.definition("y"));
}

// the texts through i18n/<code>.json of the definition's folder
void TestElements::test_language()
{
	ElementLibrary& library = ElementLibrary::instance();
	library.setCustomPath(QStringList() << SHIPPED);
	library.setLanguage("ru");
	const ElementDefinition* resistor = library.definition("resistor");
	QCOMPARE(library.text(*resistor, "Resistor"), QString::fromUtf8("Резистор"));
	QCOMPARE(library.text(*resistor, "no such text"), QString("no such text"));
	QVERIFY(resistor->findings.isEmpty());

	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	writeFile(dir.filePath("x.json"), definitionText("x", "A"));
	writeFile(dir.filePath("i18n/ru.json"), "{\"A\": 1}\n");
	library.setCustomPath(QStringList() << dir.path());
	const ElementDefinition* x = library.definition("x");
	QCOMPARE(x->findings.size(), 1);
	QCOMPARE(x->findings[0].rule, QString("element-i18n"));
	QCOMPARE(library.text(*x, "A"), QString("A"));

	library.setCustomPath(QStringList() << SHIPPED);
	library.setLanguage(UI_LANGUAGE_SOURCE);
	QCOMPARE(library.text(*library.definition("resistor"), "Resistor"), QString("Resistor"));
}

// an id names a file of a folder, never a path
void TestElements::test_unknown()
{
	ElementLibrary& library = ElementLibrary::instance();
	library.setCustomPath(QStringList() << SHIPPED);
	QVERIFY(!library.definition("nothing"));
	QVERIFY(!library.definition("../elements/button"));
	QVERIFY(!library.definition(QString()));
	QVERIFY(!library.definition(".button"));
	QVERIFY(library.shadowed("nothing").isEmpty());
}

#include "l4_runner.h"
L4_TEST_MAIN("elements", TestElements)
#include "l4-elements.moc"
