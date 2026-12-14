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


#include <QRectF>
#include <QRegularExpression>
#include <QSvgRenderer>

#include "arch_layout.h"

// the drawn sizes of what the file leaves out
static const double ELEMENT_WIDTH = 120;
static const double ELEMENT_HEIGHT = 80;
static const double SYMBOL_ONLY_SIZE = 40;
static const double LEVEL_WIDTH = 600;
static const double LEVEL_HEIGHT = 200;
static const double BOARD_PIN_PITCH = 20;
static const double BOARD_MIN_WIDTH = 240;
static const double BOARD_MIN_HEIGHT = 160;
// between the placed elements and the drawn ones
static const double PLACE_GAP = 40;
// the least part of a side under the title band that takes its ports
static const double PORT_ROOM_MIN = 12;

static const char* const SIDE_LEFT = "left";
static const char* const SIDE_RIGHT = "right";
static const char* const SIDE_TOP = "top";
static const char* const SIDE_BOTTOM = "bottom";
static const char* const SIDES[] = { SIDE_LEFT, SIDE_RIGHT, SIDE_TOP, SIDE_BOTTOM };

static bool isSide(const QString& side)
{
    for (const char* s : SIDES) {
        if (side == s) return true;
    }
    return false;
}

static bool symbolOnly(const ElementDefinition* definition)
{
    return definition && definition->readable && definition->kind == "virtual" &&
           (definition->id == "power" || definition->id == "ground");
}

QSizeF ArchLayout::defaultSize(const ElementDefinition* definition)
{
    if (symbolOnly(definition)) return QSizeF(SYMBOL_ONLY_SIZE, SYMBOL_ONLY_SIZE);
    if (!definition || !definition->readable || definition->kind != "board") {
        return QSizeF(ELEMENT_WIDTH, ELEMENT_HEIGHT);
    }
    QHash<QString, int> pins;
    for (const ElementHeader& header : definition->headers) pins[header.side] += header.pins.size();
    int across = qMax(pins.value(SIDE_TOP), pins.value(SIDE_BOTTOM));
    int down = qMax(pins.value(SIDE_LEFT), pins.value(SIDE_RIGHT));
    return QSizeF(qMax(BOARD_MIN_WIDTH, (across + 1) * BOARD_PIN_PITCH),
                  qMax(BOARD_MIN_HEIGHT, (down + 1) * BOARD_PIN_PITCH));
}

// the i-th of n points spread on the side of the block, the centre the origin
// top: the part of the left and right sides above the ports
static QPointF sidePoint(const QString& side, int i, int n, const QSizeF& size, double top)
{
    double w = size.width(), h = size.height();
    if (side == SIDE_LEFT || side == SIDE_RIGHT) {
        return QPointF(side == SIDE_LEFT ? -w / 2 : w / 2, -h / 2 + top + (h - top) * (i + 1) / (n + 1));
    }
    return QPointF(-w / 2 + w * (i + 1) / (n + 1), side == SIDE_TOP ? -h / 2 : h / 2);
}

// the nearest point of the border and its side
static QPointF borderPoint(const QPointF& p, const QSizeF& size, QString* side)
{
    double hw = size.width() / 2, hh = size.height() / 2;
    double x = qBound(-hw, p.x(), hw), y = qBound(-hh, p.y(), hh);
    const double distances[] = { qAbs(p.x() + hw), qAbs(p.x() - hw), qAbs(p.y() + hh), qAbs(p.y() - hh) };
    int nearest = 0;
    for (int i = 1; i < int(sizeof(distances) / sizeof(distances[0])); i++) {
        if (distances[i] < distances[nearest]) nearest = i;
    }
    *side = SIDES[nearest];
    if (*side == SIDE_LEFT) return QPointF(-hw, y);
    if (*side == SIDE_RIGHT) return QPointF(hw, y);
    if (*side == SIDE_TOP) return QPointF(x, -hh);
    return QPointF(x, hh);
}

