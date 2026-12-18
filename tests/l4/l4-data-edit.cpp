/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * L4: the edits of a JSON text and of a data description (EDIT-DATA-11, EDIT-DATA-12)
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

#include "data_edit.h"
#include "json_edit.h"

// the text around a value as an author writes it: the members on several lines, two of one line
static const char* const WRAPPED =
	"{\n"
	"    \"format\": \"Cyberiada-Data-0.1\",\n"
	"    \"quantities\": {\n"
	"        \"k\": {\"tex\": \"k\", \"unit\": \"mV\", \"kind\": \"measured\",\n"
	"              \"value\": 4.883, \"uncertainty\": 0.005,\n"
	"              \"source\": \"record:local/first\"},\n"
	"        \"R1\": {\"tex\": \"R_1\", \"unit\": \"kOhm\", \"kind\": \"given\", \"from\": \"R1.R\"}\n"
	"    },\n"
	"    \"code\": {\n"
	"        \"K_UV\": {\"quantity\": \"k\", \"role\": \"constant\", \"type\": \"long\", \"unit\": \"uV\"},\n"
	"        \"n\": {\"quantity\": \"k\", \"role\": \"column\"}\n"
	"    }\n"
	"}\n";

class TestDataEdit: public QObject {
	Q_OBJECT

private slots:
	void test_json_data();
	void test_json();
	void test_json_refused();
	void test_quantity_data();
	void test_quantity();
	void test_code_data();
	void test_code();
	void test_names();
	void test_removed();
	void test_stores();
	void test_one_place();
	void test_replacements();

private:
	// the lines of the text that are not of the first one, and the other way round
	static QString changed(const QString& before, const QString& after);
};

QString TestDataEdit::changed(const QString& before, const QString& after)
{
	QStringList gone = before.split('\n'), come;
	for (const QString& line: after.split('\n')) {
		if (!gone.removeOne(line)) come << "+" + line.trimmed();
	}
	for (QString& line: gone) line = "-" + line.trimmed();
	return (gone + come).join('|');
}

