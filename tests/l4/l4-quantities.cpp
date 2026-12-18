/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The quantities of a project framed in the formulas (EDIT-DATA-2)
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
#include <QApplication>
#include <QCheckBox>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QTemporaryDir>

#include "code_editor.h"
#include "data_document.h"
#include "data_table_model.h"
#include "data_view.h"
#include "element_library.h"
#include "markdown_importer.h"
#include "markdown_objects.h"
#include "markdown_view.h"
#include "math_renderer.h"
#include "quantity_symbols.h"
#include "settings_manager.h"
#include "smeditor_window.h"
#include "tex_symbol.h"
#include "text_document.h"
#include "text_scheme.h"
#include "dialogs/text_scheme_panel.h"

static const QSize WINDOW_SIZE(1100, 700);
// a click acts once its event is over
static const int CLICK_WAIT_MS = 50;

static const char* const OVERVIEW = "# The meter\n\n* [The page](page.md \"ontology\")\n* [The values](data.json \"data\")\n";
static const char* const DATA =
	"{\"format\": \"Cyberiada-Data-0.1\",\n"
	" \"quantities\": {\n"
	"   \"k\": {\"tex\": \"k\", \"title\": \"The step\", \"unit\": \"mV\", \"kind\": \"measured\",\n"
	"         \"value\": 4.883, \"uncertainty\": 0.005, \"source\": \"data/cal.csv\"},\n"
	"   \"N\": {\"tex\": \"N\", \"unit\": \"1\", \"kind\": \"observed\"},\n"
	"   \"U\": {\"tex\": \"U_{in}\", \"title\": \"The voltage\", \"unit\": \"V\", \"kind\": \"derived\"}},\n"
	" \"code\": {\n"
	"   \"K_UV\": {\"quantity\": \"k\", \"role\": \"constant\", \"type\": \"long\", \"unit\": \"uV\"},\n"
	"   \"k_x\": {\"quantity\": \"k\", \"role\": \"variable\", \"type\": \"int\", \"scale\": 1000}}}\n";
static const char* const PAGE =
	"# The scale\n"
	"\n"
	"The voltage $U_{in} = kN + b$, the step `$k$` and k.\n"
	"\n"
	"$$\n"
	"k^2 = \\frac{N}{T_N} +\n"
	"k\n"
	"$$\n";
// the framed symbols of the page, as the source has them
static const char* const FRAMED = "3:14 U_{in}|3:23 k|3:24 N|6:1 k|6:13 N|7:1 k";

class TestQuantities: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_places_data();
	void test_places();
	void test_marked_data();
	void test_marked();
	void test_rectangles_data();
	void test_rectangles();
	void test_hover();
	void test_source();
	void test_source_click();
	void test_wrapped();
	void test_view();
	void test_preview();
	void test_follow();
	void test_outside();
	void test_switches();
	void test_colors();
	void test_pdf();
	void test_panel();

private:
	// the project of the test, its page open in a shown window
	struct Opened {
		QString                 folder;
		CyberiadaSMEditorWindow window;
		TextDocument*           page = nullptr;
		CodeEditor* editor() const { return page->editor(); }
		MarkdownView* view() const { return page->page()->findChild<MarkdownView*>(); }
	};
	bool open(Opened& o, const QString& name, const QString& text = PAGE);
	static bool write(const QString& file, const QString& text);
	// "line:column symbol" of the marks of the source, '|' between
	static QString framed(const TextDocument* doc);
	// the place of a character of the source in its viewport
	static QPoint at(const CodeEditor* editor, int line, int column);
	static bool shows(const QImage& image, const QColor& color);
	// how far the middle of the ink between the last two frame lines of a row stands from theirs, a
	// large number when there are none
	static qreal offMiddle(const QImage& image, int row, const QColor& frame);

	QTemporaryDir home;
};

void TestQuantities::initTestCase()
{
	qApp->setProperty("batchMode", true);
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
}

void TestQuantities::init()
{
	SettingsManager& sm = SettingsManager::instance();
	sm.setQuantitiesInView(true);
	sm.setQuantitiesInSource(true);
	sm.setMarkdownPreview(false);
	sm.setTextSchemes(builtinTextSchemes());
	sm.setTextScheme(TEXT_SCHEME_DEFAULT);
}

