/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * L4: the data updated from the ontology (EDIT-DATA-15, EDIT-DATA-16)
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
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QToolBar>
#include <QTreeWidget>
#include <QUndoStack>

#include "code_editor.h"
#include "data_description.h"
#include "data_document.h"
#include "data_tree_model.h"
#include "data_view.h"
#include "dialogs/data_update_dialog.h"
#include "element_library.h"
#include "ontology_symbols.h"
#include "program_names.h"
#include "project_model.h"
#include "project_view.h"
#include "si_units.h"
#include "smeditor_window.h"
#include "tex_symbol.h"
#include "text_document.h"

static const char* const PROJECT = "projects/ontology";
static const char* const MARK = "outdated";
// the marks come after a pause in the edits
static const int MARK_TIMEOUT_MS = 10000;
// a modal dialog is answered from the event loop it runs
static const int DIALOG_DELAY_MS = 50;

class TestDataUpdate: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_symbol_data();
	void test_symbol();
	void test_equation_data();
	void test_equation();
	void test_unit_data();
	void test_unit();
	void test_name_unit_data();
	void test_name_unit();
	void test_value_data();
	void test_value();
	void test_rename();
	void test_dialog_changes();
	void test_dialog_quantities();
	void test_dialog_cells();
	void test_action();
	void test_nothing();
	void test_unreadable();
	void test_read_only();
	void test_marks();

private:
	// a copy of the project, its folder
	QString makeProject(const QString& name);
	// a project of one page and one description
	QString makePage(const QString& name, const QString& page, const QString& quantities = QString());
	static bool write(const QString& file, const QString& text);
	static bool open(CyberiadaSMEditorWindow& window, const QString& file);
	static QAction* action(CyberiadaSMEditorWindow& window) { return window.findChild<QAction*>("actionUpdateData"); }
	// "id change now>next", of a new one "new id kind value unit"
	static QStringList rows(const QList<OntologyRow>& rows);
	static QStringList rows(const CyberiadaSMEditorWindow& window) { return rows(window.ontologyRows()); }
	// of the files on the disk
	static QStringList rows(const QString& folder);
	static QString marker(const CyberiadaSMEditorWindow& window, const QString& title, QString* tip = nullptr);
	static QTreeWidgetItem* quantity(const DataUpdateDialog& dialog, const QString& id);
	static ProjectFiles files(const CyberiadaSMEditorWindow& window);
	// what the next modal dialog is asked to do
	template <typename Dialog> static void answer(std::function<void(Dialog*)> what);

	QTemporaryDir home;
};

void TestDataUpdate::initTestCase()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
}

void TestDataUpdate::init()
{
	// no message box waits for an answer but in the tests of the window
	qApp->setProperty("batchMode", true);
}

bool TestDataUpdate::write(const QString& name, const QString& text)
{
	QFile file(name);
	return file.open(QIODevice::WriteOnly) && file.write(text.toUtf8()) >= 0;
}

QString TestDataUpdate::makeProject(const QString& name)
{
	const QDir from(PROJECT), to(home.filePath(name));
	for (const QString& folder: { QString(""), QString("docs") }) {
		if (!QDir().mkpath(to.filePath(folder))) return QString();
		for (const QFileInfo& file: QDir(from.filePath(folder)).entryInfoList(QDir::Files)) {
			const QString copy = QDir(to.filePath(folder)).filePath(file.fileName());
			QFile::copy(file.filePath(), copy);
			QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
		}
	}
	return to.absolutePath();
}

QString TestDataUpdate::makePage(const QString& name, const QString& page, const QString& quantities)
{
	const QDir folder(home.filePath(name));
	const bool made = QDir().mkpath(folder.path()) &&
		write(folder.filePath("CYBERIADA.md"), "# One\n\n* [The page](page.md \"ontology\")\n* [The data](data.json \"data\")\n") &&
		write(folder.filePath("page.md"), page) &&
		write(folder.filePath("data.json"), "{\"format\": \"Cyberiada-Data-0.1\", \"quantities\": {" + quantities + "}, \"code\": {}}\n");
	return made ? folder.absolutePath() : QString();
}

bool TestDataUpdate::open(CyberiadaSMEditorWindow& window, const QString& file)
{
	QString error;
	const bool ok = window.openFile(file, &error);
	if (!ok) qWarning() << error;
	return ok;
}