void TestDataEdit::test_json_data()
{
	QTest::addColumn<QString>("text");
	QTest::addColumn<QString>("verb");
	QTest::addColumn<QString>("path");
	QTest::addColumn<QString>("value");
	QTest::addColumn<QString>("expected");

	QTest::newRow("another value") << "{ \"a\" : 1,\n\"b\":2 }" << "set" << "a" << "10" << "{ \"a\" : 10,\n\"b\":2 }";
	QTest::newRow("the same value") << "{\"a\": 1}" << "set" << "a" << "1" << "{\"a\": 1}";
	QTest::newRow("a nested value") << "{\"a\": {\"b\": [1, 2]}}" << "set" << "a/b" << "[3, 4]" << "{\"a\": {\"b\": [3, 4]}}";
	QTest::newRow("a new member of a line") << "{\"a\": 1, \"b\": 2}" << "set" << "c" << "3" << "{\"a\": 1, \"b\": 2, \"c\": 3}";
	QTest::newRow("a new member of a dense line") << "{\"a\":1,\"b\":2}" << "set" << "c" << "3" << "{\"a\":1,\"b\":2,\"c\":3}";
	QTest::newRow("a new member on its line") << "{\n  \"a\": 1,\n  \"b\": 2\n}" << "set" << "c" << "3" << "{\n  \"a\": 1,\n  \"b\": 2,\n  \"c\": 3\n}";
	QTest::newRow("a new member after two lines") << "{\"a\": 1,\n \"b\": 2, \"c\": 3}" << "set" << "d" << "4" << "{\"a\": 1,\n \"b\": 2, \"c\": 3, \"d\": 4}";
	QTest::newRow("into an empty text") << "{}" << "set" << "a" << "1" << "{\"a\": 1}";
	QTest::newRow("into an empty object of a line") << "{\"a\": {}}" << "set" << "a/b" << "1" << "{\"a\": {\"b\": 1}}";
	QTest::newRow("into an empty object on its line") << "{\n  \"a\": {}\n}" << "set" << "a/b" << "1" << "{\n  \"a\": {\n    \"b\": 1\n  }\n}";
	QTest::newRow("into a new object") << "{\n  \"a\": 1\n}" << "set" << "b/c" << "1" << "{\n  \"a\": 1,\n  \"b\": {\n    \"c\": 1\n  }\n}";
	QTest::newRow("a tab indent") << "{\n\t\"a\": {}\n}" << "set" << "a/b" << "1" << "{\n\t\"a\": {\n\t\t\"b\": 1\n\t}\n}";

	QTest::newRow("an object as the ones beside it") << "{\"q\": {\n \"a\": {\"x\": 0}}}" << "add" << "q/b" << "" << "{\"q\": {\n \"a\": {\"x\": 0},\n \"b\": {\"x\": 1, \"y\": 2}}}";
	QTest::newRow("an object of lines") << "{\n  \"a\": {\n    \"x\": 0\n  }\n}" << "add" << "b" << ""
		<< "{\n  \"a\": {\n    \"x\": 0\n  },\n  \"b\": {\n    \"x\": 1,\n    \"y\": 2\n  }\n}";
	QTest::newRow("a dense object") << "{\"a\":{\"x\":0,\"y\":0}}" << "add" << "b" << "" << "{\"a\":{\"x\":0,\"y\":0}, \"b\":{\"x\":1,\"y\":2}}";

	QTest::newRow("the first of a line") << "{\"a\": 1, \"b\": 2}" << "remove" << "a" << "" << "{\"b\": 2}";
	QTest::newRow("the last of a line") << "{\"a\": 1, \"b\": 2}" << "remove" << "b" << "" << "{\"a\": 1}";
	QTest::newRow("the middle of a line") << "{\"a\": 1, \"b\": 2, \"c\": 3}" << "remove" << "b" << "" << "{\"a\": 1, \"c\": 3}";
	QTest::newRow("the only one") << "{\n  \"a\": 1\n}" << "remove" << "a" << "" << "{}";
	QTest::newRow("a line alone") << "{\n  \"a\": 1,\n  \"b\": 2,\n  \"c\": 3\n}" << "remove" << "b" << "" << "{\n  \"a\": 1,\n  \"c\": 3\n}";
	QTest::newRow("the last line") << "{\n  \"a\": 1,\n  \"b\": 2\n}" << "remove" << "b" << "" << "{\n  \"a\": 1\n}";
	QTest::newRow("the end of a line") << "{\"a\": 1, \"b\": 2,\n \"c\": 3}" << "remove" << "b" << "" << "{\"a\": 1,\n \"c\": 3}";
	QTest::newRow("the start of a line") << "{\"a\": 1,\n \"b\": 2, \"c\": 3}" << "remove" << "b" << "" << "{\"a\": 1,\n \"c\": 3}";

	QTest::newRow("another key") << "{\"a\": {\"b\" : 1}}" << "rename" << "a/b" << "c" << "{\"a\": {\"c\" : 1}}";
	QTest::newRow("a key with a quote") << "{\"a\": 1}" << "rename" << "a" << "x\"y" << "{\"x\\\"y\": 1}";
	QTest::newRow("the first already") << "{\"a\": 1, \"b\": 2}" << "first" << "a" << "" << "{\"a\": 1, \"b\": 2}";
	QTest::newRow("to the first place") << "{\"a\": 1,\n \"b\": 2, \"c\": 3}" << "first" << "c" << "" << "{\"c\": 3,\n \"a\": 1, \"b\": 2}";
}

void TestDataEdit::test_json()
{
	QFETCH(QString, text);
	QFETCH(QString, verb);
	QFETCH(QString, path);
	QFETCH(QString, value);
	QFETCH(QString, expected);

	JsonEdit edit(text);
	const QStringList keys = path.split('/');
	if (verb == "set") QVERIFY(edit.set(keys, value));
	else if (verb == "add") QVERIFY(edit.add(keys, JsonEdit::Members() << qMakePair(QString("x"), QString("1")) << qMakePair(QString("y"), QString("2"))));
	else if (verb == "remove") QVERIFY(edit.remove(keys));
	else if (verb == "rename") QVERIFY(edit.rename(keys, value));
	else QVERIFY(edit.moveFirst(keys));
	QCOMPARE(edit.text(), expected);
	QVERIFY(checkJson(edit.text()).ok);
	QCOMPARE(edit.replacements().isEmpty(), text == expected);
}

void TestDataEdit::test_json_refused()
{
	QVERIFY(!JsonEdit("{\"a\": }").isValid());
	QVERIFY(!JsonEdit("42").isValid());
	QVERIFY(!JsonEdit("[1]").set(QStringList() << "a", "1"));
	JsonEdit edit("{\"a\": 1, \"b\": 2}");
	QVERIFY(!edit.set(QStringList() << "a" << "b", "1"));
	QVERIFY(!edit.add(QStringList() << "a", JsonEdit::Members()));
	QVERIFY(!edit.remove(QStringList() << "c"));
	QVERIFY(!edit.rename(QStringList() << "a", "b"));
	QVERIFY(!edit.moveFirst(QStringList() << "c"));
	QVERIFY(edit.replacements().isEmpty());
	QCOMPARE(JsonEdit::quoted("a\"\\\n\t\x01"), QString("\"a\\\"\\\\\\n\\t\\u0001\""));
}