static QRectF centredRect(const QPointF& center, const QSizeF& size)
{
    return QRectF(center.x() - size.width() / 2, center.y() - size.height() / 2, size.width(), size.height());
}

bool ArchElementPlace::symbolOnly() const
{
    return known && definition.kind == "virtual" && (definition.id == "power" || definition.id == "ground");
}

ArchLayout::ArchLayout(const Cyberiada::Document* document, double titleBand):
    band(titleBand)
{
    const Cyberiada::Architecture* architecture = document ? document->get_architecture() : nullptr;
    if (!architecture) return;
    placeCollection(architecture, QPointF());
    for (const Cyberiada::Connection* connection : architecture->get_connections()) placeWire(connection);
}

void ArchLayout::placeCollection(const Cyberiada::ElementCollection* collection, const QPointF& scene)
{
    ElementLibrary& library = ElementLibrary::instance();
    QRectF placed;
    QList<int> drawn;
    QList<int> children;
    for (const Cyberiada::Element* child : collection->get_children()) {
        Cyberiada::ElementType type = child->get_type();
        if (type == Cyberiada::elementArchElement || type == Cyberiada::elementLevel) {
            ArchElementPlace place;
            place.element = child;
            const Cyberiada::ElementCollection* box = static_cast<const Cyberiada::ElementCollection*>(child);
            const ElementDefinition* definition = nullptr;
            if (type == Cyberiada::elementArchElement) {
                const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(child);
                definition = library.definition(QString::fromStdString(element->get_element_type()));
                if (definition) place.definition = *definition;
                place.known = definition && definition->readable;
                place.title = QString::fromStdString(element->get_title());
                if (place.title.isEmpty() && place.known) place.title = library.text(*definition, definition->title);
                if (place.known && !definition->symbolFile.isEmpty()) {
                    place.symbol = QSharedPointer<QSvgRenderer>(new QSvgRenderer(definition->symbolFile));
                }
            } else {
                place.title = QString::fromStdString(child->get_name());
            }
            if (box->has_geometry()) {
                const Cyberiada::Rect& r = box->get_geometry_rect();
                place.center = QPointF(r.x, r.y);
                place.size = QSizeF(r.width, r.height);
                place.stored = true;
                placed |= centredRect(place.center, place.size);
            } else {
                place.size = type == Cyberiada::elementLevel ? QSizeF(LEVEL_WIDTH, LEVEL_HEIGHT)
                                                             : defaultSize(definition);
                drawn.append(places.size());
            }
            placeIndex.insert(QString::fromStdString(child->get_id()), places.size());
            children.append(places.size());
            places.append(place);
        } else if (type == Cyberiada::elementJunction) {
            const Cyberiada::Junction* junction = static_cast<const Cyberiada::Junction*>(child);
            QPointF point;
            if (junction->has_geometry()) {
                point = QPointF(junction->get_geometry_point().x, junction->get_geometry_point().y);
                placed |= QRectF(point, QSizeF());
            }
            QString id = QString::fromStdString(child->get_id());
            junctions.insert(id, scene + point);
            junctionOrder.append(id);
        } else if (type == Cyberiada::elementComment && child->has_geometry()) {
            const Cyberiada::Rect& r = static_cast<const Cyberiada::Comment*>(child)->get_geometry_rect();
            placed |= centredRect(QPointF(r.x, r.y), QSizeF(r.width, r.height));
        }
    }
    // in a row under the placed ones
    double x = placed.isNull() ? 0 : placed.left();
    double top = placed.isNull() ? 0 : placed.bottom() + PLACE_GAP;
    for (int index : drawn) {
        ArchElementPlace& place = places[index];
        place.center = QPointF(x + place.size.width() / 2, top + place.size.height() / 2);
        x += place.size.width() + PLACE_GAP;
    }
    for (int index : children) {
        places[index].scene = scene + places[index].center;
        if (places[index].element->get_type() == Cyberiada::elementArchElement) {
            placePorts(&places[index]);
        } else {
            QPointF levelScene = places[index].scene;
            placeCollection(static_cast<const Cyberiada::ElementCollection*>(places[index].element), levelScene);
        }
    }
}

