/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The calibration: the law read, the least squares, the file, the window (EDIT-DATA-18..20)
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
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>

#include "calibration.h"
#include "data_description.h"
#include "data_document.h"
#include "data_table_model.h"
#include "data_view.h"
#include "dialogs/calibration_dialog.h"
#include "record_plot.h"
#include "records_document.h"
#include "smeditor_window.h"
#include "tex_expression.h"
#include "tex_symbol.h"
#include "text_document.h"

static const char* const PROJECT = "projects/calibration";
static const char* const RECORD = "volts-2026-12-13-101203";
static const char* const TWO_TABLES = "volts-2026-12-14-090000";
static const char* const LAW = "U = k N + b";
static const char* const PICTURES = QT_TESTCASE_BUILDDIR "/tests/";
static const double NEAR = 1e-9;
// the plots are painted later than they are resized, in milliseconds
static const int PAINT_WAIT = 300;

class TestCalibration: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_value_data();
	void test_value();
	void test_refused_data();
	void test_refused();
	void test_linear_data();
	void test_linear();
	void test_laws();
	void test_fit();
	void test_units();
	void test_no_result();
	void test_file();
	void test_window();
	void test_drag();
	void test_law_changed();
	void test_continued();
	void test_apply();
	void test_entries();

private:
	static bool near(double a, double b) { return qAbs(a - b) <= NEAR * qMax(1.0, qAbs(b)); }
	// of rows of the first table
	static CalibrationPoint point(CalibrationSource* source, const CalibrationLaw& law, int from, int to, double reference,
								  bool used = true, const QString& record = RECORD);
	static QSet<QString> setOf(const QStringList& list);
	static void type(CalibrationDialog* dialog, int row, const QString& text);

	QScopedPointer<QTemporaryDir> work;
	QScopedPointer<CyberiadaSMEditorWindow> win;
	QSharedPointer<CalibrationSource> source;
};

void TestCalibration::initTestCase()
{
	qApp->setProperty("batchMode", true);
}

// a copy of the project, its overview open
void TestCalibration::init()
{
	win.reset();
	work.reset(new QTemporaryDir);
	QVERIFY(work->isValid());
	const QDir from(QDir(PROJECT).absolutePath()), to(work->path());
	QDirIterator files(from.path(), QDir::Files, QDirIterator::Subdirectories);
	while (files.hasNext()) {
		const QString name = from.relativeFilePath(files.next());
		QVERIFY(to.mkpath(QFileInfo(name).path()));
		QVERIFY(QFile::copy(from.filePath(name), to.filePath(name)));
	}
	win.reset(new CyberiadaSMEditorWindow);
	QString error;
	QVERIFY2(win->openFile(to.filePath("CYBERIADA.md"), &error), qPrintable(error));
	source = win->calibrationSource(&error);
	QVERIFY2(source, qPrintable(error));
}

QSet<QString> TestCalibration::setOf(const QStringList& list)
{
	QSet<QString> set;
	for (const QString& s : list) set << s;
	return set;
}

void TestCalibration::test_value_data()
{
	QTest::addColumn<QString>("tex");
	QTest::addColumn<double>("value");
	// a = 2, b = 3, x_1 = 5
	QTest::newRow("sum") << "a + b - x_1" << 0.0;
	QTest::newRow("left to right") << "a - b - x_1" << -6.0;
	QTest::newRow("minus first") << "-a b" << -6.0;
	QTest::newRow("minus of a power") << "-a^2" << -4.0;
	QTest::newRow("side by side") << "2 a b x_1" << 60.0;
	QTest::newRow("signs") << "a \\cdot b \\times 2 * 2" << 24.0;
	QTest::newRow("decimal comma") << "0,5 a" << 1.0;
	QTest::newRow("decimal point") << "1.5a" << 3.0;
	QTest::newRow("fraction") << "\\frac{a + b}{x_1}" << 1.0;
	QTest::newRow("short fraction") << "\\frac12 a" << 1.0;
	QTest::newRow("quotient") << "a / b \\cdot 3" << 2.0;
	QTest::newRow("brackets") << "a \\left( b + 1 \\right) [2]" << 16.0;
	QTest::newRow("curly brackets") << "2 \\{ a + 1 \\}" << 6.0;
	QTest::newRow("power") << "a^{b + 1}" << 16.0;
	QTest::newRow("power of brackets") << "(a + 1)^2" << 9.0;
	QTest::newRow("short power") << "a^23" << 12.0;
	QTest::newRow("root") << "\\sqrt{x_1 + 4} a" << 6.0;
	QTest::newRow("exponent") << "e^{a - 2}" << 1.0;
	QTest::newRow("exponent by name") << "\\exp(a - 2)" << 1.0;
	QTest::newRow("logarithm") << "\\ln e" << 1.0;
	QTest::newRow("sine") << "\\sin \\left(\\pi / 2\\right)" << 1.0;
	QTest::newRow("cosine") << "\\cos{0}" << 1.0;
	QTest::newRow("spaces") << "a\\,b\\;x_{1}" << 30.0;
	QTest::newRow("index in braces") << "x_{1} + x_1" << 10.0;
}

