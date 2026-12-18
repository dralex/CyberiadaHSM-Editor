/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Records tab: the points and the intervals of a plot, the list with its ticks, the window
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
#include <QAction>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QPushButton>
#include <QSvgRenderer>
#include <QTableView>
#include <QTemporaryDir>
#include <QTreeWidget>

#include "cyberiada_constants.h"
#include "document_mode.h"
#include "record_document.h"
#include "record_list.h"
#include "record_plot.h"
#include "record_properties_view.h"
#include "record_series.h"
#include "records_document.h"
#include "smeditor_window.h"

static const char* const PROJECT = "projects/plots";
static const char* const NEWEST = "probe-2026-01-03-090000";
static const char* const BATTERY = "probe-2026-01-02-100000";
static const char* const COLUMN = "probe-2026-01-01-080000";
static const char* const PICTURES = QT_TESTCASE_BUILDDIR "/tests/";

class TestRecords: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_axes();
	void test_units();
	void test_lines();
	void test_statistics();
	void test_intervals_data();
	void test_intervals();
	void test_colors();
	void test_cache();
	void test_tab();
	void test_ticks();
	void test_controls();
	void test_zoom();
	void test_tooltip();
	void test_growth();
	void test_open();
	void test_export();
	void test_look();

private:
	// a record of one table; the meaning of its columns, "?" for none
	static Record record(const QStringList& columns, const QStringList& rows);
	static PlotSource source(const Record& record, int color = 0);
	static DataModel model();
	// of one column
	static Plot histogram(const QStringList& values);
	RecordsDocument* open(CyberiadaSMEditorWindow* win);
	static int row(RecordsDocument* doc, const QString& name);
	static void choose(QComboBox* box, const QString& text);

	QString folder;
	QTemporaryDir work;
};

void TestRecords::initTestCase()
{
	qApp->setProperty("batchMode", true);
	folder = QDir(PROJECT).absolutePath();
	QVERIFY(work.isValid());
}

Record TestRecords::record(const QStringList& columns, const QStringList& rows)
{
	QStringList lines = QStringList() << Record::formatLine(), names;
	for (const QString& c : columns) {
		lines << "# column: " + c;
		names << c.section(" = ", 0, 0);
	}
	lines << "# " + names.join(';') << rows;
	Record r;
	QString error;
	if (!Record::read(lines.join('\n'), &r, &error)) qWarning("%s", qPrintable(error));
	return r;
}

PlotSource TestRecords::source(const Record& record, int color)
{
	PlotSource s;
	s.id = s.name = QString("record %1").arg(color);
	s.color = color;
	s.record = &record;
	return s;
}

DataModel TestRecords::model()
{
	QFile file(QString(PROJECT) + "/data.json");
	return file.open(QIODevice::ReadOnly) ? DataModel::parse(QString::fromUtf8(file.readAll())) : DataModel();
}

Plot TestRecords::histogram(const QStringList& values)
{
	const Record r = record(QStringList() << "N = N [1]", values);
	PlotOptions options;
	options.y = "N";
	options.draw = PlotOptions::histogram;
	return Plot::make(QList<PlotSource>() << source(r), options, DataModel());
}

// every column once, the unit of the data description, the name without an entry
void TestRecords::test_axes()
{
	const Record a = record(QStringList() << "t_ms = t [ms]" << "raw = ?", QStringList() << "0;1" << "1;2");
	const Record b = record(QStringList() << "time = t [s]" << "T = T [degC]", QStringList() << "0;21");
	const QList<PlotAxis> axes = Plot::axes(QList<PlotSource>() << source(a) << source(b, 1), model());
	QCOMPARE(axes.size(), 3);
	QCOMPARE(axes.at(0).text(), QString("t, s"));
	QCOMPARE(axes.at(0).tex, QString("t"));
	QCOMPARE(axes.at(0).title, QString("The time"));
	QCOMPARE(axes.at(1).text(), QString("raw"));
	// the description has it no more
	QCOMPARE(axes.at(2).text(), QString("T, degC"));
	QVERIFY(axes.at(2).tex.isEmpty());
	QCOMPARE(Plot::proposed(a).x, QString("t"));
	QCOMPARE(Plot::proposed(a).y, QString("raw"));
	// one column: the number of the row
	const PlotOptions one = Plot::proposed(record(QStringList() << "N = N [1]", QStringList() << "1"));
	QVERIFY(one.x.isEmpty());
	QCOMPARE(one.y, QString("N"));
	QVERIFY(Plot::proposed(record(QStringList() << "N = N [1]", QStringList())).y.isEmpty());
}

