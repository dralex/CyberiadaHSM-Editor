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
#include "arch_router.h"
#include "cyberiada_constants.h"
#include "execution_context.h"
#include "timing_log.h"

#include <algorithm>
#include <cfloat>

// the drawn sizes of what the file leaves out
static const double ELEMENT_WIDTH = 120;
static const double ELEMENT_HEIGHT = 80;
// a system: its ports on both sides of its level and its symbol
static const double SYSTEM_WIDTH = 220;
static const double SYSTEM_HEIGHT = 90;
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
// the names of the lone side ports make a block this much wider at most
static const double WIDTH_GROWTH = 1.5;
// the coordinates closer than this are the same
static const double PLACE_EPSILON = 0.01;


static const char* const CAPTION_SEPARATOR = " · ";
static const char* const USES_SEPARATOR = ", ";
static const char* const KIND_ANY = "any";
// what a net is, the first one found
static const char* const NET_KINDS[] = { "usb", "serial", PORT_KIND_GROUND, PORT_KIND_POWER, PORT_KIND_PIN };
// of a power symbol
static const char* const VOLTAGE_PARAMETER = "voltage";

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
    if (definition && definition->readable && definition->kind == "system") return QSizeF(SYSTEM_WIDTH, SYSTEM_HEIGHT);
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

QPointF ArchLayout::nearestBorder(const QPointF& point, const QSizeF& size, QString* side)
{
    QString found;
    QPointF p = borderPoint(point, size, &found);
    if (side) *side = found;
    return p;
}

bool ArchLayout::referencesChanged() const
{
    for (const ArchElementPlace& place : places) {
        if (!place.reference.current()) return true;
    }
    return false;
}

static QRectF centredRect(const QPointF& center, const QSizeF& size)
{
    return QRectF(center.x() - size.width() / 2, center.y() - size.height() / 2, size.width(), size.height());
}

bool ArchElementPlace::system() const
{
    return known && definition.kind == "system";
}

QString ArchElementPlace::caption() const
{
    QString id = QString::fromStdString(element->get_id());
    QString text = known || element->get_type() != Cyberiada::elementArchElement
        ? title : QString::fromStdString(static_cast<const Cyberiada::ArchElement*>(element)->get_element_type());
    return text.isEmpty() ? id : id + QString::fromUtf8(CAPTION_SEPARATOR) + text;
}

bool ArchElementPlace::board() const
{
    return known && definition.kind == "board";
}

bool ArchElementPlace::symbolOnly() const
{
    return known && definition.kind == "virtual" && (definition.id == "power" || definition.id == "ground");
}

static QString labelWith(const QString& label, const QStringList& uses)
{
    return uses.isEmpty() ? label : label + QString::fromUtf8(CAPTION_SEPARATOR) + uses.join(USES_SEPARATOR);
}

QString ArchPortPlace::label() const
{
    return labelWith(known ? definition.label() : name, uses);
}

// the ids of the ports of the board on the pin
static QStringList usesOf(const QList<BoardPart>& parts, const QString& pin)
{
    QStringList uses;
    for (const BoardPart& part : parts) {
        if (part.kind == BoardPart::Port && part.pin() == pin) uses << part.id;
    }
    return uses;
}

// a pin the programs know by its number
static bool numbered(const ElementDefinition& definition, const QString& pin)
{
    const ElementPort* port = definition.port(pin);
    return port && port->number >= 0;
}

QString ArchElementPlace::pinLabel(const QString& pin) const
{
    return labelWith(definition.portLabel(pin), usesOf(parts, pin));
}

QList<BoardPart> ArchElementPlace::timers() const
{
    QList<BoardPart> row;
    for (const BoardPart& part : parts) {
        const bool elsewhere = part.kind == BoardPart::Port ? numbered(definition, part.pin())
                                                            : BoardHardware::find(hardware, part.id) != nullptr;
        if (part.kind == BoardPart::Timer || !elsewhere) row << part;
    }
    return row;
}

bool ArchElementPlace::has(const QString& part) const
{
    return BoardPart::find(parts, part) || BoardHardware::find(hardware, part) ||
        (board() && numbered(definition, part));
}

ArchLayout::ArchLayout(const Cyberiada::Document* document, const ArchMetrics& textMetrics, bool fit, ArchView view):
    metrics(textMetrics), fitToText(fit)
{
    const Cyberiada::Architecture* architecture = document ? document->get_architecture() : nullptr;
    if (!architecture) return;
    // a full document carries exact sizes, so the texts fit into the stored rects and a font
    // change moves nothing; otherwise the rects are nominal and grow to the text as drawn
    if (document->meta().get_geometry() != Cyberiada::geometryDeclarationFull) fitToText = true;
    TimedStep step("layout");
    if (const Cyberiada::LocalDocument* local = dynamic_cast<const Cyberiada::LocalDocument*>(document)) {
        file = QString::fromStdString(local->get_file_path());
    }
    own = ExecutionContext::platformOf(document, file);
    placeCollection(architecture, -1);
    // a level before its content: the scene point is the sum down the parents
    for (int i = 0; i < places.size(); i++) {
        places[i].scene = (placeParent[i] < 0 ? QPointF() : places[placeParent[i]].scene) + places[i].center;
    }
    for (int i = 0; i < notes.size(); i++) {
        notes[i].scene = (noteParent[i] < 0 ? QPointF() : places[noteParent[i]].scene) + notes[i].center;
    }
    for (const QString& id : junctionOrder) {
        const QPair<int, QPointF>& anchor = junctionAnchors[id];
        junctions.insert(id, (anchor.first < 0 ? QPointF() : places[anchor.first].scene) + anchor.second);
    }
    orient(architecture);
    if (view == ArchView::Devices) placeDevices(document);
    placeWires(architecture);
}