QStringList TestDataUpdate::rows(const QString& folder)
{
	ProjectFiles files;
	files.readData(ProjectModel::read(folder));
	return rows(OntologySymbols(files).rows(files.dataFiles()));
}

QStringList TestDataUpdate::rows(const QList<OntologyRow>& all)
{
	QStringList list;
	for (const OntologyRow& r: all) {
		list << (r.change == OntologyRow::added ? QString("new %1 %2 %3 %4").arg(r.id, r.kind, r.number, r.unit).simplified()
												: QString("%1 %2 %3>%4").arg(r.id, r.changeText(), r.now, r.next));
	}
	return list;
}

QString TestDataUpdate::marker(const CyberiadaSMEditorWindow& window, const QString& title, QString* tip)
{
	const QTreeWidget* tree = window.projectView()->tree();
	const QList<QTreeWidgetItem*> found = tree->findItems(title, Qt::MatchStartsWith | Qt::MatchRecursive);
	if (found.isEmpty()) return "no entry";
	if (tip) *tip = found.first()->toolTip(ProjectView::columnMarker);
	return found.first()->text(ProjectView::columnMarker);
}

QTreeWidgetItem* TestDataUpdate::quantity(const DataUpdateDialog& dialog, const QString& id)
{
	return dialog.quantities()->findItems(id, Qt::MatchExactly, DataUpdateDialog::newId).value(0);
}

ProjectFiles TestDataUpdate::files(const CyberiadaSMEditorWindow& window)
{
	ProjectFiles files;
	files.readData(window.project());
	return files;
}

template <typename Dialog> void TestDataUpdate::answer(std::function<void(Dialog*)> what)
{
	QTimer::singleShot(DIALOG_DELAY_MS, qApp, [what]() {
		QWidget* modal = QApplication::activeModalWidget();
		Dialog* dialog = qobject_cast<Dialog*>(modal);
		if (dialog) what(dialog);
		else if (modal) modal->close();
	});
}

// ---------------------------------------------------------------------------- the formulas

// a letter with an accent or a subscript, alone; the id proposed for it
void TestDataUpdate::test_symbol_data()
{
	QTest::addColumn<QString>("formula");
	QTest::addColumn<QString>("symbol");
	QTest::addColumn<QString>("name");
	QTest::newRow("letter") << "k" << "k" << "k";
	QTest::newRow("braces") << " {k} " << "k" << "k";
	QTest::newRow("digit") << "R_1" << "R_1" << "R1";
	QTest::newRow("digit in braces") << "R_{1}" << "R_{1}" << "R1";
	QTest::newRow("letter in braces") << "{R}_1" << "{R}_1" << "R1";
	QTest::newRow("word") << "U_{in}" << "U_{in}" << "U_in";
	QTest::newRow("text") << "x_\\text{out}" << "x_\\text{out}" << "x_out";
	QTest::newRow("text in braces") << "x_{\\text{out}}" << "x_{\\text{out}}" << "x_out";
	QTest::newRow("greek") << "\\alpha" << "\\alpha" << "alpha";
	QTest::newRow("greek subscript") << "\\varphi_0" << "\\varphi_0" << "varphi0";
	QTest::newRow("accent") << "\\bar{x}" << "\\bar{x}" << "x_bar";
	QTest::newRow("accent subscript") << "\\hat{x}_1" << "\\hat{x}_1" << "x1_hat";
	QTest::newRow("no Latin letter") << QString(QChar(0x0414)) << QString(QChar(0x0414)) << "";
	QTest::newRow("pi") << "\\pi" << "" << "";
	QTest::newRow("power") << "k^2" << "" << "";
	QTest::newRow("sum") << "a + b" << "" << "";
	QTest::newRow("product") << "kN" << "" << "";
	QTest::newRow("number") << "10" << "" << "";
	QTest::newRow("command") << "\\cdot" << "" << "";
	QTest::newRow("word alone") << "\\text{ms}" << "" << "";
	QTest::newRow("open subscript") << "R_" << "" << "";
	QTest::newRow("empty") << "" << "" << "";
}

void TestDataUpdate::test_symbol()
{
	QFETCH(QString, formula);
	QFETCH(QString, symbol);
	QFETCH(QString, name);
	QCOMPARE(texSymbolAlone(formula), symbol);
	if (!symbol.isEmpty()) QCOMPARE(texSymbolName(symbol), name);
}