// the units and the scales of the records of one quantity meet
void TestRecords::test_units()
{
	const Record a = record(QStringList() << "t_ms = t [ms]" << "U_mV = U [mV]", QStringList() << "1500;1499");
	const Record b = record(QStringList() << "t = t [s] x10" << "U = U [V]", QStringList() << "15;1,499");
	PlotOptions options;
	options.x = "t";
	options.y = "U";
	const Plot plot = Plot::make(QList<PlotSource>() << source(a) << source(b, 1), options, model());
	QCOMPARE(plot.series.size(), 2);
	for (const PlotSeries& s : plot.series) {
		QCOMPARE(s.count, 1);
		QVERIFY(qAbs(s.min.x() - 1.5) < 1e-9);
		QVERIFY(qAbs(s.min.y() - 1499) < 1e-9);
	}
	// the description gave the quantity another dimension since
	const Record c = record(QStringList() << "t = t [V]" << "U = U [V]", QStringList() << "1;2");
	QCOMPARE(Plot::make(QList<PlotSource>() << source(c), options, model()).series.first().count, 1);
	QCOMPARE(Plot::axes(QList<PlotSource>() << source(c), model()).first().text(), QString("t, V"));
}

// a line a table; a row without a value and a summary are no points
void TestRecords::test_lines()
{
	Record r;
	QString error;
	QVERIFY(Record::read(Record::formatLine() + "\n# column: t = t [s]\n# column: N = N [1]\n# t;N\n0;1\n1;\n2;3\n# 1;2\n"
						 "# t;N\n0;5\n# N\n7\n", &r, &error));
	PlotOptions options;
	options.x = "t";
	options.y = "N";
	const Plot plot = Plot::make(QList<PlotSource>() << source(r), options, DataModel());
	const PlotSeries& s = plot.series.first();
	QCOMPARE(s.lines.size(), 2);
	QCOMPARE(s.lines.at(0), QVector<QPointF>() << QPointF(0, 1) << QPointF(2, 3));
	QCOMPARE(s.lines.at(1), QVector<QPointF>() << QPointF(0, 5));
	QCOMPARE(s.count, 3);
	QCOMPARE(s.max, QPointF(2, 5));
	options.x.clear();
	QCOMPARE(Plot::make(QList<PlotSource>() << source(r), options, DataModel()).series.first().count, 4);
}

void TestRecords::test_statistics()
{
	const Plot plot = histogram(QStringList() << "2" << "4" << "4" << "4" << "5" << "5" << "7" << "9");
	const PlotSeries& s = plot.series.first();
	QCOMPARE(s.mean, 5.0);
	QVERIFY(qAbs(s.deviation - 2.13809) < 1e-5);
	QCOMPARE(s.statistics(), QString("n = 8, mean 5.0, sd 2.1"));
	QCOMPARE(histogram(QStringList() << "7").series.first().statistics(), QString("n = 1, mean 7"));
}

void TestRecords::test_intervals_data()
{
	QTest::addColumn<QStringList>("values");
	QTest::addColumn<double>("start");
	QTest::addColumn<double>("width");
	QTest::addColumn<QVector<int> >("counts");
	QTest::newRow("steps of one") << (QStringList() << "1" << "2" << "2" << "3") << 0.5 << 2.0 << (QVector<int>() << 3 << 1);
	QTest::newRow("one value") << (QStringList() << "5" << "5") << 4.5 << 1.0 << (QVector<int>() << 2);
	QTest::newRow("steps of five") << (QStringList() << "0" << "5" << "10" << "15") << -2.5 << 10.0 << (QVector<int>() << 2 << 2);
	QTest::newRow("a far one") << (QStringList() << "0" << "1" << "100" << "1") << -0.5 << 100.0 << (QVector<int>() << 3 << 1);
}

// an interval takes whole steps of the values, no value is on its edge
void TestRecords::test_intervals()
{
	QFETCH(QStringList, values);
	QFETCH(double, start);
	QFETCH(double, width);
	QFETCH(QVector<int>, counts);
	const Plot plot = histogram(values);
	QCOMPARE(plot.start, start);
	QCOMPARE(plot.width, width);
	QCOMPARE(plot.series.first().counts, counts);
}