bool TestQuantities::write(const QString& file, const QString& text)
{
	QFile f(file);
	return f.open(QIODevice::WriteOnly) && f.write(text.toUtf8()) >= 0;
}

bool TestQuantities::open(Opened& o, const QString& name, const QString& text)
{
	o.folder = QDir(home.path()).filePath(name);
	if (!QDir().mkpath(o.folder) || !write(o.folder + "/CYBERIADA.md", OVERVIEW) || !write(o.folder + "/data.json", DATA) ||
		!write(o.folder + "/page.md", text)) {
		return false;
	}
	o.window.resize(WINDOW_SIZE);
	o.window.show();
	QString error;
	if (!o.window.openFile(o.folder + "/page.md", &error)) {
		qWarning() << error;
		return false;
	}
	o.page = o.window.currentText();
	return o.page && QTest::qWaitForWindowExposed(&o.window);
}

QString TestQuantities::framed(const TextDocument* doc)
{
	QStringList list;
	for (QTextBlock block = doc->editor()->document()->begin(); block.isValid(); block = block.next()) {
		for (const QTextLayout::FormatRange& range : block.layout()->formats()) {
			if (!range.format.hasProperty(CodeQuantityProperty)) continue;
			list << QString("%1:%2 %3").arg(block.blockNumber() + 1).arg(range.start + 1)
			                           .arg(block.text().mid(range.start, range.length));
		}
	}
	return list.join('|');
}

QPoint TestQuantities::at(const CodeEditor* editor, int line, int column)
{
	QTextCursor cursor(editor->document()->findBlockByNumber(line - 1));
	cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, column - 1);
	const QRect before = editor->cursorRect(cursor);
	cursor.movePosition(QTextCursor::Right);
	return QPoint((before.left() + editor->cursorRect(cursor).left()) / 2, before.center().y());
}

bool TestQuantities::shows(const QImage& image, const QColor& color)
{
	for (int y = 0; y < image.height(); y++) {
		for (int x = 0; x < image.width(); x++) {
			if (image.pixelColor(x, y).rgb() == color.rgb()) return true;
		}
	}
	return false;
}

qreal TestQuantities::offMiddle(const QImage& image, int row, const QColor& frame)
{
	const qreal none = image.width();
	int right = image.width() - 1;
	while (right >= 0 && image.pixelColor(right, row).rgb() != frame.rgb()) right--;
	int left = right - 1;
	while (left >= 0 && image.pixelColor(left, row).rgb() != frame.rgb()) left--;
	if (left < 0) return none;
	qreal ink = 0, moment = 0;
	for (int x = left + 1; x < right; x++) {
		const qreal dark = 255 - qGray(image.pixelColor(x, row).rgb());
		ink += dark;
		moment += dark * x;
	}
	return ink > 0 ? qAbs(moment / ink - (left + right) / 2.0) : none;
}

// the places of the symbols: the longest at a place, none inside another, the first of equal ones
void TestQuantities::test_places_data()
{
	QTest::addColumn<QString>("formula");
	QTest::addColumn<QString>("symbols");
	QTest::addColumn<QString>("places");
	QTest::newRow("in a run") << "U = kN + b" << "k|N" << "0:k 1:N";
	QTest::newRow("a power") << "k^2 + k_0" << "k" << "0:k";
	QTest::newRow("the longest") << "R_1 + R" << "R|R_1" << "1:R_1 0:R";
	QTest::newRow("another writing") << "R_{1} + R_ 1" << "R_1" << "0:R_{1} 0:R_ 1";
	QTest::newRow("none inside another") << "U_{k}" << "k|U_k" << "1:U_{k}";
	QTest::newRow("the first of equal ones") << "N" << "x|N|N" << "1:N";
	QTest::newRow("a command") << "\\alpha_0 \\alpha" << "\\alpha" << "0:\\alpha";
	QTest::newRow("over a line") << "a +\nk" << "k" << "0:k";
	QTest::newRow("words") << "\\text{k} \\mathrm{kN} \\begin{matrix}k\\end{matrix}" << "k|m" << "0:k";
	QTest::newRow("no symbols") << "k" << "" << "";
	QTest::newRow("an empty one") << "k" << "|k" << "1:k";
}

