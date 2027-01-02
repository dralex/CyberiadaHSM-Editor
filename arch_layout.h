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

// a block diagram or a circuit (docs/ARCH.md, The block diagram and the circuit)
enum class ArchScheme { Circuit, Block };
// of the document: scheme/, a circuit without it
ArchScheme archSchemeOf(const Cyberiada::Document* document);

// the sizes of the drawn texts (the items' fonts): a block is drawn no smaller than they
// need (docs/ARCH.md, Drawing); the default ones size nothing
struct ArchMetrics {
    // the height of a block's title band
    double titleBand = 0;
    // the height of a port name beside its dot
    double portRow = 0;
    // the side of a readable symbol, with its inset
    double symbolArea = 0;
    // the side of the symbol of a device in a block diagram, with its inset
    double blockSymbolArea = 0;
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
    // of an implementing circuit, but a circuit element: the element of its id in the block diagram,
    // which owns its records (the title, the parameters, run/, architecture/, the settings)
    const Cyberiada::ArchElement* owner = nullptr;
    // the file of the owner, absolute
    QString ownerFile;
    // of a board: the built-ins it uses, its timers and ports, and its hardware blocks
    QList<BoardPart> parts;
    QList<BoardHardware> hardware;
    QList<ArchPortPlace> ports;
    QSharedPointer<QSvgRenderer> symbol;
    // wide enough for the names of its lone side ports beside the symbol
    bool names = true;
    // a device of a block diagram: a square of its title band and its symbol, the names of its lone
    // side ports in their tooltips
    bool block = false;
    // drawn mirrored left to right: its wires are shorter so (no port point in the file)
    bool mirrored = false;
    // described by another architecture
    bool system() const;
    // the element whose records are drawn: the owner, else its own
    const Cyberiada::ArchElement* records() const;
    // a path written in a record (run/, architecture/): absolute when the owner's
    QString recordPath(const std::string& written) const;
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
    // implemented: the block diagram of an implementing circuit as edited (a check); by default it is read
    // from the disk as saved
    explicit ArchLayout(const Cyberiada::Document* document, const ArchMetrics& metrics = ArchMetrics(),
                        bool fitToText = false, const ArchImplemented* implemented = nullptr);

    // the platform of the document, not readable when it has no description
    const PlatformDescription& platform() const { return own; }
    // a block diagram draws the block variants of the definitions (ElementDefinition::blockDiagram)
    ArchScheme scheme() const { return ownScheme; }
    // the block diagram of implements/; the state None for a block diagram and a circuit without it
    const ArchImplemented& implemented() const { return ownImplemented; }
    // of the document, empty when it has none
    const QString& documentFile() const { return file; }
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
    const ArchCommentPlace* comment(const QString& id) const;
    const ArchWirePlace* wire(const QString& id) const;

    // the drawn sizes of what the file leaves out
    static QSizeF defaultSize(const ElementDefinition* definition, ArchScheme scheme = ArchScheme::Circuit);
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
    void placeBranches(const QList<int>& nets);

    // the file the references are relative to
    QString file;
    PlatformDescription own;
    ArchScheme ownScheme = ArchScheme::Circuit;
    ArchImplemented ownImplemented;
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
