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

#ifndef RECORD_PLOT_H
#define RECORD_PLOT_H

#include <QList>
#include <QPair>
#include <QRectF>
#include <QWidget>

#include "record_series.h"

class JKQTBasePlotter;
class JKQTPlotter;
class QLabel;
class QStackedLayout;

// Draws a Plot. A build without JKQtPlotter says so instead
class RecordPlot: public QWidget {
Q_OBJECT
public:
    // of the X axis, from the least; none when it is empty
    typedef QPair<double, double> Stretch;

    explicit RecordPlot(QWidget* parent = nullptr);

    static bool isAvailable();

    // the zoom of the user stays while the axes are the same
    void        setPlot(const Plot& plot);
    const Plot& plot() const { return m_plot; }
    // shown in place of a plot without points
    void        setEmptyText(const QString& text);
    // a drag with the left button selects a stretch of the X axis instead of a zoom
    void        setSelecting(bool selecting) { m_selecting = selecting; }
    // shaded over the plot; the current one is darker
    void        setStretches(const QList<Stretch>& stretches, const Stretch& current);
    // the shown ranges of the axes
    QRectF      range() const;
    void        setRange(const QRectF& range);
    // of the point, or of the interval, at a position of the plot in pixels; empty for none
    QString     textAt(const QPointF& position) const;
    // the plot as it is zoomed, on white: an .svg, else a picture of the resolution
    bool        save(const QString& file, int dpi, QString* error) const;

public slots:
    // everything is shown
    void        fit();

signals:
    // while it is dragged and at its end
    void        stretchDragged(double from, double to);

protected:
    void        changeEvent(QEvent* event) override;
    bool        eventFilter(QObject* object, QEvent* event) override;

private:
    bool        isDark() const;
    void        draw();
    // a text at a position of the mouse, in the units of the axes
    void        showText(double x, double y);

    Plot            m_plot;
    // what `fit` showed
    QRectF          m_fitted;
    QStackedLayout* m_pages;
    QLabel*         m_text;
    QString         m_empty;
    JKQTPlotter*    m_view = nullptr;
    QList<Stretch>  m_stretches;
    Stretch         m_current;
    bool            m_selecting = false;
    // the drag, from the x of the axis
    bool            m_dragging = false;
    double          m_start = 0;
};

#endif