// a colour is taken and freed by its record only; the ninth is refused
void TestRecords::test_colors()
{
	QDir(work.path()).mkpath("many");
	const QDir many(work.filePath("many"));
	for (int i = 0; i <= RECORD_COLORS; i++) {
		QFile file(many.filePath(QString("m%1.csv").arg(i)));
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("# Cyberiada-Record-0.1\n# column: N = N [1]\n# N\n1\n2\n");
	}
	DataStore store;
	store.name = "local";
	store.driver = "csv";
	store.path = "many";
	RecordList list;
	list.read(RecordList::Stores() << RecordStore::make(store, work.path()), [](const Record&) { return QStringList(); });
	QCOMPARE(list.items().size(), RECORD_COLORS + 1);
	QString error;
	for (int i = 0; i < RECORD_COLORS; i++) QVERIFY(list.setDrawn(i, true, &error));
	for (int i = 0; i < RECORD_COLORS; i++) QCOMPARE(list.items().at(i).color, i);
	QVERIFY(!list.setDrawn(RECORD_COLORS, true, &error));
	QVERIFY(!error.isEmpty());
	const QModelIndex last = list.index(RECORD_COLORS, RecordList::columnDraw);
	QVERIFY(!(list.flags(last) & Qt::ItemIsUserCheckable));
	QCOMPARE(last.data(Qt::ToolTipRole).toString(), error);
	list.setDrawn(2, false);
	QVERIFY(list.flags(last) & Qt::ItemIsUserCheckable);
	QVERIFY(list.setData(last, Qt::Checked, Qt::CheckStateRole));
	QCOMPARE(list.items().at(RECORD_COLORS).color, 2);
	QCOMPARE(list.items().at(3).color, 3);
	QCOMPARE(list.drawn().size(), RECORD_COLORS);
}

// the rows of the ticked only; a file that changed is read again, its tick stays
void TestRecords::test_cache()
{
	QDir(work.path()).mkpath("one");
	const QString path = work.filePath("one/a.csv");
	auto write = [&path](const char* rows) {
		QFile file(path);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write("# Cyberiada-Record-0.1\n# column: N = N [1]\n# N\n");
		file.write(rows);
	};
	write("1\n2\n");
	DataStore store;
	store.name = "local";
	store.driver = "csv";
	store.path = "one";
	const RecordList::Stores stores = RecordList::Stores() << RecordStore::make(store, work.path());
	const RecordList::Changes none = [](const Record&) { return QStringList(); };
	RecordList list;
	list.read(stores, none);
	QVERIFY(list.items().first().record.entries().isEmpty());
	QCOMPARE(list.items().first().record.rows(), 2);
	list.setDrawn(0, true);
	QVERIFY(!list.items().first().record.entries().isEmpty());
	write("1\n2\n3\n");
	list.read(stores, none);
	QVERIFY(list.items().first().isDrawn());
	QCOMPARE(list.items().first().record.rows(), 3);
	QVERIFY(!list.items().first().record.entries().isEmpty());
	QFile later(path);
	QVERIFY(later.open(QIODevice::WriteOnly));
	later.write("# Cyberiada-Record-9.9\n");
	later.close();
	list.read(stores, none);
	QCOMPARE(list.items().size(), 1);
	QVERIFY(!list.items().first().isDrawn());
	QVERIFY(!list.items().first().error.isEmpty());
	QVERIFY(!list.setDrawn(0, true));
}

RecordsDocument* TestRecords::open(CyberiadaSMEditorWindow* win)
{
	QString error;
	if (!win->openFile(folder + "/CYBERIADA.md", &error) || !win->openRecords(&error)) qWarning("%s", qPrintable(error));
	return win->currentRecords();
}

int TestRecords::row(RecordsDocument* doc, const QString& name)
{
	return doc->list()->find(name);
}

void TestRecords::choose(QComboBox* box, const QString& text)
{
	box->setCurrentIndex(box->findText(text));
	emit box->activated(box->currentIndex());
}