// the left side alone: a number with its unit, or a law
void TestDataUpdate::test_equation_data()
{
	QTest::addColumn<QString>("formula");
	// "symbol|number|unit|law"
	QTest::addColumn<QString>("read");
	QTest::newRow("number") << "T = 10" << "T|10||";
	QTest::newRow("comma") << "m = 3,2" << "m|3.2||";
	QTest::newRow("comma in braces") << "h = 1{,}25" << "h|1.25||";
	QTest::newRow("negative") << "V = -5" << "V|-5||";
	QTest::newRow("text unit") << "T = 20\\,\\text{ms}" << "T|20|ms|";
	QTest::newRow("roman unit") << "T = 20\\ \\mathrm{ms}" << "T|20|ms|";
	QTest::newRow("ohm") << "R = 22\\,k\\Omega" << QString("R|22|k%1|").arg(QChar(0x03A9));
	QTest::newRow("percent") << "p = 5\\%" << "p|5|%|";
	QTest::newRow("law") << "U = k N + b" << "U|||law";
	QTest::newRow("law of one") << "m = \\frac{R_1}{2}" << "m|||law";
	QTest::newRow("number times symbol") << "U = 5 N" << "U|||law";
	QTest::newRow("numbers") << "k = 5 / 1024" << "k|||";
	QTest::newRow("range") << "N = 0 \\ldots 1023" << "N|||";
	QTest::newRow("product left") << "k N = U" << "|||";
	QTest::newRow("no equation") << "U" << "|||";
	QTest::newRow("no right side") << "U =" << "U|||";
}

void TestDataUpdate::test_equation()
{
	QFETCH(QString, formula);
	QFETCH(QString, read);
	const TexEquation e = texEquation(formula);
	QCOMPARE(QStringList({ e.symbol, e.number, e.unit, e.law ? "law" : "" }).join('|'), read);
}

void TestDataUpdate::test_unit_data()
{
	QTest::addColumn<QString>("word");
	QTest::addColumn<QString>("unit");
	const QList<QPair<const char*, const char*>> units = {
		{ "ms", "ms" }, { "kOhm", "kOhm" }, { u8"k\u03A9", "kOhm" }, { u8"\u00B5s", "us" }, { u8"\u00B0", "deg" },
		{ u8"мс", "ms" }, { u8"мкс", "us" }, { u8"с", "s" }, { u8"мВ", "mV" }, { u8"кОм", "kOhm" }, { u8"Ом", "Ohm" },
		{ u8"МГц", "MHz" }, { u8"Гц", "Hz" }, { u8"Гн", "H" }, { u8"м", "m" }, { u8"мм", "mm" }, { u8"кг", "kg" },
		{ u8"мкФ", "uF" }, { "lx", "lx" }, { u8"лк", "lx" }, { u8"клк", "klx" },
		{ "%", "%" }, { u8"мин", "" }, { u8"измерений", "" }, { "apples", "" }, { "", "" }
	};
	for (const auto& u: units) QTest::newRow(u.first) << QString(u.first) << QString(u.second);
}

void TestDataUpdate::test_unit()
{
	QFETCH(QString, word);
	QFETCH(QString, unit);
	QCOMPARE(SiUnit::written(word), unit);
}

// the unit and the scale in the name of a program
void TestDataUpdate::test_name_unit_data()
{
	QTest::addColumn<QString>("name");
	QTest::addColumn<QString>("unit");
	QTest::addColumn<double>("scale");
	QTest::newRow("ms") << "SAMPLE_MS" << "ms" << 1.0;
	QTest::newRow("lx") << "DUSK_LX" << "lx" << 1.0;
	QTest::newRow("klx") << "sun_klx" << "klx" << 1.0;
	QTest::newRow("scale") << "DUSK_LX_X10" << "lx" << 10.0;
	QTest::newRow("no unit") << "LX" << "" << 1.0;
}

void TestDataUpdate::test_name_unit()
{
	QFETCH(QString, name);
	QFETCH(QString, unit);
	QFETCH(double, scale);
	QString readUnit;
	double readScale = 0;
	ProgramNames::unitOf(name, &readUnit, &readScale);
	QCOMPARE(readUnit, unit);
	QCOMPARE(readScale, scale);
}

