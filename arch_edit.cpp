/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of an architecture (docs/ARCH.md, Editing)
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

#include "arch_edit.h"

#include <algorithm>
#include <cmath>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLineF>
#include <QRegularExpression>
#include <QSet>

#include "arch_router.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_model.h"
#include "element_library.h"
#include "execution_context.h"
#include "si_units.h"
#include "timing_log.h"

// a point on a drawn wire: within this distance of its route
static const double WIRE_REACH = 4;
// geometry compared as equal within
static const double EDIT_EPSILON = 0.01;
// the pushes of a snapped item followed: the neighbours stored, then the texts under them
static const int GRID_PASSES = 8;
// the wires of a junction joined into one when it goes
static const int JOINED_WIRES = 2;
// a level drawn on an empty canvas
static const double LEVEL_MIN_WIDTH = 600;
static const QChar PORT_SEPARATOR = '.';
static const QChar POINT_SEPARATOR = ',';
// the port node ids: <element id>:<port name>, as the library makes them
static const char* const PORT_ID_SEPARATOR = ":";
static const char* const FORMAL_NAME = "\\A[A-Za-z_][A-Za-z0-9_]*\\z";
static const char* const NUMBER = "[+-]?(?:\\d+(?:\\.\\d*)?|\\.\\d+)(?:[eE][+-]?\\d+)?";
static const char* const KIND_JUNCTION = "junction";
// a block diagram has none of the circuit (ARCH-17)
static const char* const NO_JUNCTIONS = "a block diagram has no junctions (ARCH-17)";
// a boundary port off any net: it takes the kind of what it is wired to
static const char* const KIND_ANY = "any";
static const char* const KIND_BOARD = "board";
static const char* const KIND_VIRTUAL = "virtual";
static const char* const UNIT_TIME = "s";
static const char* const UNIT_VOLT = "V";
// the voltage of a power symbol
static const char* const VOLTAGE_PARAMETER = "voltage";
// the records the parameters never take
static const char* const RESERVED[] = { CYBERIADA_ARCH_RECORD_TYPE, CYBERIADA_ARCH_RECORD_NAME,
                                        CYBERIADA_ARCH_RECORD_DESCRIPTION, CYBERIADA_ARCH_RECORD_RUN,
                                        CYBERIADA_ARCH_RECORD_ARCHITECTURE };

static QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

static std::string toStd(const QString& s)
{
    return s.toStdString();
}

static QString portId(const QString& element, const QString& port)
{
    return element + PORT_ID_SEPARATOR + port;
}

static QRectF centred(const QPointF& center, const QSizeF& size)
{
    return QRectF(center.x() - size.width() / 2, center.y() - size.height() / 2, size.width(), size.height());
}

static Cyberiada::Rect rectOf(const QPointF& center, const QSizeF& size)
{
    return Cyberiada::Rect(center.x(), center.y(), size.width(), size.height());
}

// the point of the segment nearest to p
static QPointF projection(const QPointF& p, const QPointF& a, const QPointF& b)
{
    QPointF d = b - a;
    double length = d.x() * d.x() + d.y() * d.y();
    if (length < EDIT_EPSILON) return a;
    double t = qBound(0.0, ((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / length, 1.0);
    return a + t * d;
}

static Cyberiada::Polyline relativePolyline(const QPolygonF& points, const QPointF& origin)
{
    Cyberiada::Polyline polyline;
    for (const QPointF& p : points) polyline.push_back(Cyberiada::Point(p.x() - origin.x(), p.y() - origin.y()));
    return polyline;
}

static Cyberiada::CommentSubject retargeted(const Cyberiada::CommentSubject& s, Cyberiada::Element* element)
{
    if (s.has_fragment()) {
        return Cyberiada::CommentSubject(s.get_id(), element, s.get_type(), s.get_fragment(),
                                         s.get_geometry_source_point(), s.get_geometry_target_point(),
                                         s.get_geometry_polyline());
    }
    return Cyberiada::CommentSubject(s.get_id(), element, s.get_geometry_source_point(),
                                     s.get_geometry_target_point(), s.get_geometry_polyline());
}

bool ArchWireEnd::parse(const QString& text, ArchWireEnd* end)
{
    *end = ArchWireEnd();
    if (text.isEmpty()) return false;
    if (text.contains(POINT_SEPARATOR)) {
        QStringList xy = text.split(POINT_SEPARATOR);
        bool okX = false, okY = false;
        if (xy.size() != 2) return false;
        end->point = QPointF(xy[0].toDouble(&okX), xy[1].toDouble(&okY));
        end->atPoint = true;
        return okX && okY;
    }
    int dot = text.indexOf(PORT_SEPARATOR);
    if (dot < 0) {
        end->junction = text;
        return true;
    }
    end->element = text.left(dot);
    end->port = text.mid(dot + 1);
    return !end->element.isEmpty() && !end->port.isEmpty();
}

ArchEditor::ArchEditor(CyberiadaSMModel* model, const ArchMetrics& metrics):
    model(model), metrics(metrics)
{
}

Cyberiada::Document* ArchEditor::document() const
{
    return model ? model->rootDocument() : nullptr;
}

Cyberiada::Architecture* ArchEditor::architecture() const
{
    return document() ? document()->get_architecture() : nullptr;
}

Cyberiada::Element* ArchEditor::find(const QString& id) const
{
    return id.isEmpty() || !document() ? nullptr : document()->find_element_by_id(toStd(id));
}

bool ArchEditor::taken(const QString& id) const
{
    return find(id) || !partBoard(document(), id).isEmpty();
}

QString ArchEditor::partBoard(const Cyberiada::Document* document, const QString& id)
{
    for (const Cyberiada::Element* e : document->find_elements_by_type(Cyberiada::elementArchElement)) {
        if (BoardPart::find(BoardPart::of(static_cast<const Cyberiada::ArchElement*>(e)), id)) return str(e->get_id());
    }
    return QString();
}

bool ArchEditor::partOf(const QString& path, QString* board, QString* id) const
{
    if (!BoardPart::split(path, board, id)) return false;
    const Cyberiada::Element* element = find(*board);
    return element && element->get_type() == Cyberiada::elementArchElement &&
        BoardPart::find(partsOf(static_cast<const Cyberiada::ArchElement*>(element)), *id);
}

PlatformDescription ArchEditor::platform() const
{
    return ExecutionContext::platformOf(document(), model->baseFile());
}

// the definition of a board, nullptr for another element
static const ElementDefinition* boardDefinition(const Cyberiada::ArchElement* element)
{
    const ElementDefinition* definition = ElementLibrary::instance().definition(str(element->get_element_type()));
    return definition && definition->readable && definition->kind == KIND_BOARD ? definition : nullptr;
}

QList<BoardPart> ArchEditor::partsOf(const Cyberiada::ArchElement* board) const
{
    const ElementDefinition* definition = boardDefinition(board);
    return definition ? BoardPart::of(board, *definition, platform()) : BoardPart::of(board);
}

QString ArchEditor::limitProblem(const QList<BoardPart>& parts, const PlatformDescription& platform,
                                 const PlatformComponent& driver, const QString& except)
{
    int count = 0;
    for (const BoardPart& part : parts) {
        const PlatformComponent* other = part.id != except ? platform.driver(part.type) : nullptr;
        if (other && other->limitGroup == driver.limitGroup) count++;
    }
    return !driver.limit || count < driver.limit ? QString()
        : QCoreApplication::translate("ArchEditor", "the platform %1 has at most %2 of '%3'")
              .arg(platform.id).arg(driver.limit).arg(platform.limitedTypes(driver));
}

QString ArchEditor::pinProblem(const Cyberiada::Document* document, const PlatformDescription& platform,
                               const QString& board, const PlatformComponent& driver, const QString& pin,
                               const QString& except)
{
    const Cyberiada::Element* element = document->find_element_by_id(toStd(board));
    const Cyberiada::ArchElement* owner = element && element->get_type() == Cyberiada::elementArchElement
        ? static_cast<const Cyberiada::ArchElement*>(element) : nullptr;
    const ElementDefinition* definition = owner ? boardDefinition(owner) : nullptr;
    const int number = definition ? platform.pinNumber(*definition, pin) : -1;
    if (pin.isEmpty()) return QCoreApplication::translate("ArchEditor", "a port needs a pin");
    if (number < 0) {
        return QCoreApplication::translate("ArchEditor", "the board %1 has no pin '%2'").arg(board, pin);
    }
    const PlatformParameter* parameter = driver.pin();
    if (!definition->port(pin)->capabilities.contains(parameter->capability) ||
        (!parameter->choices.isEmpty() && !parameter->choices.contains(QString::number(number)))) {
        return QCoreApplication::translate("ArchEditor", "the pin %1 is no %2 pin").arg(pin, parameter->capability);
    }
    const QList<BoardPart> parts = BoardPart::of(owner, *definition, platform);
    for (const BoardPart& part : parts) {
        if (part.kind == BoardPart::Port && part.id != except && part.pin() == pin) {
            return QCoreApplication::translate("ArchEditor", "the pin %1 has the port '%2'").arg(pin, part.id);
        }
    }
    return limitProblem(parts, platform, driver, except);
}

QString ArchEditor::partProblem(const Cyberiada::Document* document, const PlatformDescription& platform,
                                const QString& id)
{
    if (!formalName(id)) {
        return QCoreApplication::translate("ArchEditor", "the name '%1' is not a formal name").arg(id);
    }
    if (platform.module(id) || platform.instance(id)) {
        return QCoreApplication::translate("ArchEditor", "'%1' is a component of the platform %2").arg(id, platform.id);
    }
    if (document->find_element_by_id(toStd(id))) {
        return QCoreApplication::translate("ArchEditor", "the architecture has an element '%1'").arg(id);
    }
    const QString board = partBoard(document, id);
    return board.isEmpty() ? QString()
        : QCoreApplication::translate("ArchEditor", "the board %1 has a part '%2'").arg(board, id);
}

Cyberiada::ArchElement* ArchEditor::archElement(const QString& id, QString* error) const
{
    Cyberiada::Element* element = find(id);
    if (!element || element->get_type() != Cyberiada::elementArchElement) {
        *error = "no element '" + id + "'";
        return nullptr;
    }
    return static_cast<Cyberiada::ArchElement*>(element);
}

bool ArchEditor::editable(QString* error) const
{
    if (!model || !model->isArchitecture() || !architecture()) {
        *error = "the document is not an architecture";
        return false;
    }
    if (model->readOnly()) {
        *error = "the document is read-only";
        return false;
    }
    return true;
}

bool ArchEditor::change(const QString& text, const std::function<bool()>& edit, QString* error)
{
    TimedStep step("edit");
    try {
        if (model->changeDocument(text, edit)) return true;
    } catch (const Cyberiada::Exception& e) {
        *error = str(e.str());
        return false;
    }
    if (error->isEmpty()) *error = "the document was not changed";
    return false;
}

bool ArchEditor::isBoard(const QString& type, QString* error)
{
    if (type.isEmpty()) return true;
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    if (definition && definition->readable && definition->kind == KIND_BOARD) return true;
    *error = QCoreApplication::translate("ArchEditor", "'%1' is not a board of the element library").arg(type);
    return false;
}

bool ArchEditor::newDocument(CyberiadaSMModel* model, const ArchMetrics& metrics, const QString& name,
                             const QString& platform, const QString& board, QString* boardId, QString* error,
                             ArchScheme scheme)
{
    if (!isBoard(board, error)) return false;
    if (!model->newArchitecture(name, platform.trimmed(), scheme == ArchScheme::Block)) {
        *error = QCoreApplication::translate("ArchEditor", "cannot make an architecture");
        return false;
    }
    if (board.isEmpty()) return true;
    QString id = ARCH_BOARD_ID;
    for (int n = ARCH_BOARD_FIRST_NUMBER; model->idToElement(id); n++) id = ARCH_BOARD_ID + QString::number(n);
    if (!ArchEditor(model, metrics).newElement(board, id, nullptr, error)) return false;
    if (boardId) *boardId = id;
    return true;
}

bool ArchEditor::formalName(const QString& id)
{
    static const QRegularExpression pattern(FORMAL_NAME);
    return pattern.match(id).hasMatch();
}

QString ArchEditor::proposedId(const QString& type) const
{
    QString base = type;
    base.replace(QRegularExpression("[^A-Za-z0-9_]"), "_");
    if (base.isEmpty() || base.at(0).isDigit()) base.prepend('_');
    for (int n = 1;; n++) {
        QString id = base + QString::number(n);
        if (!taken(id)) return id;
    }
}

QString ArchEditor::proposedPortId(const QString& pin) const
{
    const QString id = pin.toLower();
    return formalName(id) && !taken(id) ? id : proposedId(id);
}

bool ArchEditor::reservedRecord(const QString& name)
{
    for (const char* reserved : RESERVED) {
        if (name == reserved) return true;
    }
    return false;
}

QString ArchEditor::rangeText(const ElementParameter& parameter)
{
    return (parameter.hasMin ? QString::number(parameter.min) : QString()) + ".." +
        (parameter.hasMax ? QString::number(parameter.max) : QString());
}

ArchEditor::ParameterFit ArchEditor::parameterFit(const ElementParameter& parameter, const QString& text,
                                                  QString* normalized, bool* isDefault)
{
    if (normalized) *normalized = text;
    if (isDefault) *isDefault = parameter.defaultValue.isString() && parameter.defaultValue.toString() == text;
    if (!parameter.choices.isEmpty()) return parameter.choices.contains(text) ? valueFits : valueNotListed;
    if (parameter.unit.isEmpty() && !parameter.hasMin && !parameter.hasMax && !parameter.defaultValue.isDouble()) {
        return valueFits;
    }
    double number = 0;
    QString written;
    if (!quantity(text, parameter.unit, &number, &written)) return valueNoNumber;
    if ((parameter.hasMin && number < parameter.min) || (parameter.hasMax && number > parameter.max)) {
        return valueOutOfRange;
    }
    if (normalized) *normalized = written;
    if (isDefault) {
        *isDefault = parameter.defaultValue.isDouble() &&
            qAbs(parameter.defaultValue.toDouble() - number) < EDIT_EPSILON * qMax(1.0, qAbs(number));
    }
    return valueFits;
}

bool ArchEditor::quantity(const QString& text, const QString& unit, double* value, QString* normalized)
{
    // the prefix and the unit together: "5 m" is 5 metres, "22 k" no quantity of Ohm
    QRegularExpression pattern(unit.isEmpty() ? QString("\\A(%1)\\z").arg(NUMBER)
                                              : QString("\\A(%1)\\s*(?:([%2])?(%3))?\\z")
                                                    .arg(NUMBER, siPrefixes(), QRegularExpression::escape(unit)));
    QRegularExpressionMatch m = pattern.match(text.trimmed());
    if (!m.hasMatch()) return false;
    SiUnit prefixed, base;
    prefixed.exponent = m.captured(2).isEmpty() ? 0 : siExponent(m.captured(2).at(0));
    *value = prefixed.convert(m.captured(1).toDouble(), base);
    *normalized = unit.isEmpty() ? m.captured(1) : m.captured(1) + " " + m.captured(2) + unit;
    return true;
}

bool ArchEditor::wirable(const QString& a, const QString& b, const QString& voltageA, const QString& voltageB)
{
    // an unknown type has no kinds: the check of the document finds it
    if (a.isEmpty() || b.isEmpty()) return true;
    if (a == KIND_ANY || b == KIND_ANY) return true;
    auto electrical = [](const QString& kind) {
        return kind == PORT_KIND_PIN || kind == PORT_KIND_POWER || kind == PORT_KIND_GROUND || kind == KIND_JUNCTION;
    };
    if (a == KIND_JUNCTION || b == KIND_JUNCTION) return electrical(a) && electrical(b);
    if (a == PORT_KIND_PIN || b == PORT_KIND_PIN) return electrical(a) && electrical(b);
    if (a == PORT_KIND_POWER && b == PORT_KIND_POWER) {
        double va = 0, vb = 0;
        QString text;
        if (!quantity(voltageA, UNIT_VOLT, &va, &text) || !quantity(voltageB, UNIT_VOLT, &vb, &text)) return true;
        return qAbs(va - vb) < EDIT_EPSILON;
    }
    return a == b;
}

QString ArchEditor::wireAt(const ArchLayout& layout, const QPointF& point, QPointF* on)
{
    QString found;
    double best = WIRE_REACH;
    for (const ArchWirePlace& wire : layout.wires()) {
        for (int i = 0; i + 1 < wire.route.size(); i++) {
            QPointF p = projection(point, wire.route[i], wire.route[i + 1]);
            double d = QLineF(p, point).length();
            if (d <= best) {
                best = d;
                found = str(wire.connection->get_id());
                if (on) *on = p;
            }
        }
    }
    return found;
}

Cyberiada::ElementCollection* ArchEditor::parentAt(const ArchLayout& layout, const QPointF& point,
                                                   QPointF* origin) const
{
    *origin = QPointF();
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() != Cyberiada::elementLevel) continue;
        if (centred(place.scene, place.size).contains(point)) {
            *origin = place.scene;
            return static_cast<Cyberiada::ElementCollection*>(find(str(place.element->get_id())));
        }
    }
    return architecture();
}