void TestQuantities::test_places()
{
	QFETCH(QString, formula);
	QFETCH(QString, symbols);
	QFETCH(QString, places);
	const QStringList list = symbols.split('|');
	QStringList found;
	for (const TexSymbolPlace& p : texSymbolPlaces(formula, texSymbols(list))) {
		found << QString("%1:%2").arg(p.symbol).arg(formula.mid(p.begin, p.end - p.begin));
	}
	QCOMPARE(found.join(' '), places);
}

// whole runs are marked: two letters set apart stand wider than one text
void TestQuantities::test_marked_data()
{
	QTest::addColumn<QString>("formula");
	QTest::addColumn<QString>("symbols");
	QTest::addColumn<int>("marks");
	QTest::newRow("a letter") << "k + 1" << "k" << 1;
	QTest::newRow("two in a run") << "kN" << "k|N" << 1;
	QTest::newRow("a subscript") << "R_1 R_2" << "R_1|R_2" << 4;
	QTest::newRow("none") << "a + 1" << "k" << 0;
}

void TestQuantities::test_marked()
{
	QFETCH(QString, formula);
	QFETCH(QString, symbols);
	QFETCH(int, marks);
	QVector<TexMark> list;
	const QString text = texMarked(formula, texSymbolPlaces(formula, texSymbols(symbols.split('|'))), &list);
	if (!marks) QCOMPARE(text, formula);
	QCOMPARE(text.count("\\textcolor"), marks);
	QCOMPARE(list.size(), marks);
}

// a rectangle per symbol, in their order, inside the drawn formula, of a plausible size
void TestQuantities::test_rectangles_data()
{
	QTest::addColumn<QString>("formula");
	QTest::addColumn<bool>("display");
	QTest::addColumn<QString>("symbols");
	QTest::addColumn<QString>("found");
	QTest::newRow("a run") << "U = kN + b" << false << "b|k|N|U" << "3 1 2 0";
	QTest::newRow("a fraction") << "m = \\frac{R_1 + R_2}{R_2}" << true << "m|R_1|R_2" << "0 1 2 2";
	QTest::newRow("a power") << "k^2" << false << "k" << "0";
	QTest::newRow("a root") << "\\sqrt{x + y}" << true << "y" << "0";
	QTest::newRow("greek") << "\\alpha x" << false << "\\alpha" << "0";
	QTest::newRow("a sum") << "\\sum_{i=1}^{n} x_i" << true << "n|x_i" << "0 1";
	QTest::newRow("none of them") << "T_0" << false << "T" << "";
	QTest::newRow("not read") << "\\frac{k" << false << "k" << "";
}

void TestQuantities::test_rectangles()
{
#ifndef CYBERIADA_WITH_MATH
	QSKIP("the formulas are drawn as text");
#endif
	QFETCH(QString, formula);
	QFETCH(bool, display);
	QFETCH(QString, symbols);
	QFETCH(QString, found);
	const QFont font = QApplication::font();
	MathRenderer& renderer = MathRenderer::instance();
	const MathBox box = renderer.render(formula, display, font, Qt::black);
	const QVector<MathSymbol> list = renderer.symbols(formula, display, font, symbols.split('|'));
	QStringList ids;
	const qreal slack = 1.5;
	for (int i = 0; i < list.size(); i++) {
		const QRectF& rect = list.at(i).rect;
		ids << QString::number(list.at(i).symbol);
		QVERIFY(rect.width() > 1 && rect.height() > 1);
		QVERIFY(rect.left() >= -slack && rect.right() <= box.width + slack);
		QVERIFY(rect.top() >= -box.ascent - slack && rect.bottom() <= box.descent + slack);
		for (int j = 0; j < i; j++) {
			const QRectF both = rect.intersected(list.at(j).rect);
			QVERIFY2(both.width() < slack || both.height() < slack, "the symbols stand apart");
		}
	}
	QCOMPARE(ids.join(' '), found);
	// the second asking is the kept answer
	QCOMPARE(renderer.symbols(formula, display, font, symbols.split('|')).constData(), list.constData());
}

