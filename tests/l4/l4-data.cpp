/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The parts of the data checks: the JSON values, the units, the literals, the symbols, the code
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

#include <cmath>

#include <QtTest>

#include "code_highlighter.h"
#include "cyberiada_constants.h"
#include "data_model.h"
#include "json_text.h"
#include "program_code.h"
#include "si_units.h"
#include "tex_symbol.h"

class TestData: public QObject {
	Q_OBJECT

private slots:
	void test_json_places();
	void test_json_depth();
	void test_units_data();
	void test_units();
	void test_literals_data();
	void test_literals();
	void test_sizes_data();
	void test_sizes();
	void test_code_value();
	void test_places();
	void test_symbols_data();
	void test_symbols();
	void test_declarations_data();
	void test_declarations();
	void test_names();
};

// the values in the order of the text, each with its place
void TestData::test_json_places()
{
	const QString text = " {\"b\": [1, \"x\\ny\", {}],\n  \"a\": -2.5e1, \"b\": null, \"\\u0063\": true}";
	const JsonNode root = readJson(text);
	QCOMPARE(int(root.kind), int(JsonNode::object));
	QCOMPARE(text.mid(root.begin, root.end - root.begin), text.mid(1));
	QStringList keys, values, places;
	for (const JsonNode& child : root.children) {
		keys << child.key;
		values << child.text;
		places << text.mid(child.keyBegin, child.keyEnd - child.keyBegin) + " " + text.mid(child.begin, child.end - child.begin);
	}
	QCOMPARE(keys, QStringList() << "b" << "a" << "b" << "c");
	QCOMPARE(values, QStringList() << "" << "-2.5e1" << "null" << "true");
	QCOMPARE(places, QStringList() << "\"b\" [1, \"x\\ny\", {}]" << "\"a\" -2.5e1" << "\"b\" null" << "\"\\u0063\" true");
	const JsonNode* list = root.member("b");
	QVERIFY(list);
	QCOMPARE(list->children.size(), 3);
	QCOMPARE(list->children.at(1).text, QString("x\ny"));
	QCOMPARE(int(list->children.at(2).kind), int(JsonNode::object));
	QVERIFY(list->children.at(0).key.isEmpty());
	QVERIFY(root.children.at(2).isNull());
	QVERIFY(!root.member("d"));
	QVERIFY(!list->member(""));
	QCOMPARE(int(readJson("{\"a\": }").kind), int(JsonNode::none));
	QCOMPARE(readJson("7").text, QString("7"));
}

void TestData::test_json_depth()
{
	const QString open(JSON_DEPTH_MAX, '['), close(JSON_DEPTH_MAX, ']');
	QCOMPARE(int(readJson(open + close).kind), int(JsonNode::array));
	QCOMPARE(int(readJson("[" + open + close + "]").kind), int(JsonNode::none));
}

void TestData::test_units_data()
{
	QTest::addColumn<QString>("from");
	QTest::addColumn<QString>("to");
	QTest::addColumn<double>("value");
	QTest::addColumn<double>("result");   // NaN: no such conversion

	const double none = std::nan("");
	QTest::newRow("mV uV") << "mV" << "uV" << 4.883 << 4883.0;
	QTest::newRow("uV mV") << "uV" << "mV" << 4883.0 << 4.883;
	QTest::newRow("kOhm Ohm") << "kOhm" << "Ohm" << 22.0 << 22000.0;
	QTest::newRow("same") << "Hz" << "Hz" << 50.0 << 50.0;
	QTest::newRow("metre") << "m" << "mm" << 0.4 << 400.0;
	QTest::newRow("gram") << "kg" << "g" << 1.5 << 1500.0;
	QTest::newRow("lux") << "klx" << "lx" << 1.5 << 1500.0;
	QTest::newRow("percent") << "%" << "1" << 5.0 << 0.05;
	QTest::newRow("degree") << "deg" << "rad" << 180.0 << std::acos(-1.0);
	QTest::newRow("two prefixes") << "GHz" << "pHz" << 1.0 << 1e21;
	QTest::newRow("dimension") << "mV" << "mA" << 1.0 << none;
	QTest::newRow("case") << "MV" << "mv" << 1.0 << none;
	QTest::newRow("prefix alone") << "k" << "k" << 1.0 << none;
	QTest::newRow("prefix of one") << "k1" << "1" << 1.0 << none;
	QTest::newRow("empty") << "" << "1" << 1.0 << none;
}

void TestData::test_units()
{
	QFETCH(QString, from);
	QFETCH(QString, to);
	QFETCH(double, value);
	QFETCH(double, result);
	const SiUnit a = SiUnit::read(from), b = SiUnit::read(to);
	const bool known = a.isValid() && a.dimension == b.dimension;
	QCOMPARE(known, !std::isnan(result));
	if (known) QCOMPARE(a.convert(value, b), result);
}