void ArchEditor::storeDrawn(const ArchLayout& layout, Cyberiada::ArchElement* element, bool pinning) const
{
    const ArchElementPlace* place = layout.element(str(element->get_id()));
    if (!place) return;
    if (pinning && place->mirrored) {
        for (const ArchPortPlace& drawn : place->ports) {
            storedPort(element, drawn.name)->update_geometry(Cyberiada::Point(drawn.pos.x(), drawn.pos.y()));
        }
    }
    for (Cyberiada::Port* port : element->get_ports()) {
        if (!port->has_geometry()) continue;
        for (const ArchPortPlace& drawn : place->ports) {
            if (drawn.port == port) port->update_geometry(Cyberiada::Point(drawn.pos.x(), drawn.pos.y()));
        }
    }
    // the drawn place, a push included: the drawing stays as it was seen
    element->update_geometry(rectOf(place->center, place->size));
}

Cyberiada::Port* ArchEditor::storedPort(Cyberiada::ArchElement* element, const QString& name) const
{
    for (Cyberiada::Port* port : element->get_ports()) {
        if (str(port->get_name()) == name) return port;
    }
    return document()->new_port(element, toStd(name), Cyberiada::Point());
}

void ArchEditor::keepOnGrid(const ArchLayout& before, const QString& moved, double grid) const
{
    Cyberiada::Element* element = find(moved);
    bool note = element->get_type() == Cyberiada::elementComment;
    for (int pass = 0; pass < GRID_PASSES; pass++) {
        const ArchLayout after(document(), metrics);
        const ArchElementPlace* place = after.element(moved);
        const ArchCommentPlace* comment = after.comment(moved);
        if (!place && !comment) return;
        Cyberiada::Rect r = note ? static_cast<Cyberiada::Comment*>(element)->get_geometry_rect()
                                 : static_cast<Cyberiada::ElementCollection*>(element)->get_geometry_rect();
        QPointF push = (note ? comment->center : place->center) - QPointF(r.x, r.y);
        if (qAbs(push.x()) + qAbs(push.y()) <= EDIT_EPSILON) return;
        if (pass == 0) {
            storePlaces(before, moved);
            continue;
        }
        // off the text under another block: to the next lines, the push is down or to the right
        r.x += std::ceil((push.x() - EDIT_EPSILON) / grid) * grid;
        r.y += std::ceil((push.y() - EDIT_EPSILON) / grid) * grid;
        if (note) static_cast<Cyberiada::Comment*>(element)->update_geometry(r);
        else static_cast<Cyberiada::ElementCollection*>(element)->update_geometry(r);
    }
}

void ArchEditor::storePlaces(const ArchLayout& layout, const QString& except, bool comments) const
{
    for (const ArchElementPlace& place : layout.elements()) {
        QString id = str(place.element->get_id());
        Cyberiada::Element* element = id == except ? nullptr : find(id);
        if (element && element->get_type() == Cyberiada::elementArchElement) {
            storeDrawn(layout, static_cast<Cyberiada::ArchElement*>(element));
        } else if (element && element->get_type() == Cyberiada::elementLevel) {
            static_cast<Cyberiada::Level*>(element)->update_geometry(rectOf(place.center, place.size));
        }
    }
    // a comment reflows to its body text on display, so its stored size is not
    // authoritative; resizing it here would desync a subject link's source point
    // kept on the old border, so baking leaves comment geometry untouched
    if (!comments) return;
    for (Cyberiada::Element* element : document()->find_elements_by_type(Cyberiada::elementComment)) {
        const ArchCommentPlace* place = layout.comment(str(element->get_id()));
        if (place && str(element->get_id()) != except) {
            static_cast<Cyberiada::Comment*>(element)->update_geometry(rectOf(place->rect().center(), place->size));
        }
    }
}