void TestQuantities::test_hover()
{
	Opened o;
	QVERIFY(open(o, "hover"));
	const QList<QuantitySymbol>& list = o.page->quantities();
	QCOMPARE(list.size(), 3);
	QCOMPARE(list.at(0).id, QString("k"));
	QCOMPARE(list.at(0).file, QFileInfo(o.folder + "/data.json").absoluteFilePath());
	QCOMPARE(list.at(0).text, QString::fromUtf8("k: The step\n"
	                                            "measured: 4.883 \xc2\xb1 0.005 mV, data/cal.csv\n"
	                                            "K_UV: constant, long, uV\n"
	                                            "k_x: variable, int, mV, \xc3\x97" "1000\n"
	                                            "Ctrl+click to open data.json"));
	QCOMPARE(list.at(1).text, QString("N\nobserved\nCtrl+click to open data.json"));
	QCOMPARE(list.at(2).text, QString("U: The voltage\nderived, V\nCtrl+click to open data.json"));
}

// the source: the frames round the characters, the lines as without them
void TestQuantities::test_source()
{
	Opened o;
	QVERIFY(open(o, "source"));
	QCOMPARE(framed(o.page), QString(FRAMED));
	const QVector<QRectF> frames = o.editor()->quantityFrames();
	QCOMPARE(frames.size(), QString(FRAMED).split('|').size());
	for (const QRectF& f : frames) QVERIFY(f.width() > 1 && f.height() > 1);
	// U_{in} has six characters of one width, k one
	QVERIFY(qAbs(frames.at(0).width() - 6 * frames.at(1).width()) < 1);
	QVERIFY(qAbs(frames.at(1).right() - frames.at(2).left()) < 1);

	// the hover of a symbol, of the rest of its formula, of a code span and of the text
	QString text;
	QCOMPARE(o.editor()->quantityAt(at(o.editor(), 3, 23), &text), 0);
	QVERIFY(text.startsWith("k: The step\n"));
	QCOMPARE(o.editor()->quantityAt(at(o.editor(), 3, 16)), 2);
	QCOMPARE(o.editor()->quantityAt(at(o.editor(), 3, 28)), -1);
	QVERIFY(o.editor()->formulaAt(at(o.editor(), 3, 28)) >= 0);
	QCOMPARE(o.editor()->quantityAt(at(o.editor(), 3, 42)), -1);
	QCOMPARE(o.editor()->quantityAt(at(o.editor(), 1, 3)), -1);

	// an edit of a formula moves and drops the frames
	QTextCursor cursor(o.editor()->document()->findBlockByNumber(2));
	cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 23);
	cursor.insertText("_1");
	QCOMPARE(framed(o.page), QString("3:14 U_{in}|3:26 N|6:1 k|6:13 N|7:1 k"));
	// a dollar less: no formula, no frame; the rest of the text stays
	cursor = QTextCursor(o.editor()->document()->findBlockByNumber(2));
	cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 12);
	cursor.deleteChar();
	QCOMPARE(framed(o.page), QString("6:1 k|6:13 N|7:1 k"));
	// the first of the lines of a symbol written over two
	o.page->setText("$U_\n{in}$ $k$\n");
	QCOMPARE(framed(o.page), QString("1:2 U_|2:1 {in}|2:8 k"));
	// an edit of the second line drops the frame of the first and brings it back
	cursor = QTextCursor(o.editor()->document()->findBlockByNumber(1));
	cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 1);
	cursor.insertText("x");
	QTRY_COMPARE(framed(o.page), QString("2:9 k"));
	cursor.deletePreviousChar();
	QTRY_COMPARE(framed(o.page), QString("1:2 U_|2:1 {in}|2:8 k"));
}

