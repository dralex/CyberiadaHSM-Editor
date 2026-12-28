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

#ifndef RECORD_SERIES_H
#define RECORD_SERIES_H

#include <QColor>
#include <QCoreApplication>
#include <QList>
#include <QPointF>
#include <QString>
#include <QVector>

#include "data_model.h"
#include "record.h"

// the x of a plot by the number of the row, in the batch
#define PLOT_ROW "row"

// What is drawn along an axis
struct PlotAxis {
    // the id of a quantity, the name of a column without an entry; empty for the number of the row
    QString key;
    // of a quantity of the data description
    QString tex;
    QString title;
    // empty for none
    QString unit;

    bool    isRow() const { return key.isEmpty(); }
    // "t, ms"
    QString text() const;
};

struct PlotOptions {
    enum Draw { lines = 0, points, histogram };

    // the keys of the axes
    QString x;
    QString y;
    Draw    draw = lines;

    // "lines", "points", "histogram" of the batch
    static QString drawName(Draw draw);
    static bool    readDraw(const QString& name, Draw* draw);
};

// a record to draw
struct PlotSource {
    QString       id;
    // the name of the legend
    QString       name;
    // the number of its colour
    int           color = 0;
    const Record* record = nullptr;
    // the only one drawn, from 1; 0 for all
    int           table = 0;
};

// the points of a record
struct PlotSeries {
    QString                 id;
    QString                 name;
    int                     color = 0;
    // a line per table
    QList<QVector<QPointF>> lines;
    // drawn as points whatever the plot is
    bool                    isPoints = false;
    int                     count = 0;
    QPointF                 min;
    QPointF                 max;
    // of a histogram: the values in each interval
    QVector<int>            counts;
    double                  mean = 0;
    // of the sample; 0 for less than two values
    double                  deviation = 0;

    void                    add(const QPointF& point);
    // "n = 380, mean 306.8, sd 1.2"
    QString                 statistics() const;
};

// A plot of the records, no GUI (docs/DATA.md, The Records tab)
struct Plot {
    Q_DECLARE_TR_FUNCTIONS(Plot)
public:
    PlotOptions       options;
    PlotAxis          x;
    PlotAxis          y;
    QList<PlotSeries> series;
    // of a histogram: the beginning of the first interval, their width
    double            start = 0;
    double            width = 0;

    bool              isEmpty() const;
    // the axis of the counts
    static QString    countTitle();

    // the columns of the tables with rows, each once, in their order. The units are those of the model
    static QList<PlotAxis> axes(const QList<PlotSource>& sources, const DataModel& model);
    // the first and the last column of the longest table; no y for a record without rows
    static PlotOptions     proposed(const Record& record);
    static Plot            make(const QList<PlotSource>& sources, const PlotOptions& options, const DataModel& model);
    // a colour of the records drawn together, RECORD_COLORS of them
    static QColor          color(int number, bool dark);

private:
    void              count();
};

#endif
