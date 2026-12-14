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

#include "arch_router.h"

#include <QString>
#include <QVector>

#include <algorithm>
#include <cfloat>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

// the clearance around a block: a wire leaves its port by it
static const double ROUTE_MARGIN = 12;
// the distance between the parallel wires of two nets
static const double ROUTE_TRACK = 8;
// a bend costs as a run of this length
static const double BEND_COST = 40;
// a run along a wire of another net costs this per unit
static const double SHARED_COST = 20;
// a run through the clearance of a block costs this per unit
static const double MARGIN_COST = 4;
static const double EPSILON = 0.01;

// the directions of a run: +x, -x, +y, -y; none at a junction's start
enum { DIR_RIGHT, DIR_LEFT, DIR_DOWN, DIR_UP, DIRECTIONS, DIR_NONE = DIRECTIONS };

static int direction(const QPointF& v)
{
    if (v.isNull()) return DIR_NONE;
    if (qAbs(v.x()) >= qAbs(v.y())) return v.x() > 0 ? DIR_RIGHT : DIR_LEFT;
    return v.y() > 0 ? DIR_DOWN : DIR_UP;
}

static bool inside(const QRectF& r, const QPointF& p)
{
    return p.x() > r.left() + EPSILON && p.x() < r.right() - EPSILON &&
           p.y() > r.top() + EPSILON && p.y() < r.bottom() - EPSILON;
}

// an axis-parallel segment through the inside of the rect
static bool crosses(const QRectF& r, const QPointF& a, const QPointF& b)
{
    if (qAbs(a.y() - b.y()) < EPSILON) {
        return a.y() > r.top() + EPSILON && a.y() < r.bottom() - EPSILON &&
               qMax(a.x(), b.x()) > r.left() + EPSILON && qMin(a.x(), b.x()) < r.right() - EPSILON;
    }
    return a.x() > r.left() + EPSILON && a.x() < r.right() - EPSILON &&
           qMax(a.y(), b.y()) > r.top() + EPSILON && qMin(a.y(), b.y()) < r.bottom() - EPSILON;
}

// the length of an axis-parallel segment inside the rect
static double within(const QRectF& r, const QPointF& a, const QPointF& b)
{
    if (!crosses(r, a, b)) return 0;
    if (qAbs(a.y() - b.y()) < EPSILON) return qMin(qMax(a.x(), b.x()), r.right()) - qMax(qMin(a.x(), b.x()), r.left());
    return qMin(qMax(a.y(), b.y()), r.bottom()) - qMax(qMin(a.y(), b.y()), r.top());
}

// the length the segment runs along the track
static double shared(const QLineF& track, const QPointF& a, const QPointF& b)
{
    bool horizontal = qAbs(a.y() - b.y()) < EPSILON;
    bool trackHorizontal = qAbs(track.y1() - track.y2()) < EPSILON;
    if (horizontal != trackHorizontal) return 0;
    if (horizontal) {
        if (qAbs(a.y() - track.y1()) > EPSILON) return 0;
        double lo = qMax(qMin(a.x(), b.x()), qMin(track.x1(), track.x2()));
        double hi = qMin(qMax(a.x(), b.x()), qMax(track.x1(), track.x2()));
        return qMax(0.0, hi - lo);
    }
    if (qAbs(a.x() - track.x1()) > EPSILON) return 0;
    double lo = qMax(qMin(a.y(), b.y()), qMin(track.y1(), track.y2()));
    double hi = qMin(qMax(a.y(), b.y()), qMax(track.y1(), track.y2()));
    return qMax(0.0, hi - lo);
}

static void addLine(QVector<double>* lines, double value)
{
    lines->append(value);
}

static QVector<double> unique(QVector<double> lines)
{
    std::sort(lines.begin(), lines.end());
    QVector<double> result;
    for (double v : lines) {
        if (result.isEmpty() || v - result.last() > EPSILON) result.append(v);
    }
    return result;
}

