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

// an end of a route: a port leaves its block across its side, a junction any way
struct ArchRouteEnd {
    QPointF point;
    // the outward normal of the port's side; null for a junction
    QPointF out;
};

// the wires routed one after another: none crosses a block, each keeps a clearance from
// the blocks where there is room and runs beside, not along, the wires of the other nets
// routed before it
class ArchRouter {
public:
    // the blocks in the scene coordinates
    explicit ArchRouter(const QList<QRectF>& blocks);

    // the polyline from the start to the end, its segments horizontal or vertical; empty
    // when the blocks leave no way
    QPolygonF route(const ArchRouteEnd& from, const ArchRouteEnd& to, int net);

    // the outward normal of a side: left, right, top or bottom
    static QPointF outward(const QString& side);
    // the room a wire keeps from a block; two blocks this far apart twice let one pass
    static double clearance();
    // a polyline with a bend added where two points are neither in a row nor in a column;
    // the last segment comes into the end across its side (out: its outward normal)
    static QPolygonF orthogonal(const QPolygonF& route, const QPointF& out);
    // the polyline without its repeated and collinear points
    static QPolygonF simplified(const QPolygonF& route);

private:
    struct Track {
        QLineF segment;
        int net;
    };

    // the first stop of a wire leaving the end: a clearance out, or half the way to a
    // block in front of it
    QPointF stub(const ArchRouteEnd& end) const;

    QList<QRectF> blocks;
    QList<QRectF> margins;
    QList<Track> tracks;
};

#endif