// Project > Records: one tab, read-only, its docks and its actions
void TestRecords::test_tab()
{
	CyberiadaSMEditorWindow win;
	QAction* action = win.findChild<QAction*>("actionRecords");
	QVERIFY(action && !action->isEnabled());
	QString error;
	QVERIFY(!win.openRecords(&error));
	RecordsDocument* doc = open(&win);
	QVERIFY(doc);
	QVERIFY(action->isEnabled());
	QCOMPARE(doc->mode(), QString(MODE_RECORDS));
	QCOMPARE(doc->title(), QString("The bench"));
	QVERIFY(!doc->hasFile() && doc->isReadOnly() && doc->isClean());
	QCOMPARE(win.project().title(), QString("The bench"));
	QCOMPARE(doc->list()->items().size(), 5);
	// the newest one is drawn
	QCOMPARE(doc->plot().series.size(), 1);
	QCOMPARE(doc->plot().series.first().id, QString("local/") + NEWEST);
	QVERIFY(!win.findChild<QAction*>("actionSave")->isEnabled());
	QVERIFY(win.findChild<QAction*>("actionExport")->isEnabled() == RecordPlot::isAvailable());
	// the header of the selected one
	QVERIFY(win.recordProperties()->isVisibleTo(&win));
	const int tabs = win.findChildren<RecordsDocument*>().size();
	QVERIFY(win.openFile(folder + "/CYBERIADA.md", &error));
	QVERIFY(!win.currentRecords());
	action->trigger();
	QCOMPARE(win.currentRecords(), doc);
	QCOMPARE(win.findChildren<RecordsDocument*>().size(), tabs);
}

void TestRecords::test_ticks()
{
	CyberiadaSMEditorWindow win;
	win.resize(1200, 700);
	win.show();
	RecordsDocument* doc = open(&win);
	QTableView* view = doc->view();
	QSignalSpy drawn(doc, &RecordsDocument::plotChanged);
	const QModelIndex battery = doc->list()->index(row(doc, BATTERY), RecordList::columnDraw);
	// the mark of the tick, in the middle of the cell or left of it
	const QRect cell = view->visualRect(battery);
	for (int x = cell.left() + 1; x < cell.right() && drawn.isEmpty(); x += 2) {
		QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(x, cell.center().y()));
	}
	QCOMPARE(drawn.size(), 1);
	QCOMPARE(doc->plot().series.size(), 2);
	QCOMPARE(doc->currentItem()->id, QString(BATTERY));
	QTreeWidget* properties = win.recordProperties();
	QCOMPARE(properties->findItems("the battery", Qt::MatchExactly | Qt::MatchRecursive, 1).size(), 1);
	// the keys
	QTest::keyClick(view, Qt::Key_Space);
	QCOMPARE(doc->plot().series.size(), 1);
	QTest::keyClick(view, Qt::Key_Space);
	QCOMPARE(doc->plot().series.size(), 2);
	// none is left
	doc->list()->clearDrawn();
	QVERIFY(doc->plot().isEmpty());
	QVERIFY(!win.findChild<QAction*>("actionExport")->isEnabled());
}

void TestRecords::test_controls()
{
	CyberiadaSMEditorWindow win;
	RecordsDocument* doc = open(&win);
	QComboBox* x = doc->page()->findChild<QComboBox*>("recordAxisX");
	QComboBox* y = doc->page()->findChild<QComboBox*>("recordAxisY");
	QComboBox* draw = doc->page()->findChild<QComboBox*>("recordDraw");
	QVERIFY(x && y && draw);
	QCOMPARE(x->currentText(), QString("t, s"));
	QCOMPARE(y->currentText(), QString("U, mV"));
	choose(y, "N");
	QCOMPARE(doc->plot().options.y, QString("N"));
	// the number of the row
	x->setCurrentIndex(0);
	emit x->activated(0);
	QVERIFY(doc->plot().x.isRow());
	QCOMPARE(doc->plot().series.first().max.x(), 3.0);
	choose(draw, "histogram");
	QVERIFY(doc->plot().width > 0);
	QVERIFY(!x->isEnabled());
	choose(draw, "points");
	QVERIFY(x->isEnabled());
	// the choice stays while a ticked record has it, else that of the record
	QVERIFY(doc->list()->setDrawn(row(doc, BATTERY), true));
	QCOMPARE(doc->plot().options.y, QString("N"));
	doc->list()->clearDrawn();
	QVERIFY(doc->list()->setDrawn(row(doc, COLUMN), true));
	QCOMPARE(doc->plot().options.y, QString("raw"));
	QVERIFY(doc->plot().x.isRow());
	QCOMPARE(doc->plot().options.draw, PlotOptions::points);
}