void TestCalibration::test_value()
{
	QFETCH(QString, tex);
	QFETCH(double, value);
	QHash<QString, double> values;
	values.insert(texSymbolKey("a"), 2);
	values.insert(texSymbolKey("b"), 3);
	values.insert(texSymbolKey("x_1"), 5);
	TexExpression expression;
	QString error;
	QVERIFY2(TexExpression::read(tex, setOf(values.keys()), &expression, &error), qPrintable(error));
	LinearForm result;
	QVERIFY2(expression.calculate(values, &result, &error), qPrintable(error));
	QVERIFY(result.isKnown());
	QVERIFY2(near(result.constant, value), qPrintable(QString::number(result.constant)));
}

void TestCalibration::test_refused_data()
{
	QTest::addColumn<QString>("tex");
	QTest::addColumn<QString>("reason");
	QTest::newRow("empty") << "" << "the formula is not complete";
	QTest::newRow("an end") << "a +" << "the formula is not complete";
	QTest::newRow("an integral") << "a + \\int b" << "\\int b is not read";
	QTest::newRow("a bracket") << "(a + b" << "the formula is not complete";
	QTest::newRow("other brackets") << "(a + b]" << "] is not read";
	QTest::newRow("equal") << "a = b" << "= b is not read";
	QTest::newRow("after a quotient") << "a / b x" << "x: brackets are needed after /";
	QTest::newRow("after a function") << "\\sin 2 a" << "\\sin 2 a: brackets are needed after \\sin";
	QTest::newRow("a root of a degree") << "\\sqrt[3]{a}" << "[3]{a} is not read";
}

void TestCalibration::test_refused()
{
	QFETCH(QString, tex);
	QFETCH(QString, reason);
	TexExpression expression;
	QString error;
	QVERIFY(!TexExpression::read(tex, QSet<QString>(), &expression, &error));
	QCOMPARE(error, reason);
}

void TestCalibration::test_linear_data()
{
	QTest::addColumn<QString>("tex");
	QTest::addColumn<QString>("unknown");
	QTest::addColumn<QString>("reason");
	QTest::newRow("a line") << "k N + b" << "k b" << "";
	QTest::newRow("a factor") << "m (k N + b)" << "m" << "";
	QTest::newRow("inside") << "m (k N + b)" << "k b" << "";
	QTest::newRow("any form of the others") << "k e^{-N / b} + \\sqrt{N}" << "k" << "";
	QTest::newRow("two factors") << "m (k N + b)" << "m k" << "m and k are multiplied: one of them must be known";
	QTest::newRow("a square") << "k k" << "k" << "k and k are multiplied: one of them must be known";
	QTest::newRow("a power") << "k^2 N" << "k" << "the law is not linear in k";
	QTest::newRow("below") << "N / k" << "k" << "the law is not linear in k";
	QTest::newRow("in a function") << "k e^{-N / b}" << "b" << "the law is not linear in b";
	QTest::newRow("in a sum of a function") << "\\ln(k + b)" << "k b" << "the law is not linear in k, b";
}

void TestCalibration::test_linear()
{
	QFETCH(QString, tex);
	QFETCH(QString, unknown);
	QFETCH(QString, reason);
	TexExpression expression;
	QString error;
	QVERIFY(TexExpression::read(tex, QSet<QString>(), &expression, &error));
	QCOMPARE(expression.isLinear(setOf(unknown.split(' ')), &error), reason.isEmpty());
	QCOMPARE(error, reason);
}