// what follows the symbol in the text
void TestDataUpdate::test_value_data()
{
	QTest::addColumn<QString>("text");
	QTest::addColumn<QString>("row");
	const QList<QPair<const char*, const char*>> values = {
		{ "$T$ = 10 ms", "new T given 10 ms" }, { "$T$=10ms.", "new T given 10 ms" }, { "**$T$ = 10 ms**", "new T given 10 ms" },
		{ "$T = 10$ ms", "new T given 10 ms" }, { "$T$ = 10\nms", "new T given 10 ms" }, { "$T$ = 10\n\nms", "new T given 10 1" },
		{ u8"$R_1$ = 22 кОм и", "new R1 given 22 kOhm" }, { u8"$R$ = 22 000 Ом", "new R given 22000 Ohm" },
		{ u8"$E$ = 10 лк и", "new E given 10 lx" },
		{ u8"$m$ = 3,2; то", "new m given 3.2 1" }, { u8"$m$ = 3.2 – the ratio", "new m given 3.2 1" },
		{ u8"$V$ = \u22125 mV", "new V given -5 mV" }, { u8"$k$ = 4.883 ± 0.005 mV", "new k given 4.883 mV" },
		{ u8"$U$ = 0–5 V", "new U" }, { "$U$ = 0 ... 5 V", "new U" }, { u8"$U$ = 5 · 2 V", "new U" },
		{ "$v$ = 3 m/s", "new v given 3" }, { "$n$ = 100 counts", "new n given 100" }, { "$T$ is 10 ms", "new T" },
		{ "$T$", "new T" }, { "$T$ and $T = a b$", "new T derived" }, { "$T$ = 10 ms and $T = a b$", "new T given 10 ms" }
	};
	for (const auto& v: values) QTest::newRow(v.first) << QString(v.first) << QString(v.second);
}

void TestDataUpdate::test_value()
{
	QFETCH(QString, text);
	QFETCH(QString, row);
	QCOMPARE(rows(makePage("value", "# A page\n\n" + text + "\n")), QStringList() << row);
}

// ---------------------------------------------------------------------------- the rows

// the symbol has another letter only where no other reading is possible
void TestDataUpdate::test_rename()
{
	const QString b = "\"b\": {\"tex\": \"b\", \"unit\": \"V\", \"kind\": \"measured\", \"value\": 1, \"ontology\": \"page.md#one\"}";
	const QString c = ", \"c\": {\"tex\": \"c\", \"unit\": \"V\", \"kind\": \"measured\", \"value\": 1, \"ontology\": \"page.md#one\"}";
	auto read = [this](const QString& page, const QString& quantities) { return rows(makePage("rename", page, quantities)); };
	QCOMPARE(read("# One\n\n$q$\n", b), QStringList() << "b symbol b>q");
	QCOMPARE(read("# One\n\nnothing\n\n# Two\n\n$q$\n", b), QStringList() << "b gone b>" << "new q");
	QCOMPARE(read("# One\n\n$q$ $p$\n", b), QStringList() << "b gone b>" << "new q" << "new p");
	QCOMPARE(read("# One\n\n$q$\n", b + c), QStringList() << "b gone b>" << "c gone c>" << "new q");
	// its section has another name too
	QCOMPARE(read("# Two\n\n$q$\n", b), QStringList() << "b gone b>" << "new q");
	// a use in a law is no loss
	QCOMPARE(read("# One\n\n$U = b x$ $q$\n", b), QStringList() << "new q");
}