void TestDataEdit::test_quantity_data()
{
	QTest::addColumn<QString>("id");
	QTest::addColumn<QString>("field");
	QTest::addColumn<QString>("value");
	// the changed lines, or the reason after a !
	QTest::addColumn<QString>("expected");

	const QString k = "-\"value\": 4.883, \"uncertainty\": 0.005,|+";
	QTest::newRow("a number") << "k" << "value" << "4.9 " << k + "\"value\": 4.9,";
	QTest::newRow("a number and its uncertainty") << "k" << "value" << QString::fromUtf8("4.9 \u00b1 0.01") << k + "\"value\": 4.9, \"uncertainty\": 0.01,";
	QTest::newRow("the sign typed") << "k" << "value" << "4.9+-0.01" << k + "\"value\": 4.9, \"uncertainty\": 0.01,";
	QTest::newRow("the same") << "k" << "value" << "4.883 +- 0.005" << "";
	QTest::newRow("not as JSON writes it") << "k" << "value" << ".5 +- 5e-2" << k + "\"value\": 0.5, \"uncertainty\": 5e-2,";
	QTest::newRow("no value") << "k" << "value" << "" << "-\"value\": 4.883, \"uncertainty\": 0.005,";
	QTest::newRow("a comma") << "k" << "value" << "4,9" << "!'4,9' is not a number";
	QTest::newRow("no number") << "k" << "value" << "nan" << "!'nan' is not a number";
	QTest::newRow("a bad uncertainty") << "k" << "value" << "4 +- x" << "!'x' is not a number";
	QTest::newRow("a negative uncertainty") << "k" << "value" << "4 +- -1" << "!a negative uncertainty";
	QTest::newRow("a parameter of a measured one") << "k" << "value" << "R2.R" << "!only a given quantity takes a parameter of the architecture";
	const QString r1 = "-\"R1\": {\"tex\": \"R_1\", \"unit\": \"kOhm\", \"kind\": \"given\", \"from\": \"R1.R\"}|+\"R1\": {\"tex\": \"R_1\", \"unit\": \"kOhm\", \"kind\": ";
	QTest::newRow("a parameter") << "R1" << "value" << "box.graphml#R2.R" << r1 + "\"given\", \"from\": \"box.graphml#R2.R\"}";
	QTest::newRow("a number for a parameter") << "R1" << "value" << "22" << r1 + "\"given\", \"value\": 22}";
	QTest::newRow("computed") << "k" << "kind" << "derived"
		<< "-\"k\": {\"tex\": \"k\", \"unit\": \"mV\", \"kind\": \"measured\",|-\"value\": 4.883, \"uncertainty\": 0.005,|+\"k\": {\"tex\": \"k\", \"unit\": \"mV\", \"kind\": \"derived\",";
	QTest::newRow("measured") << "R1" << "kind" << "measured" << r1 + "\"measured\"}";
	QTest::newRow("no kind") << "k" << "kind" << "guess" << "!the kind 'guess' is not one of: given, measured, method, observed, derived";
	QTest::newRow("a unit") << "k" << "unit" << "V" << "-\"k\": {\"tex\": \"k\", \"unit\": \"mV\", \"kind\": \"measured\",|+\"k\": {\"tex\": \"k\", \"unit\": \"V\", \"kind\": \"measured\",";
	QTest::newRow("no unit") << "k" << "unit" << "volt" << "!unknown unit 'volt'";
	QTest::newRow("a removed unit") << "k" << "unit" << " " << "!a quantity needs its unit";
	QTest::newRow("a range") << "R1" << "range" << "0 ... 100" << r1 + "\"given\", \"from\": \"R1.R\", \"range\": [0, 100]}";
	QTest::newRow("a range as JSON") << "R1" << "range" << "[-1.5, 100]" << r1 + "\"given\", \"from\": \"R1.R\", \"range\": [-1.5, 100]}";
	QTest::newRow("a range the other way") << "R1" << "range" << "5 ... 1" << "!5 is more than 1";
	QTest::newRow("no range") << "R1" << "range" << "5" << "!'5' is not a range: 0 ... 1023";
	QTest::newRow("a title") << "R1" << "title" << "The \"upper\" one" << r1 + "\"given\", \"from\": \"R1.R\", \"title\": \"The \\\"upper\\\" one\"}";
	QTest::newRow("no storage") << "R1" << "storage" << "flash" << "!the storage 'flash' is not one of: build, persistent";
	QTest::newRow("no field") << "k" << "formula" << "x" << "!a quantity has no field 'formula'";
	QTest::newRow("no quantity") << "x" << "unit" << "V" << "!no quantity 'x'";
}