// the laws of the page, each once, with their roles or the reason
void TestCalibration::test_laws()
{
	QCOMPARE(source->laws().size(), 7);
	const CalibrationLaw& line = source->laws().at(source->law(LAW));
	QCOMPARE(line.problem, QString());
	QCOMPARE(line.reference, QString("U"));
	QCOMPARE(line.observed, QStringList("N"));
	QCOMPARE(line.measured, QStringList() << "k" << "b");
	QCOMPARE(line.proposed(), line.measured);
	const CalibrationLaw& divider = source->laws().at(source->law("U_{in}"));
	QCOMPARE(divider.proposed(), QStringList("m"));
	QCOMPARE(divider.proposed("b"), QStringList("b"));
	QStringList problems;
	for (const CalibrationLaw& l : source->laws()) {
		if (!l.problem.isEmpty()) problems << l.problem;
	}
	QCOMPARE(problems, QStringList() << "R_1 is no quantity" << "q is no quantity" << "\\int k\\, dN is not read"
									 << "U is computed by the programs: it has no value");
	// U is on the left of two laws
	QCOMPARE(source->law("U"), -1);
}

CalibrationPoint TestCalibration::point(CalibrationSource* source, const CalibrationLaw& law, int from, int to,
										double reference, bool used, const QString& record)
{
	CalibrationPoint p;
	p.record = record;
	p.from = from;
	p.to = to;
	p.used = used;
	p.hasReference = true;
	p.reference = reference;
	QString error;
	if (!source->measure(law, &p, &error)) qWarning("%s", qPrintable(error));
	return p;
}

// against the closed formulas of a line
void TestCalibration::test_fit()
{
	Calibration c(source->laws().at(source->law(LAW)), source->description().model);
	c.points << point(source.data(), c.law, 1, 8, 783) << point(source.data(), c.law, 11, 18, 1563)
			 << point(source.data(), c.law, 21, 28, 3131) << point(source.data(), c.law, 30, 37, 3303, false);
	QCOMPARE(c.points.first().observed.value("N").count, 8);
	QVERIFY2(c.fit(), qPrintable(c.problem()));
	double mx = 0, my = 0, sxx = 0, sxy = 0, left = 0;
	const int n = 3;
	for (int i = 0; i < n; i++) {
		mx += c.points.at(i).observed.value("N").mean / n;
		my += c.points.at(i).reference / n;
	}
	for (int i = 0; i < n; i++) {
		const double dx = c.points.at(i).observed.value("N").mean - mx;
		sxx += dx * dx;
		sxy += dx * (c.points.at(i).reference - my);
	}
	const double k = sxy / sxx, b = my - k * mx;
	for (const CalibrationPoint& p : c.points) {
		const double deviation = p.reference - k * p.observed.value("N").mean - b;
		QVERIFY(qAbs(p.deviation - deviation) < 1e-6);
		if (p.used) left += deviation * deviation;
	}
	const double dk = std::sqrt(left / sxx), db = std::sqrt(left * (1.0 / n + mx * mx / sxx));
	QCOMPARE(c.results.at(0).text(), CalibrationResult::text(k, dk));
	QCOMPARE(c.results.at(1).text(), CalibrationResult::text(b, db));
	QCOMPARE(c.results.at(0).text(), QString::fromUtf8("4.8809 \u00B1 0.0033"));
	QCOMPARE(c.notices().size(), 1);
}

// V, mV and the ratio together
void TestCalibration::test_units()
{
	Calibration c(source->laws().at(source->law("U_{in}")), source->description().model);
	c.points << point(source.data(), c.law, 1, 8, 2.5);
	QVERIFY2(c.fit(), qPrintable(c.problem()));
	QCOMPARE(c.known.keys(), QStringList() << "b" << "k");
	QVERIFY(qAbs(c.results.first().value - 2.5 / (4.9e-3 * c.points.first().observed.value("N").mean)) < 1e-5);
	QVERIFY(!c.results.first().hasUncertainty);
	QCOMPARE(c.notices().size(), 2);
}