void TestDataUpdate::test_dialog_changes()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(PROJECT) + "/CYBERIADA.md"));
	const QList<OntologyRow> all = window.ontologyRows();
	DataUpdateDialog dialog(all, files(window), QString());
	QTreeWidget* table = dialog.changes();
	QCOMPARE(table->topLevelItemCount(), 9);
	// two descriptions
	QVERIFY(!table->isColumnHidden(DataUpdateDialog::changeFile));
	QStringList ticked, refused;
	for (int i = 0; i < table->topLevelItemCount(); i++) {
		const QTreeWidgetItem* item = table->topLevelItem(i);
		const QString name = item->text(DataUpdateDialog::changeQuantity) + ' ' + item->text(DataUpdateDialog::changeName);
		if (!(item->flags() & Qt::ItemIsUserCheckable)) refused << name;
		else if (item->checkState(DataUpdateDialog::changeQuantity) == Qt::Checked) ticked << name;
	}
	QCOMPARE(ticked, QStringList() << "U section" << "R1 section" << "S section");
	QCOMPARE(refused, QStringList() << "R2 value" << "W gone");
	QCOMPARE(dialog.chosen().size(), 3);
	QVERIFY(dialog.applyButton()->isEnabled());
	for (int i = 0; i < table->topLevelItemCount(); i++) {
		QTreeWidgetItem* item = table->topLevelItem(i);
		if (item->flags() & Qt::ItemIsUserCheckable) item->setCheckState(DataUpdateDialog::changeQuantity, Qt::Unchecked);
	}
	QVERIFY(dialog.chosen().isEmpty() && !dialog.applyButton()->isEnabled());
}

// a row gets its tick when it has a kind and a unit (EDIT-DATA-16)
void TestDataUpdate::test_dialog_quantities()
{
	typedef DataUpdateDialog D;
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(PROJECT) + "/CYBERIADA.md"));
	QList<OntologyRow> added;
	for (const OntologyRow& r: window.ontologyRows()) {
		if (r.change == OntologyRow::added) added << r;
	}
	D dialog(added, files(window), "A note");
	QVERIFY(dialog.changes()->isHidden());
	QCOMPARE(dialog.target()->count(), 2);
	QCOMPARE(dialog.quantities()->topLevelItemCount(), added.size());
	for (int i = 0; i < added.size(); i++) QCOMPARE(dialog.quantities()->topLevelItem(i)->checkState(D::newSymbol), Qt::Unchecked);
	QVERIFY(!dialog.applyButton()->isEnabled());
	QCOMPARE(dialog.status()->text(), QString("A note"));

	// complete from the text
	QTreeWidgetItem* u0 = quantity(dialog, "U0");
	QCOMPARE(u0->text(D::newKind), QString("Constant: given"));
	u0->setCheckState(D::newSymbol, Qt::Checked);
	QCOMPARE(dialog.chosen().size(), 1);
	QVERIFY(dialog.applyButton()->isEnabled());
	// a variable has no value
	u0->setText(D::newKind, D::kindText("observed"));
	QVERIFY(u0->text(D::newValue).isEmpty());
	QCOMPARE(u0->data(D::newValue, DataTreeModel::EditorRole).toInt(), int(DataCell::none));
	QCOMPARE(dialog.chosen().first().kind, QString("observed"));

	// not complete: no tick, the reason, the cell
	QTreeWidgetItem* alpha = quantity(dialog, "alpha");
	alpha->setCheckState(D::newSymbol, Qt::Checked);
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Unchecked);
	QCOMPARE(dialog.status()->text(), QString("Choose the kind and the unit of alpha"));
	QCOMPARE(dialog.quantities()->currentColumn(), int(D::newKind));
	alpha->setText(D::newKind, D::kindText("measured"));
	QCOMPARE(dialog.status()->text(), QString("Choose the unit of alpha"));
	alpha->setText(D::newUnit, "apples");
	QVERIFY(dialog.status()->text().contains("apples"));
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Unchecked);
	alpha->setText(D::newUnit, "V");
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Checked);
	alpha->setText(D::newValue, "much");
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Unchecked);
	alpha->setText(D::newValue, "1.5");
	QCOMPARE(dialog.chosen().size(), 2);

	// one id twice
	alpha->setText(D::newId, "U0");
	QVERIFY(dialog.status()->text().contains("U0") && !dialog.applyButton()->isEnabled());
	alpha->setText(D::newId, "alpha");
	QVERIFY(dialog.applyButton()->isEnabled());
	// an id of the other description
	alpha->setText(D::newId, "g");
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Checked);
	dialog.target()->setCurrentIndex(1);
	QVERIFY(dialog.status()->text().contains("'g'") && !dialog.applyButton()->isEnabled());
	alpha->setText(D::newId, "alpha");
	QCOMPARE(dialog.chosen().first().label, QString("more.json"));
	QString error;
	QVERIFY2(window.applyOntology(dialog.chosen(), &error), qPrintable(error));
	QVERIFY(window.currentData() && window.currentData()->data()->model().quantity("alpha"));
	QCOMPARE(window.currentData()->data()->model().quantity("alpha")->value, 1.5);
	QCOMPARE(window.currentData()->data()->model().quantity("U0")->ontology, QString("docs/ontology.md#the-new-ones"));
}

