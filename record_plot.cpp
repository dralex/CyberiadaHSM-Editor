/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The plot of the records, drawn by JKQtPlotter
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

#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QFileInfo>
#include <QFontInfo>
#include <QImage>
#include <QLabel>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QStackedLayout>
#include <QSvgGenerator>
#include <QToolTip>

#include "record_plot.h"
#include "cyberiada_constants.h"
#include "math_renderer.h"

#ifdef CYBERIADA_WITH_MATH
#include "jkqtplotter/jkqtplotter.h"
#include "jkqtplotter/graphs/jkqtplines.h"
#include "jkqtplotter/graphs/jkqtpspecialline.h"
#include "jkqtplotter/graphs/jkqtprange.h"
#endif

namespace {

// the part of the range left free around the points
const double MARGIN = 0.04;
// the digits of the values in the tooltip
const int VALUE_DIGITS = 8;
// pixels from the mouse to a point that is still under it
const double HOVER_DISTANCE = 24;

// the plot recedes, the lines of the records do not
struct Look {
    QColor back;
    QColor text;
    QColor grid;
    QColor axis;
    bool   dark;
};

const char* const GRID_LIGHT = "#e7e7e7";
const char* const GRID_DARK = "#303030";
const char* const AXIS_LIGHT = "#c2c2c2";
const char* const AXIS_DARK = "#474747";
const char* const TEXT_LIGHT = "#404040";
const char* const TEXT_DARK = "#d0d0d0";

Look lookOf(bool dark, const QColor& back)
{
    Look look;
    look.back = back;
    look.dark = dark;
    look.text = QColor(dark ? TEXT_DARK : TEXT_LIGHT);
    look.grid = QColor(dark ? GRID_DARK : GRID_LIGHT);
    look.axis = QColor(dark ? AXIS_DARK : AXIS_LIGHT);
    return look;
}

// a range with some place around the values, also around a single one
void widen(double* from, double* to, double before, double after)
{
    const double range = *to - *from;
    const double base = range > 0 ? range : (*from != 0 ? std::abs(*from) : 1);
    *from -= base * before;
    *to += base * after;
}

// everything of the plot: x, y are the least values
QRectF fittedRange(const Plot& plot)
{
    double x1 = 0, x2 = 1, y1 = 0, y2 = 1;
    bool first = true;
    if (plot.options.draw == PlotOptions::histogram) {
        int most = 0, intervals = 0;
        for (const PlotSeries& s : plot.series) {
            intervals = qMax(intervals, s.counts.size());
            for (int n : s.counts) most = qMax(most, n);
        }
        if (intervals) {
            x1 = plot.start;
            x2 = plot.start + intervals * plot.width;
            y2 = most;
        }
        widen(&x1, &x2, MARGIN, MARGIN);
        widen(&y1, &y2, 0, MARGIN);
        return QRectF(QPointF(x1, y1), QPointF(x2, y2));
    }
    for (const PlotSeries& s : plot.series) {
        if (!s.count) continue;
        x1 = first ? s.min.x() : qMin(x1, s.min.x());
        y1 = first ? s.min.y() : qMin(y1, s.min.y());
        x2 = first ? s.max.x() : qMax(x2, s.max.x());
        y2 = first ? s.max.y() : qMax(y2, s.max.y());
        first = false;
    }
    widen(&x1, &x2, MARGIN, MARGIN);
    widen(&y1, &y2, MARGIN, MARGIN);
    return QRectF(QPointF(x1, y1), QPointF(x2, y2));
}

QString valueText(const PlotAxis& axis, double value)
{
    const QString number = QString::number(value, 'g', VALUE_DIGITS);
    const QString name = axis.isRow() ? axis.text() : axis.key;
    return QString("%1 = %2").arg(name, axis.unit.isEmpty() ? number : number + " " + axis.unit);
}

#ifdef CYBERIADA_WITH_MATH
// sizes in points: 1.5 pt are 2 pixels of a screen of 96 dpi
const double LINE_WIDTH = 1.5;
const double POINT_SIZE = 4.5;
// the light fill of a histogram lets the others be seen through it
const double FILL_ALPHA = 0.12;
// of a stretch, of the current one
const double STRETCH_ALPHA = 0.15;
const double CURRENT_ALPHA = 0.35;
// the resolution the sizes are told for
const int SCREEN_DPI = 96;
const double METERS_PER_INCH = 0.0254;

// told apart without the colours
const JKQTPGraphSymbols SYMBOLS[] = {
    JKQTPFilledCircle, JKQTPFilledRect, JKQTPFilledTriangle, JKQTPFilledDiamond,
    JKQTPFilledDownTriangle, JKQTPCross, JKQTPPlus, JKQTPFilledStar
};
static_assert(sizeof(SYMBOLS) / sizeof(*SYMBOLS) == RECORD_COLORS, "a symbol per record");

// a name is read as TeX by the library
QString plain(const QString& text)
{
    QString s;
    for (const QChar c : text) {
        if (c == '\\') s += "\\backslash ";
        else if (c == '^') s += "\\^{}";
        else if (c == '~') s += "\\sim ";
        else if (QString("_$%&#{}[]").contains(c)) s += QString("\\") + c;
        else s += c;
    }
    return s;
}

QString axisTitle(const PlotAxis& axis)
{
    if (axis.tex.isEmpty()) return plain(axis.text());
    const QString symbol = "$" + axis.tex + "$";
    return axis.unit.isEmpty() ? symbol : symbol + ", " + plain(axis.unit);
}

void styleAxis(JKQTPCoordinateAxisStyle* style, const Look& look, double size)
{
    style->tickLabelType = JKQTPCALTdefault;
    style->labelFontSize = size;
    style->tickLabelFontSize = size;
    style->labelColor = look.text;
    style->tickLabelColor = look.text;
    style->axisColor = look.axis;
    style->tickColor = look.axis;
    style->minorTickColor = look.axis;
    style->drawMode2 = JKQTPCADMnone;
    style->majorGridStyle.enabled = true;
    style->majorGridStyle.lineColor = look.grid;
    style->majorGridStyle.lineStyle = Qt::SolidLine;
    style->minorGridStyle.enabled = false;
}

JKQTBasePlotterStyle styleOf(const Look& look, const QFont& widgetFont)
{
    // the formulas are of the text face: the one of the Markdown pages has no italic, and a slanted
    // font loses the slant along the Y axis
    const QString font = QString("%1/%1/XITS/XITS").arg(widgetFont.family());
    const double size = QFontInfo(widgetFont).pointSizeF();
    JKQTBasePlotterStyle style;
    style.widgetBackgroundBrush = look.back;
    style.exportBackgroundBrush = look.back;
    style.plotBackgroundBrush = look.back;
    style.defaultTextColor = look.text;
    style.defaultFontName = font;
    style.defaultFontSize = size;
    styleAxis(&style.xAxisStyle, look, size);
    styleAxis(&style.yAxisStyle, look, size);
    style.keyStyle.frameVisible = false;
    style.keyStyle.backgroundBrush = QBrush(Qt::NoBrush);
    style.keyStyle.fontName = font;
    style.keyStyle.fontSize = size;
    style.keyStyle.textColor = look.text;
    style.keyStyle.position = JKQTPKeyOutsideTopLeft;
    style.keyStyle.layout = JKQTPKeyLayoutOneColumn;
    return style;
}

void addLines(JKQTBasePlotter* plotter, const Plot& plot, const PlotSeries& series, const QColor& color)
{
    bool first = true;
    for (const QVector<QPointF>& line : series.lines) {
        QVector<double> x, y;
        for (const QPointF& p : line) {
            x << p.x();
            y << p.y();
        }
        JKQTPXYLineGraph* graph = new JKQTPXYLineGraph(plotter);
        graph->setXColumn(plotter->getDatastore()->addCopiedColumn(x, plot.x.key));
        graph->setYColumn(plotter->getDatastore()->addCopiedColumn(y, plot.y.key));
        graph->setColor(color);
        graph->setLineWidth(LINE_WIDTH);
        // a line of one point is not seen
        const bool points = series.isPoints || plot.options.draw == PlotOptions::points || line.size() == 1;
        graph->setDrawLine(!series.isPoints && plot.options.draw == PlotOptions::lines);
        graph->setSymbolType(points ? SYMBOLS[series.color % RECORD_COLORS] : JKQTPNoSymbol);
        graph->setSymbolSize(POINT_SIZE);
        graph->setSymbolFillColor(color);
        // one line of the legend for a record
        if (first) graph->setTitle(plain(series.name));
        first = false;
        plotter->addGraph(graph);
    }
}

void addHistogram(JKQTBasePlotter* plotter, const Plot& plot, const PlotSeries& series, const QColor& color)
{
    if (!series.count) return;
    // the count steps at the right end of each interval
    QVector<double> x, y;
    x << plot.start;
    y << 0;
    for (int i = 0; i < series.counts.size(); i++) {
        x << plot.start + i * plot.width;
        y << series.counts.at(i);
    }
    x << plot.start + series.counts.size() * plot.width;
    y << 0;
    JKQTPSpecialLineHorizontalGraph* graph = new JKQTPSpecialLineHorizontalGraph(plotter);
    graph->setSpecialLineType(JKQTPStepRight);
    graph->setXColumn(plotter->getDatastore()->addCopiedColumn(x, plot.y.key));
    graph->setYColumn(plotter->getDatastore()->addCopiedColumn(y, Plot::countTitle()));
    graph->setColor(color);
    graph->setLineWidth(LINE_WIDTH);
    graph->setFillCurve(true);
    graph->setFillColor(color, FILL_ALPHA);
    graph->setTitle(plain(series.name + ": " + series.statistics()));
    plotter->addGraph(graph);
}

void addStretch(JKQTBasePlotter* plotter, const RecordPlot::Stretch& stretch, const QColor& color, double alpha)
{
    if (stretch.first >= stretch.second) return;
    JKQTPVerticalRange* range = new JKQTPVerticalRange(plotter);
    range->setRangeMin(stretch.first);
    range->setRangeMax(stretch.second);
    range->setPlotCenterLine(false);
    range->setPlotRangeLines(false);
    range->setColor(color);
    range->setFillColor(color, alpha);
    plotter->addGraph(range);
}

void fill(JKQTBasePlotter* plotter, const Plot& plot, const Look& look, const QFont& font)
{
    plotter->getMathText()->setFallbackFontSymbols(JKQTMathTextFontSpecifier::getXITSFamilies().fallbackSymbolsFontName(),
                                                   MTFEUnicode);
    plotter->setCurrentPlotterStyle(styleOf(look, font));
    plotter->clearGraphs(true);
    plotter->getDatastore()->clear();
    const bool histogram = plot.options.draw == PlotOptions::histogram;
    plotter->getXAxis()->setAxisLabel(axisTitle(histogram ? plot.y : plot.x));
    plotter->getYAxis()->setAxisLabel(histogram ? plain(Plot::countTitle()) : axisTitle(plot.y));
    for (const PlotSeries& s : plot.series) {
        const QColor color = Plot::color(s.color, look.dark);
        if (histogram) addHistogram(plotter, plot, s, color);
        else addLines(plotter, plot, s, color);
    }
}

void setRangeOf(JKQTBasePlotter* plotter, const QRectF& range)
{
    plotter->setXY(range.left(), range.right(), range.top(), range.bottom());
}
#endif

} // namespace