void ArchLayout::orient(const Cyberiada::Architecture* architecture)
{
    const std::vector<const Cyberiada::Connection*> connections = architecture->get_connections();
    for (ArchElementPlace& place : places) {
        if (place.element->get_type() != Cyberiada::elementArchElement || !place.known || place.symbolOnly() ||
            place.definition.kind == "board" || place.ports.isEmpty()) {
            continue;
        }
        bool sided = true;
        for (const ArchPortPlace& port : place.ports) {
            if ((port.side != SIDE_LEFT && port.side != SIDE_RIGHT) || (port.port && port.port->has_geometry())) {
                sided = false;
            }
        }
        if (!sided) continue;
        // the lengths to the other ends as drawn and as mirrored
        double straight = 0, mirrored = 0;
        for (const ArchPortPlace& port : place.ports) {
            if (!port.port) continue;
            std::string id = port.port->get_id();
            for (const Cyberiada::Connection* connection : connections) {
                std::string other;
                if (connection->source_element_id() == id) other = connection->target_element_id();
                else if (connection->target_element_id() == id) other = connection->source_element_id();
                else continue;
                QPointF end;
                if (!endPoint(QString::fromStdString(other), &end)) continue;
                QPointF at = place.scene + port.pos, flipped = place.scene + QPointF(-port.pos.x(), port.pos.y());
                straight += qAbs(end.x() - at.x()) + qAbs(end.y() - at.y());
                mirrored += qAbs(end.x() - flipped.x()) + qAbs(end.y() - flipped.y());
            }
        }
        if (mirrored >= straight) continue;
        place.mirrored = true;
        for (ArchPortPlace& port : place.ports) {
            port.pos.setX(-port.pos.x());
            port.side = port.side == SIDE_LEFT ? SIDE_RIGHT : SIDE_LEFT;
        }
    }
}

QString ArchLayout::sideOf(const ArchElementPlace& place, const ElementPort& port) const
{
    for (const Cyberiada::Port* stored : static_cast<const Cyberiada::ArchElement*>(place.element)->get_ports()) {
        if (!stored->has_geometry() || QString::fromStdString(stored->get_name()) != port.name) continue;
        QString side;
        const Cyberiada::Point& p = stored->get_geometry_point();
        borderPoint(QPointF(p.x, p.y), place.fileSize, &side);
        return side;
    }
    return port.side;
}

QHash<QString, QStringList> ArchLayout::portSides(const ArchElementPlace& place) const
{
    QHash<QString, QStringList> sides;
    if (place.known) {
        for (const ElementPort& port : place.definition.ports) sides[sideOf(place, port)].append(port.name);
    }
    return sides;
}

double ArchLayout::columnsWidth(const ArchElementPlace& place, double* lone) const
{
    // a side of several ports takes a column of their names, a side of one its lead with the name
    const QHash<QString, QStringList> sides = portSides(place);
    double columns = 0;
    for (const char* side : { SIDE_LEFT, SIDE_RIGHT }) {
        const QStringList names = sides.value(side);
        double column = 0;
        for (const QString& name : names) {
            if (metrics.portWidth) column = qMax(column, metrics.portWidth(place.definition.portLabel(name)));
        }
        if (names.size() > 1) columns += column;
        else if (lone) *lone = qMax(*lone, column);
    }
    return columns;
}

double ArchLayout::namesWidth(const ArchElementPlace& place) const
{
    if (place.symbolOnly() || (place.known && place.definition.kind == "board")) return 0;
    double lone = 0;
    const double columns = columnsWidth(place, &lone);
    return lone > 0 ? columns + 2 * lone + metrics.symbolArea : 0;
}

QSizeF ArchLayout::fitted(const ArchElementPlace& place, const QSizeF& size) const
{
    if (place.element->get_type() != Cyberiada::elementArchElement || place.symbolOnly()) return size;
    if (place.known && place.definition.kind == "board") {
        if (!metrics.board) return size;
        QSizeF least = metrics.board(place);
        return QSizeF(qMax(size.width(), least.width()), qMax(size.height(), least.height()));
    }
    // a system is known by its title, a part by its id
    QString title = place.system() ? place.caption() : QString::fromStdString(place.element->get_id());
    double width = metrics.titleWidth ? metrics.titleWidth(title) : 0;
    if (metrics.linksWidth) width += metrics.linksWidth(place);
    const QHash<QString, QStringList> sides = portSides(place);
    const double columns = columnsWidth(place);
    const int rows = qMax(sides.value(SIDE_LEFT).size(), sides.value(SIDE_RIGHT).size());
    const int along = qMax(sides.value(SIDE_TOP).size(), sides.value(SIDE_BOTTOM).size());
    width = qMax(width, qMax(columns + metrics.symbolArea, (along + 1) * metrics.portRow));
    const double height = qMax(size.height(), metrics.titleBand +
                                                  qMax(metrics.symbolArea, (rows + 1) * metrics.portRow));
    width = qMax(width, size.width());
    // a compact block keeps its form: the names of its lone ports are left to the tooltip then
    const double names = namesWidth(place);
    if (height - metrics.titleBand >= metrics.nameRoom && names <= WIDTH_GROWTH * width) width = qMax(width, names);
    return QSizeF(width, height);
}