// the keys and the mouse in the cells
void TestDataUpdate::test_dialog_cells()
{
	typedef DataUpdateDialog D;
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(PROJECT) + "/CYBERIADA.md"));
	D dialog(window.ontologyRows(), files(window), QString());
	dialog.show();
	QVERIFY(QTest::qWaitForWindowExposed(&dialog));
	QTreeWidget* table = dialog.quantities();
	QTreeWidgetItem* alpha = quantity(dialog, "alpha");

	// Return opens the list of the kinds, a letter another cell
	table->setCurrentItem(alpha, D::newKind);
	table->setFocus();
	QTest::keyClick(table, Qt::Key_Return);
	DataListEdit* list = table->viewport()->findChild<DataListEdit*>();
	QVERIFY(list && dialog.isVisible());
	QCOMPARE(list->count(), 5);
	QTRY_VERIFY(list->view()->isVisible());
	list->hidePopup();
	list->setCurrentIndex(list->findText(D::kindText("measured")));
	// to the value, then to the unit
	QTest::keyClick(list, Qt::Key_Tab);
	QCOMPARE(alpha->text(D::newKind), D::kindText("measured"));
	QCOMPARE(table->currentColumn(), int(D::newValue));
	QLineEdit* line = table->viewport()->findChild<QLineEdit*>();
	QTRY_VERIFY((line = table->viewport()->findChild<QLineEdit*>()) != nullptr);
	QTest::keyClicks(line, "1.5");
	QTest::keyClick(line, Qt::Key_Tab);
	QCOMPARE(alpha->text(D::newValue), QString("1.5"));
	QCOMPARE(table->currentColumn(), int(D::newUnit));
	QTRY_VERIFY(table->viewport()->findChildren<QLineEdit*>().size() == 1);
	line = table->viewport()->findChild<QLineEdit*>();
	QTest::keyClicks(line, "mV");
	QTest::keyClick(line, Qt::Key_Return);
	QCOMPARE(alpha->text(D::newUnit), QString("mV"));
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Checked);
	QVERIFY(dialog.isVisible());

	// Escape leaves the cell, not the dialog
	QTRY_VERIFY(!table->viewport()->findChild<QLineEdit*>());
	table->setCurrentItem(alpha, D::newTitle);
	QTest::keyClicks(table, "x");
	QTRY_VERIFY((line = table->viewport()->findChild<QLineEdit*>()) != nullptr);
	QTest::keyClick(line, Qt::Key_Escape);
	QVERIFY(dialog.isVisible() && alpha->text(D::newTitle).isEmpty());

	// a click on the tick, beside the formula
	const QRect cell = table->visualItemRect(alpha);
	QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(cell.left() + 8, cell.center().y()));
	QCOMPARE(alpha->checkState(D::newSymbol), Qt::Unchecked);
}

// ---------------------------------------------------------------------------- the window

void TestDataUpdate::test_action()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("action");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(action(window));
	QVERIFY(open(window, "diagrams/hierarchy.graphml"));
	QVERIFY(!action(window)->isEnabled());
	// no ontology
	QVERIFY(open(window, "projects/box/box.graphml"));
	QVERIFY(!action(window)->isEnabled());
	QVERIFY(open(window, folder + "/values.json"));
	QVERIFY(action(window)->isEnabled());
	// the bar of the dock
	QStringList bar;
	for (const QAction* a: window.projectView()->toolBar()->actions()) bar << a->objectName();
	QCOMPARE(bar, QStringList() << "actionUpdateData" << "actionSyncConfiguration" << "actionCheckProject");
	for (const QAction* a: window.projectView()->toolBar()->actions()) QVERIFY(!a->icon().isNull());

	const int count = rows(window).size();
	bool shown = false;
	answer<DataUpdateDialog>([&shown](DataUpdateDialog* dialog) { shown = true; dialog->reject(); });
	action(window)->trigger();
	QVERIFY(shown);
	QCOMPARE(rows(window).size(), count);
	answer<DataUpdateDialog>([](DataUpdateDialog* dialog) { dialog->applyButton()->click(); });
	action(window)->trigger();
	QCOMPARE(rows(window).size(), count - 3);
	// both descriptions, an undo step each
	QVERIFY(window.currentData());
	QCOMPARE(QFileInfo(window.currentData()->filePath()).fileName(), QString("values.json"));
	QVERIFY(window.currentData()->hasEdits());
	QCOMPARE(window.currentData()->data()->model().quantity("R1")->ontology, QString("docs/ontology.md#the-divider"));
	window.currentData()->undoStack()->undo();
	QVERIFY(!window.currentData()->hasEdits());
	QCOMPARE(rows(window).size(), count - 1);
}