bool RecordPlot::isAvailable()
{
#ifdef CYBERIADA_WITH_MATH
    return true;
#else
    return false;
#endif
}

RecordPlot::RecordPlot(QWidget* parent): QWidget(parent)
{
    m_pages = new QStackedLayout(this);
    m_text = new QLabel(this);
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setWordWrap(true);
    m_pages->addWidget(m_text);
#ifdef CYBERIADA_WITH_MATH
    // the fonts of the formulas
    MathRenderer::instance();
    m_view = new JKQTPlotter(this);
    JKQTPlotterStyle style;
    style.usePaletteColors = false;
    style.toolbarEnabled = false;
    style.displayMousePosition = false;
    m_view->setCurrentPlotterStyle(style);
    m_view->setContextMenuMode(jkqtpcmmNoContextMenu);
    m_view->clearAllRegisteredMouseDoubleClickActions();
    m_view->registerMouseDragAction(Qt::RightButton, Qt::NoModifier, jkqtpmdaPanPlotOnMove);
    m_view->installEventFilter(this);
    connect(m_view, &JKQTPlotter::plotMouseMove, this, &RecordPlot::showText);
    connect(m_view, &JKQTPlotter::plotMouseDoubleClicked, this, &RecordPlot::fit);
    m_pages->addWidget(m_view);
#endif
    draw();
}