void TestCalibration::test_no_result()
{
	Calibration c(source->laws().at(source->law(LAW)), source->description().model);
	c.points << point(source.data(), c.law, 1, 8, 783);
	QVERIFY(!c.fit());
	QCOMPARE(c.problem(), QString("the points needed: 2, ready: 1"));
	c.points << c.points.first();
	QVERIFY(!c.fit());
	QCOMPARE(c.problem(), QString("the points do not tell k, b"));
	QVERIFY(c.results.isEmpty() && !c.points.first().hasDeviation);
	c.found.clear();
	QVERIFY(!c.fit());
	QCOMPARE(c.problem(), QString("choose what to find"));
}

void TestCalibration::test_file()
{
	Calibration c(source->laws().at(source->law(LAW)), source->description().model);
	c.points << point(source.data(), c.law, 1, 8, 783) << point(source.data(), c.law, 11, 18, 1563, false)
			 << point(source.data(), c.law, 21, 28, 3131);
	c.points << c.points.first();
	c.points.last().hasReference = false;
	QVERIFY(c.fit());
	const QString file = source->newFile(c.law, QDateTime(QDate(2026, 12, 28), QTime(10, 5, 7)));
	QCOMPARE(QDir(work->path()).relativeFilePath(file), QString("data/calibration-U-2026-12-28-100507.json"));
	const QString text = c.text(file, source->description().file);
	Calibration read;
	QString error;
	QVERIFY2(Calibration::read(text, &read, &error), qPrintable(error));
	QCOMPARE(read.law.law.tex, QString(LAW));
	QCOMPARE(read.points.size(), 4);
	QVERIFY(!read.points.at(1).used && !read.points.at(3).hasReference);
	QCOMPARE(read.points.at(2).to, 28);
	QVERIFY(near(read.points.at(2).observed.value("N").mean, c.points.at(2).observed.value("N").mean));
	QCOMPARE(read.result("k")->text(), c.result("k")->text());
	QVERIFY(!read.result("m"));
	QVERIFY(!Calibration::read("{}", &read, &error));
	QVERIFY(!Calibration::read("{", &read, &error));
	QVERIFY(Calibration::isSame(4.9, "mV", 0.0049, "V") && !Calibration::isSame(4.9, "mV", 4.9, "V"));
}

// what is typed in the cell of the reference
void TestCalibration::type(CalibrationDialog* dialog, int row, const QString& text)
{
	QTreeWidget* points = dialog->points();
	points->setCurrentItem(points->topLevelItem(row));
	// a new point has its cell open
	if (!points->findChild<QLineEdit*>()) points->editItem(points->currentItem(), CalibrationDialog::pointReference);
	QLineEdit* line = points->findChild<QLineEdit*>();
	QVERIFY(line);
	line->selectAll();
	QTest::keyClicks(line, text);
	QTest::keyClick(line, Qt::Key_Return);
	QTRY_VERIFY(!points->findChild<QLineEdit*>());
}