void ArchLayout::placeCollection(const Cyberiada::ElementCollection* collection, int parent)
{
    ElementLibrary& library = ElementLibrary::instance();
    QRectF placed;
    QList<int> drawn;
    QList<int> children;
    QList<int> comments;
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
                if (place.board()) {
                    place.parts = BoardPart::of(element, place.definition, own);
                    place.hardware = BoardHardware::of(place.definition, own, place.parts);
                }
                place.title = QString::fromStdString(element->get_title());
                if (element->has_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE)) {
                    place.reference = ArchReferences::instance().reference(
                        file, QString::fromStdString(element->get_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE)));
                }
                if (place.system()) {
                    place.definition.ports = place.reference.ports;
                    if (place.title.isEmpty()) place.title = place.reference.name;
                }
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
                place.fileSize = QSizeF(r.width, r.height);
                // a stored block keeps its stored size; the texts fit into it (a font change
                // moves nothing); fitToText grows it for a bake or a size-changing edit
                place.size = fitToText ? fitted(place, place.fileSize) : place.fileSize;
                place.stored = true;
                placed |= centredRect(place.center, place.size);
            } else {
                place.fileSize = type == Cyberiada::elementLevel ? QSizeF(LEVEL_WIDTH, LEVEL_HEIGHT)
                                                                 : defaultSize(definition);
                place.size = fitted(place, place.fileSize);
                drawn.append(places.size());
            }
            if (type == Cyberiada::elementArchElement) {
                place.names = place.size.width() >= namesWidth(place) - PLACE_EPSILON;
            }
            placeIndex.insert(QString::fromStdString(child->get_id()), places.size());
            children.append(places.size());
            places.append(place);
            placeParent.append(parent);
        } else if (type == Cyberiada::elementJunction) {
            const Cyberiada::Junction* junction = static_cast<const Cyberiada::Junction*>(child);
            QPointF point;
            if (junction->has_geometry()) {
                point = QPointF(junction->get_geometry_point().x, junction->get_geometry_point().y);
                placed |= QRectF(point, QSizeF());
            }
            QString id = QString::fromStdString(child->get_id());
            junctionAnchors.insert(id, qMakePair(parent, point));
            junctionOrder.append(id);
        } else if (type == Cyberiada::elementComment && child->has_geometry()) {
            const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(child);
            const Cyberiada::Rect& r = comment->get_geometry_rect();
            ArchCommentPlace note;
            note.comment = comment;
            note.center = QPointF(r.x, r.y);
            note.fileSize = QSizeF(r.width, r.height);
            double text = metrics.commentHeight ? metrics.commentHeight(comment, r.width) : 0;
            note.size = QSizeF(r.width, qMax(r.height, text));
            placed |= centredRect(note.center, note.fileSize);
            noteIndex.insert(QString::fromStdString(child->get_id()), notes.size());
            comments.append(notes.size());
            notes.append(note);
            noteParent.append(parent);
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
        if (places[index].element->get_type() == Cyberiada::elementArchElement) {
            placePorts(&places[index]);
        } else {
            placeCollection(static_cast<const Cyberiada::ElementCollection*>(places[index].element), index);
        }
    }
    separate(children, comments);
    if (parent >= 0) growLevel(parent);
}

QRectF ArchLayout::levelContent(int level) const
{
    QRectF content;
    for (int i = 0; i < places.size(); i++) {
        if (placeParent[i] != level) continue;
        const ArchElementPlace& place = places[i];
        content |= place.element->get_type() == Cyberiada::elementArchElement ? drawnRect(place, place.center)
                                                                               : centredRect(place.center, place.size);
    }
    for (int i = 0; i < notes.size(); i++) {
        if (noteParent[i] == level) content |= notes[i].rect();
    }
    return content;
}

void ArchLayout::growLevel(int level)
{
    const QRectF content = levelContent(level);
    ArchElementPlace& place = places[level];
    QSizeF title = metrics.levelTitle ? metrics.levelTitle(place) : QSizeF();
    // round its centre, so its content keeps its place
    double width = qMax(place.size.width() / 2, title.width() / 2);
    double height = place.size.height() / 2;
    if (!content.isNull()) {
        const double margin = ArchRouter::clearance();
        width = qMax(width, qMax(-content.left(), content.right()) + margin);
        height = qMax(height, qMax(-content.top() + title.height(), content.bottom()) + margin);
    }
    place.size = QSizeF(2 * width, 2 * height);
}

QSizeF ArchLayout::fit(const QString& id, const QSizeF& size) const
{
    if (const ArchCommentPlace* note = comment(id)) {
        const double width = qMax(size.width(), double(ARCH_COMMENT_MIN_WIDTH));
        const double text = metrics.commentHeight ? metrics.commentHeight(note->comment, width) : 0;
        return QSizeF(width, qMax(size.height(), qMax(text, double(ELEMENT_MIN_SIZE))));
    }
    const int index = placeIndex.value(id, -1);
    if (index < 0) return size;
    const ArchElementPlace& place = places[index];
    const QSizeF asked = size.expandedTo(QSizeF(ELEMENT_MIN_SIZE, ELEMENT_MIN_SIZE));
    if (place.element->get_type() != Cyberiada::elementLevel) return fitted(place, asked);
    const QPointF corner = -QPointF(place.size.width(), place.size.height()) / 2;
    return levelRoom(index, QRectF(corner, asked)).size();
}