void TestDataUpdate::test_nothing()
{
	qApp->setProperty("batchMode", false);
	const QString folder = makePage("nothing", "# One\n\n$T$ = 10 ms\n",
									"\"T\": {\"tex\": \"T\", \"unit\": \"s\", \"kind\": \"given\", \"value\": 0.01, \"ontology\": \"page.md#one\"}");
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, folder + "/CYBERIADA.md"));
	QString told;
	answer<QMessageBox>([&told](QMessageBox* box) { told = box->text(); box->close(); });
	action(window)->trigger();
	QVERIFY2(told.contains("agrees"), qPrintable(told));
}

// what a description that cannot be read has is not known
void TestDataUpdate::test_unreadable()
{
	const QString folder = makeProject("unreadable");
	QVERIFY(write(folder + "/more.json", "{\"format\": "));
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, folder + "/CYBERIADA.md"));
	QString notice;
	const QList<OntologyRow> all = window.ontologyRows(&notice);
	QVERIFY2(notice.contains("more.json"), qPrintable(notice));
	for (const OntologyRow& r: all) QVERIFY(r.change != OntologyRow::added);
	QVERIFY(!all.isEmpty());
}

void TestDataUpdate::test_read_only()
{
	const QString folder = makeProject("readonly");
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, folder + "/values.json"));
	window.currentTab()->setReadOnlyFlag(true);
	for (const OntologyRow& r: window.ontologyRows()) {
		if (r.change != OntologyRow::added) QCOMPARE(r.problem.isEmpty(), r.label == "more.json");
	}
	QString error;
	QVERIFY(!window.applyOntology(window.ontologyRows().mid(0, 1), &error));
	QVERIFY(error.contains("values.json"));
}

// the dock without a question: an edit of the page, an undo, a change on the disk (EDIT-PROJ-2)
void TestDataUpdate::test_marks()
{
	qApp->setProperty("batchMode", false);
	const QString page = "# One\n\n$T$ = 10 ms, $U_0$\n";
	const QString folder = makePage("marks", page,
									"\"T\": {\"tex\": \"T\", \"unit\": \"ms\", \"kind\": \"given\", \"value\": 10, \"ontology\": \"page.md#one\"}");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(open(window, folder + "/page.md"));
	// a symbol without a quantity is no mark
	QTest::qWait(1000);
	QCOMPARE(marker(window, "The data"), QString());
	QCOMPARE(rows(window), QStringList() << "new U0");
	TextDocument* text = window.currentText();
	QVERIFY(text);
	QTextCursor cursor = text->editor()->document()->find("10");
	QVERIFY(!cursor.isNull());
	cursor.insertText("20");
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The data"), QString(MARK), MARK_TIMEOUT_MS);
	QString tip;
	marker(window, "The data", &tip);
	QVERIFY2(tip.contains("T: 10 ms, the ontology gives 20 ms") && tip.contains("no quantity for U_0"), qPrintable(tip));
	text->undoStack()->undo();
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The data"), QString(), MARK_TIMEOUT_MS);
	QVERIFY(write(folder + "/data.json", "{\"format\": \"Cyberiada-Data-0.1\", \"quantities\": {\"T\": {\"tex\": \"T\", "
				  "\"unit\": \"ms\", \"kind\": \"given\", \"value\": 11, \"ontology\": \"page.md#one\"}}, \"code\": {}}\n"));
	QTRY_COMPARE_WITH_TIMEOUT(marker(window, "The data"), QString(MARK), MARK_TIMEOUT_MS);
}

#include "l4_runner.h"
L4_TEST_MAIN("data-update", TestDataUpdate)
#include "l4-data-update.moc"