// Ctrl+click on a symbol opens the table at its quantity, a click alone nothing
void TestQuantities::test_source_click()
{
	Opened o;
	QVERIFY(open(o, "click"));
	QWidget* viewport = o.editor()->viewport();
	const QPoint symbol = at(o.editor(), 3, 16);
	QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, symbol);
	QTest::qWait(CLICK_WAIT_MS);
	QCOMPARE(o.window.currentText(), o.page);

	const Qt::CursorShape shape = viewport->cursor().shape();
	QMouseEvent over(QEvent::MouseMove, symbol, Qt::NoButton, Qt::NoButton, Qt::ControlModifier);
	QApplication::sendEvent(viewport, &over);
	QCOMPARE(viewport->cursor().shape(), Qt::PointingHandCursor);
	QVERIFY(shape != Qt::PointingHandCursor);

	QTest::mouseClick(viewport, Qt::LeftButton, Qt::ControlModifier, symbol);
	QTRY_VERIFY(o.window.currentData());
	DataTableModel* table = o.window.currentData()->table();
	const QModelIndex row = o.window.currentData()->view()->currentIndex();
	QCOMPARE(row.sibling(row.row(), DataTableModel::columnId).data().toString(), QString("U"));
	QCOMPARE(row.model(), static_cast<const QAbstractItemModel*>(table));

	// a tab a plugin has locked still shows where its symbols lead
	o.window.setCurrentDocument(o.page);
	o.page->setLocked(true);
	QTest::mouseClick(viewport, Qt::LeftButton, Qt::ControlModifier, at(o.editor(), 3, 23));
	QTRY_VERIFY(o.window.currentData());
	const QModelIndex next = o.window.currentData()->view()->currentIndex();
	QCOMPARE(next.sibling(next.row(), DataTableModel::columnId).data().toString(), QString("k"));
	o.page->setLocked(false);
}

// a symbol over two rows of a wrapped line: a frame in each
void TestQuantities::test_wrapped()
{
	Opened o;
	QVERIFY(open(o, "wrapped", QString("$%1 + k$\n").arg(QString("U_{in}").repeated(60))));
	SettingsManager::instance().setEditorWrap(true);
	QVERIFY(o.editor()->document()->firstBlock().layout()->lineCount() > 1);
	QVERIFY(o.editor()->quantityFrames().size() > 61);
	SettingsManager::instance().setEditorWrap(false);
	QCOMPARE(framed(o.page).count('|'), 60);
}

// the rendered page of a read-only tab: the same symbols framed, their hover and their click
void TestQuantities::test_view()
{
#ifndef CYBERIADA_WITH_MATH
	QSKIP("the formulas are drawn as text");
#endif
	Opened o;
	QVERIFY(open(o, "view"));
	o.window.actionReadOnly->trigger();
	QVERIFY(o.page->showsRendered());
	MarkdownView* view = o.view();
	QVERIFY(view->isVisible());
	QCoreApplication::processEvents();

	QStringList ids;
	QPoint voltage, last;
	for (int i = 0; i < view->document()->characterCount(); i++) {
		for (const MathSymbol& s : markdownQuantities(view->document(), i)) {
			const QPoint middle = s.rect.center().toPoint();
			ids << o.page->quantities().at(s.symbol).id;
			QCOMPARE(view->quantityAt(middle), s.symbol);
			if (ids.last() == "U") voltage = middle;
			last = middle;
		}
	}
	QCOMPARE(ids.join(' '), QString("U k N k N k"));
	QCOMPARE(view->quantityAt(QPoint(3, 3)), -1);
	const QColor blue = builtinTextScheme(TEXT_SCHEME_DEFAULT).color(textSchemeQuantity);
	const QImage shown = view->viewport()->grab().toImage();
	QVERIFY(shows(shown, blue));
	// the letter in the middle of its frame, at another resolution of the screen too: QtTest has 96
	// dots per inch, the screen 100
	const qreal off = offMiddle(shown, last.y(), blue);
	QVERIFY2(off < 2, qPrintable(QString::number(off)));
	QVERIFY(shown.save(QT_TESTCASE_BUILDDIR "/tests/quantities-view.png"));

	// nothing but the frames: the page has the same size and places without them
	const QSizeF size = view->document()->size();
	SettingsManager::instance().setQuantitiesInView(false);
	QCOMPARE(view->document()->size(), size);
	QCOMPARE(view->quantityAt(voltage), -1);
	QVERIFY(!shows(view->viewport()->grab().toImage(), blue));
	SettingsManager::instance().setQuantitiesInView(true);

	QMouseEvent over(QEvent::MouseMove, voltage, Qt::NoButton, Qt::NoButton, Qt::ControlModifier);
	QApplication::sendEvent(view->viewport(), &over);
	QCOMPARE(view->viewport()->cursor().shape(), Qt::PointingHandCursor);
	QMouseEvent away(QEvent::MouseMove, QPoint(3, 3), Qt::NoButton, Qt::NoButton, Qt::ControlModifier);
	QApplication::sendEvent(view->viewport(), &away);
	QVERIFY(view->viewport()->cursor().shape() != Qt::PointingHandCursor);

	QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, voltage);
	QTest::qWait(CLICK_WAIT_MS);
	QCOMPARE(o.window.currentText(), o.page);
	QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::ControlModifier, voltage);
	QTRY_VERIFY(o.window.currentData());
	const QModelIndex row = o.window.currentData()->view()->currentIndex();
	QCOMPARE(row.sibling(row.row(), DataTableModel::columnId).data().toString(), QString("U"));
}