void ArchEditor::pinPort(const ArchLayout& layout, const QString& end) const
{
    Cyberiada::Element* e = find(end);
    if (!e || e->get_type() != Cyberiada::elementPort || e->has_geometry()) return;
    Cyberiada::Port* port = static_cast<Cyberiada::Port*>(e);
    Cyberiada::ArchElement* element = static_cast<Cyberiada::ArchElement*>(port->get_parent());
    const ArchPortPlace* drawn = layout.port(str(element->get_id()), str(port->get_name()));
    if (!drawn) return;
    storeDrawn(layout, element, true);
    port->update_geometry(Cyberiada::Point(drawn->pos.x(), drawn->pos.y()));
}

void ArchEditor::resizePorts(const ArchLayout& layout, Cyberiada::ArchElement* element, const QSizeF& to) const
{
    const QHash<QString, QPointF> points = layout.resizedPorts(str(element->get_id()), to);
    for (Cyberiada::Port* port : element->get_ports()) {
        auto p = points.constFind(str(port->get_name()));
        if (p != points.constEnd()) port->update_geometry(Cyberiada::Point(p->x(), p->y()));
    }
}

void ArchEditor::keepBends(const ArchLayout& before, const Cyberiada::ArchElement* element) const
{
    QList<Cyberiada::Connection*> bent;
    for (const Cyberiada::Port* port : element->get_ports()) {
        for (Cyberiada::Connection* connection : connectionsAt(str(port->get_id()))) {
            if (connection->has_polyline() && !bent.contains(connection)) bent << connection;
        }
    }
    if (bent.isEmpty()) return;
    auto store = [](Cyberiada::Connection* connection, const QPolygonF& route) {
        connection->update(relativePolyline(route.mid(1, qMax(0, route.size() - 2)), route.first()));
    };
    const ArchLayout resized(document(), metrics);
    for (Cyberiada::Connection* connection : bent) {
        const ArchWirePlace* drawn = before.wire(str(connection->get_id()));
        QPointF from, to;
        if (!drawn || !resized.endPoint(str(connection->source_element_id()), &from) ||
            !resized.endPoint(str(connection->target_element_id()), &to)) {
            continue;
        }
        store(connection, ArchRouter::attached(drawn->route, from, to));
    }
    // a bend the block covers now is drawn out of it
    const ArchLayout after(document(), metrics);
    for (Cyberiada::Connection* connection : bent) {
        const ArchWirePlace* drawn = after.wire(str(connection->get_id()));
        if (drawn && drawn->stored) store(connection, drawn->route);
    }
}

void ArchEditor::holdContent(const ArchLayout& before, Cyberiada::Level* level, const QPointF& offset,
                             const QString& except) const
{
    const ArchElementPlace* band = before.element(str(level->get_id()));
    for (Cyberiada::Element* child : level->get_children()) {
        const QString id = str(child->get_id());
        if (id == except) continue;
        switch (child->get_type()) {
        case Cyberiada::elementArchElement: {
            Cyberiada::ArchElement* element = static_cast<Cyberiada::ArchElement*>(child);
            storeDrawn(before, element);
            Cyberiada::Rect r = element->get_geometry_rect();
            r.x -= offset.x();
            r.y -= offset.y();
            element->update_geometry(r);
            break;
        }
        case Cyberiada::elementComment:
            if (const ArchCommentPlace* note = before.comment(id)) {
                static_cast<Cyberiada::Comment*>(child)->update_geometry(rectOf(note->rect().center() - offset, note->size));
            }
            break;
        case Cyberiada::elementJunction: {
            const QPointF p = before.junction(id) - band->scene - offset;
            static_cast<Cyberiada::Junction*>(child)->update_geometry(Cyberiada::Point(p.x(), p.y()));
            break;
        }
        default:
            break;
        }
    }
}

QList<Cyberiada::Connection*> ArchEditor::connectionsAt(const QString& end) const
{
    QList<Cyberiada::Connection*> result;
    for (Cyberiada::Connection* c : architecture()->get_connections()) {
        if (str(c->source_element_id()) == end || str(c->target_element_id()) == end) result.append(c);
    }
    return result;
}

void ArchEditor::dropLoosePorts(const QStringList& ports, const QList<SubjectRef>& links) const
{
    QSet<QString> linked;
    for (const SubjectRef& link : links) linked.insert(link.target);
    for (const QString& id : ports) {
        if (linked.contains(id)) continue;
        Cyberiada::Element* port = find(id);
        if (!port || port->get_type() != Cyberiada::elementPort || port->has_geometry()) continue;
        if (!connectionsAt(id).isEmpty()) continue;
        static_cast<Cyberiada::ElementCollection*>(port->get_parent())->remove_element(toStd(id));
    }
}

QList<ArchEditor::SubjectRef> ArchEditor::captureSubjects() const
{
    QList<SubjectRef> refs;
    for (const Cyberiada::Element* e : document()->find_elements_by_type(Cyberiada::elementComment)) {
        const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(e);
        const std::vector<Cyberiada::CommentSubject>& subjects = comment->get_subjects();
        for (size_t i = 0; i < subjects.size(); i++) {
            const Cyberiada::Element* target = subjects[i].get_element();
            refs.append(SubjectRef{ str(comment->get_id()), int(i), target ? str(target->get_id()) : QString() });
        }
    }
    return refs;
}

void ArchEditor::rebindSubjects(const QList<SubjectRef>& refs) const
{
    // the last first: a removal keeps the indexes before it
    for (int i = refs.size() - 1; i >= 0; i--) {
        Cyberiada::Element* e = find(refs[i].comment);
        if (!e || e->get_type() != Cyberiada::elementComment) continue;
        Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(e);
        if (refs[i].index >= int(comment->get_subjects().size())) continue;
        Cyberiada::Element* target = find(refs[i].target);
        if (target) {
            comment->update_subject(size_t(refs[i].index),
                                    retargeted(comment->get_subjects()[size_t(refs[i].index)], target));
        } else {
            comment->remove_subject(size_t(refs[i].index));
        }
    }
}

void ArchEditor::reparent(Cyberiada::Element* element, Cyberiada::ElementCollection* parent,
                          const QPointF& center) const
{
    Cyberiada::ElementCollection* old = static_cast<Cyberiada::ElementCollection*>(element->get_parent());
    Cyberiada::Element* copy = element->copy(parent);
    if (copy->get_type() == Cyberiada::elementJunction) {
        static_cast<Cyberiada::Junction*>(copy)->update_geometry(Cyberiada::Point(center.x(), center.y()));
    } else if (copy->get_type() == Cyberiada::elementComment) {
        Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(copy);
        const Cyberiada::Rect& r = comment->get_geometry_rect();
        comment->update_geometry(Cyberiada::Rect(center.x(), center.y(), r.width, r.height));
    } else if (Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(copy)) {
        const Cyberiada::Rect& r = c->get_geometry_rect();
        c->update_geometry(Cyberiada::Rect(center.x(), center.y(), r.width, r.height));
    }
    old->remove_element(element->get_id());
    parent->add_element(copy);
}

Cyberiada::Junction* ArchEditor::splitWire(const ArchLayout& layout, const QString& wire, const QPointF& point) const
{
    const ArchWirePlace* place = layout.wire(wire);
    Cyberiada::Element* e = find(wire);
    if (!place || !e || e->get_type() != Cyberiada::elementConnection || place->route.size() < 2) return nullptr;
    Cyberiada::Connection* connection = static_cast<Cyberiada::Connection*>(e);
    const QPolygonF& route = place->route;
    int segment = 0;
    QPointF at = projection(point, route[0], route[1]);
    for (int i = 1; i + 1 < route.size(); i++) {
        QPointF p = projection(point, route[i], route[i + 1]);
        if (QLineF(p, point).length() < QLineF(at, point).length()) {
            at = p;
            segment = i;
        }
    }
    QPointF origin;
    Cyberiada::ElementCollection* parent = parentAt(layout, at, &origin);
    Cyberiada::Junction* junction = document()->new_junction(parent, Cyberiada::Point(at.x() - origin.x(),
                                                                                     at.y() - origin.y()));
    QString target = str(connection->target_element_id());
    // the first part keeps the id, the label and the comment links
    connection->update(connection->source_element_id(), junction->get_id());
    Cyberiada::Polyline second;
    Cyberiada::Point ends;
    if (connection->has_polyline()) {
        connection->update(relativePolyline(route.mid(1, segment), route[0]));
        second = relativePolyline(route.mid(segment + 1, route.size() - segment - 2), at);
        ends = Cyberiada::Point(0, 0);
        pinPort(layout, str(connection->source_element_id()));
        pinPort(layout, target);
    }
    document()->new_connection(architecture(), junction, find(target), second, ends, ends);
    return junction;
}

bool ArchEditor::newElement(const QString& type, const QString& id, const QPointF* at, QString* error,
                            QString* created, const QString& architecture, double grid)
{
    if (!editable(error)) return false;
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    if (!definition || !definition->readable) {
        *error = "no element type '" + type + "' in the library";
        return false;
    }
    if (archSchemeOf(document()) == ArchScheme::Block && definition->circuit()) {
        *error = "a block diagram has no " + type + ": it is of the circuit (ARCH-17)";
        return false;
    }
    QString name = id.isEmpty() ? proposedId(type) : id;
    if (!formalName(name)) {
        *error = "the id '" + name + "' is not a formal name";
        return false;
    }
    if (taken(name)) {
        *error = "the id '" + name + "' is taken";
        return false;
    }
    QString reference;
    if (!architecture.isEmpty() && !referencePath(architecture, &reference, error)) return false;
    ArchLayout layout(document(), metrics);
    QSizeF size = ArchLayout::defaultSize(definition, layout.scheme());
    QPointF point;
    if (at) {
        point = *at;
    } else {
        // under the drawn items, at their left
        QRectF drawn;
        for (const ArchElementPlace& place : layout.elements()) drawn |= centred(place.scene, place.size);
        if (!drawn.isNull()) {
            point = QPointF(drawn.left() + size.width() / 2,
                            drawn.bottom() + 2 * ArchRouter::clearance() + size.height() / 2);
        }
    }
    QPointF origin;
    Cyberiada::ElementCollection* parent = parentAt(layout, point, &origin);
    bool ok = change("new element", [&]() {
        Cyberiada::ArchElement* element = document()->new_arch_element(parent, toStd(name), toStd(type),
                                                                       rectOf(point - origin, size));
        if (!reference.isEmpty()) element->set_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE, toStd(reference));
        // the drawn size: the fit to its texts, stored so it keeps it on reopen
        ArchLayout fitted(document(), metrics, true);
        storeDrawn(fitted, element);
        const ArchElementPlace* place = grid > 0 ? fitted.element(name) : nullptr;
        if (place) {
            element->update_geometry(rectOf(onGrid(*place, place->scene, grid) - origin, place->size));
            keepOnGrid(layout, name, grid);
        }
        return true;
    }, error);
    if (ok && created) *created = name;
    return ok;
}