void ArchLayout::placePorts(ArchElementPlace* place)
{
    const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place->element);
    QHash<QString, const Cyberiada::Port*> stored;
    QStringList storedOrder;
    for (const Cyberiada::Port* port : element->get_ports()) {
        QString name = QString::fromStdString(port->get_name());
        stored.insert(name, port);
        storedOrder.append(name);
    }
    // the drawn ports of each side in their order
    QHash<QString, QStringList> sides;
    if (place->known) {
        if (place->definition.kind == "board") {
            for (const ElementHeader& header : place->definition.headers) {
                if (isSide(header.side)) sides[header.side].append(header.pins);
            }
        } else {
            for (const ElementPort& port : place->definition.ports) {
                if (isSide(port.side)) sides[port.side].append(port.name);
            }
        }
    }
    // a device keeps its side ports out of its title band when the rest holds them
    double top = 0;
    if (place->known && place->definition.kind != "board" && !place->symbolOnly() &&
        place->size.height() - band >= PORT_ROOM_MIN) {
        top = band;
    }
    QSet<QString> done;
    for (const char* side : SIDES) {
        const QStringList& names = sides.value(side);
        for (int i = 0; i < names.size(); i++) {
            const ElementPort* definition = place->definition.port(names[i]);
            if (!definition || done.contains(names[i])) continue;
            ArchPortPlace port;
            port.name = names[i];
            port.definition = *definition;
            port.known = true;
            port.side = side;
            port.pos = sidePoint(side, i, names.size(), place->size, top);
            const Cyberiada::Port* storedPort = stored.value(names[i]);
            if (storedPort) {
                port.port = storedPort;
                if (storedPort->has_geometry()) {
                    const Cyberiada::Point& p = storedPort->get_geometry_point();
                    port.pos = borderPoint(QPointF(p.x, p.y), place->size, &port.side);
                }
            }
            done.insert(names[i]);
            place->ports.append(port);
        }
    }
    // a stored port the definition does not draw: at its point
    for (const QString& name : storedOrder) {
        if (done.contains(name)) continue;
        const Cyberiada::Port* storedPort = stored.value(name);
        ArchPortPlace port;
        port.name = name;
        port.port = storedPort;
        const ElementPort* definition = place->known ? place->definition.port(name) : nullptr;
        if (definition) {
            port.definition = *definition;
            port.known = true;
        }
        const Cyberiada::Point& p = storedPort->get_geometry_point();
        port.pos = borderPoint(storedPort->has_geometry() ? QPointF(p.x, p.y) : QPointF(),
                               place->size, &port.side);
        place->ports.append(port);
    }
    int index = placeIndex.value(QString::fromStdString(element->get_id()));
    for (int i = 0; i < place->ports.size(); i++) {
        if (place->ports[i].port) {
            storedPorts.insert(QString::fromStdString(place->ports[i].port->get_id()), qMakePair(index, i));
        }
    }
}

void ArchLayout::placeWire(const Cyberiada::Connection* connection)
{
    ArchWirePlace wire;
    wire.connection = connection;
    QString source = QString::fromStdString(connection->source_element_id());
    QString target = QString::fromStdString(connection->target_element_id());
    QPointF from, to;
    if (endPoint(source, &from) && endPoint(target, &to)) {
        wire.route.append(from);
        if (connection->has_polyline()) {
            // relative to the source, as a transition's (docs/ARCH.md, Opening and the nets)
            for (const Cyberiada::Point& p : connection->get_geometry_polyline()) {
                wire.route.append(from + QPointF(p.x, p.y));
            }
            wire.stored = true;
        } else if (from.x() != to.x() && from.y() != to.y()) {
            const ArchPortPlace* port = storedPort(source);
            bool across = !port || port->side == SIDE_LEFT || port->side == SIDE_RIGHT;
            wire.route.append(across ? QPointF(to.x(), from.y()) : QPointF(from.x(), to.y()));
        }
        wire.route.append(to);
    }
    const QStringList ends = { source, target };
    for (const QString& end : ends) {
        const ArchPortPlace* port = storedPort(end);
        if (port && (port->definition.kind == "usb" || port->definition.kind == "serial")) wire.dataLink = true;
    }
    routeIndex.insert(QString::fromStdString(connection->get_id()), routes.size());
    routes.append(wire);
}