// docs/DATA.md, Code representations
void TestData::test_literals_data()
{
	QTest::addColumn<QString>("type");
	QTest::addColumn<double>("value");
	QTest::addColumn<QString>("literal");

	QTest::newRow("int") << "int" << 4883.0 << "4883";
	QTest::newRow("long") << "long" << 4882.5 << "4883L";
	QTest::newRow("negative") << "long" << -5.0 << "-5L";
	QTest::newRow("negative zero") << "int" << -0.2 << "0";
	QTest::newRow("unsigned") << "unsigned" << 10.0 << "10U";
	QTest::newRow("unsigned long") << "unsigned long" << 4e9 << "4000000000UL";
	QTest::newRow("int16_t") << "int16_t" << 7.0 << "7";
	QTest::newRow("uint32_t") << "uint32_t" << 7.0 << "7U";
	QTest::newRow("float") << "float" << 4.883 << "4.883f";
	QTest::newRow("whole float") << "float" << 3.0 << "3.0f";
	QTest::newRow("double") << "double" << 4.883 << "4.883";
	QTest::newRow("small double") << "double" << 1.5e-7 << "1.5e-07";
	QTest::newRow("unknown") << "char" << 1.0 << "";
}

void TestData::test_literals()
{
	QFETCH(QString, type);
	QFETCH(double, value);
	QFETCH(QString, literal);
	QCOMPARE(DataModel::literal(type, value), literal);
}

void TestData::test_sizes_data()
{
	QTest::addColumn<QString>("type");
	QTest::addColumn<double>("value");
	QTest::addColumn<bool>("fits");

	QTest::newRow("int max") << "int" << 32767.0 << true;
	QTest::newRow("int over") << "int" << 32768.0 << false;
	QTest::newRow("int rounded over") << "int" << 32767.5 << false;
	QTest::newRow("int min") << "int" << -32768.0 << true;
	QTest::newRow("int under") << "int" << -32769.0 << false;
	QTest::newRow("unsigned max") << "unsigned" << 65535.0 << true;
	QTest::newRow("unsigned negative") << "unsigned" << -1.0 << false;
	QTest::newRow("long") << "long" << 2147483647.0 << true;
	QTest::newRow("long over") << "long" << 2147483648.0 << false;
	QTest::newRow("uint8_t") << "uint8_t" << 256.0 << false;
	QTest::newRow("float") << "float" << 1e30 << true;
}

void TestData::test_sizes()
{
	QFETCH(QString, type);
	QFETCH(double, value);
	QFETCH(bool, fits);
	// of the Arduino Uno
	const QMap<QString, int> sizes = { { "int", 16 }, { "long", 32 } };
	const DataType t = DataType::read(type);
	QVERIFY(t.isValid());
	QCOMPARE(t.holds(value, t.size(sizes)), fits);
	// without a platform only the fixed sizes are known
	if (t.bits == 0) QVERIFY(t.holds(value, t.size(QMap<QString, int>())));
}

void TestData::test_code_value()
{
	const DataModel model = DataModel::parse("{\"format\": \"Cyberiada-Data-0.1\", \"quantities\": {"
		"\"m\": {\"tex\": \"m\", \"unit\": \"1\", \"kind\": \"measured\", \"value\": 3.2},"
		"\"k\": {\"tex\": \"k\", \"unit\": \"mV\", \"kind\": \"measured\", \"value\": 4.883}}, \"code\": {"
		"\"M\": {\"quantity\": \"m\", \"role\": \"constant\", \"type\": \"long\", \"scale\": 1000},"
		"\"K\": {\"quantity\": \"k\", \"role\": \"constant\", \"type\": \"long\", \"unit\": \"uV\"}}}");
	QVERIFY(model.findings().isEmpty());
	QCOMPARE(model.code().size(), 2);
	for (const DataCode& c : model.code()) {
		const DataQuantity* q = model.quantity(c.quantity);
		QVERIFY(q && q->hasValue && !q->computed());
		double inCode = 0, back = 0;
		QVERIFY(DataModel::codeValue(*q, c, q->value, &inCode));
		QCOMPARE(DataModel::literal(c.type, inCode), c.name == "M" ? QString("3200L") : QString("4883L"));
		QVERIFY(DataModel::quantityValue(*q, c, inCode, &back));
		QCOMPARE(back, q->value);
	}
}

// the line and the column of a finding
void TestData::test_places()
{
	const DataModel model = DataModel::parse("{\"format\": \"Cyberiada-Data-0.1\",\n \"quantities\": {\n  \"q\": {}},\n \"code\": {}}");
	QCOMPARE(model.findings().size(), 3);   // tex, unit, kind
	int line = 0, column = 0;
	for (const DataFinding& f : model.findings()) {
		QCOMPARE(f.rule, QString("DATA-1"));
		model.place(f.position, &line, &column);
		QCOMPARE(line, 3);
		QCOMPARE(column, 3);
	}
	model.place(0, &line, &column);
	QCOMPARE(line, 1);
	QCOMPARE(column, 1);
	QVERIFY(DataModel::parse("").findings().size() == 1);
	QVERIFY(DataModel::isDataDescription("{\"format\" : \"Cyberiada-Data-0.1\", "));
	QVERIFY(!DataModel::isDataDescription("{\"format\": \"Cyberiada-Element-0.1\"}"));
}