bool ArchEditor::newPart(const QString& board, const BoardPart& part, QString* error,
                         const PlatformDescription* platform)
{
    if (!editable(error)) return false;
    *error = ownedProblem(board);
    if (!error->isEmpty()) return false;
    Cyberiada::ArchElement* element = archElement(board, error);
    if (!element) return false;
    const ElementDefinition* definition = ElementLibrary::instance().definition(str(element->get_element_type()));
    if (!definition || !definition->readable || definition->kind != KIND_BOARD) {
        *error = "'" + board + "' is not a board";
        return false;
    }
    const PlatformDescription own = platform ? *platform
                                             : ExecutionContext::platformOf(document(), model->baseFile());
    if (!own.readable) {
        *error = "the platform of the architecture has no description";
        return false;
    }
    // a built-in is told by its name alone, or declared by the program with its type
    const QString name = part.id.isEmpty() ? part.type : part.id;
    QString type = part.type;
    if (definition->id == own.board && own.onBoard(name) &&
        (part.id.isEmpty() || type == BoardHardware::typeOf(own, name))) {
        type = BoardHardware::typeOf(own, name);
        if (element->has_record(toStd(BoardPart::path(name, CYBERIADA_ARCH_RECORD_TYPE)))) {
            *error = "the board " + board + " has the component '" + name + "'";
            return false;
        }
    } else {
        const PlatformComponent* driver = own.driver(type);
        if (!driver || !driver->software) {
            *error = part.id.isEmpty() ? "the board " + board + " has no component '" + name + "'"
                                       : "the platform " + own.id + " has no timer and no port of the type '" + type + "'";
            return false;
        }
        if (part.id.isEmpty()) {
            *error = "a " + type + " needs an id";
            return false;
        }
        *error = partProblem(document(), own, name);
        if (error->isEmpty() && driver->pin()) *error = pinProblem(document(), own, board, *driver, part.pin());
        if (!error->isEmpty()) return false;
    }
    const ArchLayout before(document(), metrics);
    return change("new part", [&]() {
        BoardPart::set(element, name, CYBERIADA_ARCH_RECORD_TYPE, type);
        if (!part.title.isEmpty()) BoardPart::set(element, name, CYBERIADA_ARCH_RECORD_NAME, part.title);
        if (!part.description.isEmpty()) {
            BoardPart::set(element, name, CYBERIADA_ARCH_RECORD_DESCRIPTION, part.description);
        }
        for (const QPair<QString, QString>& value : part.values) {
            BoardPart::set(element, name, value.first, value.second);
        }
        growToTexts(before, element);
        return true;
    }, error);
}

bool ArchEditor::renameElement(const QString& id, const QString& newId, QString* error)
{
    if (!editable(error)) return false;
    QString board, part;
    if (!find(id)) {
        *error = ownedProblem(id);
        if (!error->isEmpty()) return false;
    }
    if (partOf(id, &board, &part)) {
        if (newId == part) return true;
        Cyberiada::ArchElement* owner = archElement(board, error);
        const QList<BoardPart> parts = partsOf(owner);
        if (BoardPart::find(parts, part)->kind == BoardPart::Builtin) {
            *error = "'" + part + "' is named by the platform";
            return false;
        }
        *error = partProblem(document(), platform(), newId);
        if (!error->isEmpty()) return false;
        const ArchLayout before(document(), metrics);
        return change("rename", [&]() {
            BoardPart::rename(owner, part, newId);
            growToTexts(before, owner);
            return true;
        }, error);
    }
    Cyberiada::ArchElement* element = archElement(id, error);
    if (!element) return false;
    if (newId == id) return true;
    if (!formalName(newId)) {
        *error = "the id '" + newId + "' is not a formal name";
        return false;
    }
    if (taken(newId)) {
        *error = "the id '" + newId + "' is taken";
        return false;
    }
    const bool boundary = str(element->get_element_type()) == ELEMENT_BOUNDARY;
    const bool done = change("rename", [&]() {
        QHash<QString, QString> ends;
        for (Cyberiada::Port* port : element->get_ports()) {
            QString renamed = portId(newId, str(port->get_name()));
            ends.insert(str(port->get_id()), renamed);
            port->set_id(toStd(renamed));
        }
        element->set_id(toStd(newId));
        element->set_name(toStd(newId));
        renameEnds(ends);
        return true;
    }, error);
    if (done && boundary) model->noteBoundaryRename(id, newId);
    return done;
}

void ArchEditor::renameEnds(const QHash<QString, QString>& ends)
{
    for (Cyberiada::Connection* c : architecture()->get_connections()) {
        QString source = str(c->source_element_id()), target = str(c->target_element_id());
        if (ends.contains(source) || ends.contains(target)) {
            c->update(toStd(ends.value(source, source)), toStd(ends.value(target, target)));
        }
    }
}

bool ArchEditor::renamePorts(const QStringList& elements, const QHash<QString, QString>& names, QString* error)
{
    if (!editable(error)) return false;
    return change("rename ports", [&]() {
        QHash<QString, QString> ends;
        for (const QString& id : elements) {
            Cyberiada::ArchElement* element = archElement(id, error);
            if (!element) return false;
            QStringList stored;
            for (const Cyberiada::Port* port : element->get_ports()) stored << str(port->get_name());
            for (Cyberiada::Port* port : element->get_ports()) {
                const QString name = names.value(str(port->get_name()));
                // the port of the new name is there already: the author has wired it
                if (name.isEmpty() || (stored.contains(name) && !names.contains(name))) continue;
                ends.insert(str(port->get_id()), portId(id, name));
                port->set_name(toStd(name));
                port->set_id(toStd(portId(id, name)));
            }
        }
        renameEnds(ends);
        return !ends.isEmpty();
    }, error);
}

bool ArchEditor::setTitle(const QString& id, const QString& title, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Element* element = find(id);
    if (element && element->get_type() == Cyberiada::elementLevel) {
        if (title.isEmpty()) {
            *error = "a level needs a name";
            return false;
        }
        return change("title", [&]() { element->set_name(toStd(title)); return true; }, error);
    }
    *error = ownedProblem(id);
    if (!error->isEmpty()) return false;
    QString board, part;
    const bool ofBoard = partOf(id, &board, &part);
    Cyberiada::ArchElement* e = archElement(ofBoard ? board : id, error);
    if (!e) return false;
    const QString type = ofBoard ? BoardPart::find(partsOf(e), part)->type : QString();
    return change("title", [&]() {
        const std::string record = ofBoard ? toStd(BoardPart::path(part, CYBERIADA_ARCH_RECORD_NAME))
                                           : CYBERIADA_ARCH_RECORD_NAME;
        if (ofBoard) BoardPart::set(e, part, CYBERIADA_ARCH_RECORD_TYPE, type);
        if (title.isEmpty()) {
            if (e->has_record(record)) e->remove_record(record);
        } else if (ofBoard) {
            BoardPart::set(e, part, CYBERIADA_ARCH_RECORD_NAME, title);
        } else {
            e->set_record(CYBERIADA_ARCH_RECORD_NAME, toStd(title));
        }
        return true;
    }, error);
}

bool ArchEditor::setParameter(const QString& id, const QString& name, const QString& value, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Element* found = find(id);
    if (found && found->get_type() == Cyberiada::elementLevel) {
        Cyberiada::Level* level = static_cast<Cyberiada::Level*>(found);
        QString text = value.trimmed();
        if (name == CYBERIADA_ARCH_RECORD_LEVEL) {
            if (!formalName(text)) {
                *error = "the kind of a level is a formal name";
                return false;
            }
            return change("level", [&]() { level->set_record(CYBERIADA_ARCH_RECORD_LEVEL, toStd(text)); return true; },
                          error);
        }
        if (name == CYBERIADA_ARCH_RECORD_TIME) {
            double seconds = 0;
            QString normalized;
            if (!quantity(text, UNIT_TIME, &seconds, &normalized) || seconds <= 0) {
                *error = "'" + text + "' is not a time (10 ms)";
                return false;
            }
            return change("time", [&]() {
                level->set_record(CYBERIADA_ARCH_RECORD_TIME, toStd(normalized));
                return true;
            }, error);
        }
        *error = "a level has its kind (level) and time";
        return false;
    }
    *error = ownedProblem(id);
    if (!error->isEmpty()) return false;
    QString board, part;
    if (partOf(id, &board, &part)) {
        return setPartParameter(board, *BoardPart::find(partsOf(archElement(board, error)), part), name, value, error);
    }
    Cyberiada::ArchElement* element = archElement(id, error);
    if (!element) return false;
    if (reservedRecord(name)) {
        *error = "'" + name + "' is not a parameter";
        return false;
    }
    QString type = str(element->get_element_type());
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    if (!definition || !definition->readable) {
        *error = "the parameters of the unknown type '" + type + "' are not known";
        return false;
    }
    QString text = value.trimmed();
    QString componentType;
    bool removes = text.isEmpty();
    int dot = name.indexOf(PORT_SEPARATOR);
    if (dot >= 0) {
        // a built-in setting of a board: the platform knows its components (stage 6)
        if (definition->kind != KIND_BOARD) {
            *error = "only a board takes the <component>.<parameter> settings";
            return false;
        }
        if (!formalName(name.left(dot)) || !formalName(name.mid(dot + 1))) {
            *error = "'" + name + "' is not <component>.<parameter>";
            return false;
        }
        if (name.mid(dot + 1) == CYBERIADA_ARCH_RECORD_TYPE || name.mid(dot + 1) == CYBERIADA_ARCH_RECORD_NAME) {
            *error = "'" + name + "' is no setting: a part is made by new-part, named by set-title";
            return false;
        }
        // the component of a file that did not declare it is declared with its setting
        const PlatformDescription own = platform();
        const QString component = name.left(dot);
        if (own.readable && own.board == definition->id && own.onBoard(component) && !removes) {
            componentType = BoardHardware::typeOf(own, component);
        }
    } else {
        const ElementParameter* parameter = definition->parameter(name);
        if (!parameter) {
            *error = "the type '" + type + "' has no parameter '" + name + "'";
            return false;
        }
        if (!removes) {
            QString normalized;
            switch (parameterFit(*parameter, text, &normalized, &removes)) {
            case valueNotListed:
                *error = "'" + text + "' is not one of: " + parameter->choices.join(", ");
                return false;
            case valueNoNumber:
                *error = "'" + text + "' is not a number" +
                    (parameter->unit.isEmpty() ? QString() : " of " + parameter->unit);
                return false;
            case valueOutOfRange:
                *error = "'" + text + "' is out of " + rangeText(*parameter);
                return false;
            case valueFits:
                text = normalized;
                break;
            }
        }
    }
    std::string record = toStd(name);
    if (removes && !element->has_record(record)) return true;
    return change("parameter", [&]() {
        if (removes) element->remove_record(record);
        else if (dot >= 0) BoardPart::set(element, name.left(dot), name.mid(dot + 1), text);
        else element->set_record(record, toStd(text));
        if (!componentType.isEmpty()) BoardPart::set(element, name.left(dot), CYBERIADA_ARCH_RECORD_TYPE, componentType);
        return true;
    }, error);
}