// the zoom stays while the rows come, not for other axes
void TestRecords::test_zoom()
{
	if (!RecordPlot::isAvailable()) QSKIP("no plots");
	CyberiadaSMEditorWindow win;
	RecordsDocument* doc = open(&win);
	RecordPlot* plot = doc->plotView();
	const QRectF all = plot->range();
	QVERIFY(all.contains(QPointF(0, 1489)) && all.contains(QPointF(0.02, 1494)));
	const QRectF part(0.005, 1490, 0.01, 2);
	plot->setRange(part);
	QVERIFY(doc->list()->setDrawn(row(doc, BATTERY), true));
	QCOMPARE(plot->range(), part);
	doc->page()->findChild<QPushButton*>()->click();
	QVERIFY(plot->range().contains(QPointF(0.03, 1465)));
	plot->setRange(part);
	PlotOptions options = doc->plot().options;
	options.y = "N";
	QString error;
	QVERIFY(doc->setOptions(options, &error));
	QVERIFY(plot->range().contains(QPointF(0, 300)));
}

void TestRecords::test_tooltip()
{
	if (!RecordPlot::isAvailable()) QSKIP("no plots");
	CyberiadaSMEditorWindow win;
	win.resize(1200, 700);
	win.show();
	RecordsDocument* doc = open(&win);
	// the widget gets its size after a delay
	QTest::qWait(300);
	const QString somewhere = doc->plotView()->textAt(QPointF(-1000, -1000));
	QVERIFY(somewhere.isEmpty());
	QString text;
	for (int x = 0; x < doc->plotView()->width() && !text.contains("U = 1494 mV"); x += 5) {
		for (int y = 0; y < doc->plotView()->height() && !text.contains("U = 1494 mV"); y += 5) {
			text = doc->plotView()->textAt(QPointF(x, y));
		}
	}
	QCOMPARE(text, QString("01-03 09:00:00 1111111+\nt = 0.01 s\nU = 1494 mV"));
	PlotOptions options = doc->plot().options;
	options.draw = PlotOptions::histogram;
	QString error;
	QVERIFY(doc->setOptions(options, &error));
	const QSize size = doc->plotView()->size();
	QVERIFY(doc->plotView()->textAt(QPointF(size.width() / 2, size.height() / 2)).contains("\n01-03 09:00:00 1111111+: "));
}

// a recording: the list counts its rows, the plot draws them when it is ticked
void TestRecords::test_growth()
{
	CyberiadaSMEditorWindow win;
	RecordsDocument* doc = open(&win);
	const QString id = "probe-2026-01-04-120000";
	auto field = [](const char* key, const QString& value) {
		RecordEntry e;
		e.kind = RecordEntry::field;
		e.key = key;
		e.value = value;
		return e;
	};
	doc->begin("local", id, work.filePath(id + ".csv"), Record());
	doc->append(field(RECORD_STARTED, "2026-01-04T12:00:00Z"));
	doc->append(field(RECORD_COLUMN, "t_ms = t [ms]"));
	doc->append(field(RECORD_COLUMN, "U_mV = U [mV]"));
	RecordEntry e;
	e.kind = RecordEntry::table;
	e.fields << "t_ms" << "U_mV";
	doc->append(e);
	QCOMPARE(row(doc, "local/" + id), 0);
	QVERIFY(doc->list()->isRecording());
	doc->list()->clearDrawn();
	QVERIFY(doc->list()->setDrawn(0, true));
	QVERIFY(doc->plot().isEmpty());
	e.kind = RecordEntry::row;
	for (int i = 0; i < 3; i++) {
		e.fields = QStringList() << QString::number(i * 10) << QString::number(1500 + i);
		doc->append(e);
	}
	// not at every row
	QVERIFY(doc->plot().isEmpty());
	QTRY_COMPARE_WITH_TIMEOUT(doc->plot().series.first().count, 3, 10 * PLOT_REFRESH_MS);
	QCOMPARE(doc->list()->index(0, RecordList::columnRows).data().toInt(), 3);
	// a new reading of the stores keeps it
	QString error;
	QVERIFY(win.openFile(folder + "/CYBERIADA.md", &error));
	QVERIFY(win.openRecords(&error));
	QCOMPARE(row(doc, "local/" + id), 0);
	QCOMPARE(doc->plot().series.first().count, 3);
	// the plot that is not zoomed follows the rows
	e.fields = QStringList() << "5000" << "1600";
	doc->append(e);
	doc->end();
	QVERIFY(!RecordPlot::isAvailable() || doc->plotView()->range().contains(QPointF(5, 1600)));
	QVERIFY(!doc->list()->isRecording());
	QCOMPARE(doc->plot().series.first().count, 4);
}