void TestCalibration::test_window()
{
	CalibrationDialog dialog(source, QString(), QString("local/") + RECORD);
	dialog.show();
	QVERIFY(QTest::qWaitForWindowExposed(&dialog));
	QCOMPARE(dialog.laws()->count(), 7);
	QCOMPARE(dialog.laws()->currentText().section(QChar(0x00B7), 0, 0).trimmed(), QString(LAW));
	QVERIFY(!(dialog.laws()->model()->flags(dialog.laws()->model()->index(2, 0)) & Qt::ItemIsEnabled));
	// the newest first, a table of its own
	QCOMPARE(dialog.records()->count(), 3);
	QCOMPARE(dialog.records()->currentData(Qt::ToolTipRole).toString(), QString(RECORD));
	QVERIFY(!dialog.addButton()->isEnabled() && !dialog.applyButton()->isEnabled());
	const int rows[][2] = { { 1, 8 }, { 11, 18 }, { 21, 28 }, { 30, 37 } };
	const char* const references[] = { "783", "1563", "3131", "3303" };
	for (int i = 0; i < 4; i++) {
		dialog.select(rows[i][0], rows[i][1]);
		QVERIFY(dialog.addButton()->isEnabled());
		dialog.addButton()->click();
		// no tick before the reading
		QVERIFY(!dialog.points()->topLevelItem(i)->data(CalibrationDialog::pointRecord, Qt::CheckStateRole).isValid());
		type(&dialog, i, references[i]);
	}
	QTreeWidgetItem* check = dialog.points()->topLevelItem(3);
	QCOMPARE(check->checkState(CalibrationDialog::pointRecord), Qt::Checked);
	check->setCheckState(CalibrationDialog::pointRecord, Qt::Unchecked);
	QCOMPARE(check->text(CalibrationDialog::pointDeviation), QString("0.87"));
	QCOMPARE(dialog.results()->topLevelItem(0)->text(CalibrationDialog::resultNow), QString("4.9 mV"));
	QCOMPARE(dialog.results()->topLevelItem(0)->text(CalibrationDialog::resultNew), QString::fromUtf8("4.8809 \u00B1 0.0033 mV"));
	QVERIFY(dialog.applyButton()->isEnabled());
	dialog.results()->topLevelItem(1)->setCheckState(CalibrationDialog::resultQuantity, Qt::Unchecked);
	QCOMPARE(dialog.chosen(), QStringList("k"));
	QTest::qWait(PAINT_WAIT);
	dialog.grab().save(QString(PICTURES) + "calibration.png");
	// what is no number is refused
	type(&dialog, 0, "abc");
	QCOMPARE(dialog.points()->topLevelItem(0)->text(CalibrationDialog::pointReference), QString("783"));
	QCOMPARE(dialog.status()->text(), QString("not a number: abc"));
	// Return does not apply, Delete removes the point
	QVERIFY(dialog.isVisible());
	dialog.points()->setFocus();
	QTest::keyClick(dialog.points(), Qt::Key_Delete);
	QCOMPARE(dialog.calibration().points.size(), 3);
	QCOMPARE(dialog.calibration().points.first().from, 11);
}

// a level drag over the plot, to the right and to the left
void TestCalibration::test_drag()
{
	if (!RecordPlot::isAvailable()) QSKIP("built without the plots");
	CalibrationDialog dialog(source, QString(), RECORD);
	dialog.show();
	QVERIFY(QTest::qWaitForWindowExposed(&dialog));
	QTest::qWait(PAINT_WAIT);
	QWidget* view = nullptr;
	for (QWidget* w : dialog.recordPlot()->findChildren<QWidget*>()) {
		if (w->inherits("JKQTPlotter")) view = w;
	}
	QVERIFY(view);
	const QPoint from(view->width() / 3, view->height() / 2), to(view->width() / 2, view->height() / 2);
	const QRectF range = dialog.recordPlot()->range();
	auto drag = [view](const QPoint& a, const QPoint& b) {
		QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, a);
		QMouseEvent move(QEvent::MouseMove, b, view->mapToGlobal(b), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
		qApp->sendEvent(view, &move);
		QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, b);
	};
	drag(from, to);
	QVERIFY(dialog.addButton()->isEnabled());
	dialog.addButton()->click();
	drag(to, from);
	dialog.addButton()->click();
	const QList<CalibrationPoint> points = dialog.calibration().points;
	QCOMPARE(points.size(), 2);
	QVERIFY(points.at(0).from > 1 && points.at(0).to > points.at(0).from && points.at(0).to < 37);
	QCOMPARE(points.at(1).from, points.at(0).from);
	QCOMPARE(points.at(1).to, points.at(0).to);
	// no zoom
	QCOMPARE(dialog.recordPlot()->range(), range);
}

// the points stay, the readings are of another quantity
void TestCalibration::test_law_changed()
{
	CalibrationDialog dialog(source, QString(), RECORD);
	dialog.select(1, 8);
	dialog.addButton()->click();
	type(&dialog, 0, "783");
	const int other = dialog.laws()->findData(source->law("U_{in}"));
	dialog.laws()->setCurrentIndex(other);
	emit dialog.laws()->activated(other);
	QCOMPARE(dialog.calibration().points.size(), 1);
	QVERIFY(!dialog.calibration().points.first().hasReference);
	QCOMPARE(dialog.calibration().found, QStringList("m"));
	QCOMPARE(dialog.found().size(), 3);
	dialog.found().at(1)->setChecked(true);
	QCOMPARE(dialog.calibration().found, QStringList() << "m" << "k");
	type(&dialog, 0, "2,5");
	QCOMPARE(dialog.status()->text(), QString("m and k are multiplied: one of them must be known"));
	dialog.found().at(1)->setChecked(false);
	QVERIFY(dialog.applyButton()->isEnabled());
	// no law of the quantity
	CalibrationDialog none(source, "R2", QString());
	QVERIFY(!none.applyButton()->isEnabled());
	QCOMPARE(none.laws()->currentIndex(), -1);
}