// the live preview has them too, after an edit as well
void TestQuantities::test_preview()
{
#ifndef CYBERIADA_WITH_MATH
	QSKIP("the formulas are drawn as text");
#endif
	Opened o;
	QVERIFY(open(o, "preview"));
	SettingsManager::instance().setMarkdownPreview(true);
	QVERIFY(o.page->showsPreview());
	auto count = [&o]() {
		int symbols = 0;
		QTextDocument* doc = o.page->preview()->document();
		for (int i = 0; i < doc->characterCount(); i++) symbols += markdownQuantities(doc, i).size();
		return symbols;
	};
	QCOMPARE(count(), 6);
	QTextCursor end(o.editor()->document());
	end.movePosition(QTextCursor::End);
	end.insertText("\nAnd $k + N$\n");
	QTRY_COMPARE(count(), 8);
}

// the frames follow the description as edited in its tab; those of a broken text stay
void TestQuantities::test_follow()
{
	Opened o;
	QVERIFY(open(o, "follow"));
	QString error;
	QVERIFY2(o.window.openFile(o.folder + "/data.json", &error), qPrintable(error));
	TextDocument* data = o.window.currentText();
	QVERIFY(data && data != o.page);

	data->setText(QString(DATA).replace("\"tex\": \"N\"", "\"tex\": \"b\""));
	o.window.setCurrentDocument(o.page);
	QCOMPARE(framed(o.page), QString("3:14 U_{in}|3:23 k|3:28 b|6:1 k|7:1 k"));

	data->setText(QString(DATA).replace("\"code\"", "code"));
	o.window.setCurrentDocument(data);
	o.window.setCurrentDocument(o.page);
	QCOMPARE(framed(o.page), QString("3:14 U_{in}|3:23 k|3:28 b|6:1 k|7:1 k"));

	data->setText(DATA);
	o.window.setCurrentDocument(data);
	o.window.setCurrentDocument(o.page);
	QCOMPARE(framed(o.page), QString(FRAMED));
	// a description with no quantities
	data->setText("{\"format\": \"Cyberiada-Data-0.1\", \"quantities\": {}}\n");
	o.window.setCurrentDocument(data);
	o.window.setCurrentDocument(o.page);
	QCOMPARE(framed(o.page), QString());
}

// a Markdown file outside a project and the other text tabs have none
void TestQuantities::test_outside()
{
	Opened o;
	QVERIFY(open(o, "outside"));
	QString error;
	const QString alone = home.path() + "/alone.md";
	QVERIFY(write(alone, PAGE));
	QVERIFY2(o.window.openFile(alone, &error), qPrintable(error));
	QVERIFY(o.window.currentText()->quantities().isEmpty());
	QCOMPARE(framed(o.window.currentText()), QString());

	// another mode drops the marks, Markdown again brings them back
	o.window.setCurrentDocument(o.page);
	QVERIFY(o.page->setMode(MODE_TEXT));
	QCOMPARE(framed(o.page), QString());
	QVERIFY(o.page->setMode(MODE_MARKDOWN));
	QCOMPARE(framed(o.page), QString(FRAMED));
}

void TestQuantities::test_switches()
{
	Opened o;
	QVERIFY(open(o, "switches"));
	SettingsManager& sm = SettingsManager::instance();
	sm.setQuantitiesInSource(false);
	QCOMPARE(framed(o.page), QString());
	QVERIFY(o.editor()->quantityFrames().isEmpty());
	QCOMPARE(o.editor()->quantityAt(at(o.editor(), 3, 23)), -1);
	QVERIFY(o.editor()->formulaAt(at(o.editor(), 3, 23)) >= 0);
	sm.setQuantitiesInSource(true);
	QCOMPARE(framed(o.page), QString(FRAMED));
	QCOMPARE(QSettings().value("display/quantitiesInSource").toBool(), true);
	sm.setQuantitiesInView(false);
	QCOMPARE(framed(o.page), QString(FRAMED));
	QCOMPARE(QSettings().value("display/quantitiesInView").toBool(), false);
	// Reset of the Preferences: both on
	sm.setQuantitiesInSource(false);
	sm.loadDefaults();
	QVERIFY(sm.getQuantitiesInView() && sm.getQuantitiesInSource());
}