const ArchElementPlace* ArchLayout::element(const QString& id) const
{
    auto i = placeIndex.constFind(id);
    return i == placeIndex.constEnd() ? nullptr : &places[i.value()];
}

const ArchPortPlace* ArchLayout::port(const QString& element, const QString& name) const
{
    const ArchElementPlace* place = this->element(element);
    if (!place) return nullptr;
    for (const ArchPortPlace& port : place->ports) {
        if (port.name == name) return &port;
    }
    return nullptr;
}

const ArchPortPlace* ArchLayout::storedPort(const QString& id) const
{
    auto i = storedPorts.constFind(id);
    return i == storedPorts.constEnd() ? nullptr : &places[i.value().first].ports[i.value().second];
}

bool ArchLayout::portOf(const QString& id, QString* element, QString* name) const
{
    auto i = storedPorts.constFind(id);
    if (i == storedPorts.constEnd()) return false;
    *element = QString::fromStdString(places[i.value().first].element->get_id());
    *name = places[i.value().first].ports[i.value().second].name;
    return true;
}

bool ArchLayout::endPoint(const QString& id, QPointF* point) const
{
    auto i = storedPorts.constFind(id);
    if (i != storedPorts.constEnd()) {
        const ArchElementPlace& place = places[i.value().first];
        *point = place.scene + place.ports[i.value().second].pos;
        return true;
    }
    auto j = junctions.constFind(id);
    if (j == junctions.constEnd()) return false;
    *point = j.value();
    return true;
}

const ArchWirePlace* ArchLayout::wire(const QString& id) const
{
    auto i = routeIndex.constFind(id);
    return i == routeIndex.constEnd() ? nullptr : &routes[i.value()];
}

/* -----------------------------------------------------------------------------
 * Nets
 * ----------------------------------------------------------------------------- */

static QString portKey(const QString& element, const QString& port)
{
    return element + '\n' + port;
}

static QString junctionKey(const QString& id)
{
    return '\n' + id;
}

// the leading number of a voltage: "5 V" and "5" are one
static QString voltageKey(const QString& text)
{
    static const QRegularExpression number("^\\s*([0-9]+(?:\\.[0-9]+)?)");
    QRegularExpressionMatch m = number.match(text);
    return m.hasMatch() ? QString::number(m.captured(1).toDouble()) : QString();
}

// the elements and the junctions depth first, the nodes of a net in the document order
static void documentOrder(const Cyberiada::ElementCollection* collection, QStringList* elements, QStringList* junctions)
{
    for (const Cyberiada::Element* child : collection->get_children()) {
        if (child->get_type() == Cyberiada::elementArchElement) {
            elements->append(QString::fromStdString(child->get_id()));
        } else if (child->get_type() == Cyberiada::elementJunction) {
            junctions->append(QString::fromStdString(child->get_id()));
        } else if (child->get_type() == Cyberiada::elementLevel) {
            documentOrder(static_cast<const Cyberiada::ElementCollection*>(child), elements, junctions);
        }
    }
}