bool ArchEditor::setPartParameter(const QString& board, const BoardPart& part, const QString& name,
                                  const QString& value, QString* error)
{
    const bool type = name == CYBERIADA_ARCH_RECORD_TYPE;
    const PlatformDescription own = platform();
    const PlatformComponent* driver = own.readable ? own.driver(type ? value.trimmed() : part.type) : nullptr;
    const bool pin = part.kind == BoardPart::Port && name == BoardPart::PIN;
    if (!type && !pin) return setParameter(board, BoardPart::path(part.id, name), value, error);
    if (type && (part.kind != BoardPart::Port || !driver || !driver->pin())) {
        *error = part.kind != BoardPart::Port ? "'" + part.id + "' has the only type"
                                              : "the platform " + own.id + " has no port of the type '" + value.trimmed() + "'";
        return false;
    }
    const QString place = pin ? value.trimmed() : part.pin();
    if (driver) {
        *error = pinProblem(document(), own, board, *driver, place, part.id);
        if (!error->isEmpty()) return false;
    }
    Cyberiada::ArchElement* element = archElement(board, error);
    const ArchLayout before(document(), metrics);
    return change("parameter", [&]() {
        BoardPart::set(element, part.id, name, value.trimmed());
        for (const QPair<QString, QString>& old : type ? part.values : QList<QPair<QString, QString>>()) {
            if (!driver->parameter(old.first)) element->remove_record(toStd(BoardPart::path(part.id, old.first)));
        }
        growToTexts(before, element);
        return true;
    }, error);
}

bool ArchEditor::setRun(const QString& id, const QString& file, QString* error)
{
    if (!editable(error)) return false;
    *error = ownedProblem(id);
    if (!error->isEmpty()) return false;
    Cyberiada::ArchElement* element = archElement(id, error);
    if (!element) return false;
    const ElementDefinition* definition = ElementLibrary::instance().definition(str(element->get_element_type()));
    if (!definition || definition->kind != KIND_BOARD) {
        *error = "only a board runs a program";
        return false;
    }
    QString path = file.trimmed();
    if (path.isEmpty() && !element->has_record(CYBERIADA_ARCH_RECORD_RUN)) return true;
    const ArchLayout before(document(), metrics);
    return change("run", [&]() {
        if (path.isEmpty()) element->remove_record(CYBERIADA_ARCH_RECORD_RUN);
        else element->set_record(CYBERIADA_ARCH_RECORD_RUN, toStd(path));
        growToTexts(before, element);
        return true;
    }, error);
}

bool ArchEditor::referencePath(const QString& file, QString* path, QString* error) const
{
    *path = file;
    QString own = model->documentPath();
    if (QFileInfo(file).isAbsolute()) {
        if (own.isEmpty()) {
            *error = "save the architecture first: the reference is relative to its file";
            return false;
        }
        *path = QFileInfo(own).absoluteDir().relativeFilePath(file);
    }
    if (own.isEmpty()) return true;
    QFileInfo target(QFileInfo(own).absoluteDir().absoluteFilePath(*path));
    if (QDir::cleanPath(target.absoluteFilePath()) == QDir::cleanPath(QFileInfo(own).absoluteFilePath()) ||
        (target.exists() && target.canonicalFilePath() == QFileInfo(own).canonicalFilePath())) {
        *error = "an architecture is not a part of itself";
        return false;
    }
    return true;
}

bool ArchEditor::setArchitecture(const QString& id, const QString& file, QString* error)
{
    if (!editable(error)) return false;
    *error = ownedProblem(id);
    if (!error->isEmpty()) return false;
    Cyberiada::ArchElement* element = archElement(id, error);
    if (!element) return false;
    const ElementDefinition* definition = ElementLibrary::instance().definition(str(element->get_element_type()));
    if (definition && definition->kind == KIND_VIRTUAL) {
        *error = "'" + id + "' is a part of the drawing: it has no architecture";
        return false;
    }
    QString path = file.trimmed();
    if (path.isEmpty() && !element->has_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE)) return true;
    if (!path.isEmpty() && !referencePath(path, &path, error)) return false;
    return change("architecture", [&]() {
        if (path.isEmpty()) element->remove_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE);
        else element->set_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE, toStd(path));
        return true;
    }, error);
}

bool ArchEditor::setMark(const QString& name, const QString& value, QString* error)
{
    if (!editable(error)) return false;
    QString text = value.trimmed();
    if (!text.isEmpty()) {
        if (name == CYBERIADA_ARCH_RECORD_LEVEL) {
            if (!formalName(text)) {
                *error = "the kind of a level is a formal name";
                return false;
            }
            for (const Cyberiada::Element* child : architecture()->get_children()) {
                if (child->get_type() != Cyberiada::elementLevel) continue;
                *error = "the diagram has the level band '" + str(child->get_name()) +
                    "': the bands or one level of the whole diagram";
                return false;
            }
        } else {
            double seconds = 0;
            QString normalized;
            if (!quantity(text, UNIT_TIME, &seconds, &normalized) || seconds <= 0) {
                *error = "'" + text + "' is not a time (10 ms)";
                return false;
            }
            text = normalized;
        }
    }
    if (str(document()->meta().get_string(toStd(name))) == text) return true;
    return change("level", [&]() {
        if (text.isEmpty()) document()->meta().remove_string(toStd(name));
        else document()->meta().set_string(toStd(name), toStd(text));
        document()->update_metainfo_element();
        return true;
    }, error);
}

bool ArchEditor::setImplements(const QString& file, QString* error)
{
    if (!editable(error)) return false;
    if (archSchemeOf(document()) == ArchScheme::Block) {
        *error = "a block diagram implements nothing (ARCH-17)";
        return false;
    }
    QString path = file.trimmed();
    const QString own = model->documentPath();
    if (!path.isEmpty() && QFileInfo(path).isAbsolute()) {
        if (own.isEmpty()) {
            *error = "save the circuit first: the block diagram is relative to its file";
            return false;
        }
        path = QFileInfo(own).absoluteDir().relativeFilePath(path);
    }
    if (!path.isEmpty() && !own.isEmpty() &&
        QDir::cleanPath(QFileInfo(own).absoluteDir().absoluteFilePath(path)) == QDir::cleanPath(QFileInfo(own).absoluteFilePath())) {
        *error = "a circuit does not implement itself";
        return false;
    }
    if (str(document()->meta().get_string(ARCH_META_IMPLEMENTS)) == path) return true;
    return change("implements", [&]() {
        if (path.isEmpty()) document()->meta().remove_string(ARCH_META_IMPLEMENTS);
        else document()->meta().set_string(ARCH_META_IMPLEMENTS, toStd(path));
        document()->update_metainfo_element();
        return true;
    }, error);
}

bool ArchEditor::setType(const QString& id, const QString& type, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::ArchElement* e = archElement(id, error);
    if (!e) return false;
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    if (!definition || !definition->readable) {
        *error = "the type " + type + " is not in the element library";
        return false;
    }
    if (str(e->get_element_type()) == type) return true;
    QStringList loose;
    for (const Cyberiada::Port* port : static_cast<const Cyberiada::ArchElement*>(e)->get_ports()) {
        const QString name = str(port->get_name());
        if (definition->port(name)) continue;
        if (!connectionsAt(str(port->get_id())).isEmpty()) {
            *error = name + " is not of " + type;
            return false;
        }
        loose << str(port->get_id());
    }
    return change("type", [&]() {
        e->set_record(CYBERIADA_ARCH_RECORD_TYPE, toStd(type));
        for (const QString& port : loose) e->remove_element(toStd(port));
        return true;
    }, error);
}

bool ArchEditor::setRecords(const QString& id, const NamedValues& records, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::ArchElement* e = archElement(id, error);
    if (!e) return false;
    const ArchLayout before(document(), metrics);
    return change("records", [&]() {
        for (const QPair<QString, QString>& record : records) {
            if (record.first != CYBERIADA_ARCH_RECORD_TYPE) e->set_record(toStd(record.first), toStd(record.second));
        }
        // the title, the run chip, the timers drawn in it
        growToTexts(before, e);
        return true;
    }, error);
}

bool ArchEditor::removeRecords(const QString& id, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::ArchElement* e = archElement(id, error);
    if (!e) return false;
    QStringList names;
    for (const Cyberiada::Record& record : e->get_records()) {
        if (record.name != CYBERIADA_ARCH_RECORD_TYPE) names << str(record.name);
    }
    if (names.isEmpty()) return true;
    return change("records", [&]() {
        for (const QString& name : names) e->remove_record(toStd(name));
        return true;
    }, error);
}