QRectF ArchLayout::levelRoom(int level, const QRectF& rect) const
{
    // the content keeps its place, a clearance inside
    const double margin = ArchRouter::clearance();
    const QRectF content = levelContent(level);
    QPointF last = content.isNull() ? rect.topLeft() : content.bottomRight();
    for (const QPair<int, QPointF>& junction : junctionAnchors) {
        if (junction.first != level) continue;
        last = QPointF(qMax(last.x(), junction.second.x()), qMax(last.y(), junction.second.y()));
    }
    const QSizeF title = metrics.levelTitle ? metrics.levelTitle(places[level]) : QSizeF(0, 0);
    const QSizeF least(last.x() + margin - rect.left(), last.y() + margin - rect.top());
    return QRectF(rect.topLeft(), rect.size().expandedTo(title).expandedTo(least));
}

QRectF ArchLayout::levelRoom(const QString& id, const QSizeF& size) const
{
    const int index = placeIndex.value(id, -1);
    return index < 0 ? QRectF() : levelRoom(index, centredRect(QPointF(), size));
}

QRectF ArchLayout::sceneRect(const QString& id) const
{
    if (const ArchCommentPlace* note = comment(id)) return note->rect().translated(note->scene - note->center);
    const ArchElementPlace* place = element(id);
    return place ? centredRect(place->scene, place->size) : QRectF();
}

QRectF ArchLayout::drawnRect(const ArchElementPlace& place, const QPointF& center) const
{
    QRectF block = centredRect(center, place.size);
    if (!metrics.outside) return block;
    QRectF text = metrics.outside(place);
    return text.isNull() ? block : block | text.translated(center);
}

QRectF ArchCommentPlace::rect() const
{
    return QRectF(center.x() - size.width() / 2, center.y() - fileSize.height() / 2, size.width(), size.height());
}

void ArchLayout::separate(const QList<int>& elements, const QList<int>& comments)
{
    struct Box {
        int element;
        int comment;
        // as the file has it: which side of the other an item is
        QRectF file;
        // the file's rect with the texts outside it: the room between them is the file's
        QRectF room;
        QRectF drawn;
    };
    QList<Box> boxes;
    for (int index : elements) {
        const ArchElementPlace& place = places[index];
        bool block = place.element->get_type() == Cyberiada::elementArchElement;
        QRectF drawn = block ? drawnRect(place, place.center) : centredRect(place.center, place.size);
        QRectF file = centredRect(place.center, place.fileSize);
        QRectF text = block && metrics.outside ? metrics.outside(place) : QRectF();
        boxes.append(Box{ index, -1, file, text.isNull() ? file : file | text.translated(place.center), drawn });
    }
    for (int index : comments) {
        const ArchCommentPlace& note = notes[index];
        QRectF file = centredRect(note.center, note.fileSize);
        boxes.append(Box{ -1, index, file, file, note.rect() });
    }
    std::stable_sort(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) {
        return a.file.top() < b.file.top() || (a.file.top() == b.file.top() && a.file.left() < b.file.left());
    });
    // a grown item keeps the file's room to the next one, up to the room a wire passes in; a
    // text running into the next one keeps the least room a wire takes
    const double room = 2 * ArchRouter::clearance();
    auto gapOf = [room](double fileRoom) {
        return fileRoom < -PLACE_EPSILON ? ArchRouter::clearance() : qBound(0.0, fileRoom, room);
    };
    for (int k = 1; k < boxes.size(); k++) {
        Box& b = boxes[k];
        // each push may meet another item placed before
        for (int pass = 0; pass < k; pass++) {
            QPointF shift;
            for (int i = 0; i < k; i++) {
                const Box& a = boxes[i];
                double down = DBL_MAX, right = DBL_MAX;
                // under the other in the file, their columns meeting as drawn
                if (a.file.bottom() <= b.file.top() + PLACE_EPSILON &&
                    a.drawn.left() < b.drawn.right() && b.drawn.left() < a.drawn.right()) {
                    double gap = gapOf(b.room.top() - a.room.bottom());
                    double lack = a.drawn.bottom() + gap - b.drawn.top();
                    if (lack > PLACE_EPSILON) down = lack;
                }
                // beside it, their rows meeting
                if (a.file.right() <= b.file.left() + PLACE_EPSILON &&
                    a.drawn.top() < b.drawn.bottom() && b.drawn.top() < a.drawn.bottom()) {
                    double gap = gapOf(b.room.left() - a.room.right());
                    double lack = a.drawn.right() + gap - b.drawn.left();
                    if (lack > PLACE_EPSILON) right = lack;
                }
                if (down == DBL_MAX && right == DBL_MAX) continue;
                shift = down <= right ? QPointF(0, down) : QPointF(right, 0);
                break;
            }
            if (shift.isNull()) break;
            b.drawn.translate(shift);
            if (b.element >= 0) places[b.element].center += shift;
            else notes[b.comment].center += shift;
        }
    }
}

double ArchLayout::portsTop(const ArchElementPlace& place, const QSizeF& size) const
{
    if (place.known && (place.definition.kind == "board" || place.symbolOnly())) return 0;
    return size.height() - metrics.titleBand >= PORT_ROOM_MIN ? metrics.titleBand : 0;
}