void TestCalibration::test_apply()
{
	Calibration c(source->laws().at(source->law(LAW)), source->description().model);
	c.points << point(source.data(), c.law, 1, 8, 783) << point(source.data(), c.law, 11, 18, 1563)
			 << point(source.data(), c.law, 21, 28, 3131);
	QVERIFY(c.fit());
	QString error;
	QVERIFY2(win->applyCalibration(*source, c, QStringList("k"), &error), qPrintable(error));
	DataDocument* table = win->currentData();
	QVERIFY(table && !table->isClean());
	const DataQuantity k = *table->data()->model().quantity("k");
	QCOMPARE(k.value, 4.8809);
	QCOMPARE(k.uncertainty, 0.0033);
	QVERIFY(k.source.startsWith("data/calibration-U-") && QFile::exists(work->path() + "/" + k.source));
	QCOMPARE(table->data()->model().quantity("b")->value, 0.0);
	QCOMPARE(table->undoStack()->count(), 1);
	table->undoStack()->undo();
	table->refresh();
	QCOMPARE(table->data()->model().quantity("k")->value, 4.9);
	QVERIFY(QFile::exists(work->path() + "/" + k.source));
	// a read-only table is refused before a file is written
	table->text()->setReadOnlyFlag(true);
	const int files = QDir(work->path() + "/data").entryList(QDir::Files).size();
	QVERIFY(!win->applyCalibration(*source, c, QStringList("k"), &error));
	QCOMPARE(QDir(work->path() + "/data").entryList(QDir::Files).size(), files);
}

// the calibration the source names is opened with its points, a record that is gone too
void TestCalibration::test_continued()
{
	Calibration c(source->laws().at(source->law(LAW)), source->description().model);
	c.points << point(source.data(), c.law, 1, 8, 783) << point(source.data(), c.law, 1, 8, 490, true, TWO_TABLES);
	c.found = QStringList("k");
	QVERIFY(c.fit());
	QString error;
	QVERIFY(win->applyCalibration(*source, c, c.found, &error));
	QVERIFY(QFile::remove(work->path() + "/data/" + RECORD + ".csv"));
	source = win->calibrationSource(&error);
	CalibrationDialog dialog(source, "k", QString());
	QCOMPARE(dialog.calibration().points.size(), 2);
	QCOMPARE(dialog.calibration().found, QStringList("k"));
	QCOMPARE(dialog.calibration().result("k")->text(), c.result("k")->text());
	QCOMPARE(dialog.records()->count(), 2);
	QCOMPARE(dialog.laws()->count(), 2);
}

// Calibrate... of the Records tab and of a measured quantity
void TestCalibration::test_entries()
{
	QString error;
	QString title;
	auto watch = [&title]() {
		QTimer::singleShot(0, qApp, [&title]() {
			QDialog* dialog = qobject_cast<QDialog*>(qApp->activeModalWidget());
			if (!dialog) return;
			title = dialog->windowTitle();
			dialog->reject();
		});
	};
	QVERIFY(win->openRecords(&error));
	QPushButton* button = win->currentRecords()->page()->findChild<QPushButton*>("recordCalibrate");
	QVERIFY(button);
	button->click();
	watch();
	QTRY_COMPARE(title, QString("Calibration"));
	QVERIFY(win->openTable(work->path() + "/data.json", &error));
	DataDocument* table = win->currentData();
	const DataTableModel* model = table->table();
	const QModelIndex k = model->rowOf(DataTableModel::rowQuantity, "k"), n = model->rowOf(DataTableModel::rowQuantity, "N");
	QCOMPARE(table->measuredAt(k), QString("k"));
	QCOMPARE(table->measuredAt(model->index(0, 0, k)), QString("k"));
	QCOMPARE(table->measuredAt(n), QString());
	watch();
	emit table->calibrateRequested("k");
	QCOMPARE(title, QString("Calibration of k"));
}

#include "l4_runner.h"
L4_TEST_MAIN("calibration", TestCalibration)
#include "l4-calibration.moc"
