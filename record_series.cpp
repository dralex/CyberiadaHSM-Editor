/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What a plot of the records shows: the points, the axes, the intervals of a histogram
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

#include <algorithm>
#include <cmath>

#include "record_series.h"
#include "cyberiada_constants.h"
#include "si_units.h"

static const char* const DRAW_NAMES[] = { "lines", "points", "histogram" };

// told apart by everyone, the neighbours most of all: the order is a part of the choice. The same
// hues on white and on dark
static const char* const COLORS_LIGHT[] = {
    "#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"
};
static const char* const COLORS_DARK[] = {
    "#338ced", "#e76624", "#00a888", "#d28e05", "#e24d8b", "#0aac23", "#9887ef", "#eb6263"
};
static_assert(sizeof(COLORS_LIGHT) / sizeof(*COLORS_LIGHT) == RECORD_COLORS, "a colour per record");
static_assert(sizeof(COLORS_DARK) / sizeof(*COLORS_DARK) == RECORD_COLORS, "a colour per record");

// values nearer than this part of their range are one value
static const double SAME_VALUE = 1e-9;
// the significant digits of a deviation; the mean has the same last one
static const int DEVIATION_DIGITS = 2;
// the digits of a mean without a deviation
static const int MEAN_DIGITS = 6;
// the round widths of the intervals, in each power of ten
static const double ROUND_WIDTHS[] = { 1, 2, 5, 10 };

static QString unitText(const QString& unit)
{
    return unit == UNIT_ONE ? QString() : unit;
}

QString PlotAxis::text() const
{
    if (isRow()) return Plot::tr("row");
    return unit.isEmpty() ? key : key + ", " + unit;
}

QString PlotOptions::drawName(Draw draw)
{
    return DRAW_NAMES[draw];
}

bool PlotOptions::readDraw(const QString& name, Draw* draw)
{
    for (int i = lines; i <= histogram; i++) {
        if (name != DRAW_NAMES[i]) continue;
        *draw = Draw(i);
        return true;
    }
    return false;
}

QString PlotSeries::statistics() const
{
    if (count < 2 || deviation <= 0) return Plot::tr("n = %1, mean %2").arg(count).arg(mean, 0, 'g', MEAN_DIGITS);
    // the place of the last digit that is kept
    const int places = qMax(0, DEVIATION_DIGITS - 1 - int(std::floor(std::log10(deviation))));
    return Plot::tr("n = %1, mean %2, sd %3").arg(count).arg(mean, 0, 'f', places).arg(deviation, 0, 'f', places);
}

bool Plot::isEmpty() const
{
    for (const PlotSeries& s : series) {
        if (s.count) return false;
    }
    return true;
}

QString Plot::countTitle()
{
    return tr("number");
}

static QString keyOf(const RecordTable& table, int column)
{
    const RecordMeaning& m = table.columns.at(column);
    return m.isKnown() ? m.quantity : table.names.at(column);
}

// of the first column with the key; -1 for none
static int columnOf(const RecordTable& table, const QString& key)
{
    for (int c = 0; c < table.names.size(); c++) {
        if (keyOf(table, c) == key) return c;
    }
    return -1;
}

QList<PlotAxis> Plot::axes(const QList<PlotSource>& sources, const DataModel& model)
{
    QList<PlotAxis> list;
    QStringList known;
    for (const PlotSource& source : sources) {
        for (const RecordTable& table : source.record->tables()) {
            if (!table.rows) continue;
            for (int c = 0; c < table.names.size(); c++) {
                PlotAxis axis;
                axis.key = keyOf(table, c);
                if (known.contains(axis.key)) continue;
                known << axis.key;
                const RecordMeaning& m = table.columns.at(c);
                axis.title = m.title;
                axis.unit = unitText(m.unit);
                const DataQuantity* q = m.isKnown() ? model.quantity(m.quantity) : nullptr;
                if (q) {
                    axis.tex = q->tex;
                    axis.title = q->title;
                    // the quantity may have got another meaning since
                    if (SiUnit::read(q->unit).dimension == SiUnit::read(m.unit).dimension) axis.unit = unitText(q->unit);
                }
                list << axis;
            }
        }
    }
    return list;
}

PlotOptions Plot::proposed(const Record& record)
{
    PlotOptions options;
    const RecordTable* longest = nullptr;
    for (const RecordTable& table : record.tables()) {
        if (table.rows > (longest ? longest->rows : 0)) longest = &table;
    }
    if (!longest) return options;
    const int last = longest->names.size() - 1;
    if (last > 0) options.x = keyOf(*longest, 0);
    options.y = keyOf(*longest, last);
    return options;
}