bool RecordPlot::isDark() const
{
    return palette().color(QPalette::Base).lightness() < palette().color(QPalette::Text).lightness();
}

void RecordPlot::setEmptyText(const QString& text)
{
    m_empty = text;
    draw();
}

void RecordPlot::setPlot(const Plot& plot)
{
    const PlotOptions& now = m_plot.options;
    const PlotOptions& next = plot.options;
    const bool same = now.x == next.x && now.y == next.y && now.draw == next.draw && !m_plot.isEmpty();
    const QRectF shown = range();
    const bool zoomed = same && shown != m_fitted;
    m_plot = plot;
    m_fitted = fittedRange(m_plot);
    draw();
    setRange(zoomed ? shown : m_fitted);
}

void RecordPlot::draw()
{
    if (!isAvailable()) {
        m_text->setText(tr("The editor is built without the plots"));
        return;
    }
    if (m_plot.isEmpty()) {
        m_text->setText(!m_empty.isEmpty() ? m_empty : m_plot.series.isEmpty() ? tr("Tick a record to draw it")
                                                : tr("The ticked records have no values of these axes"));
        m_pages->setCurrentWidget(m_text);
        return;
    }
#ifdef CYBERIADA_WITH_MATH
    m_pages->setCurrentWidget(m_view);
    m_view->setPlotUpdateEnabled(false);
    fill(m_view->getPlotter(), m_plot, lookOf(isDark(), palette().color(QPalette::Base)), font());
    const QColor marked = palette().color(QPalette::Highlight);
    for (const Stretch& s : m_stretches) addStretch(m_view->getPlotter(), s, marked, STRETCH_ALPHA);
    addStretch(m_view->getPlotter(), m_current, marked, CURRENT_ALPHA);
    m_view->setPlotUpdateEnabled(true);
    m_view->redrawPlot();
#endif
}