QHash<QString, QPointF> ArchLayout::resizedPorts(const QString& id, const QSizeF& size) const
{
    QHash<QString, QPointF> points;
    const ArchElementPlace* place = element(id);
    if (!place) return points;
    bool pinned = false;
    for (const ArchPortPlace& port : place->ports) pinned = pinned || (port.port && port.port->has_geometry());
    if (!pinned) return points;
    for (const char* side : SIDES) {
        const bool down = QString(side) == SIDE_LEFT || QString(side) == SIDE_RIGHT;
        const double before = down ? place->size.height() : place->size.width();
        const double after = down ? size.height() : size.width();
        bool shared = false;
        double farthest = 0;
        for (const ArchPortPlace& port : place->ports) {
            if (port.side != side) continue;
            shared = shared || !port.port;
            farthest = qMax(farthest, before / 2 + (down ? port.pos.y() : port.pos.x()));
        }
        double from = 0, to = 0, scale = 1;
        if (shared) {
            from = down ? portsTop(*place, place->size) : 0;
            to = down ? portsTop(*place, size) : 0;
            scale = (after - to) / (before - from);
        } else if (farthest > after - ARCH_PORT_HIT) {
            // clear of the corner: there the side is not known
            scale = (after - ARCH_PORT_HIT) / farthest;
        }
        for (const ArchPortPlace& port : place->ports) {
            if (port.side != side || !port.port) continue;
            const double at = to + (before / 2 + (down ? port.pos.y() : port.pos.x()) - from) * scale - after / 2;
            const double edge = QString(side) == SIDE_LEFT || QString(side) == SIDE_TOP ? -1 : 1;
            points.insert(port.name, down ? QPointF(edge * size.width() / 2, at) : QPointF(at, edge * size.height() / 2));
        }
    }
    return points;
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
    // a stored port of no point the definition lacks (an unknown type, a system that was not
    // read): down the left side after the known ones
    for (const QString& name : storedOrder) {
        if (!stored.value(name)->has_geometry() && !place->definition.port(name)) sides[SIDE_LEFT].append(name);
    }
    const double top = portsTop(*place, place->size);
    // a stored point keeps its place on the border of a grown block
    auto storedPoint = [place](const Cyberiada::Point& p) {
        QPointF point(p.x, p.y);
        if (!place->fileSize.isEmpty()) {
            point = QPointF(point.x() * place->size.width() / place->fileSize.width(),
                            point.y() * place->size.height() / place->fileSize.height());
        }
        return point;
    };
    QSet<QString> done;
    for (const char* side : SIDES) {
        const QStringList& names = sides.value(side);
        for (int i = 0; i < names.size(); i++) {
            const ElementPort* definition = place->definition.port(names[i]);
            if ((!definition && !stored.contains(names[i])) || done.contains(names[i])) continue;
            ArchPortPlace port;
            port.name = names[i];
            if (definition) port.definition = *definition;
            port.known = definition != nullptr;
            port.side = side;
            port.pos = sidePoint(side, i, names.size(), place->size, top);
            const Cyberiada::Port* storedPort = stored.value(names[i]);
            if (storedPort) {
                port.port = storedPort;
                if (storedPort->has_geometry()) {
                    port.pos = borderPoint(storedPoint(storedPort->get_geometry_point()), place->size, &port.side);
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
        port.pos = borderPoint(storedPort->has_geometry() ? storedPoint(storedPort->get_geometry_point()) : QPointF(),
                               place->size, &port.side);
        place->ports.append(port);
    }
    if (place->board()) {
        for (ArchPortPlace& port : place->ports) port.uses = usesOf(place->parts, port.name);
    }
    int index = placeIndex.value(QString::fromStdString(element->get_id()));
    for (int i = 0; i < place->ports.size(); i++) {
        if (place->ports[i].port) {
            storedPorts.insert(QString::fromStdString(place->ports[i].port->get_id()), qMakePair(index, i));
        }
    }
}

// a route is orthogonal: its points in a row or in a column
static bool orthogonalRoute(const QPolygonF& route)
{
    for (int i = 1; i < route.size(); i++) {
        if (route[i].x() != route[i - 1].x() && route[i].y() != route[i - 1].y()) return false;
    }
    return true;
}

QPointF ArchLayout::outward(const QString& end) const
{
    const ArchPortPlace* port = storedPort(end);
    return port ? ArchRouter::outward(port->side) : QPointF();
}

QRectF ArchLayout::blockOf(const QString& end) const
{
    auto i = storedPorts.constFind(end);
    if (i == storedPorts.constEnd()) return QRectF();
    return sceneRect(QString::fromStdString(places[i.value().first].element->get_id()));
}

QPolygonF ArchLayout::uncovered(const QPolygonF& route, const QString& source, const QString& target) const
{
    return ArchRouter::uncovered(route, blockOf(source), outward(source), blockOf(target), outward(target));
}

QPolygonF ArchLayout::movedSegment(const QString& wire, int segment, const QPointF& offset) const
{
    const ArchWirePlace* place = this->wire(wire);
    if (!place || segment < 0 || segment + 1 >= place->route.size()) return QPolygonF();
    const QPointF along = place->route[segment + 1] - place->route[segment];
    const QPointF across = qAbs(along.y()) < qAbs(along.x()) ? QPointF(0, offset.y()) : QPointF(offset.x(), 0);
    const QString source = QString::fromStdString(place->connection->source_element_id());
    const QString target = QString::fromStdString(place->connection->target_element_id());
    return uncovered(ArchRouter::moved(place->route, segment, across, outward(source), outward(target)), source, target);
}

QList<double> ArchLayout::joinLines(const QString& wire, int segment) const
{
    QList<double> lines;
    const ArchWirePlace* place = this->wire(wire);
    if (!place || segment < 0 || segment + 1 >= place->route.size()) return lines;
    const QPolygonF& route = place->route;
    const QPointF along = route[segment + 1] - route[segment];
    const bool horizontal = qAbs(along.y()) < qAbs(along.x());
    auto line = [&](int point) { return horizontal ? route[point].y() : route[point].x(); };
    auto join = [&](int point) {
        const bool first = point == 0, last = point + 1 == route.size();
        const QPointF out = first ? outward(QString::fromStdString(place->connection->source_element_id()))
                                  : last ? outward(QString::fromStdString(place->connection->target_element_id()))
                                         : QPointF();
        if (out.isNull() || (qAbs(out.x()) > qAbs(out.y())) == horizontal) lines.append(line(point));
    };
    if (segment > 0) join(segment - 1);
    if (segment + 2 < route.size()) join(segment + 2);
    if (segment == 0 || segment + 2 == route.size()) lines.append(line(segment));
    return lines;
}

static bool isSupply(const QString& kind)
{
    return kind == PORT_KIND_POWER || kind == PORT_KIND_GROUND;
}

void ArchLayout::placeDevices(const Cyberiada::Document* document)
{
    const ArchNets nets(document, *this);
    const BoardPins pins(*this, nets, own);
    const std::vector<const Cyberiada::Connection*> connections = document->get_architecture()->get_connections();
    auto idOf = [](const Cyberiada::Element* element) { return QString::fromStdString(element->get_id()); };
    // a net of a supply; a device powered by a pin of the board is on none: the program switches it
    QSet<int> supplies;
    for (const ArchElementPlace& place : places) {
        for (const ArchPortPlace& port : place.ports) {
            const int net = nets.portNet(idOf(place.element), port.name);
            if (!isSupply(nets.kind(net))) continue;
            const bool source = isSupply(port.definition.kind) && place.definition.kind != ELEMENT_KIND_DEVICE;
            if (source || pins.pinsOf(net).isEmpty()) supplies.insert(net);
        }
    }
    // the nets of the circuit: the supplies and those of its elements
    QSet<int> circuit = supplies;
    for (ArchElementPlace& place : places) {
        place.hidden = place.known && place.definition.circuit();
        for (const ArchPortPlace& port : place.ports) {
            if (place.hidden) circuit.insert(nets.portNet(idOf(place.element), port.name));
        }
        // a supply from outside of the diagram
        if (place.known && place.definition.id == ELEMENT_BOUNDARY && !place.ports.isEmpty()) {
            place.hidden = supplies.contains(nets.portNet(idOf(place.element), place.ports.first().name));
        }
    }
    QHash<int, QString> wireOf;
    for (const Cyberiada::Connection* connection : connections) {
        const QString id = idOf(connection);
        const int net = nets.connectionNet(id);
        if (!circuit.contains(net)) continue;
        hiddenWires.insert(id);
        if (!wireOf.contains(net)) wireOf.insert(net, id);
    }
    for (const QString& id : junctionOrder) {
        if (circuit.contains(nets.junctionNet(id))) hiddenJunctions.insert(id);
    }
    // the contacts of the shown elements on those nets, joined by links: to the pin of a board, of a
    // net without one to its first contact
    QHash<int, ArchNetLink::Contact> first;
    QSet<QString> linked, joinedPins;
    auto link = [&](const ArchNetLink::Contact& from, const ArchNetLink::Contact& to, const BoardPins::Joined& by) {
        ArchNetLink made;
        made.from = from;
        made.to = to;
        made.through = by.through;
        made.wire = wireOf.value(nets.portNet(from.element, from.port));
        netLinks << made;
        linked << from.text() << to.text();
    };
    for (const ArchElementPlace& place : places) {
        if (place.hidden || place.element->get_type() != Cyberiada::elementArchElement) continue;
        for (const ArchPortPlace& port : place.ports) {
            const ArchNetLink::Contact contact = { idOf(place.element), port.name };
            const int net = nets.portNet(contact.element, contact.port);
            if (!circuit.contains(net) || supplies.contains(net) || !nets.wired(contact.element, contact.port)) continue;
            const QList<BoardPins::Joined> joined = pins.joined(contact.element, contact.port);
            bool pin = false, found = false;
            for (const BoardPin& p : pins.pinsOf(net)) pin |= p.element == contact.element && p.port == contact.port;
            for (const BoardPins::Joined& by : joined) {
                for (const BoardPin& p : pins.pinsOf(by.net)) {
                    const ArchNetLink::Contact to = { p.element, p.port };
                    // two pins are joined once
                    if (to.text() == contact.text() || (pin && joinedPins.contains(to.text() + contact.text()))) continue;
                    if (pin) joinedPins << contact.text() + to.text();
                    link(contact, to, by);
                    found = true;
                }
            }
            if (pin || found || !pins.supply(place, port.name).isEmpty()) continue;
            // the parts up to the net of that contact, not to the nearest one it reaches
            const ArchNetLink::Contact hub = first.value(net);
            for (const BoardPins::Joined& by : joined) {
                if (found || hub.element.isEmpty() || by.net != nets.portNet(hub.element, hub.port)) continue;
                link(contact, hub, by);
                found = true;
            }
            for (const BoardPins::Joined& by : joined) {
                if (!found && !supplies.contains(by.net)) first.insert(by.net, contact);
            }
        }
    }
    // a contact with no signal is not shown: of a supply, or with nothing on it beside one that asks
    // for a pin (the cathode beside the anode)
    for (ArchElementPlace& place : places) {
        const QString id = idOf(place.element);
        const bool asks = std::any_of(place.ports.begin(), place.ports.end(), [](const ArchPortPlace& port) {
            return !port.definition.requires.isEmpty();
        });
        for (ArchPortPlace& port : place.ports) {
            if (!port.known) continue;
            const bool supply = isSupply(port.definition.kind);
            if (place.hidden || place.board()) {
                port.hidden = place.hidden || supply;
                continue;
            }
            const int net = nets.portNet(id, port.name);
            const bool drawn = nets.wired(id, port.name) && (!circuit.contains(net) || linked.contains(id + "." + port.name));
            port.hidden = !drawn && (supply || supplies.contains(net) || !pins.supply(place, port.name).isEmpty() ||
                                     (asks && port.definition.requires.isEmpty()));
        }
    }
}

bool ArchLayout::hidden(const QString& id) const
{
    if (hiddenWires.contains(id) || hiddenJunctions.contains(id)) return true;
    if (const ArchElementPlace* place = element(id)) return place->hidden;
    const ArchPortPlace* port = storedPort(id);
    return port && port->hidden;
}

void ArchLayout::placeWires(const Cyberiada::Architecture* architecture)
{
    QList<QRectF> blocks;
    for (const ArchCommentPlace& note : notes) blocks.append(note.rect().translated(note.scene - note.center));
    for (const ArchElementPlace& place : places) {
        if (place.element->get_type() == Cyberiada::elementLevel) {
            QSizeF title = metrics.levelTitle ? metrics.levelTitle(place) : QSizeF();
            QRectF band = centredRect(place.scene, place.size);
            if (!title.isEmpty()) blocks.append(QRectF(band.topLeft(), title));
            continue;
        }
        if (place.hidden) continue;
        // the text apart: its union with the block would cover the ports beside it
        blocks.append(centredRect(place.scene, place.size));
        QRectF text = metrics.outside ? metrics.outside(place) : QRectF();
        if (!text.isNull()) blocks.append(text.translated(place.scene));
    }
    const std::vector<const Cyberiada::Connection*> connections = architecture->get_connections();
    // the nets of the routes: the connections joined by their ends
    QList<int> net;
    QHash<QString, int> firstAt;
    std::function<int(int)> root = [&](int i) { return net[i] == i ? i : (net[i] = root(net[i])); };
    for (int i = 0; i < int(connections.size()); i++) {
        net.append(i);
        const QString ends[] = { QString::fromStdString(connections[size_t(i)]->source_element_id()),
                                 QString::fromStdString(connections[size_t(i)]->target_element_id()) };
        for (const QString& end : ends) {
            if (firstAt.contains(end)) net[root(i)] = root(firstAt.value(end));
            else firstAt.insert(end, i);
        }
    }
    // the wires of no stored polyline and their places in the routes
    QList<ArchRouteWire> drawn;
    QList<int> drawnAt;
    for (int i = 0; i < int(connections.size()); i++) {
        const Cyberiada::Connection* connection = connections[size_t(i)];
        ArchWirePlace wire;
        wire.connection = connection;
        QString source = QString::fromStdString(connection->source_element_id());
        QString target = QString::fromStdString(connection->target_element_id());
        QPointF from, to;
        wire.hidden = hiddenWires.contains(QString::fromStdString(connection->get_id()));
        if (!wire.hidden && endPoint(source, &from) && endPoint(target, &to)) {
            if (connection->has_polyline()) {
                // relative to the source, as a transition's (docs/ARCH.md, Opening and the nets)
                wire.route.append(from);
                for (const Cyberiada::Point& p : connection->get_geometry_polyline()) {
                    wire.route.append(from + QPointF(p.x, p.y));
                }
                wire.route.append(to);
                // an end moved with its grown block comes back into a row or a column
                if (!orthogonalRoute(wire.route)) wire.route = ArchRouter::orthogonal(wire.route, outward(target));
                wire.route = uncovered(wire.route, source, target);
                // each segment is one to drag, none of no length
                const QPolygonF plain = ArchRouter::simplified(wire.route);
                if (plain.size() >= 2) wire.route = plain;
                wire.stored = true;
            } else {
                drawn.append(ArchRouteWire{ { from, outward(source) }, { to, outward(target) }, root(i) });
                drawnAt.append(routes.size());
            }
        }
        const QStringList ends = { source, target };
        for (const QString& end : ends) {
            const ArchPortPlace* port = storedPort(end);
            if (port && (port->definition.kind == "usb" || port->definition.kind == "serial")) wire.dataLink = true;
        }
        routeIndex.insert(QString::fromStdString(connection->get_id()), routes.size());
        routes.append(wire);
    }
    // the links after the wires; those to one contact are of one net
    QStringList ends;
    for (const ArchNetLink& link : netLinks) {
        auto end = [this](const ArchNetLink::Contact& contact) {
            const ArchPortPlace* at = port(contact.element, contact.port);
            return ArchRouteEnd{ element(contact.element)->scene + at->pos, ArchRouter::outward(at->side) };
        };
        if (!ends.contains(link.to.text())) ends << link.to.text();
        drawn.append(ArchRouteWire{ end(link.from), end(link.to), int(connections.size()) + ends.indexOf(link.to.text()) });
    }
    const QList<QPolygonF> routed = ArchRouter::routes(blocks, drawn);
    for (int i = 0; i < routed.size(); i++) {
        const int link = i - drawnAt.size();
        QPolygonF& route = link < 0 ? routes[drawnAt[i]].route : netLinks[link].route;
        route = routed[i];
        if (route.size() >= 2) continue;
        // no way round: one bend, as across the side of the source
        const ArchRouteWire& wire = drawn[i];
        route = ArchRouter::orthogonal(QPolygonF() << wire.from.point << wire.to.point, wire.to.out);
    }
    QHash<int, QList<Line>> nets;
    for (int i = 0; i < int(connections.size()); i++) nets[root(i)].append({ &routes[i].route, &routes[i].branches });
    for (ArchNetLink& link : netLinks) {
        nets[int(connections.size()) + ends.indexOf(link.to.text())].append({ &link.route, &link.branches });
    }
    placeBranches(nets);
}

void ArchLayout::placeBranches(const QHash<int, QList<Line>>& nets)
{
    for (const QList<Line>& wires : nets) {
        if (wires.size() < 2) continue;
        // the ways a net's routes leave the point: right, left, down, up
        auto ways = [&](const QPointF& p) {
            bool way[] = { false, false, false, false };
            for (const Line& w : wires) {
                const QPolygonF& route = *w.route;
                for (int k = 1; k < route.size(); k++) {
                    const QPointF& a = route[k - 1];
                    const QPointF& b = route[k];
                    if (qAbs(a.y() - b.y()) < PLACE_EPSILON && qAbs(a.y() - p.y()) < PLACE_EPSILON) {
                        double lo = qMin(a.x(), b.x()), hi = qMax(a.x(), b.x());
                        if (p.x() < lo - PLACE_EPSILON || p.x() > hi + PLACE_EPSILON) continue;
                        if (hi > p.x() + PLACE_EPSILON) way[0] = true;
                        if (lo < p.x() - PLACE_EPSILON) way[1] = true;
                    } else if (qAbs(a.x() - b.x()) < PLACE_EPSILON && qAbs(a.x() - p.x()) < PLACE_EPSILON) {
                        double lo = qMin(a.y(), b.y()), hi = qMax(a.y(), b.y());
                        if (p.y() < lo - PLACE_EPSILON || p.y() > hi + PLACE_EPSILON) continue;
                        if (hi > p.y() + PLACE_EPSILON) way[2] = true;
                        if (lo < p.y() - PLACE_EPSILON) way[3] = true;
                    }
                }
            }
            int count = 0;
            for (bool w : way) count += w ? 1 : 0;
            return count;
        };
        QList<QPointF> done;
        for (const Line& w : wires) {
            const QPolygonF& route = *w.route;
            // the ends are ports and junctions, drawn with their dots
            for (int k = 1; k + 1 < route.size(); k++) {
                const QPointF& p = route[k];
                bool seen = false;
                for (const QPointF& q : done) seen |= QLineF(p, q).length() < PLACE_EPSILON;
                if (seen || ways(p) < 3) continue;
                done.append(p);
                w.branches->append(p);
            }
        }
    }
}

const ArchCommentPlace* ArchLayout::comment(const QString& id) const
{
    auto i = noteIndex.constFind(id);
    return i == noteIndex.constEnd() ? nullptr : &notes[i.value()];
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

// the voltage of a power port: the parameter of a power symbol, else the definition's
static QString powerVoltage(const ArchElementPlace& place, const ArchPortPlace& port)
{
    const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
    if (place.definition.kind != "virtual") return port.definition.voltage;
    if (element->has_record(VOLTAGE_PARAMETER)) return QString::fromStdString(element->get_record(VOLTAGE_PARAMETER));
    const ElementParameter* parameter = place.definition.parameter(VOLTAGE_PARAMETER);
    return parameter && !parameter->defaultValue.isUndefined() ? parameter->defaultValue.toVariant().toString()
                                                               : QString();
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

ArchNets::ArchNets(const Cyberiada::Document* document, const ArchLayout& layout, const QString& without)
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
            if (!port.known) continue;
            kinds[n] = port.definition.kind;
            if (port.definition.kind == PORT_KIND_POWER) voltages[n] = powerVoltage(place, port);
            if (!(symbol || board)) continue;
            if (port.definition.kind == PORT_KIND_GROUND) {
                if (ground < 0) ground = n;
                else join(ground, n);
            } else if (port.definition.kind == PORT_KIND_POWER) {
                QString key = voltageKey(voltages[n]);
                if (key.isEmpty()) continue;
                if (power.contains(key)) join(power.value(key), n);
                else power.insert(key, n);
            }
        }
    }
    for (const QString& id : junctionIds) names[node(junctionKey(id))] = id;
    const std::string left = without.toStdString();
    for (const Cyberiada::Connection* connection : architecture->get_connections()) {
        if (!left.empty() && connection->get_id() == left) continue;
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
    kinds.append(QString());
    voltages.append(QString());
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

QString ArchNets::portKind(const QString& element, const QString& port, QString* voltage) const
{
    auto i = nodes.constFind(portKey(element, port));
    if (i == nodes.constEnd()) return QString();
    if (voltage) *voltage = voltages.at(i.value());
    return kinds.at(i.value());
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

QString ArchNets::kind(int net, QString* voltage) const
{
    QSet<QString> found;
    QString volts;
    for (int n = 0; net >= 0 && n < parent.size(); n++) {
        if (find(n) != net) continue;
        found.insert(kinds[n]);
        if (volts.isEmpty()) volts = voltages[n];
    }
    for (const char* kind : NET_KINDS) {
        if (!found.contains(kind)) continue;
        if (voltage && QLatin1String(kind) == PORT_KIND_POWER) *voltage = volts;
        return kind;
    }
    return KIND_ANY;
}

bool ArchNets::wired(const QString& element, const QString& port) const
{
    return wiredPorts.contains(portKey(element, port));
}