void TestDataEdit::test_quantity()
{
	QFETCH(QString, id);
	QFETCH(QString, field);
	QFETCH(QString, value);
	QFETCH(QString, expected);
	DataEdit edit(WRAPPED);
	if (expected.startsWith('!')) {
		QVERIFY(!edit.setQuantity(id, field, value));
		QCOMPARE("!" + edit.error(), expected);
		QCOMPARE(edit.text(), QString(WRAPPED));
		return;
	}
	QVERIFY2(edit.setQuantity(id, field, value), qPrintable(edit.error()));
	QCOMPARE(changed(WRAPPED, edit.text()), expected);
}

void TestDataEdit::test_code_data()
{
	QTest::addColumn<QString>("name");
	QTest::addColumn<QString>("field");
	QTest::addColumn<QString>("value");
	QTest::addColumn<QString>("expected");

	const QString k = "-\"K_UV\": {\"quantity\": \"k\", \"role\": \"constant\", \"type\": \"long\", \"unit\": \"uV\"},|+\"K_UV\": {\"quantity\": ";
	const QString n = "-\"n\": {\"quantity\": \"k\", \"role\": \"column\"}|+\"n\": {\"quantity\": \"k\", \"role\": ";
	QTest::newRow("a type") << "K_UV" << "type" << "unsigned long" << k + "\"k\", \"role\": \"constant\", \"type\": \"unsigned long\", \"unit\": \"uV\"},";
	QTest::newRow("no type") << "K_UV" << "type" << "short" << "!the type 'short' is not one of: " + DataType::names().join(", ");
	QTest::newRow("a column") << "K_UV" << "role" << "column" << k + "\"k\", \"role\": \"column\", \"unit\": \"uV\"},";
	QTest::newRow("a type of a column") << "n" << "type" << "int" << "!a column has no type";
	QTest::newRow("no column any more") << "n" << "role" << "variable" << n + "\"variable\", \"type\": \"long\"}";
	QTest::newRow("a scale") << "n" << "scale" << QString::fromUtf8("\u00d71000") << n + "\"column\", \"scale\": 1000}";
	QTest::newRow("a scale of 0") << "n" << "scale" << "0" << "!the scale is 0";
	QTest::newRow("the unit of the quantity") << "K_UV" << "unit" << "" << k + "\"k\", \"role\": \"constant\", \"type\": \"long\"},";
	QTest::newRow("a unit of another dimension") << "K_UV" << "unit" << "ms" << "!ms is not a unit of k (mV)";
	QTest::newRow("another quantity") << "K_UV" << "quantity" << "R1" << k + "\"R1\", \"role\": \"constant\", \"type\": \"long\", \"unit\": \"uV\"},";
	QTest::newRow("no quantity") << "K_UV" << "quantity" << "x" << "!no quantity 'x'";
	QTest::newRow("no role") << "K_UV" << "role" << "" << "!a code name needs its role";
	QTest::newRow("no code name") << "x" << "unit" << "mV" << "!no code name 'x'";
}

void TestDataEdit::test_code()
{
	QFETCH(QString, name);
	QFETCH(QString, field);
	QFETCH(QString, value);
	QFETCH(QString, expected);
	DataEdit edit(WRAPPED);
	if (expected.startsWith('!')) {
		QVERIFY(!edit.setCode(name, field, value));
		QCOMPARE("!" + edit.error(), expected);
		QCOMPARE(edit.text(), QString(WRAPPED));
		return;
	}
	QVERIFY2(edit.setCode(name, field, value), qPrintable(edit.error()));
	QCOMPARE(changed(WRAPPED, edit.text()), expected);
}