QString ArchEditor::ownedProblem(const QString& id) const
{
    const Cyberiada::Document* doc = document();
    if (!doc || archSchemeOf(doc) != ArchScheme::Circuit) return QString();
    const QString implements = str(doc->meta().get_string(ARCH_META_IMPLEMENTS));
    if (implements.isEmpty()) return QString();
    QString element = id;
    const Cyberiada::Element* found = find(id);
    // <board>.<part>: a part id has no dot
    if (!found && id.contains(PORT_SEPARATOR)) {
        element = id.left(id.lastIndexOf(PORT_SEPARATOR));
        found = find(element);
    }
    if (!found || found->get_type() != Cyberiada::elementArchElement) return QString();
    const QString type = str(static_cast<const Cyberiada::ArchElement*>(found)->get_element_type());
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    if (definition && definition->circuit()) return QString();
    const ArchImplemented implemented = ArchReferences::instance().implemented(model->documentPath(), implements);
    if (!implemented.element(element)) return QString();
    return "'" + element + "' is drawn from the block diagram " + QFileInfo(implemented.file).fileName() +
        ": change it there (EDIT-ARCH-39)";
}

bool ArchEditor::move(const QString& id, const QPointF& center, const QSizeF* size, QString* error, double grid)
{
    if (!editable(error)) return false;
    Cyberiada::Element* element = find(id);
    if (!element) {
        *error = "no element '" + id + "'";
        return false;
    }
    if (size && (size->width() <= 0 || size->height() <= 0)) {
        *error = "the size must be positive";
        return false;
    }
    ArchLayout layout(document(), metrics);
    switch (element->get_type()) {
    case Cyberiada::elementArchElement: {
        Cyberiada::ArchElement* e = static_cast<Cyberiada::ArchElement*>(element);
        return change("move", [&]() {
            storeDrawn(layout, e);
            const Cyberiada::Rect& r = e->get_geometry_rect();
            const QSizeF to = size ? layout.fit(id, *size) : QSizeF(r.width, r.height);
            if (size) resizePorts(layout, e, to);
            e->update_geometry(rectOf(center, to));
            if (grid > 0) keepOnGrid(layout, id, grid);
            return true;
        }, error);
    }
    case Cyberiada::elementLevel: {
        Cyberiada::Level* level = static_cast<Cyberiada::Level*>(element);
        const ArchElementPlace* place = layout.element(id);
        QSizeF to = size ? *size : (place ? place->size : QSizeF());
        return change("move", [&]() {
            level->update_geometry(rectOf(center, to));
            if (grid > 0) keepOnGrid(layout, id, grid);
            return true;
        }, error);
    }
    case Cyberiada::elementJunction: {
        if (size) {
            *error = "a junction has no size";
            return false;
        }
        Cyberiada::Junction* junction = static_cast<Cyberiada::Junction*>(element);
        return change("move", [&]() {
            junction->update_geometry(Cyberiada::Point(center.x(), center.y()));
            return true;
        }, error);
    }
    case Cyberiada::elementComment: {
        Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(element);
        const ArchCommentPlace* place = layout.comment(id);
        const Cyberiada::Rect& r = comment->get_geometry_rect();
        QSizeF to = size ? *size : (comment->has_geometry() ? QSizeF(r.width, r.height)
                                                             : (place ? place->fileSize : QSizeF()));
        return change("move", [&]() {
            comment->update_geometry(rectOf(center, to));
            if (grid > 0) keepOnGrid(layout, id, grid);
            return true;
        }, error);
    }
    case Cyberiada::elementPort:
        *error = "a port is moved by move-port";
        return false;
    case Cyberiada::elementConnection:
        *error = "a wire follows its ends";
        return false;
    default:
        *error = "'" + id + "' is not moved";
        return false;
    }
}

bool ArchEditor::movePort(const QString& id, const QString& name, const QPointF& pos, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::ArchElement* element = archElement(id, error);
    if (!element) return false;
    ArchLayout layout(document(), metrics);
    const ArchElementPlace* place = layout.element(id);
    if (!place || !layout.port(id, name)) {
        *error = "'" + id + "' has no port '" + name + "'";
        return false;
    }
    if (place->symbolOnly()) {
        *error = "the port of a symbol stays on it";
        return false;
    }
    QPointF border = ArchLayout::nearestBorder(pos, place->size);
    return change("move port", [&]() {
        storeDrawn(layout, element, true);
        storedPort(element, name)->update_geometry(Cyberiada::Point(border.x(), border.y()));
        return true;
    }, error);
}

void ArchEditor::growBand(const ArchLayout& before, Cyberiada::Element* child) const
{
    if (child->get_parent()->get_type() != Cyberiada::elementLevel) return;
    Cyberiada::Level* level = static_cast<Cyberiada::Level*>(child->get_parent());
    const QString id = str(level->get_id());
    const ArchElementPlace* band = before.element(id);
    const ArchLayout resized(document(), metrics);
    const QRectF room = resized.levelRoom(id, band->size);
    if (room.size() == band->size) return;
    const QPointF offset = room.center();
    holdContent(before, level, offset, str(child->get_id()));
    const bool note = child->get_type() == Cyberiada::elementComment;
    Cyberiada::Rect r = note ? static_cast<Cyberiada::Comment*>(child)->get_geometry_rect()
                             : static_cast<Cyberiada::ArchElement*>(child)->get_geometry_rect();
    r.x -= offset.x();
    r.y -= offset.y();
    if (note) static_cast<Cyberiada::Comment*>(child)->update_geometry(r);
    else static_cast<Cyberiada::ArchElement*>(child)->update_geometry(r);
    level->update_geometry(rectOf(band->center + offset, room.size()));
}

bool ArchEditor::resize(const QString& id, const QRectF& rect, QString* error)
{
    if (!editable(error)) return false;
    ArchLayout layout(document(), metrics);
    const ArchElementPlace* place = layout.element(id);
    const ArchCommentPlace* note = layout.comment(id);
    if (!place && !note) {
        *error = "'" + id + "' is not resized";
        return false;
    }
    if (place && place->symbolOnly()) {
        *error = "the symbol '" + id + "' has one size";
        return false;
    }
    const QRectF from = place ? centred(place->center, place->size) : note->rect();
    const QRectF to(rect.topLeft(), layout.fit(id, rect.size()));
    if (to == from) return true;
    return change("resize", [&]() {
        resizeTo(layout, find(id), from, to);
        return true;
    }, error);
}

void ArchEditor::resizeTo(const ArchLayout& before, Cyberiada::Element* element, const QRectF& from,
                          const QRectF& to) const
{
    const QString id = str(element->get_id());
    const ArchElementPlace* place = before.element(id);
    const ArchCommentPlace* note = before.comment(id);
    auto apply = [&]() {
        if (note) {
            static_cast<Cyberiada::Comment*>(element)->update_geometry(rectOf(to.center(), to.size()));
        } else if (element->get_type() == Cyberiada::elementLevel) {
            Cyberiada::Level* level = static_cast<Cyberiada::Level*>(element);
            holdContent(before, level, to.center() - from.center());
            level->update_geometry(rectOf(to.center(), to.size()));
        } else {
            Cyberiada::ArchElement* block = static_cast<Cyberiada::ArchElement*>(element);
            storeDrawn(before, block);
            resizePorts(before, block, to.size());
            block->update_geometry(rectOf(to.center(), to.size()));
        }
        growBand(before, element);
    };
    apply();
    // a neighbour drawn larger than its stored rect would push it
    const ArchLayout resized(document(), metrics);
    const QPointF parent = place ? place->scene - place->center : note->scene - note->center;
    if (QLineF(resized.sceneRect(id).center(), to.center() + parent).length() > EDIT_EPSILON) {
        storePlaces(before, id);
        apply();
    }
    if (element->get_type() == Cyberiada::elementArchElement) {
        keepBends(before, static_cast<Cyberiada::ArchElement*>(element));
    }
}

void ArchEditor::growToTexts(const ArchLayout& before, Cyberiada::ArchElement* board) const
{
    const QString id = str(board->get_id());
    const ArchElementPlace* place = before.element(id);
    if (!place) return;
    QSizeF least = ArchLayout(document(), metrics).fit(id, place->size);
    if (least == place->size) return;
    // whole units: the widths of the texts differ a little between the systems
    if (least.width() > place->size.width()) least.setWidth(std::ceil(least.width()));
    if (least.height() > place->size.height()) least.setHeight(std::ceil(least.height()));
    const QRectF from = centred(place->center, place->size);
    resizeTo(before, board, from, QRectF(from.topLeft(), least));
}

bool ArchEditor::bakeGeometry(QString* error)
{
    if (!editable(error)) return false;
    return change("bake geometry", [&]() {
        // fit every block to its texts and store the drawn geometry (sizes and ports);
        // comments are left as authored, they reflow to their body on display
        ArchLayout layout(document(), metrics, true);
        storePlaces(layout, QString(), false);
        return true;
    }, error);
}

bool ArchEditor::drop(const QString& id, const QPointF& point, QString* error, double grid)
{
    if (!editable(error)) return false;
    Cyberiada::Element* element = find(id);
    if (!element) {
        *error = "no element '" + id + "'";
        return false;
    }
    Cyberiada::ElementType type = element->get_type();
    if (type != Cyberiada::elementArchElement && type != Cyberiada::elementJunction &&
        type != Cyberiada::elementComment) {
        // a level is the root's; the rest is refused by move
        return move(id, point, nullptr, error, grid);
    }
    ArchLayout layout(document(), metrics);
    QPointF origin;
    Cyberiada::ElementCollection* parent = parentAt(layout, point, &origin);
    if (parent == element->get_parent()) return move(id, point - origin, nullptr, error, grid);
    return change("move", [&]() {
        if (type == Cyberiada::elementArchElement) storeDrawn(layout, static_cast<Cyberiada::ArchElement*>(element));
        QList<SubjectRef> subjects = captureSubjects();
        reparent(element, parent, point - origin);
        if (grid > 0 && type != Cyberiada::elementJunction) keepOnGrid(layout, id, grid);
        rebindSubjects(subjects);
        return true;
    }, error);
}

