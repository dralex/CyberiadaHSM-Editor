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

#include <cyberiada/cyberiadamlpp.h>

#include "element_library.h"

class QSvgRenderer;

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
};

// an element or a level: the centres as the Qt geometry (relative to the parent's centre)
struct ArchElementPlace {
    const Cyberiada::Element* element = nullptr;
    QPointF center;
    // the absolute centre
    QPointF scene;
    QSizeF size;
    // the rect is the file's
    bool stored = false;
    // an element of a readable definition
    bool known = false;
    // a copy: another tab may change the library's project
    ElementDefinition definition;
    // name/, else the definition's title in the interface language
    QString title;
    QList<ArchPortPlace> ports;
    QSharedPointer<QSvgRenderer> symbol;
    // power and ground: their symbol alone, no title band
    bool symbolOnly() const;
};

struct ArchWirePlace {
    const Cyberiada::Connection* connection = nullptr;
    // absolute, from the source to the target
    QPolygonF route;
    // the polyline is the file's
    bool stored = false;
    // usb or serial: dashed, an arrow at the target
    bool dataLink = false;
};

// the file as it is, what it leaves out placed for the display only; the definitions
// are read from the element library as it stands (its project set by the caller)
class ArchLayout {
public:
    // titleBand: the height of a block's title (the items' font); the left and right ports
    // of a device are spread below it when it leaves them room
    explicit ArchLayout(const Cyberiada::Document* document, double titleBand = 0);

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
    // the junction ids in the document order
    const QStringList& junctionIds() const { return junctionOrder; }
    const QList<ArchWirePlace>& wires() const { return routes; }
    const ArchWirePlace* wire(const QString& id) const;

    // the drawn sizes of what the file leaves out
    static QSizeF defaultSize(const ElementDefinition* definition);

private:
    void placeCollection(const Cyberiada::ElementCollection* collection, const QPointF& scene);
    void placePorts(ArchElementPlace* place);
    void placeWire(const Cyberiada::Connection* connection);

    QList<ArchElementPlace> places;
    QHash<QString, int> placeIndex;
    QHash<QString, QPair<int, int>> storedPorts;
    QHash<QString, QPointF> junctions;
    QStringList junctionOrder;
    QList<ArchWirePlace> routes;
    QHash<QString, int> routeIndex;
    double band;
};

// the nets: the ports and the junctions joined by the connections, every ground port in
// one net, the power ports of one voltage in one (docs/ARCH.md, Opening and the nets)
class ArchNets {
public:
    ArchNets(const Cyberiada::Document* document, const ArchLayout& layout);

    // the net of a port of an element or of a junction; -1 for none
    int portNet(const QString& element, const QString& port) const;
    int junctionNet(const QString& id) const;
    int connectionNet(const QString& id) const;
    // the members in the document order: "uno.D7", "j1"
    QStringList members(int net) const;
    // a connection ends on the port
    bool wired(const QString& element, const QString& port) const;

private:
    int node(const QString& key);
    int find(int n) const;
    void join(int a, int b);

    QHash<QString, int> nodes;
    QStringList names;
    mutable QList<int> parent;
    QHash<QString, int> connectionNode;
    QSet<QString> wiredPorts;
};

#endif