// the source in the scheme of the editors, the page in White as the user has changed it
void TestQuantities::test_colors()
{
	Opened o;
	QVERIFY(open(o, "colors"));
	const QColor white = builtinTextScheme(TEXT_SCHEME_DEFAULT).color(textSchemeQuantity);
	const QColor dark = builtinTextScheme("dark").color(textSchemeQuantity);
	QVERIFY(white.isValid() && dark.isValid() && white != dark);
	QVERIFY(o.editor()->viewport()->grab().toImage().save(QT_TESTCASE_BUILDDIR "/tests/quantities-source.png"));
	QVERIFY(shows(o.editor()->viewport()->grab().toImage(), white));
	SettingsManager& sm = SettingsManager::instance();
	sm.setTextScheme("dark");
	const QImage source = o.editor()->viewport()->grab().toImage();
	QVERIFY(source.save(QT_TESTCASE_BUILDDIR "/tests/quantities-source-dark.png"));
	QVERIFY(shows(source, dark));
	QVERIFY(!shows(source, white));

#ifdef CYBERIADA_WITH_MATH
	o.window.actionReadOnly->trigger();
	MarkdownView* view = o.view();
	QVERIFY(shows(view->viewport()->grab().toImage(), white));
	QVERIFY(!shows(view->viewport()->grab().toImage(), dark));
	const QColor own("#12aa34");
	TextSchemes schemes = sm.getTextSchemes();
	for (TextScheme& s : schemes) {
		if (s.id == TEXT_SCHEME_DEFAULT) s.colors[textSchemeQuantity] = own;
	}
	sm.setTextSchemes(schemes);
	QVERIFY(shows(view->viewport()->grab().toImage(), own));
#endif
}

// the PDF draws the formulas as written
void TestQuantities::test_pdf()
{
	Opened o;
	QVERIFY(open(o, "pdf"));
	auto exported = [&o](const QString& name) {
		QString error;
		const QString file = o.folder + "/" + name;
		if (!o.page->exportPdf(file, &error)) return QByteArray();
		QFile pdf(file);
		QString content = pdf.open(QIODevice::ReadOnly) ? QString::fromLatin1(pdf.readAll()) : QString();
		// the time of the export
		return content.remove(QRegularExpression("/CreationDate[^\\n]*")).toLatin1();
	};
	const QByteArray framedPage = exported("framed.pdf");
	QVERIFY(!framedPage.isEmpty());
	SettingsManager::instance().setQuantitiesInView(false);
	SettingsManager::instance().setQuantitiesInSource(false);
	QCOMPARE(exported("plain.pdf"), framedPage);
}

// the two boxes of Preferences > Text, the frame of its preview
void TestQuantities::test_panel()
{
	TextSchemePanel panel;
	panel.load();
	QVERIFY(panel.quantitiesInViewBox()->isChecked() && panel.quantitiesInSourceBox()->isChecked());
	panel.resize(panel.sizeHint());
	panel.show();
	QVERIFY(QTest::qWaitForWindowExposed(&panel));
	QCOMPARE(panel.preview()->quantityFrames().size(), 1);
	panel.quantitiesInSourceBox()->setChecked(false);
	QVERIFY(panel.preview()->quantityFrames().isEmpty());
	panel.quantitiesInViewBox()->setChecked(false);
	SettingsManager& sm = SettingsManager::instance();
	QVERIFY(sm.getQuantitiesInView() && sm.getQuantitiesInSource());
	panel.apply();
	QVERIFY(!sm.getQuantitiesInView() && !sm.getQuantitiesInSource());
	panel.quantitiesInSourceBox()->setChecked(true);
	QVERIFY(panel.grab().toImage().save(QT_TESTCASE_BUILDDIR "/tests/quantities-panel.png"));
}

#include "l4_runner.h"
L4_TEST_MAIN("quantities", TestQuantities)
#include "l4-quantities.moc"