bool ArchEditor::moveSegment(const QString& wire, int segment, const QPointF& offset, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Element* element = find(wire);
    if (!element || element->get_type() != Cyberiada::elementConnection) {
        *error = "no wire '" + wire + "'";
        return false;
    }
    ArchLayout layout(document(), metrics);
    const ArchWirePlace* place = layout.wire(wire);
    if (!place) {
        *error = "the wire '" + wire + "' is not drawn";
        return false;
    }
    if (segment < 0 || segment + 1 >= place->route.size()) {
        *error = "the wire '" + wire + "' has no such segment";
        return false;
    }
    const QPolygonF route = layout.movedSegment(wire, segment, offset);
    if (route == ArchRouter::simplified(place->route)) return true;
    const QPolygonF via = route.mid(1, route.size() - 2);
    Cyberiada::Connection* connection = static_cast<Cyberiada::Connection*>(element);
    return change("move segment", [&]() {
        pinPort(layout, str(connection->source_element_id()));
        pinPort(layout, str(connection->target_element_id()));
        connection->update(relativePolyline(via, route.first()));
        connection->update(Cyberiada::Point(0, 0), Cyberiada::Point(0, 0));
        return true;
    }, error);
}

bool ArchEditor::resolve(const ArchLayout& layout, const ArchWireEnd& end, End* resolved, QString* error,
                         const QString& without) const
{
    if (end.atPoint) {
        if (layout.scheme() == ArchScheme::Block) {
            *error = NO_JUNCTIONS;
            return false;
        }
        QPointF on;
        if (wireAt(layout, end.point, &on).isEmpty()) {
            *error = QString("no wire at %1,%2").arg(end.point.x()).arg(end.point.y());
            return false;
        }
        resolved->kind = KIND_JUNCTION;
        resolved->point = on;
        return true;
    }
    if (!end.junction.isEmpty()) {
        Cyberiada::Element* junction = find(end.junction);
        if (!junction || junction->get_type() != Cyberiada::elementJunction) {
            *error = "no junction '" + end.junction + "' (a port is <id>.<port>)";
            return false;
        }
        resolved->id = end.junction;
        resolved->kind = KIND_JUNCTION;
        resolved->point = layout.junction(end.junction);
        return true;
    }
    Cyberiada::ArchElement* element = archElement(end.element, error);
    if (!element) return false;
    const ArchElementPlace* place = layout.element(end.element);
    const ArchPortPlace* port = layout.port(end.element, end.port);
    if (!place || !port) {
        *error = "'" + end.element + "' has no port '" + end.port + "'";
        return false;
    }
    resolved->id = portId(end.element, end.port);
    resolved->element = element;
    resolved->port = end.port;
    resolved->kind = port->known ? port->definition.kind : QString();
    resolved->voltage = port->definition.voltage;
    if (resolved->kind == KIND_ANY) {
        ArchNets nets(document(), layout, without);
        resolved->kind = nets.kind(nets.portNet(end.element, end.port), &resolved->voltage);
    }
    if (resolved->kind == PORT_KIND_POWER && element->has_record(VOLTAGE_PARAMETER)) {
        resolved->voltage = str(element->get_record(VOLTAGE_PARAMETER));
    }
    resolved->point = place->scene + port->pos;
    return true;
}

bool ArchEditor::joinable(const End& a, const End& b, QString* error, const QString& without) const
{
    if (!a.id.isEmpty() && a.id == b.id) {
        *error = "a wire joins two different ends";
        return false;
    }
    if (!wirable(a.kind, b.kind, a.voltage, b.voltage)) {
        *error = "a port of " + a.kind + " is not wired to one of " + b.kind + " (ARCH-10)";
        return false;
    }
    if (a.id.isEmpty() || b.id.isEmpty()) return true;
    for (Cyberiada::Connection* c : connectionsAt(a.id)) {
        if (str(c->get_id()) == without) continue;
        QString other = str(c->source_element_id()) == a.id ? str(c->target_element_id())
                                                             : str(c->source_element_id());
        if (other == b.id) {
            *error = "'" + a.id + "' and '" + b.id + "' are wired already";
            return false;
        }
    }
    return true;
}

Cyberiada::Element* ArchEditor::endElement(const ArchWireEnd& end, const End& resolved) const
{
    if (end.atPoint) {
        // the layout of the document as changed so far: a first split moved the wires
        ArchLayout now(document(), metrics);
        QPointF on;
        QString wire = wireAt(now, end.point, &on);
        return wire.isEmpty() ? nullptr : splitWire(now, wire, on);
    }
    if (resolved.element) return storedPort(resolved.element, resolved.port);
    return find(resolved.id);
}

bool ArchEditor::rewire(const QString& wire, bool source, const ArchWireEnd& end, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Element* element = find(wire);
    if (!element || element->get_type() != Cyberiada::elementConnection) {
        *error = "no wire '" + wire + "'";
        return false;
    }
    Cyberiada::Connection* connection = static_cast<Cyberiada::Connection*>(element);
    ArchLayout layout(document(), metrics);
    if (end.atPoint && wireAt(layout, end.point) == wire) {
        *error = "a wire does not end on itself";
        return false;
    }
    const QString left = str(source ? connection->source_element_id() : connection->target_element_id());
    const QString kept = str(source ? connection->target_element_id() : connection->source_element_id());
    ArchWireEnd other;
    if (!layout.portOf(kept, &other.element, &other.port)) other.junction = kept;
    End moved, stays;
    if (!resolve(layout, end, &moved, error, wire) || !resolve(layout, other, &stays, error, wire)) return false;
    if (moved.id == left) return true;
    if (!joinable(moved, stays, error, wire)) return false;
    return change("move wire end", [&]() {
        QList<SubjectRef> subjects = captureSubjects();
        Cyberiada::Element* to = endElement(end, moved);
        if (!to) return false;
        if (source) connection->update(to->get_id(), toStd(kept));
        else connection->update(toStd(kept), to->get_id());
        // the bends and the place of the label were those of the old route
        connection->clean_geometry();
        dropLoosePorts(QStringList() << left, subjects);
        rebindSubjects(subjects);
        return true;
    }, error);
}

bool ArchEditor::routeAgain(const QStringList& wires, QString* error)
{
    if (!editable(error)) return false;
    QList<Cyberiada::Connection*> connections;
    for (const QString& wire : wires) {
        Cyberiada::Element* element = find(wire);
        if (!element || element->get_type() != Cyberiada::elementConnection) {
            *error = "no wire '" + wire + "'";
            return false;
        }
        connections << static_cast<Cyberiada::Connection*>(element);
        if (!connections.last()->has_polyline()) {
            *error = "the wire '" + wire + "' has no stored bends";
            return false;
        }
    }
    return change("route again", [&]() {
        for (Cyberiada::Connection* connection : connections) connection->clean_geometry();
        return true;
    }, error);
}

bool ArchEditor::newWire(const ArchWireEnd& from, const ArchWireEnd& to, const QPolygonF& via, QString* error)
{
    if (!editable(error)) return false;
    ArchLayout layout(document(), metrics);
    End a, b;
    if (!resolve(layout, from, &a, error) || !resolve(layout, to, &b, error)) return false;
    if (from.atPoint && to.atPoint && QLineF(a.point, b.point).length() < EDIT_EPSILON) {
        *error = "a wire joins two different ends";
        return false;
    }
    if (!joinable(a, b, error)) return false;
    for (int i = 0; i + 1 < via.size(); i++) {
        if (qAbs(via[i].x() - via[i + 1].x()) > EDIT_EPSILON && qAbs(via[i].y() - via[i + 1].y()) > EDIT_EPSILON) {
            *error = "the via points make a slanted segment";
            return false;
        }
    }
    return change("new wire", [&]() {
        Cyberiada::Element* source = endElement(from, a);
        Cyberiada::Element* target = endElement(to, b);
        if (!source || !target) return false;
        Cyberiada::Point end;
        if (!via.isEmpty()) {
            end = Cyberiada::Point(0, 0);
            pinPort(layout, str(source->get_id()));
            pinPort(layout, str(target->get_id()));
        }
        document()->new_connection(architecture(), source, target, relativePolyline(via, a.point), end, end);
        return true;
    }, error);
}

static QPointF nearestCrossing(const QPointF& p, double grid)
{
    return QPointF(qRound(p.x() / grid), qRound(p.y() / grid)) * grid;
}

QPointF ArchEditor::onGrid(const ArchElementPlace& place, const QPointF& center, double grid)
{
    QPointF at = place.symbolOnly() && !place.ports.isEmpty()
        ? place.ports.first().pos : QPointF(-place.size.width() / 2, -place.size.height() / 2);
    return nearestCrossing(center + at, grid) - at;
}

bool ArchEditor::newComment(const QPointF& at, const QString& body, QString* error, QString* created, double grid)
{
    if (!editable(error)) return false;
    ArchLayout layout(document(), metrics);
    QPointF origin;
    Cyberiada::ElementCollection* parent = parentAt(layout, at, &origin);
    QString made;
    bool ok = change("new comment", [&]() {
        const QPointF half(ARCH_COMMENT_WIDTH / 2.0, ARCH_COMMENT_HEIGHT / 2.0);
        QPointF center = (grid > 0 ? nearestCrossing(at - half, grid) + half : at) - origin;
        Cyberiada::Comment* comment = document()->new_comment(parent, toStd(body),
            Cyberiada::Rect(center.x(), center.y(), ARCH_COMMENT_WIDTH, ARCH_COMMENT_HEIGHT));
        made = str(comment->get_id());
        if (grid > 0) keepOnGrid(layout, made, grid);
        return true;
    }, error);
    if (ok && created) *created = made;
    return ok;
}

bool ArchEditor::newJunction(const QPointF& at, QString* error, QString* created)
{
    if (!editable(error)) return false;
    ArchLayout layout(document(), metrics);
    if (layout.scheme() == ArchScheme::Block) {
        *error = NO_JUNCTIONS;
        return false;
    }
    QPointF on;
    QString wire = wireAt(layout, at, &on);
    if (wire.isEmpty()) {
        *error = QString("no wire at %1,%2").arg(at.x()).arg(at.y());
        return false;
    }
    QString made;
    bool ok = change("new junction", [&]() {
        Cyberiada::Junction* junction = splitWire(layout, wire, on);
        if (junction) made = str(junction->get_id());
        return junction != nullptr;
    }, error);
    if (ok && created) *created = made;
    return ok;
}