// Enter and a double click open the record, not the one of the tick
void TestRecords::test_open()
{
	CyberiadaSMEditorWindow win;
	win.resize(1200, 700);
	win.show();
	RecordsDocument* doc = open(&win);
	QTableView* view = doc->view();
	auto click = [view](const QModelIndex& index) {
		const QPoint at = view->visualRect(index).center();
		QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
		QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
	};
	click(doc->list()->index(row(doc, BATTERY), RecordList::columnDraw));
	QCoreApplication::processEvents();
	QCOMPARE(win.currentRecords(), doc);
	click(doc->list()->index(row(doc, BATTERY), RecordList::columnNote));
	QTRY_VERIFY(win.currentRecord());
	QCOMPARE(win.currentRecord()->title(), QString(BATTERY));
	QString error;
	QVERIFY(win.openRecords(&error));
	view->setCurrentIndex(doc->list()->index(row(doc, COLUMN), RecordList::columnProgram));
	QTest::keyClick(view, Qt::Key_Return);
	QTRY_VERIFY(win.currentRecord());
	QCOMPARE(win.currentRecord()->title(), QString(COLUMN));
	// closed, the list is there again
	win.closeDocument(win.currentTab(), true);
	QVERIFY(win.currentRecords() || win.currentRecord());
}

void TestRecords::test_export()
{
	CyberiadaSMEditorWindow win;
	RecordsDocument* doc = open(&win);
	QString error;
	const QString svg = work.filePath("plot.svg"), png = work.filePath("plot.png");
	if (!RecordPlot::isAvailable()) {
		QVERIFY(!doc->plotView()->save(svg, 96, &error));
		QVERIFY(!error.isEmpty());
		return;
	}
	QVERIFY2(doc->plotView()->save(svg, 96, &error), qPrintable(error));
	QSvgRenderer renderer(svg);
	QVERIFY(renderer.isValid());
	QCOMPARE(renderer.viewBox().size(), QSize(PLOT_PICTURE_WIDTH, PLOT_PICTURE_HEIGHT));
	QVERIFY(doc->plotView()->save(png, 192, &error));
	const QImage image(png);
	QCOMPARE(image.size(), QSize(PLOT_PICTURE_WIDTH, PLOT_PICTURE_HEIGHT) * 2);
	// on white, in the colour of the record
	QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white));
	bool found = false;
	const QColor color = Plot::color(0, false);
	for (int y = 0; y < image.height() && !found; y++) {
		for (int x = 0; x < image.width() && !found; x++) found = image.pixelColor(x, y) == color;
	}
	QVERIFY(found);
	QVERIFY(!doc->plotView()->save(work.filePath("no/such/folder.svg"), 96, &error));
	doc->list()->clearDrawn();
	QVERIFY(!doc->plotView()->save(svg, 96, &error));
}

// the pictures of the window, to be looked at
void TestRecords::test_look()
{
	CyberiadaSMEditorWindow win;
	win.resize(1400, 760);
	win.show();
	RecordsDocument* doc = open(&win);
	QVERIFY(doc->list()->setDrawn(row(doc, BATTERY), true));
	QTest::qWait(300);
	QVERIFY(win.grab().save(QString(PICTURES) + "records-light.png"));
	const QPalette light = qApp->palette();
	QPalette dark = light;
	dark.setColor(QPalette::Window, QColor("#2b2b2b"));
	dark.setColor(QPalette::Base, QColor("#1e1e1e"));
	dark.setColor(QPalette::AlternateBase, QColor("#262626"));
	dark.setColor(QPalette::Button, QColor("#3a3a3a"));
	for (QPalette::ColorRole role : { QPalette::Text, QPalette::WindowText, QPalette::ButtonText }) dark.setColor(role, QColor("#dddddd"));
	qApp->setPalette(dark);
	QTest::qWait(300);
	QVERIFY(win.grab().save(QString(PICTURES) + "records-dark.png"));
	// the export of a dark window is light
	const QString svg = work.filePath("look.svg");
	QString error;
	if (doc->plotView()->save(svg, 96, &error)) {
		QImage picture(PLOT_PICTURE_WIDTH, PLOT_PICTURE_HEIGHT, QImage::Format_ARGB32);
		picture.fill(Qt::transparent);
		QPainter painter(&picture);
		QSvgRenderer(svg).render(&painter);
		painter.end();
		QCOMPARE(picture.pixelColor(0, 0), QColor(Qt::white));
		QVERIFY(picture.save(QString(PICTURES) + "records-svg.png"));
	}
	qApp->setPalette(light);
}

#include "l4_runner.h"
L4_TEST_MAIN("records", TestRecords)
#include "l4-records.moc"
