/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The drawn geometry of an architecture (docs/ARCH.md, Drawing)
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

#ifndef ARCH_LAYOUT_H
#define ARCH_LAYOUT_H

#include <QHash>
#include <QList>
#include <QPointF>
#include <QPolygonF>
#include <QSet>
#include <QSharedPointer>
#include <QSizeF>
#include <QString>

#include <functional>

#include <cyberiada/cyberiadamlpp.h>

#include "arch_reference.h"
#include "board_parts.h"
#include "element_library.h"
#include "platform_catalog.h"

class QSvgRenderer;

struct ArchElementPlace;

// the whole circuit, or the devices and what joins them (docs/ARCH.md, The two views)
enum class ArchView { Circuit, Devices };

// the sizes of the drawn texts (the items' fonts): a block is drawn no smaller than they
// need (docs/ARCH.md, Drawing); the default ones size nothing
struct ArchMetrics {
    // the height of a block's title band
    double titleBand = 0;
    // the height of a port name beside its dot
    double portRow = 0;
    // the side of a readable symbol, with its inset
    double symbolArea = 0;
    // the width the title band needs for a text
    std::function<double(const QString&)> titleWidth;
    // the width the link icons of a block take in its title band
    std::function<double(const ArchElementPlace&)> linksWidth;
    // the width a port name takes beside its dot
    std::function<double(const QString&)> portWidth;
    // the height under the title band that shows the names of lone side ports at any place
    double nameRoom = 0;
    // the text drawn outside a block (its parameter lines), relative to its centre; null
    // when there is none
    std::function<QRectF(const ArchElementPlace&)> outside;
    // the least size of a board: its pin names, title, internal parts, timers and run chip
    std::function<QSizeF(const ArchElementPlace&)> board;
    // the title of a level at its top left, with its padding
    std::function<QSizeF(const ArchElementPlace&)> levelTitle;
    // the height of a comment's text in a box of the width
    std::function<double(const Cyberiada::Comment*, double)> commentHeight;
};

// a port of the definition, stored or virtual
struct ArchPortPlace {
    QString name;
    // the stored port, nullptr for a virtual one
    const Cyberiada::Port* port = nullptr;
    // the definition's port; an unknown type has none
    ElementPort definition;
    bool known = false;
    // relative to the element centre
    QPointF pos;
    // left, right, top or bottom: the side it is on
    QString side;
    // a board pin: the ids of the ports on it, one but for a mistake
    QStringList uses;
    // not of the view: a supply, a contact of a device that carries no signal
    bool hidden = false;

    // the name as drawn (A4 / SDA · temp); the name identifies the port
    QString label() const;
};

// an element or a level: the centres as the Qt geometry (relative to the parent's centre)
struct ArchElementPlace {
    const Cyberiada::Element* element = nullptr;
    QPointF center;
    // the absolute centre
    QPointF scene;
    // drawn: the file's or the default size, grown to the texts and the symbol
    QSizeF size;
    // the size of the file's rect
    QSizeF fileSize;
    // the rect is the file's
    bool stored = false;
    // an element of a readable definition
    bool known = false;
    // a copy: another tab may change the library's project
    ElementDefinition definition;
    // name/, else the name of its architecture (a system), else the definition's title in
    // the interface language
    QString title;
    // the document of its architecture/; a system takes its ports from it
    ArchReference reference;
    // of a board: the built-ins it uses, its timers and ports, and its hardware blocks
    QList<BoardPart> parts;
    QList<BoardHardware> hardware;
    QList<ArchPortPlace> ports;
    QSharedPointer<QSvgRenderer> symbol;
    // wide enough for the names of its lone side ports beside the symbol
    bool names = true;
    // drawn mirrored left to right: its wires are shorter so (no port point in the file)
    bool mirrored = false;
    // a part of the circuit in the Devices view: placed as ever, not shown
    bool hidden = false;
    // described by another architecture
    bool system() const;
    bool board() const;
    // the title band: the id and the title, of an unknown element its type
    QString caption() const;
    // power and ground: their symbol alone, no title band
    bool symbolOnly() const;
    // the parts drawn in the row of the timers: those and what fits nowhere else
    QList<BoardPart> timers() const;
    // a pin as drawn, with the ports on it
    QString pinLabel(const QString& pin) const;
    // something of the board to select: a part, a component, a pin
    bool has(const QString& part) const;
};

// a comment: drawn down to the end of its text, its top as the file's
struct ArchCommentPlace {
    const Cyberiada::Comment* comment = nullptr;
    // the item's position: the file's centre, moved when a block grown above pushes it
    QPointF center;
    QPointF scene;
    QSizeF fileSize;
    // the drawn size: the file's, its height grown to the text
    QSizeF size;
    // the drawn rect relative to the parent's centre
    QRectF rect() const;
};