ArchRouter::ArchRouter(const QList<QRectF>& rects):
    blocks(rects)
{
    for (const QRectF& block : blocks) {
        margins.append(block.adjusted(-ROUTE_MARGIN, -ROUTE_MARGIN, ROUTE_MARGIN, ROUTE_MARGIN));
    }
}

double ArchRouter::clearance()
{
    return ROUTE_MARGIN;
}

QPointF ArchRouter::stub(const ArchRouteEnd& end) const
{
    if (end.out.isNull()) return end.point;
    double length = ROUTE_MARGIN;
    // a block facing the end within the clearances of both: the stubs of the two stop a
    // track apart
    const QPointF far = end.point + end.out * 2 * ROUTE_MARGIN;
    for (const QRectF& block : blocks) {
        if (!crosses(block, end.point, far)) continue;
        double gap = end.out.x() > 0 ? block.left() - end.point.x() :
                     end.out.x() < 0 ? end.point.x() - block.right() :
                     end.out.y() > 0 ? block.top() - end.point.y() : end.point.y() - block.bottom();
        if (gap < 0) continue;
        length = qMin(length, gap > ROUTE_TRACK ? (gap - ROUTE_TRACK) / 2 : gap / 2);
    }
    return end.point + end.out * length;
}

QPointF ArchRouter::outward(const QString& side)
{
    if (side == "left") return QPointF(-1, 0);
    if (side == "right") return QPointF(1, 0);
    if (side == "top") return QPointF(0, -1);
    if (side == "bottom") return QPointF(0, 1);
    return QPointF();
}

QPolygonF ArchRouter::simplified(const QPolygonF& route)
{
    QPolygonF points;
    for (const QPointF& p : route) {
        if (!points.isEmpty() && QLineF(points.last(), p).length() < EPSILON) continue;
        if (points.size() >= 2) {
            const QPointF& a = points[points.size() - 2];
            const QPointF& b = points.last();
            bool row = qAbs(a.y() - b.y()) < EPSILON && qAbs(b.y() - p.y()) < EPSILON;
            bool column = qAbs(a.x() - b.x()) < EPSILON && qAbs(b.x() - p.x()) < EPSILON;
            if (row || column) {
                points.last() = p;
                continue;
            }
        }
        points.append(p);
    }
    return points;
}

QPolygonF ArchRouter::orthogonal(const QPolygonF& route, const QPointF& out)
{
    QPolygonF points;
    for (int i = 0; i < route.size(); i++) {
        const QPointF& p = route[i];
        if (!points.isEmpty()) {
            const QPointF& last = points.last();
            if (qAbs(last.x() - p.x()) > EPSILON && qAbs(last.y() - p.y()) > EPSILON) {
                // into the end across its side: horizontally to a left or right port
                bool across = i == route.size() - 1 && !out.isNull() ? qAbs(out.x()) > qAbs(out.y())
                                                                      : true;
                points.append(across ? QPointF(last.x(), p.y()) : QPointF(p.x(), last.y()));
            }
        }
        points.append(p);
    }
    return simplified(points);
}