bool ArchEditor::newLevel(const QString& kind, const QString& time, double top, double height, const QString& name,
                          QString* error, QString* created)
{
    if (!editable(error)) return false;
    if (kind.isEmpty()) {
        *error = "a level needs its kind";
        return false;
    }
    QString mark = str(document()->meta().get_string(CYBERIADA_ARCH_RECORD_LEVEL));
    if (!mark.isEmpty()) {
        *error = "the whole diagram is of the level '" + mark + "' (its metainformation): it takes no bands";
        return false;
    }
    if (height <= 0) {
        *error = "the height must be positive";
        return false;
    }
    double seconds = 0;
    QString timeText;
    if (!quantity(time, UNIT_TIME, &seconds, &timeText) || seconds <= 0) {
        *error = "'" + time + "' is not a time (10 ms)";
        return false;
    }
    ArchLayout layout(document(), metrics);
    QRectF drawn;
    for (const ArchElementPlace& place : layout.elements()) {
        QRectF r = centred(place.scene, place.size);
        if (place.element->get_type() == Cyberiada::elementLevel) {
            if (r.top() < top + height && top < r.bottom()) {
                *error = "the band overlaps the level '" + str(place.element->get_name()) + "'";
                return false;
            }
        }
        drawn |= r;
    }
    double margin = 2 * ArchRouter::clearance();
    double left = drawn.isNull() ? 0 : drawn.left() - margin;
    double width = qMax(LEVEL_MIN_WIDTH, drawn.isNull() ? 0 : drawn.width() + 2 * margin);
    QRectF band(left, top, width, height);
    auto inside = [&](const QPointF& p) { return p.y() >= band.top() && p.y() <= band.bottom(); };
    // the root content whose centre the band holds: the scene centres and the drawn rects
    struct Moved {
        QString id;
        QPointF scene;
        QRectF drawn;
    };
    QList<Moved> moved;
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() == Cyberiada::elementArchElement &&
            place.element->get_parent() == architecture() && inside(place.scene)) {
            QRectF r = centred(place.scene, place.size);
            QRectF text = metrics.outside ? metrics.outside(place) : QRectF();
            if (!text.isNull()) r |= text.translated(place.scene);
            moved.append(Moved{ str(place.element->get_id()), place.scene, r });
        }
    }
    for (const QString& j : layout.junctionIds()) {
        Cyberiada::Element* junction = find(j);
        if (junction && junction->get_parent() == architecture() && inside(layout.junction(j))) {
            moved.append(Moved{ j, layout.junction(j), QRectF(layout.junction(j), QSizeF()) });
        }
    }
    for (const Cyberiada::Comment* comment : architecture()->get_comments()) {
        const ArchCommentPlace* place = layout.comment(str(comment->get_id()));
        if (comment->get_type() == Cyberiada::elementComment && place && inside(place->scene)) {
            moved.append(Moved{ str(comment->get_id()), place->scene,
                                place->rect().translated(place->scene - place->center) });
        }
    }
    QString made;
    bool ok = change("new level", [&]() {
        QList<SubjectRef> subjects = captureSubjects();
        Cyberiada::Level* level = document()->new_level(architecture(), toStd(name.isEmpty() ? kind : name),
                                                        toStd(kind), rectOf(band.center(), band.size()));
        level->set_record(CYBERIADA_ARCH_RECORD_TIME, toStd(timeText));
        made = str(level->get_id());
        // the band grown to hold its content under its title: the layout keeps it then
        ArchLayout banded(document(), metrics);
        const ArchElementPlace* place = banded.element(str(level->get_id()));
        QSizeF title = place && metrics.levelTitle ? metrics.levelTitle(*place) : QSizeF();
        QRectF holds = band;
        const double room = ArchRouter::clearance();
        for (const Moved& item : moved) {
            holds |= item.drawn.adjusted(-room, -room - title.height(), room, room);
        }
        level->update_geometry(rectOf(holds.center(), holds.size()));
        for (const Moved& item : moved) {
            if (Cyberiada::Element* e = find(item.id)) reparent(e, level, item.scene - holds.center());
        }
        rebindSubjects(subjects);
        return true;
    }, error);
    if (ok && created) *created = made;
    return ok;
}

bool ArchEditor::remove(const QString& id, QString* error)
{
    if (!editable(error)) return false;
    if (!find(id)) {
        *error = ownedProblem(id);
        if (!error->isEmpty()) return false;
    }
    QString board, part;
    if (partOf(id, &board, &part)) {
        Cyberiada::ArchElement* owner = archElement(board, error);
        return change("delete", [&]() {
            BoardPart::remove(owner, part);
            return true;
        }, error);
    }
    Cyberiada::Element* element = find(id);
    if (!element) {
        *error = "no element '" + id + "'";
        return false;
    }
    ArchLayout layout(document(), metrics);
    switch (element->get_type()) {
    case Cyberiada::elementArchElement: {
        Cyberiada::ArchElement* e = static_cast<Cyberiada::ArchElement*>(element);
        return change("delete", [&]() {
            QList<SubjectRef> subjects = captureSubjects();
            QStringList others;
            for (Cyberiada::Port* port : e->get_ports()) {
                QString end = str(port->get_id());
                for (Cyberiada::Connection* c : connectionsAt(end)) {
                    others << str(c->source_element_id()) << str(c->target_element_id());
                    architecture()->remove_element(c->get_id());
                }
            }
            static_cast<Cyberiada::ElementCollection*>(e->get_parent())->remove_element(toStd(id));
            dropLoosePorts(others, subjects);
            rebindSubjects(subjects);
            return true;
        }, error);
    }
    case Cyberiada::elementConnection: {
        Cyberiada::Connection* c = static_cast<Cyberiada::Connection*>(element);
        return change("delete", [&]() {
            QList<SubjectRef> subjects = captureSubjects();
            QStringList ends = { str(c->source_element_id()), str(c->target_element_id()) };
            architecture()->remove_element(toStd(id));
            dropLoosePorts(ends, subjects);
            rebindSubjects(subjects);
            return true;
        }, error);
    }
    case Cyberiada::elementJunction: {
        QList<Cyberiada::Connection*> wires = connectionsAt(id);
        return change("delete", [&]() {
            QList<SubjectRef> subjects = captureSubjects();
            QStringList others;
            if (wires.size() == JOINED_WIRES) {
                // joined into one: the first keeps its id and runs on along the second
                Cyberiada::Connection* first = wires[0];
                Cyberiada::Connection* second = wires[1];
                const ArchWirePlace* a = layout.wire(str(first->get_id()));
                const ArchWirePlace* b = layout.wire(str(second->get_id()));
                bool firstFrom = str(first->source_element_id()) != id;
                bool secondTo = str(second->target_element_id()) != id;
                QString start = firstFrom ? str(first->source_element_id()) : str(first->target_element_id());
                QString end = secondTo ? str(second->target_element_id()) : str(second->source_element_id());
                bool stored = first->has_polyline() || second->has_polyline();
                QPolygonF route;
                if (a && b) {
                    QPolygonF ra = a->route, rb = b->route;
                    if (!firstFrom) std::reverse(ra.begin(), ra.end());
                    if (!secondTo) std::reverse(rb.begin(), rb.end());
                    route = ra + rb.mid(1);
                }
                first->update(toStd(start), toStd(end));
                Cyberiada::Polyline polyline;
                Cyberiada::Point ends;
                if (stored && route.size() > 2) {
                    polyline = relativePolyline(route.mid(1, route.size() - 2), route.first());
                    ends = Cyberiada::Point(0, 0);
                    pinPort(layout, start);
                    pinPort(layout, end);
                }
                first->update(polyline);
                first->update(ends, ends);
                architecture()->remove_element(second->get_id());
            } else {
                for (Cyberiada::Connection* c : wires) {
                    others << str(c->source_element_id()) << str(c->target_element_id());
                    architecture()->remove_element(c->get_id());
                }
            }
            static_cast<Cyberiada::ElementCollection*>(element->get_parent())->remove_element(toStd(id));
            dropLoosePorts(others, subjects);
            rebindSubjects(subjects);
            return true;
        }, error);
    }
    case Cyberiada::elementLevel: {
        // the content kept: at the root, where it is drawn
        QList<QPair<QString, QPointF>> moved;
        for (const Cyberiada::Element* child : static_cast<Cyberiada::Level*>(element)->get_children()) {
            QString child_id = str(child->get_id());
            if (const ArchElementPlace* place = layout.element(child_id)) {
                moved.append(qMakePair(child_id, place->scene));
            } else if (const ArchCommentPlace* note = layout.comment(child_id)) {
                moved.append(qMakePair(child_id, note->scene));
            } else if (child->get_type() == Cyberiada::elementJunction) {
                moved.append(qMakePair(child_id, layout.junction(child_id)));
            }
        }
        return change("delete", [&]() {
            QList<SubjectRef> subjects = captureSubjects();
            for (const QPair<QString, QPointF>& item : moved) {
                if (Cyberiada::Element* e = find(item.first)) reparent(e, architecture(), item.second);
            }
            architecture()->remove_element(toStd(id));
            rebindSubjects(subjects);
            return true;
        }, error);
    }
    case Cyberiada::elementComment:
        return change("delete", [&]() {
            static_cast<Cyberiada::ElementCollection*>(element->get_parent())->remove_element(toStd(id));
            return true;
        }, error);
    case Cyberiada::elementFormalComment:
        *error = "the metainformation is not deleted";
        return false;
    case Cyberiada::elementPort:
        *error = "a port goes with its element and its wires";
        return false;
    default:
        *error = "'" + id + "' is not deleted";
        return false;
    }
}

bool ArchEditor::joinWires(const QString& junction, QString* error, QString* joined)
{
    if (!editable(error)) return false;
    const Cyberiada::Element* element = find(junction);
    if (!element || element->get_type() != Cyberiada::elementJunction) {
        *error = "no junction '" + junction + "'";
        return false;
    }
    const QList<Cyberiada::Connection*> wires = connectionsAt(junction);
    if (wires.size() != JOINED_WIRES) {
        *error = QString("only a junction of two wires is joined into one, '%1' has %2").arg(junction).arg(wires.size());
        return false;
    }
    auto other = [&junction](const Cyberiada::Connection* wire) {
        const QString source = str(wire->source_element_id());
        return source == junction ? str(wire->target_element_id()) : source;
    };
    if (other(wires[0]) == other(wires[1])) {
        *error = "the two wires of '" + junction + "' go to the same end";
        return false;
    }
    // remove() keeps the first one
    const QString first = str(wires[0]->get_id());
    if (!remove(junction, error)) return false;
    if (joined) *joined = first;
    return true;
}