// a value of a column in the unit of the axis; false for none, or for a unit of another dimension
static bool valueOf(const RecordEntry& row, int column, const RecordMeaning& meaning, const QString& unit, double* value)
{
    if (!meaning.scale || !Record::number(row.fields.value(column), value)) return false;
    *value /= meaning.scale;
    if (unitText(meaning.unit) == unit) return true;
    const SiUnit from = SiUnit::read(meaning.unit), to = SiUnit::read(unit.isEmpty() ? QString(UNIT_ONE) : unit);
    if (!from.isValid() || from.dimension != to.dimension) return false;
    *value = from.convert(*value, to);
    return true;
}

static void addPoint(PlotSeries* series, const QPointF& point)
{
    series->lines.last() << point;
    if (!series->count++) {
        series->min = series->max = point;
        return;
    }
    series->min = QPointF(qMin(series->min.x(), point.x()), qMin(series->min.y(), point.y()));
    series->max = QPointF(qMax(series->max.x(), point.x()), qMax(series->max.y(), point.y()));
}

Plot Plot::make(const QList<PlotSource>& sources, const PlotOptions& options, const DataModel& model)
{
    Plot plot;
    plot.options = options;
    plot.x.key = options.x;
    plot.y.key = options.y;
    for (const PlotAxis& axis : axes(sources, model)) {
        if (axis.key == options.x) plot.x = axis;
        if (axis.key == options.y) plot.y = axis;
    }
    // the order of the rows is the x of a histogram: nobody sees it
    const bool byRow = plot.x.isRow() || options.draw == PlotOptions::histogram;
    for (const PlotSource& source : sources) {
        PlotSeries s;
        s.id = source.id;
        s.name = source.name;
        s.color = source.color;
        int table = -1, x = -1, y = -1, row = 0;
        for (const RecordEntry& e : source.record->entries()) {
            if (e.kind == RecordEntry::table) {
                table++;
                row = 0;
                const RecordTable& t = source.record->tables().at(table);
                x = byRow ? -1 : columnOf(t, options.x);
                y = options.y.isEmpty() ? -1 : columnOf(t, options.y);
                if (s.lines.isEmpty() || !s.lines.last().isEmpty()) s.lines << QVector<QPointF>();
            }
            if (e.kind != RecordEntry::row || table < 0) continue;
            row++;
            if (y < 0 || (x < 0 && !byRow)) continue;
            const RecordTable& t = source.record->tables().at(table);
            double vx = row, vy = 0;
            if (!valueOf(e, y, t.columns.at(y), plot.y.unit, &vy)) continue;
            if (!byRow && !valueOf(e, x, t.columns.at(x), plot.x.unit, &vx)) continue;
            addPoint(&s, QPointF(vx, vy));
        }
        if (!s.lines.isEmpty() && s.lines.last().isEmpty()) s.lines.removeLast();
        plot.series << s;
    }
    if (options.draw == PlotOptions::histogram) plot.count();
    return plot;
}

// the least round number, 1 or more, that is not less
static double roundUp(double value)
{
    double power = 1;
    while (value > power * 10) power *= 10;
    for (double round : ROUND_WIDTHS) {
        if (value <= round * power) return round * power;
    }
    return 10 * power;
}

// the intervals are common and every one takes the same number of the steps of the values, those of
// an ADC: else some would be empty for no reason
void Plot::count()
{
    QVector<double> values;
    int longest = 0;
    for (PlotSeries& s : series) {
        double sum = 0;
        for (const QVector<QPointF>& line : s.lines) {
            for (const QPointF& p : line) {
                values << p.y();
                sum += p.y();
            }
        }
        if (!s.count) continue;
        s.mean = sum / s.count;
        double squares = 0;
        for (const QVector<QPointF>& line : s.lines) {
            for (const QPointF& p : line) squares += (p.y() - s.mean) * (p.y() - s.mean);
        }
        s.deviation = s.count > 1 ? std::sqrt(squares / (s.count - 1)) : 0;
        longest = qMax(longest, s.count);
    }
    if (values.isEmpty()) return;
    std::sort(values.begin(), values.end());
    const double range = values.last() - values.first();
    double step = range;
    for (int i = 1; i < values.size(); i++) {
        const double d = values.at(i) - values.at(i - 1);
        if (d > range * SAME_VALUE) step = qMin(step, d);
    }
    // all the values are the same
    if (step <= 0) step = 1;
    width = step * roundUp((range / step + 1) / std::ceil(std::sqrt(longest)));
    // a value is in the middle of its step
    start = values.first() - step / 2;
    const int intervals = int(std::floor((values.last() - start) / width)) + 1;
    for (PlotSeries& s : series) {
        s.counts = QVector<int>(intervals, 0);
        for (const QVector<QPointF>& line : s.lines) {
            for (const QPointF& p : line) s.counts[qBound(0, int(std::floor((p.y() - start) / width)), intervals - 1)]++;
        }
    }
}

QColor Plot::color(int number, bool dark)
{
    return QColor((dark ? COLORS_DARK : COLORS_LIGHT)[number % RECORD_COLORS]);
}