void TestDataEdit::test_names()
{
	DataEdit edit(WRAPPED);
	QVERIFY(!edit.renameQuantity("k", "R1"));
	QCOMPARE(edit.error(), QString("the quantity 'R1' is there already"));
	QVERIFY(!edit.renameQuantity("k", "k 2"));
	QVERIFY(!edit.newQuantity("k"));
	QVERIFY(!edit.newCode("n", "k", "variable"));
	QVERIFY(!edit.newCode("m", "x", "variable"));
	QVERIFY(!edit.newCode("m", "k", "column", "int"));
	QCOMPARE(edit.text(), QString(WRAPPED));

	// the code entries follow the id, the names of the programs stay
	QVERIFY(edit.renameQuantity("k", "k_adc"));
	QCOMPARE(edit.model().codeName("K_UV")->quantity, QString("k_adc"));
	QCOMPARE(edit.model().codeName("n")->quantity, QString("k_adc"));
	QVERIFY(edit.model().findings().isEmpty());
	QVERIFY(edit.renameCode("n", "n_raw"));
	QVERIFY(edit.newQuantity("U"));
	QVERIFY(edit.newCode("u_mv", "U", "variable"));
	QVERIFY(edit.newCode("U_mV", "U", "column"));
	QVERIFY(edit.model().findings().isEmpty());
	QVERIFY(edit.text().contains("\n        \"U\": {\"tex\": \"U\", \"unit\": \"1\", \"kind\": \"given\"}\n    },\n"));
	QVERIFY(edit.text().contains("\n        \"u_mv\": {\"quantity\": \"U\", \"role\": \"variable\", \"type\": \"long\"},\n"));
	QVERIFY(edit.text().contains("\n        \"U_mV\": {\"quantity\": \"U\", \"role\": \"column\"}\n    }\n}\n"));
}

void TestDataEdit::test_removed()
{
	DataEdit edit(WRAPPED);
	QVERIFY(edit.removeCode("n"));
	QCOMPARE(edit.model().code().size(), 1);
	QVERIFY(edit.removeQuantity("k"));
	QCOMPARE(edit.model().quantities().size(), 1);
	QVERIFY(edit.model().code().isEmpty());
	QVERIFY(edit.text().contains("    \"quantities\": {\n        \"R1\": {"));
	QVERIFY(edit.text().contains("    },\n    \"code\": {}\n}\n"));
	QVERIFY(!edit.removeQuantity("k"));
	// into the emptied sections again
	QVERIFY(edit.newCode("r1", "R1", "constant", "int"));
	QVERIFY(edit.text().contains("    \"code\": {\n        \"r1\": {\"quantity\": \"R1\", \"role\": \"constant\", \"type\": \"int\"}\n    }\n}\n"));
}

void TestDataEdit::test_stores()
{
	DataEdit edit(WRAPPED);
	QCOMPARE(edit.model().storesInUse().size(), 1);
	QVERIFY(!edit.removeStore("local"));
	QVERIFY(!edit.newStore("local", "csv", "data"));
	QVERIFY(!edit.newStore("lab", "sqlite", "data"));
	QVERIFY(!edit.newStore("lab", "csv", " "));
	// the one of a description without stores is written with the first edit
	QVERIFY(edit.newStore("lab", "csv", "lab"));
	QVERIFY(edit.text().contains("    },\n    \"stores\": {\n        \"local\": {\"driver\": \"csv\", \"path\": \"data\"},\n"
	                             "        \"lab\": {\"driver\": \"csv\", \"path\": \"lab\"}\n    }\n}\n"));
	QVERIFY(edit.setDefaultStore("lab"));
	QCOMPARE(edit.model().storesInUse().first().name, QString("lab"));
	QVERIFY(edit.setStore("local", "path", "records"));
	QVERIFY(!edit.setStore("local", "path", ""));
	QVERIFY(!edit.setStore("local", "id", "x"));
	// the sources name the store
	QVERIFY(edit.renameStore("local", "home"));
	QCOMPARE(edit.model().quantity("k")->source, QString("record:home/first"));
	QVERIFY(!edit.renameStore("home", "lab"));
	QVERIFY(edit.removeStore("home"));
	QVERIFY(edit.removeStore("lab"));
	QCOMPARE(edit.text(), QString(WRAPPED).replace("record:local", "record:home"));
}

// EDIT-DATA-12: what is not edited stays as written
void TestDataEdit::test_one_place()
{
	const QString text = QString(WRAPPED).replace("\"unit\": \"mV\"", "\"unit\"  :\t\"mV\"").replace("\"code\": {", "\"code\" :   {");
	DataEdit edit(text);
	QVERIFY(edit.setQuantity("k", "value", "5 +- 0.005"));
	QCOMPARE(edit.replacements().size(), 1);
	QCOMPARE(edit.text(), QString(text).replace("4.883", "5"));
}

void TestDataEdit::test_replacements()
{
	DataEdit edit(WRAPPED);
	QVERIFY(edit.renameQuantity("k", "kk"));
	QVERIFY(edit.setQuantity("kk", "kind", "derived"));
	QString text = WRAPPED;
	for (const TextReplacement& r: edit.replacements()) text.replace(r.begin, r.end - r.begin, r.text);
	QCOMPARE(text, edit.text());
}

#include "l4_runner.h"
L4_TEST_MAIN("data-edit", TestDataEdit)
#include "l4-data-edit.moc"