struct ArchWirePlace {
    const Cyberiada::Connection* connection = nullptr;
    // absolute, from the source to the target
    QPolygonF route;
    // the polyline is the file's; else routed around the blocks
    bool stored = false;
    // usb or serial: dashed, an arrow at the target
    bool dataLink = false;
    // absolute: where the routes of its net branch on this one, each drawn once
    QList<QPointF> branches;
    // not of the view: it has no route
    bool hidden = false;
};

// the Devices view joins two contacts of a net that runs through the circuit by one line, routed
// as a wire of no stored bends and stored nowhere (EDIT-ARCH-36)
struct ArchNetLink {
    // an element and its port
    struct Contact {
        QString element;
        QString port;
        QString text() const { return element + "." + port; }
    };
    Contact from;
    Contact to;
    // the ids of the parts in series on its way
    QStringList through;
    // a wire of the circuit it stands for
    QString wire;
    QPolygonF route;
    // as of a wire
    QList<QPointF> branches;
};

// the file as it is, what it leaves out placed for the display only; the definitions
// are read from the element library as it stands (its project set by the caller)
class ArchLayout {
public:
    // metrics: the texts of the items; the left and right ports of a device are spread
    // below its title band when it leaves them room
    // fitToText: grow a block with stored geometry to its texts (for a bake or an edit that
    // persists the drawn size); by default a stored block keeps its stored size, the texts
    // fit into it, so a font change moves nothing (as the HSM screen stores its geometry)
    // view: what is shown; a block has one place and one size in both
    explicit ArchLayout(const Cyberiada::Document* document, const ArchMetrics& metrics = ArchMetrics(),
                        bool fitToText = false, ArchView view = ArchView::Circuit);

    // the platform of the document, not readable when it has no description
    const PlatformDescription& platform() const { return own; }
    // the elements and the levels in the document order
    const QList<ArchElementPlace>& elements() const { return places; }
    const ArchElementPlace* element(const QString& id) const;
    const ArchPortPlace* port(const QString& element, const QString& name) const;
    // the stored port of the id
    const ArchPortPlace* storedPort(const QString& id) const;
    // the element id and the port name of a stored port
    bool portOf(const QString& id, QString* element, QString* name) const;
    // the absolute point of a stored port or a junction
    bool endPoint(const QString& id, QPointF* point) const;
    QPointF junction(const QString& id) const { return junctions.value(id); }
    // the route of the wire with the segment moved across itself by the offset (its perpendicular
    // part), the ends keeping their places (EDIT-ARCH-9)
    QPolygonF movedSegment(const QString& wire, int segment, const QPointF& offset) const;
    // the coordinates across a segment at which it joins the next ones; of an end segment its
    // own one too. The line along the side of a port is none
    QList<double> joinLines(const QString& wire, int segment) const;
    // the size a block, a level or a comment asked to be of the size is drawn at, its top left
    // corner kept: no smaller than its texts, a level than its content (EDIT-ARCH-28)
    QSizeF fit(const QString& id, const QSizeF& size) const;
    // the rect of a level of the size that holds its content, relative to its centre: grown to the
    // right and down alone
    QRectF levelRoom(const QString& id, const QSizeF& size) const;
    // the points of the stored ports of a block resized to the size, none when the file has no
    // point of any: at their distances from the top left corner; on a side shared with ports
    // of no point (the pins of a board) at their shares of it
    QHash<QString, QPointF> resizedPorts(const QString& id, const QSizeF& size) const;
    // the scene rect a block, a level or a comment is drawn in; null for another item
    QRectF sceneRect(const QString& id) const;
    // the junction ids in the document order
    const QStringList& junctionIds() const { return junctionOrder; }
    const QList<ArchWirePlace>& wires() const { return routes; }
    // of the Devices view
    const QList<ArchNetLink>& links() const { return netLinks; }
    // an element, a junction, a wire or a stored port that is not of the view
    bool hidden(const QString& id) const;
    const ArchCommentPlace* comment(const QString& id) const;
    const ArchWirePlace* wire(const QString& id) const;

