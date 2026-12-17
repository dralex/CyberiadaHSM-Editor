/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The orthogonal routes of the wires around the blocks (docs/ARCH.md, Drawing)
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

#ifndef ARCH_ROUTER_H
#define ARCH_ROUTER_H

#include <QLineF>
#include <QList>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QVector>

#include <vector>

// an end of a route: a port leaves its block across its side, a junction any way
struct ArchRouteEnd {
    QPointF point;
    // the outward normal of the port's side; null for a junction
    QPointF out;
};

// a wire to route; the wires of one net may run along each other
struct ArchRouteWire {
    ArchRouteEnd from;
    ArchRouteEnd to;
    int net;
};

// the wires routed one after another: none crosses a block, each keeps a clearance from
// the blocks where there is room and runs beside, not along, the wires of the other nets
// routed before it
class ArchRouter {
public:
    // the polylines of the wires in their order, the segments horizontal or vertical; one is
    // empty when the blocks leave no way. The blocks in the scene coordinates. The last
    // results are kept by their input (EDIT-ARCH-22)
    static QList<QPolygonF> routes(const QList<QRectF>& blocks, const QList<ArchRouteWire>& wires);
    // the times the wires were routed, not taken from the kept results
    static int routings();

    // the outward normal of a side: left, right, top or bottom
    static QPointF outward(const QString& side);
    // the room a wire keeps from a block; two blocks this far apart twice let one pass
    static double clearance();
    // a polyline with a bend added where two points are neither in a row nor in a column;
    // the last segment comes into the end across its side (out: its outward normal)
    static QPolygonF orthogonal(const QPolygonF& route, const QPointF& out);
    // the polyline without its repeated and collinear points
    static QPolygonF simplified(const QPolygonF& route);
    // a segment of the route runs through the inside of the block
    static bool through(const QPolygonF& route, const QRectF& block);
    // the segment moved across itself, its neighbours stretching; an end keeps its place: a port
    // leaves a stub out of its block, a junction (a null out) turns at its point (EDIT-ARCH-9)
    static QPolygonF moved(const QPolygonF& route, int segment, const QPointF& across,
                           const QPointF& fromOut, const QPointF& toOut);
    // the route with its ends at other points: the bends stay, the end segments follow their ends
    static QPolygonF attached(const QPolygonF& route, const QPointF& from, const QPointF& to);
    // a first or last bend the block of its own end covers goes a clearance out of it, its
    // segment with it (EDIT-ARCH-28); another route is returned as it is
    static QPolygonF uncovered(const QPolygonF& route, const QRectF& from, const QPointF& fromOut,
                               const QRectF& to, const QPointF& toOut);

private:
    struct Track {
        QLineF segment;
        int net;
    };
    // a bend of a wire or the point its end leaves the block by
    struct Corner {
        QPointF point;
        int net;
    };

    // the runs of the grid between its neighbouring nodes: to the right and down of a node
    struct Runs {
        std::vector<double> cost;
        std::vector<char> blocked;
    };

    explicit ArchRouter(const QList<QRectF>& blocks);

    QPolygonF route(const ArchRouteEnd& from, const ArchRouteEnd& to, int net);
    // the runs over the lines for a wire of the net, the horizontal or the vertical ones
    Runs runs(const QVector<double>& xs, const QVector<double>& ys, int net, bool horizontal) const;
    // the first stop of a wire leaving the end: a clearance out, or half the way to a
    // block in front of it
    QPointF stub(const ArchRouteEnd& end) const;

    QList<QRectF> blocks;
    QList<QRectF> margins;
    QList<Track> tracks;
    QList<Corner> corners;
};

#endif