void TestData::test_symbols_data()
{
	QTest::addColumn<QString>("formula");
	QTest::addColumn<QString>("symbol");
	QTest::addColumn<bool>("found");

	QTest::newRow("one letter") << "U = k N + b" << "k" << true;
	QTest::newRow("braces") << "R_{1} + R_2" << "R_1" << true;
	QTest::newRow("braces of the symbol") << "R_1" << "R_{1}" << true;
	QTest::newRow("fraction") << "m = \\frac{R_1 + R_2}{R_2}" << "R_2" << true;
	QTest::newRow("another subscript") << "T_0" << "T" << false;
	QTest::newRow("in a subscript") << "x_T" << "T" << false;
	QTest::newRow("in a subscript group") << "x_{T m}" << "m" << false;
	QTest::newRow("after a subscript") << "x_{ab} m" << "m" << true;
	QTest::newRow("words") << "\\mathrm{TTL}" << "T" << false;
	QTest::newRow("one word letter") << "\\text{T}" << "T" << false;
	QTest::newRow("a word subscript") << "x_\\text{Tq} m" << "T" << false;
	QTest::newRow("after a word subscript") << "x_\\text{Tq} m" << "m" << true;
	QTest::newRow("a command") << "\\alpha + 1" << "a" << false;
	QTest::newRow("greek") << "2\\alpha x" << "\\alpha" << true;
	QTest::newRow("a longer command") << "\\alphabet" << "\\alpha" << false;
	QTest::newRow("the same words") << "U_{\\text{in}}" << "U_{\\text{in}}" << true;
	QTest::newRow("a power") << "v^2" << "v" << true;
	QTest::newRow("no symbol") << "x" << "" << false;
}

void TestData::test_symbols()
{
	QFETCH(QString, formula);
	QFETCH(QString, symbol);
	QFETCH(bool, found);
	QCOMPARE(texHasSymbol(formula, symbol), found);
}

static Cyberiada::StateMachine* machineOf(Cyberiada::LocalDocument* document, const QString& code)
{
	Cyberiada::StateMachine* machine = document->new_state_machine("M");
	document->new_formal_comment(machine, "Global Initialization", code.toStdString());
	return machine;
}

void TestData::test_declarations_data()
{
	QTest::addColumn<QString>("code");
	QTest::addColumn<QString>("type");   // of x, empty for none

	QTest::newRow("plain") << "int x;" << "int";
	QTest::newRow("value") << "long x = (1 + 2);" << "long";
	QTest::newRow("long int") << "static long int x;" << "long";
	QTest::newRow("order") << "volatile long unsigned x;" << "unsigned long";
	QTest::newRow("unsigned int") << "unsigned int x;" << "unsigned";
	QTest::newRow("in a list") << "int a = f(1, 2), b[3] = {1, 2}, x = 3;" << "int";
	QTest::newRow("array") << "int x[10];" << "int []";
	QTest::newRow("pointer") << "const char * x;" << "char *";
	QTest::newRow("fixed") << "uint8_t x;" << "uint8_t";
	QTest::newRow("parameter") << "int f(long x) { return 1; }" << "";
	QTest::newRow("function") << "int x(void);" << "";
	QTest::newRow("cast") << "int y; void f(void) { y = (long)x; }" << "";
	QTest::newRow("comment") << "/* int x; */ // long x;" << "";
	QTest::newRow("define") << "#define D int x;" << "";
	QTest::newRow("local") << "void f(void) { long x = 1; }" << "long";
	QTest::newRow("global wins") << "void f(void) { long x = 1; }\nint x;" << "int";
	QTest::newRow("longer name") << "int xx, x_; long my_x;" << "";
	QTest::newRow("open value") << "int x = {1, 2" << "int";
}

void TestData::test_declarations()
{
	QFETCH(QString, code);
	QFETCH(QString, type);
	const CodeLanguage* c = CodeStyle::instance().find("C");
	QVERIFY(c);
	Cyberiada::LocalDocument document;
	const ProgramCode program(machineOf(&document, code), c);
	const ProgramCode::Declaration* x = program.declaration("x");
	QCOMPARE(x ? x->type : QString(), type);
	if (x) QVERIFY(!x->element.isEmpty());
}

// the comments and the strings have no names; a language unknown is taken whole
void TestData::test_names()
{
	const QString code = "#define A B\n/* C */ d(\"E\"); f.G = h->i;";
	Cyberiada::LocalDocument document;
	const Cyberiada::StateMachine* machine = machineOf(&document, code);
	const ProgramCode c(machine, CodeStyle::instance().find("C"));
	for (const char* name : { "A", "B", "d", "f", "h" }) QVERIFY2(c.uses(name), name);
	for (const char* name : { "C", "E", "G", "i" }) QVERIFY2(!c.uses(name), name);
	QVERIFY(!c.constants());
	const ProgramCode whole(machine, nullptr);
	for (const char* name : { "A", "C", "d", "E" }) QVERIFY2(whole.uses(name), name);
	QVERIFY(!whole.declaration("A"));
}

#include "l4_runner.h"
L4_TEST_MAIN("data", TestData)
#include "l4-data.moc"