    // the drawn sizes of what the file leaves out
    static QSizeF defaultSize(const ElementDefinition* definition);
    // a referenced document is not as it was read any more
    bool referencesChanged() const;
    // the nearest point of the border of a block of the size, the centre the origin, and its side
    static QPointF nearestBorder(const QPointF& point, const QSizeF& size, QString* side = nullptr);

private:
    // the sizes and the positions relative to the parent level (-1: the root); a level grown
    // to hold its content
    void placeCollection(const Cyberiada::ElementCollection* collection, int parent);
    void growLevel(int level);
    // the drawn blocks and comments of a level, relative to its centre
    QRectF levelContent(int level) const;
    QRectF levelRoom(int level, const QRectF& rect) const;
    void placePorts(ArchElementPlace* place);
    // the part of the left and the right side above the ports: the title band when the rest
    // holds them
    double portsTop(const ArchElementPlace& place, const QSizeF& size) const;
    // what the Devices view hides, its links with their ends
    void placeDevices(const Cyberiada::Document* document);
    void placeWires(const Cyberiada::Architecture* architecture);
    // a two-sided element of no stored port point faces its wires
    void orient(const Cyberiada::Architecture* architecture);
    // the side a port of the definition is drawn on: of a stored point its nearest
    QString sideOf(const ArchElementPlace& place, const ElementPort& port) const;
    // the names of the ports of the definition by their sides
    QHash<QString, QStringList> portSides(const ArchElementPlace& place) const;
    // the width the names of the lone side ports need beside the symbol; 0 when there is none
    double namesWidth(const ArchElementPlace& place) const;
    // the width the columns of the names take on the sides of several ports
    double columnsWidth(const ArchElementPlace& place, double* lone = nullptr) const;
    // the size grown to what the block draws
    QSizeF fitted(const ArchElementPlace& place, const QSizeF& size) const;
    // the items of a collection that grew into the next ones push them down or right, as
    // the file had them apart
    void separate(const QList<int>& elements, const QList<int>& comments);
    // the block with the text drawn outside it
    QRectF drawnRect(const ArchElementPlace& place, const QPointF& center) const;
    // the outward normal of the side a stored port is on; null for a junction
    QPointF outward(const QString& end) const;
    // the scene rect of the element of a stored port; null for a junction
    QRectF blockOf(const QString& end) const;
    // the route with the bends its own blocks cover taken out of them
    QPolygonF uncovered(const QPolygonF& route, const QString& source, const QString& target) const;
    // the dots where the routes of a net branch
    struct Line {
        const QPolygonF* route;
        QList<QPointF>* branches;
    };
    void placeBranches(const QHash<int, QList<Line>>& nets);

    // the file the references are relative to
    QString file;
    PlatformDescription own;
    QList<ArchElementPlace> places;
    QHash<QString, int> placeIndex;
    // the level of each place, note and junction: -1 at the root
    QList<int> placeParent;
    QList<int> noteParent;
    QHash<QString, QPair<int, QPointF>> junctionAnchors;
    QHash<QString, QPair<int, int>> storedPorts;
    QHash<QString, QPointF> junctions;
    QStringList junctionOrder;
    QList<ArchWirePlace> routes;
    QHash<QString, int> routeIndex;
    QList<ArchNetLink> netLinks;
    QSet<QString> hiddenWires;
    QSet<QString> hiddenJunctions;
    // the wires go round the comments too
    QList<ArchCommentPlace> notes;
    QHash<QString, int> noteIndex;
    ArchMetrics metrics;
    // grow a stored block to its texts instead of keeping its stored size
    bool fitToText = false;
};

// the nets: the ports and the junctions joined by the connections, every ground port in
// one net, the power ports of one voltage in one (docs/ARCH.md, Opening and the nets)
class ArchNets {
public:
    // without: the id of a connection left out
    ArchNets(const Cyberiada::Document* document, const ArchLayout& layout, const QString& without = QString());

    // the net of a port of an element or of a junction; -1 for none
    int portNet(const QString& element, const QString& port) const;
    int junctionNet(const QString& id) const;
    int connectionNet(const QString& id) const;
    // the members in the document order: "uno.D7", "j1"
    QStringList members(int net) const;
    // a connection ends on the port
    bool wired(const QString& element, const QString& port) const;
    // the kind of a port and the voltage of a power one; empty for an unknown port
    QString portKind(const QString& element, const QString& port, QString* voltage = nullptr) const;
    // what the net is for a port that takes the kind of its net: usb or serial, else ground,
    // power and its voltage, pin, else any
    QString kind(int net, QString* voltage = nullptr) const;

private:
    int node(const QString& key);
    int find(int n) const;
    void join(int a, int b);

    QHash<QString, int> nodes;
    QStringList names;
    // the port kinds of the nodes and the voltages of the power ones
    QStringList kinds;
    QStringList voltages;
    mutable QList<int> parent;
    QHash<QString, int> connectionNode;
    QSet<QString> wiredPorts;
};

#endif