QPolygonF ArchRouter::route(const ArchRouteEnd& from, const ArchRouteEnd& to, int net)
{
    const QPointF start = stub(from);
    const QPointF end = stub(to);
    QVector<double> xs, ys;
    addLine(&xs, start.x());
    addLine(&ys, start.y());
    addLine(&xs, end.x());
    addLine(&ys, end.y());
    for (const QRectF& r : margins) {
        addLine(&xs, r.left());
        addLine(&xs, r.right());
        addLine(&ys, r.top());
        addLine(&ys, r.bottom());
    }
    // the spare tracks beside the wires of the other nets
    for (const Track& track : tracks) {
        if (track.net == net) continue;
        if (qAbs(track.segment.y1() - track.segment.y2()) < EPSILON) {
            addLine(&ys, track.segment.y1() - ROUTE_TRACK);
            addLine(&ys, track.segment.y1() + ROUTE_TRACK);
        } else {
            addLine(&xs, track.segment.x1() - ROUTE_TRACK);
            addLine(&xs, track.segment.x1() + ROUTE_TRACK);
        }
    }
    xs = unique(xs);
    ys = unique(ys);
    const int nx = xs.size(), ny = ys.size();
    auto index = [nx](int i, int j) { return j * nx + i; };
    auto pointOf = [&](int node) { return QPointF(xs[node % nx], ys[node / nx]); };
    auto find = [](const QVector<double>& lines, double v) {
        for (int i = 0; i < lines.size(); i++) {
            if (qAbs(lines[i] - v) <= EPSILON) return i;
        }
        return -1;
    };
    const int startNode = index(find(xs, start.x()), find(ys, start.y()));
    const int endNode = index(find(xs, end.x()), find(ys, end.y()));
    std::vector<char> open(size_t(nx * ny), 1);
    for (int n = 0; n < nx * ny; n++) {
        if (n == startNode || n == endNode) continue;
        QPointF p = pointOf(n);
        for (const QRectF& r : blocks) {
            if (inside(r, p)) {
                open[size_t(n)] = 0;
                break;
            }
        }
    }
    auto runCost = [&](const QPointF& a, const QPointF& b) {
        double cost = QLineF(a, b).length();
        for (const Track& track : tracks) {
            if (track.net != net) cost += SHARED_COST * shared(track.segment, a, b);
        }
        for (const QRectF& r : margins) cost += MARGIN_COST * within(r, a, b);
        return cost;
    };
    auto blocked = [&](const QPointF& a, const QPointF& b) {
        for (const QRectF& r : blocks) {
            if (crosses(r, a, b)) return true;
        }
        return false;
    };
    // the states: a node and the direction it was reached in
    const int states = nx * ny * (DIRECTIONS + 1);
    std::vector<double> cost(size_t(states), DBL_MAX);
    std::vector<int> previous(size_t(states), -1);
    typedef std::pair<double, int> Entry;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    const int first = startNode * (DIRECTIONS + 1) + direction(from.out);
    cost[size_t(first)] = 0;
    queue.push(Entry(0, first));
    const int arrival = direction(-to.out);
    int best = -1;
    double bestCost = DBL_MAX;
    while (!queue.empty()) {
        Entry entry = queue.top();
        queue.pop();
        const int state = entry.second;
        if (entry.first > cost[size_t(state)]) continue;
        const int node = state / (DIRECTIONS + 1), came = state % (DIRECTIONS + 1);
        if (node == endNode) {
            double total = entry.first + (arrival != DIR_NONE && came != arrival ? BEND_COST : 0);
            if (total < bestCost) {
                bestCost = total;
                best = state;
            }
            continue;
        }
        const int i = node % nx, j = node / nx;
        const int steps[DIRECTIONS][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
        for (int d = 0; d < DIRECTIONS; d++) {
            const int ni = i + steps[d][0], nj = j + steps[d][1];
            if (ni < 0 || nj < 0 || ni >= nx || nj >= ny) continue;
            const int next = index(ni, nj);
            if (!open[size_t(next)]) continue;
            const QPointF a = pointOf(node), b = pointOf(next);
            if (blocked(a, b)) continue;
            double c = entry.first + runCost(a, b) + (came != DIR_NONE && came != d ? BEND_COST : 0);
            const int nextState = next * (DIRECTIONS + 1) + d;
            if (c < cost[size_t(nextState)]) {
                cost[size_t(nextState)] = c;
                previous[size_t(nextState)] = state;
                queue.push(Entry(c, nextState));
            }
        }
    }
    if (best < 0) return QPolygonF();
    QPolygonF path;
    for (int s = best; s >= 0; s = previous[size_t(s)]) path.prepend(pointOf(s / (DIRECTIONS + 1)));
    path.prepend(from.point);
    path.append(to.point);
    QPolygonF result = simplified(path);
    for (int k = 1; k < result.size(); k++) tracks.append(Track{ QLineF(result[k - 1], result[k]), net });
    return result;
}