void RecordPlot::setStretches(const QList<Stretch>& stretches, const Stretch& current)
{
    if (m_stretches == stretches && m_current == current) return;
    m_stretches = stretches;
    m_current = current;
    if (m_plot.isEmpty()) return;
    const QRectF shown = range();
    draw();
    setRange(shown);
}

bool RecordPlot::eventFilter(QObject* object, QEvent* event)
{
#ifdef CYBERIADA_WITH_MATH
    const bool pressed = event->type() == QEvent::MouseButtonPress, moved = event->type() == QEvent::MouseMove,
               released = event->type() == QEvent::MouseButtonRelease;
    if (object == m_view && m_selecting && (pressed || moved || released)) {
        const QMouseEvent* mouse = static_cast<QMouseEvent*>(event);
        const double x = m_view->getXAxis()->p2x(mouse->localPos().x());
        if (pressed && mouse->button() == Qt::LeftButton) {
            m_dragging = true;
            m_start = x;
            return true;
        }
        if (m_dragging && (moved || mouse->button() == Qt::LeftButton)) {
            m_dragging = !released;
            if (x != m_start) emit stretchDragged(qMin(x, m_start), qMax(x, m_start));
            return true;
        }
    }
#endif
    return QWidget::eventFilter(object, event);
}

QRectF RecordPlot::range() const
{
#ifdef CYBERIADA_WITH_MATH
    return QRectF(QPointF(m_view->getXMin(), m_view->getYMin()), QPointF(m_view->getXMax(), m_view->getYMax()));
#else
    return m_fitted;
#endif
}

void RecordPlot::setRange(const QRectF& range)
{
#ifdef CYBERIADA_WITH_MATH
    setRangeOf(m_view->getPlotter(), range);
#else
    Q_UNUSED(range);
#endif
}

