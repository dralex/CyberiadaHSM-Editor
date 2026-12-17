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
#include "timing_log.h"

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
// nearer than this to a wire of another net a run looks joined with it
static const double ROUTE_NEAR = ROUTE_TRACK / 2;
// a bend costs as a run of this length
static const double BEND_COST = 40;
// a run along a wire of another net, on it or near it, costs this per unit
static const double SHARED_COST = 20;
// a run through the clearance of a block costs this per unit
static const double MARGIN_COST = 4;
// two nets touching at a bend or an end look joined: a crossing is of two straight runs
static const double TOUCH_COST = 200;
static const double EPSILON = 0.01;
// a range of the lines is taken wider than the tolerance, the exact test made on each
static const double SPAN_SLACK = 2 * EPSILON;
// the results kept: the drawings of the last edits and of the other tabs
static const int ROUTES_KEPT = 8;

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

// the length the segment runs along the track, on it or near it
static double shared(const QLineF& track, const QPointF& a, const QPointF& b)
{
    bool horizontal = qAbs(a.y() - b.y()) < EPSILON;
    bool trackHorizontal = qAbs(track.y1() - track.y2()) < EPSILON;
    if (horizontal != trackHorizontal) return 0;
    if (horizontal) {
        if (qAbs(a.y() - track.y1()) > ROUTE_NEAR - EPSILON) return 0;
        double lo = qMax(qMin(a.x(), b.x()), qMin(track.x1(), track.x2()));
        double hi = qMin(qMax(a.x(), b.x()), qMax(track.x1(), track.x2()));
        return qMax(0.0, hi - lo);
    }
    if (qAbs(a.x() - track.x1()) > ROUTE_NEAR - EPSILON) return 0;
    double lo = qMax(qMin(a.y(), b.y()), qMin(track.y1(), track.y2()));
    double hi = qMin(qMax(a.y(), b.y()), qMax(track.y1(), track.y2()));
    return qMax(0.0, hi - lo);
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

namespace {

// the indices of the lines that may be in the range, the end past the last one
struct LineSpan {
    LineSpan(const QVector<double>& lines, double from, double to):
        begin(int(std::lower_bound(lines.constBegin(), lines.constEnd(), from - SPAN_SLACK) - lines.constBegin())),
        end(int(std::upper_bound(lines.constBegin(), lines.constEnd(), to + SPAN_SLACK) - lines.constBegin()))
    {
    }
    int begin, end;
};

}

// the input of the routes, compared exactly: the points of Qt compare with a tolerance
static QVector<double> inputOf(const QList<QRectF>& blocks, const QList<ArchRouteWire>& wires)
{
    QVector<double> input;
    input << blocks.size();
    for (const QRectF& r : blocks) input << r.x() << r.y() << r.width() << r.height();
    for (const ArchRouteWire& wire : wires) {
        for (const ArchRouteEnd* end : { &wire.from, &wire.to }) {
            input << end->point.x() << end->point.y() << end->out.x() << end->out.y();
        }
        input << wire.net;
    }
    return input;
}

static int routingCount = 0;

QList<QPolygonF> ArchRouter::routes(const QList<QRectF>& blocks, const QList<ArchRouteWire>& wires)
{
    struct Kept {
        QVector<double> input;
        QList<QPolygonF> routes;
    };
    // the latest first
    static QList<Kept> kept;
    if (wires.isEmpty()) return QList<QPolygonF>();
    const QVector<double> input = inputOf(blocks, wires);
    for (int i = 0; i < kept.size(); i++) {
        if (kept[i].input != input) continue;
        kept.move(i, 0);
        return kept.first().routes;
    }
    TimedStep step("routing");
    routingCount++;
    Kept made;
    made.input = input;
    ArchRouter router(blocks);
    // the wires not routed yet leave their ports by these points
    for (const ArchRouteWire& wire : wires) {
        router.corners << Corner{ router.stub(wire.from), wire.net } << Corner{ router.stub(wire.to), wire.net };
    }
    for (const ArchRouteWire& wire : wires) made.routes.append(router.route(wire.from, wire.to, wire.net));
    kept.prepend(made);
    if (kept.size() > ROUTES_KEPT) kept.removeLast();
    return made.routes;
}

int ArchRouter::routings()
{
    return routingCount;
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

bool ArchRouter::through(const QPolygonF& route, const QRectF& block)
{
    for (int i = 1; i < route.size(); i++) {
        if (crosses(block, route[i - 1], route[i])) return true;
    }
    return false;
}

// the length of v along the unit vector
static double along(const QPointF& v, const QPointF& unit)
{
    return v.x() * unit.x() + v.y() * unit.y();
}

// the point an end segment moved across itself turns at: a junction, or a port it runs along the
// side of, is that point itself; parts: of the segment, one for each stub and one to move
static QPointF turn(const QPointF& end, const QPointF& next, const QPointF& out, int parts)
{
    const double length = along(next - end, out);
    if (out.isNull() || qAbs(length) < EPSILON) return end;
    // a segment going back through the block has the whole clearance in front of it
    return end + out * (length < 0 ? ROUTE_MARGIN : qMin(ROUTE_MARGIN, length / parts));
}

QPolygonF ArchRouter::moved(const QPolygonF& route, int segment, const QPointF& across,
                            const QPointF& fromOut, const QPointF& toOut)
{
    const bool first = segment == 0, last = segment + 2 == route.size();
    const int parts = 1 + (first && !fromOut.isNull() ? 1 : 0) + (last && !toOut.isNull() ? 1 : 0);
    QPointF a = route[segment], b = route[segment + 1];
    if (first) a = turn(a, b, fromOut, parts);
    if (last) b = turn(b, route[segment], toOut, parts);
    QPolygonF points = route.mid(0, first ? 1 : segment);
    if (first) points << a;
    points << a + across << b + across;
    if (last) points << b;
    points += route.mid(last ? segment + 1 : segment + 2);
    return simplified(points);
}

QPolygonF ArchRouter::attached(const QPolygonF& route, const QPointF& from, const QPointF& to)
{
    QPolygonF points = simplified(route);
    if (points.size() < 3) return QPolygonF() << from << to;
    const int last = points.size() - 1;
    auto horizontal = [&points](int i) { return qAbs(points[i].y() - points[i + 1].y()) < EPSILON; };
    const bool first = horizontal(0), end = horizontal(last - 1);
    points[0] = from;
    points[last] = to;
    if (first) points[1].setY(from.y());
    else points[1].setX(from.x());
    if (end) points[last - 1].setY(to.y());
    else points[last - 1].setX(to.x());
    return points;
}

// at the first end of the route
static QPolygonF uncoveredFirst(const QPolygonF& route, const QRectF& block, const QPointF& out, const QPointF& farOut)
{
    const QPolygonF points = ArchRouter::simplified(route);
    if (out.isNull() || points.size() < 3) return route;
    const QPointF first = points[1] - points[0];
    const double length = along(first, out);
    const double depth = qAbs(out.x()) * block.width() + qAbs(out.y()) * block.height();
    // along the side of the block, clear of it or through the whole of it: as it was drawn
    if (qAbs(along(first, QPointF(out.y(), out.x()))) > EPSILON || length > EPSILON ||
        length < -depth - EPSILON) {
        return route;
    }
    return ArchRouter::moved(points, 1, out * (ROUTE_MARGIN - length), QPointF(), farOut);
}

static QPolygonF reversed(const QPolygonF& route)
{
    QPolygonF points;
    for (const QPointF& p : route) points.prepend(p);
    return points;
}

QPolygonF ArchRouter::uncovered(const QPolygonF& route, const QRectF& from, const QPointF& fromOut,
                                const QRectF& to, const QPointF& toOut)
{
    const QPolygonF half = reversed(uncoveredFirst(route, from, fromOut, toOut));
    return reversed(uncoveredFirst(half, to, toOut, fromOut));
}

ArchRouter::Runs ArchRouter::runs(const QVector<double>& xs, const QVector<double>& ys, int net,
                                  bool horizontal) const
{
    const int nx = xs.size(), ny = ys.size();
    Runs result;
    result.cost.assign(size_t(nx * ny), 0);
    result.blocked.assign(size_t(nx * ny), 0);
    auto from = [&](int i, int j) { return QPointF(xs[i], ys[j]); };
    auto to = [&](int i, int j) { return horizontal ? QPointF(xs[i + 1], ys[j]) : QPointF(xs[i], ys[j + 1]); };
    const int columns = horizontal ? nx - 1 : nx, rows = horizontal ? ny : ny - 1;
    for (int j = 0; j < rows; j++) {
        for (int i = 0; i < columns; i++) {
            result.cost[size_t(j * nx + i)] = QLineF(from(i, j), to(i, j)).length();
        }
    }
    // the runs that may touch the rect; the one before the first line reaches into it
    auto over = [&](const QRectF& r, const std::function<void(size_t, const QPointF&, const QPointF&)>& visit) {
        const LineSpan x(xs, r.left(), r.right()), y(ys, r.top(), r.bottom());
        for (int j = qMax(0, y.begin - (horizontal ? 0 : 1)); j < qMin(rows, y.end); j++) {
            for (int i = qMax(0, x.begin - (horizontal ? 1 : 0)); i < qMin(columns, x.end); i++) {
                visit(size_t(j * nx + i), from(i, j), to(i, j));
            }
        }
    };
    // the order of the sums decides between the equal routes: the tracks, then the margins
    for (const Track& track : tracks) {
        if (track.net == net) continue;
        over(QRectF(track.segment.p1(), track.segment.p2()).normalized().adjusted(-ROUTE_NEAR, -ROUTE_NEAR,
                                                                                  ROUTE_NEAR, ROUTE_NEAR),
             [&](size_t run, const QPointF& a, const QPointF& b) {
                 result.cost[run] += SHARED_COST * shared(track.segment, a, b);
             });
    }
    for (const QRectF& r : margins) {
        over(r, [&](size_t run, const QPointF& a, const QPointF& b) {
            result.cost[run] += MARGIN_COST * within(r, a, b);
        });
    }
    for (const QRectF& r : blocks) {
        over(r, [&](size_t run, const QPointF& a, const QPointF& b) {
            if (crosses(r, a, b)) result.blocked[run] = 1;
        });
    }
    return result;
}

QPolygonF ArchRouter::route(const ArchRouteEnd& from, const ArchRouteEnd& to, int net)
{
    const QPointF start = stub(from);
    const QPointF end = stub(to);
    QVector<double> columns, rows;
    columns << start.x() << end.x();
    rows << start.y() << end.y();
    for (const QRectF& r : margins) {
        columns << r.left() << r.right();
        rows << r.top() << r.bottom();
    }
    // the spare tracks beside the wires of the other nets
    for (const Track& track : tracks) {
        if (track.net == net) continue;
        if (qAbs(track.segment.y1() - track.segment.y2()) < EPSILON) {
            rows << track.segment.y1() - ROUTE_TRACK << track.segment.y1() + ROUTE_TRACK;
        } else {
            columns << track.segment.x1() - ROUTE_TRACK << track.segment.x1() + ROUTE_TRACK;
        }
    }
    const QVector<double> xs = unique(columns), ys = unique(rows);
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
    for (const QRectF& r : blocks) {
        const LineSpan x(xs, r.left(), r.right()), y(ys, r.top(), r.bottom());
        for (int j = y.begin; j < y.end; j++) {
            for (int i = x.begin; i < x.end; i++) {
                if (inside(r, QPointF(xs[i], ys[j]))) open[size_t(index(i, j))] = 0;
            }
        }
    }
    open[size_t(startNode)] = open[size_t(endNode)] = 1;
    // the nodes at the corners of the other nets, and those on their wires
    auto near = [&](std::vector<char>* nodes, const QRectF& r) {
        const QRectF wide = r.adjusted(-ROUTE_NEAR, -ROUTE_NEAR, ROUTE_NEAR, ROUTE_NEAR);
        const LineSpan x(xs, wide.left(), wide.right()), y(ys, wide.top(), wide.bottom());
        for (int j = y.begin; j < y.end; j++) {
            for (int i = x.begin; i < x.end; i++) {
                if (inside(wide, QPointF(xs[i], ys[j]))) (*nodes)[size_t(index(i, j))] = 1;
            }
        }
    };
    std::vector<char> corner(size_t(nx * ny), 0), wired(size_t(nx * ny), 0);
    for (const Corner& c : corners) {
        if (c.net != net) near(&corner, QRectF(c.point, c.point));
    }
    for (const Track& track : tracks) {
        if (track.net != net) near(&wired, QRectF(track.segment.p1(), track.segment.p2()).normalized());
    }
    const Runs across = runs(xs, ys, net, true), down = runs(xs, ys, net, false);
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
        // no better end is left
        if (entry.first >= bestCost) break;
        if (entry.first > cost[size_t(state)]) continue;
        const int node = state / (DIRECTIONS + 1), came = state % (DIRECTIONS + 1);
        if (node == endNode) {
            const bool bend = arrival != DIR_NONE && came != arrival;
            double total = entry.first + (bend ? BEND_COST : 0) + (bend && wired[size_t(node)] ? TOUCH_COST : 0);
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
            // a run is of its left or upper node
            const Runs& lines = steps[d][1] == 0 ? across : down;
            const size_t run = size_t(qMin(node, next));
            if (lines.blocked[run]) continue;
            const bool bend = came != DIR_NONE && came != d;
            double c = entry.first + lines.cost[run] + (bend ? BEND_COST : 0);
            if (bend && wired[size_t(node)]) c += TOUCH_COST;
            if (corner[size_t(next)]) c += TOUCH_COST;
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
    for (int k = 1; k < result.size() - 1; k++) corners.append(Corner{ result[k], net });
    return result;
}