ArchNets::ArchNets(const Cyberiada::Document* document, const ArchLayout& layout)
{
    const Cyberiada::Architecture* architecture = document ? document->get_architecture() : nullptr;
    if (!architecture) return;
    QStringList elementIds, junctionIds;
    documentOrder(architecture, &elementIds, &junctionIds);
    int ground = -1;
    QHash<QString, int> power;
    for (const QString& id : elementIds) {
        const ArchElementPlace* found = layout.element(id);
        if (!found) continue;
        const ArchElementPlace& place = *found;
        QString name = QString::fromStdString(place.element->get_name());
        bool symbol = place.known && place.definition.kind == "virtual";
        bool board = place.known && place.definition.kind == "board";
        for (const ArchPortPlace& port : place.ports) {
            int n = node(portKey(id, port.name));
            names[n] = name + "." + port.name;
            if (!(symbol || board) || !port.known) continue;
            if (port.definition.kind == "ground") {
                if (ground < 0) ground = n;
                else join(ground, n);
            } else if (port.definition.kind == "power") {
                const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
                QString voltage = port.definition.voltage;
                if (symbol) {
                    voltage = element->has_record("voltage") ? QString::fromStdString(element->get_record("voltage"))
                                                             : QString();
                    const ElementParameter* parameter = place.definition.parameter("voltage");
                    if (voltage.isEmpty() && parameter && !parameter->defaultValue.isUndefined()) {
                        voltage = parameter->defaultValue.toVariant().toString();
                    }
                }
                QString key = voltageKey(voltage);
                if (key.isEmpty()) continue;
                if (power.contains(key)) join(power.value(key), n);
                else power.insert(key, n);
            }
        }
    }
    for (const QString& id : junctionIds) names[node(junctionKey(id))] = id;
    for (const Cyberiada::Connection* connection : architecture->get_connections()) {
        int ends[2] = { -1, -1 };
        const std::string* ids[] = { &connection->source_element_id(), &connection->target_element_id() };
        for (int i = 0; i < int(sizeof(ids) / sizeof(ids[0])); i++) {
            QString id = QString::fromStdString(*ids[i]), element, port;
            QString key = layout.portOf(id, &element, &port) ? portKey(element, port) : junctionKey(id);
            auto found = nodes.constFind(key);
            if (found == nodes.constEnd()) continue;
            ends[i] = found.value();
            if (!port.isEmpty()) wiredPorts.insert(key);
        }
        if (ends[0] >= 0 && ends[1] >= 0) join(ends[0], ends[1]);
        int end = ends[0] >= 0 ? ends[0] : ends[1];
        if (end >= 0) connectionNode.insert(QString::fromStdString(connection->get_id()), end);
    }
}

int ArchNets::node(const QString& key)
{
    auto i = nodes.constFind(key);
    if (i != nodes.constEnd()) return i.value();
    int n = parent.size();
    nodes.insert(key, n);
    parent.append(n);
    names.append(QString());
    return n;
}

int ArchNets::find(int n) const
{
    while (parent[n] != n) {
        parent[n] = parent[parent[n]];
        n = parent[n];
    }
    return n;
}

void ArchNets::join(int a, int b)
{
    a = find(a);
    b = find(b);
    // the earlier node names the net
    if (a < b) parent[b] = a;
    else if (b < a) parent[a] = b;
}

int ArchNets::portNet(const QString& element, const QString& port) const
{
    auto i = nodes.constFind(portKey(element, port));
    return i == nodes.constEnd() ? -1 : find(i.value());
}

int ArchNets::junctionNet(const QString& id) const
{
    auto i = nodes.constFind(junctionKey(id));
    return i == nodes.constEnd() ? -1 : find(i.value());
}

int ArchNets::connectionNet(const QString& id) const
{
    auto i = connectionNode.constFind(id);
    return i == connectionNode.constEnd() ? -1 : find(i.value());
}

QStringList ArchNets::members(int net) const
{
    QStringList result;
    if (net < 0) return result;
    for (int n = 0; n < parent.size(); n++) {
        if (find(n) == net) result.append(names[n]);
    }
    return result;
}

bool ArchNets::wired(const QString& element, const QString& port) const
{
    return wiredPorts.contains(portKey(element, port));
}