void RecordPlot::fit()
{
    setRange(m_fitted);
}

void RecordPlot::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange) {
        const QRectF shown = range();
        draw();
        setRange(shown);
    }
}

void RecordPlot::showText(double x, double y)
{
#ifdef CYBERIADA_WITH_MATH
    const QPointF position(m_view->getXAxis()->x2p(x), m_view->getYAxis()->x2p(y));
    const QString text = textAt(position);
    if (text.isEmpty()) QToolTip::hideText();
    else QToolTip::showText(QCursor::pos(), text, m_view);
#else
    Q_UNUSED(x);
    Q_UNUSED(y);
#endif
}

QString RecordPlot::textAt(const QPointF& position) const
{
#ifdef CYBERIADA_WITH_MATH
    if (m_plot.options.draw == PlotOptions::histogram) {
        if (m_plot.width <= 0) return QString();
        const double value = m_view->getXAxis()->p2x(position.x());
        const int interval = int(std::floor((value - m_plot.start) / m_plot.width));
        QStringList lines;
        for (const PlotSeries& s : m_plot.series) {
            if (interval >= 0 && interval < s.counts.size()) lines << QString("%1: %2").arg(s.name).arg(s.counts.at(interval));
        }
        if (lines.isEmpty()) return QString();
        const double from = m_plot.start + interval * m_plot.width;
        lines.prepend(tr("%1 to %2 %3").arg(from, 0, 'g', VALUE_DIGITS).arg(from + m_plot.width, 0, 'g', VALUE_DIGITS)
                      .arg(m_plot.y.unit).trimmed());
        return lines.join('\n');
    }
    double least = HOVER_DISTANCE;
    QString text;
    for (const PlotSeries& s : m_plot.series) {
        for (const QVector<QPointF>& line : s.lines) {
            for (const QPointF& p : line) {
                const QPointF at(m_view->getXAxis()->x2p(p.x()), m_view->getYAxis()->x2p(p.y()));
                const double distance = QLineF(at, position).length();
                if (distance >= least) continue;
                least = distance;
                text = s.name + "\n" + valueText(m_plot.x, p.x()) + "\n" + valueText(m_plot.y, p.y());
            }
        }
    }
    return text;
#else
    Q_UNUSED(position);
    return QString();
#endif
}

bool RecordPlot::save(const QString& file, int dpi, QString* error) const
{
    if (!isAvailable()) {
        *error = tr("The editor is built without the plots");
        return false;
    }
    if (m_plot.isEmpty()) {
        *error = tr("The plot is empty");
        return false;
    }
    bool ok = false;
#ifdef CYBERIADA_WITH_MATH
    const QSize size(PLOT_PICTURE_WIDTH, PLOT_PICTURE_HEIGHT);
    JKQTBasePlotter plotter(true);
    plotter.setWidgetSize(size);
    fill(&plotter, m_plot, lookOf(false, Qt::white), font());
    setRangeOf(&plotter, range());
    if (QFileInfo(file).suffix().toLower() == "svg") {
        QSvgGenerator svg;
        svg.setResolution(SCREEN_DPI);
        svg.setSize(size);
        svg.setViewBox(QRect(QPoint(), size));
        svg.setTitle(m_plot.y.text());
        svg.setFileName(file);
        JKQTPEnhancedPainter painter;
        ok = painter.begin(&svg);
        if (ok) plotter.draw(painter, QRect(QPoint(), size));
        ok = ok && painter.end();
    } else {
        const double scale = double(dpi) / SCREEN_DPI;
        QImage image(size * scale, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        JKQTPEnhancedPainter painter(&image);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        painter.scale(scale, scale);
        plotter.draw(painter, QRect(QPoint(), size));
        painter.end();
        image.setDotsPerMeterX(qRound(dpi / METERS_PER_INCH));
        image.setDotsPerMeterY(qRound(dpi / METERS_PER_INCH));
        ok = image.save(file);
    }
    plotter.clearGraphs(true);
#else
    Q_UNUSED(dpi);
#endif
    if (!ok) *error = tr("Cannot write %1").arg(file);
    return ok;
}
