/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A block diagram and the circuit refining it: compared, synced, one made of
 * the other (docs/ARCH.md, The block diagram and the circuit)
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

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <algorithm>

#include "scheme_sync.h"
#include "arch_edit.h"
#include "arch_router.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_model.h"
#include "element_library.h"
#include "implicit_architecture.h"

namespace {

// of a port: uno.D2
const QChar PORT_SEPARATOR('.');
// the ends of a data link
const char* const LINK_SEPARATOR = " \u2500\u2500 ";
// the names of a pair of files: <name>-blocks, <name>-circuit; -arch of a single one
const char* const SUFFIX_BLOCKS = "-blocks";
const char* const SUFFIX_CIRCUIT = "-circuit";
const char* const SUFFIX_ARCHITECTURE = "-arch";
const char* const SUFFIX_GRAPHML = ".graphml";
// a new block looks for a free place at most so many steps of the grid round it
const int APART_RINGS = 40;

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

inline bool isElement(const ArchElementPlace& place)
{
    return place.element->get_type() == Cyberiada::elementArchElement;
}

inline QString idOf(const ArchElementPlace& place)
{
    return str(place.element->get_id());
}

inline QString typeOf(const ArchElementPlace& place)
{
    return str(static_cast<const Cyberiada::ArchElement*>(place.element)->get_element_type());
}

inline QString same(const QString& file)
{
    return QDir::cleanPath(QFileInfo(file).absoluteFilePath());
}

// the port of a pin: D2 of uno.D2
inline QString pinName(const QString& pin)
{
    return pin.mid(pin.lastIndexOf(PORT_SEPARATOR) + 1);
}

// the data links between the ports of the elements, by the connection
QMap<QString, QString> dataLinks(const ArchLayout& layout)
{
    QMap<QString, QString> links;
    for (const ArchWirePlace& wire : layout.wires()) {
        if (!wire.dataLink) continue;
        QStringList ends;
        for (const std::string& id : {wire.connection->source_element_id(), wire.connection->target_element_id()}) {
            QString element, name;
            if (layout.portOf(str(id), &element, &name)) ends << element + PORT_SEPARATOR + name;
        }
        if (ends.size() != 2) continue;
        std::sort(ends.begin(), ends.end());
        links.insert(ends.join(QString::fromUtf8(LINK_SEPARATOR)), str(wire.connection->get_id()));
    }
    return links;
}

// of a pin of a board (uno.A4) the bus port of its block diagram that holds it (uno.I2C)
QString busPortOf(const ArchLayout& layout, const QString& pin)
{
    const QString board = pin.left(pin.lastIndexOf(PORT_SEPARATOR));
    const ArchElementPlace* place = layout.element(board);
    if (!place || !place->known) return QString();
    const ElementDefinition block = place->definition.blockDiagram();
    for (const ElementPort& port : block.ports) {
        if (port.members.contains(pinName(pin))) return board + PORT_SEPARATOR + port.name;
    }
    return QString();
}

// with the texts beside it and half the room of a wire round it: two of them keep a wire's room
QRectF boundsOf(const ArchElementPlace& place, const ArchMetrics& metrics)
{
    QRectF rect(-place.size.width() / 2, -place.size.height() / 2, place.size.width(), place.size.height());
    if (metrics.outside) rect |= metrics.outside(place);
    const double room = ArchRouter::clearance() / 2;
    return rect.translated(place.scene).adjusted(-room, -room, room, room);
}

// moved to the nearest place on the grid, in rings round it, where it overlaps none of the elements
// but the pending ones (docs/ARCH.md, Create Block Diagram...)
void apart(CyberiadaSMModel* model, const ArchMetrics& metrics, ArchEditor* editor, const QString& id,
           const QSet<QString>& pending)
{
    const ArchLayout layout(model->rootDocument(), metrics);
    const ArchElementPlace* place = layout.element(id);
    if (!place) return;
    const QRectF rect = boundsOf(*place, metrics);
    QList<QRectF> others;
    for (const ArchElementPlace& other : layout.elements()) {
        if (other.element == place->element || !isElement(other) || pending.contains(idOf(other))) continue;
        others << boundsOf(other, metrics);
    }
    auto free = [&](const QPointF& offset) {
        const QRectF moved = rect.translated(offset);
        for (const QRectF& other : others) {
            if (other.intersects(moved)) return false;
        }
        return true;
    };
    if (free(QPointF())) return;
    for (int ring = 1; ring <= APART_RINGS; ring++) {
        // the nearest of the ring first, then from above and from the left
        QList<QPoint> steps;
        for (int dy = -ring; dy <= ring; dy++) {
            for (int dx = -ring; dx <= ring; dx++) {
                if (qMax(qAbs(dx), qAbs(dy)) == ring) steps << QPoint(dx, dy);
            }
        }
        std::stable_sort(steps.begin(), steps.end(), [](const QPoint& a, const QPoint& b) {
            return a.x() * a.x() + a.y() * a.y() < b.x() * b.x() + b.y() * b.y();
        });
        for (const QPoint& step : steps) {
            const QPointF offset = QPointF(step) * GRID_SPACING_DEFAULT;
            if (!free(offset)) continue;
            QString reason;
            editor->move(id, place->center + offset, nullptr, &reason, GRID_SPACING_DEFAULT);
            return;
        }
    }
}

// a file record of an element (run/, architecture/) as the other file names it
QString rebased(const QString& value, const QString& from, const QString& to)
{
    if (value.isEmpty() || QFileInfo(value).isAbsolute()) return value;
    const QString path = QFileInfo(from).absoluteDir().absoluteFilePath(value);
    return QDir::fromNativeSeparators(QFileInfo(to).absoluteDir().relativeFilePath(path));
}

}

SchemePair::SchemePair(const Cyberiada::Document* blocks, const QString& blocksFile, const Cyberiada::Document* circuit,
                       const QString& circuitFile, const ArchMetrics& metrics):
    m_blocksFile(blocksFile), m_circuitFile(circuitFile), m_refinement(ArchRefinement::given(blocks, blocksFile)),
    m_blockLayout(blocks, metrics), m_circuitLayout(circuit, metrics, false, &m_refinement),
    m_blockNets(blocks, m_blockLayout), m_circuitNets(circuit, m_circuitLayout),
    m_blockPins(m_blockLayout, m_blockNets, m_blockLayout.platform()),
    m_circuitPins(m_circuitLayout, m_circuitNets, m_circuitLayout.platform())
{
    for (const ArchElementPlace& place : m_blockLayout.elements()) {
        if (!isElement(place)) continue;
        Difference d;
        d.id = idOf(place);
        d.blocks = typeOf(place);
        const ArchElementPlace* other = m_circuitLayout.element(d.id);
        if (!other || !isElement(*other)) {
            m_differences << d;
            continue;
        }
        d.circuit = typeOf(*other);
        if (d.blocks != d.circuit) {
            d.kind = Difference::otherType;
            m_differences << d;
            continue;
        }
        if (place.board() || place.system()) continue;
        const QHash<QString, QStringList> linked = linkedPins(place, m_blockPins);
        const QHash<QString, QStringList> here = circuitPinsOf(*other);
        for (const ArchPortPlace& port : other->ports) {
            if (!linked.contains(port.name)) continue;
            QStringList circuitPins = here.value(port.name), blockPins = linked.value(port.name);
            circuitPins.sort();
            blockPins.sort();
            if (circuitPins == blockPins) continue;
            Difference pin = d;
            pin.kind = Difference::otherPin;
            pin.port = port.name;
            pin.circuitPins = circuitPins;
            pin.blockPins = blockPins;
            pin.through = through(*other, port.name);
            m_differences << pin;
        }
    }
    for (const ArchElementPlace& place : m_circuitLayout.elements()) {
        if (!isElement(place) || (place.known && place.definition.circuit())) continue;
        if (m_blockLayout.element(idOf(place))) continue;
        Difference d;
        d.kind = Difference::notInBlocks;
        d.id = idOf(place);
        d.circuit = typeOf(place);
        m_differences << d;
    }
    m_blockLinks = dataLinks(m_blockLayout);
    m_circuitLinks = dataLinks(m_circuitLayout);
}

QHash<QString, QStringList> SchemePair::linkedPins(const ArchElementPlace& place, const BoardPins& pins)
{
    QHash<QString, QStringList> linked;
    for (const ArchPortPlace& port : place.ports) {
        if (!port.definition.members.isEmpty()) {
            const QList<BoardPin> bus = pins.bus(place, port.name);
            for (int i = 0; i < bus.size() && i < port.definition.members.size(); i++) {
                linked[port.definition.members.at(i)] << bus.at(i).text();
            }
            continue;
        }
        for (const BoardPin& pin : pins.of(place, port.name)) linked[port.name] << pin.text();
    }
    return linked;
}

// the port of the block variant a circuit port counts for, empty for none
static QString blockPortOf(const ArchElementPlace& place, const QString& port)
{
    if (!place.known) return port;
    const ElementDefinition block = place.definition.blockDiagram();
    QString sole;
    int plain = 0;
    for (const ElementPort& p : block.ports) {
        if (p.members.contains(port)) return QString();
        if (p.name == port) return port;
        if (p.members.isEmpty()) {
            sole = p.name;
            plain++;
        }
    }
    return plain == 1 ? sole : QString();
}

QStringList SchemePair::circuitPorts(const ArchElementPlace& place, const QString& port)
{
    QStringList ports;
    for (const ArchPortPlace& p : place.ports) {
        if (p.name == port || blockPortOf(place, p.name) == port) ports << p.name;
    }
    return ports;
}

QHash<QString, QStringList> SchemePair::circuitPinsOf(const ArchElementPlace& place) const
{
    QHash<QString, QStringList> pins;
    for (const ArchPortPlace& port : place.ports) {
        // a bus member, or a port of no block port, by its own name
        QString key = blockPortOf(place, port.name);
        if (key.isEmpty()) key = port.name;
        for (const BoardPin& pin : m_circuitPins.of(place, port.name)) {
            if (!pins[key].contains(pin.text())) pins[key] << pin.text();
        }
    }
    return pins;
}

QStringList SchemePair::through(const ArchElementPlace& place, const QString& port) const
{
    QStringList parts;
    for (const QString& name : circuitPorts(place, port)) {
        for (const BoardPins::Joined& joined : m_circuitPins.joined(idOf(place), name)) {
            for (const QString& part : joined.through) {
                if (!parts.contains(part)) parts << part;
            }
        }
    }
    return parts;
}

QList<QPair<QString, QString>> SchemePair::linksOf(const QMap<QString, QString>& links, const QString& element)
{
    QList<QPair<QString, QString>> found;
    const QString prefix = element + PORT_SEPARATOR;
    for (auto i = links.constBegin(); i != links.constEnd(); i++) {
        const QStringList ends = i.key().split(QString::fromUtf8(LINK_SEPARATOR));
        if (ends.size() != 2) continue;
        for (int end = 0; end < ends.size(); end++) {
            if (ends.at(end).startsWith(prefix)) found << qMakePair(ends.at(end).mid(prefix.size()), ends.at(1 - end));
        }
    }
    return found;
}

QString SchemeRow::whatText() const
{
    switch (kind) {
    case newElement: return tr("(new)");
    case renamedElement: return tr("(renamed)");
    case typeChange: return tr("type");
    case pinChange: return tr("pin");
    }
    return QString();
}

SchemeSync::SchemeSync(const Cyberiada::Document* blocks, const QString& blocksFile, const Cyberiada::Document* circuit,
                       const QString& circuitFile)
{
    const SchemePair pair(blocks, blocksFile, circuit, circuitFile);
    QStringList blocksOnly, circuitOnly;
    for (const SchemePair::Difference& d : pair.differences()) {
        if (d.kind == SchemePair::Difference::notInCircuit) blocksOnly << d.id;
        if (d.kind == SchemePair::Difference::notInBlocks) circuitOnly << d.id;
    }
    renames(pair, &blocksOnly, &circuitOnly);
    toCircuit(pair, blocksOnly);
    toBlocks(pair, circuitOnly);
}

// a row of the file: to the circuit from the block diagram, or back
static SchemeRow rowOf(const SchemePair& pair, SchemeRow::Kind kind, bool toBlocks)
{
    SchemeRow r;
    r.kind = kind;
    r.toBlocks = toBlocks;
    r.file = toBlocks ? pair.blocksFile() : pair.circuitFile();
    r.other = toBlocks ? pair.circuitFile() : pair.blocksFile();
    r.label = QFileInfo(r.file).fileName();
    r.source = QFileInfo(r.other).completeBaseName();
    return r;
}

void SchemeSync::renames(const SchemePair& pair, QStringList* blocksOnly, QStringList* circuitOnly)
{
    // one element of each file of one type on the same pins
    for (const QString& id : QStringList(*blocksOnly)) {
        const ArchElementPlace* place = pair.blockLayout().element(id);
        if (place->board() || place->system()) continue;
        const QHash<QString, QStringList> linked = SchemePair::linkedPins(*place, pair.blockPins());
        if (linked.isEmpty()) continue;
        QStringList matches;
        for (const QString& other : *circuitOnly) {
            const ArchElementPlace* candidate = pair.circuitLayout().element(other);
            if (typeOf(*candidate) != typeOf(*place)) continue;
            const QHash<QString, QStringList> here = pair.circuitPinsOf(*candidate);
            bool equal = true;
            for (auto i = linked.constBegin(); i != linked.constEnd() && equal; i++) {
                QStringList a = i.value(), b = here.value(i.key());
                a.sort();
                b.sort();
                equal = a == b;
            }
            if (equal) matches << other;
        }
        if (matches.size() != 1) continue;
        SchemeRow r = rowOf(pair, SchemeRow::renamedElement, false);
        r.element = r.now = matches.first();
        r.target = r.next = id;
        m_rows << r;
        blocksOnly->removeAll(id);
        circuitOnly->removeAll(matches.first());
    }
}

void SchemeSync::toCircuit(const SchemePair& pair, const QStringList& blocksOnly)
{
    QList<SchemeRow> boards, devices;
    for (const QString& id : blocksOnly) {
        const ArchElementPlace* place = pair.blockLayout().element(id);
        SchemeRow r = rowOf(pair, SchemeRow::newElement, false);
        r.element = id;
        r.type = typeOf(*place);
        r.board = place->board();
        r.centre = place->scene;
        const ElementDefinition* definition = ElementLibrary::instance().definition(r.type);
        if (!definition || !definition->readable) {
            r.problem = tr("the type %1 is not in the element library").arg(r.type);
        } else if (!r.board) {
            // in the order of the ports of the circuit
            const QHash<QString, QStringList> linked = SchemePair::linkedPins(*place, pair.blockPins());
            for (const ElementPort& port : definition->ports) {
                const QString pin = linked.value(port.name).value(0);
                if (!pin.isEmpty()) r.links << qMakePair(port.name, pin);
            }
            for (const QPair<QString, QString>& link : SchemePair::linksOf(pair.blockLinks(), id)) {
                if (!r.links.contains(link)) r.links << link;
            }
        }
        QStringList on;
        for (const QPair<QString, QString>& link : r.links) on << pinName(link.second);
        r.next = on.isEmpty() ? r.type : tr("%1 on %2").arg(r.type, on.join(", "));
        (r.board ? boards : devices) << r;
    }
    m_rows << boards << devices;
    for (const SchemePair::Difference& d : pair.differences()) {
        if (d.kind != SchemePair::Difference::otherType) continue;
        SchemeRow r = rowOf(pair, SchemeRow::typeChange, false);
        r.element = d.id;
        r.now = d.circuit;
        r.next = r.type = d.blocks;
        const ElementDefinition* definition = ElementLibrary::instance().definition(r.type);
        const ArchElementPlace* place = pair.circuitLayout().element(d.id);
        if (!definition || !definition->readable) {
            r.problem = tr("the type %1 is not in the element library").arg(r.type);
        } else {
            for (const ArchPortPlace& port : place->ports) {
                if (!port.port || definition->port(port.name)) continue;
                r.problem = tr("%1 is not of %2").arg(port.name, r.type);
                break;
            }
        }
        m_rows << r;
    }
}

void SchemeSync::toBlocks(const SchemePair& pair, const QStringList& circuitOnly)
{
    QList<SchemeRow> boards, devices;
    for (const QString& id : circuitOnly) {
        const ArchElementPlace* place = pair.circuitLayout().element(id);
        SchemeRow r = rowOf(pair, SchemeRow::newElement, true);
        r.element = id;
        r.type = typeOf(*place);
        r.board = place->board();
        r.centre = place->scene;
        for (const Cyberiada::Record& record : static_cast<const Cyberiada::ArchElement*>(place->element)->get_records()) {
            const QString name = str(record.name);
            if (name == CYBERIADA_ARCH_RECORD_TYPE) continue;
            QString value = str(record.value);
            if (name == CYBERIADA_ARCH_RECORD_RUN || name == CYBERIADA_ARCH_RECORD_ARCHITECTURE) {
                value = rebased(value, pair.circuitFile(), pair.blocksFile());
            }
            r.records << qMakePair(name, value);
        }
        const ElementDefinition* definition = ElementLibrary::instance().definition(r.type);
        if (!definition || !definition->readable) {
            r.problem = tr("the type %1 is not in the element library").arg(r.type);
        } else if (!r.board) {
            // a port of the block, else the bus port its pin is a member of
            const ElementDefinition block = definition->blockDiagram();
            const QHash<QString, QStringList> pins = pair.circuitPinsOf(*place);
            for (const ElementPort& port : definition->ports) {
                const QString pin = pins.value(port.name).value(0);
                if (pin.isEmpty()) continue;
                QPair<QString, QString> link;
                if (block.port(port.name)) {
                    link = qMakePair(port.name, pin);
                } else {
                    for (const ElementPort& bus : block.ports) {
                        const QString boardBus = busPortOf(pair.circuitLayout(), pin);
                        if (bus.members.contains(port.name) && !boardBus.isEmpty()) link = qMakePair(bus.name, boardBus);
                    }
                }
                if (!link.first.isEmpty() && !r.links.contains(link)) r.links << link;
            }
            for (const QPair<QString, QString>& link : SchemePair::linksOf(pair.circuitLinks(), id)) {
                if (!r.links.contains(link)) r.links << link;
            }
        }
        QStringList on;
        for (const QPair<QString, QString>& link : r.links) on << pinName(link.second);
        r.next = on.isEmpty() ? r.type : tr("%1 on %2").arg(r.type, on.join(", "));
        (r.board ? boards : devices) << r;
    }
    m_rows << boards << devices;
    for (const SchemePair::Difference& d : pair.differences()) {
        if (d.kind != SchemePair::Difference::otherPin) continue;
        SchemeRow r = rowOf(pair, SchemeRow::pinChange, true);
        r.element = d.id;
        r.port = d.port;
        r.now = d.blockPins.join(", ");
        r.next = d.circuitPins.join(", ");
        if (!d.through.isEmpty()) r.source = tr("behind %1").arg(d.through.join(", "));
        if (!pair.blockLayout().port(d.id, d.port)) {
            r.problem = tr("%1.%2 is on the line of a bus").arg(d.id, d.port);
        } else if (d.circuitPins.isEmpty()) {
            r.problem = tr("%1.%2 is on no pin in the circuit").arg(d.id, d.port);
        } else if (d.circuitPins.size() > 1) {
            r.problem = tr("%1.%2 is on several pins in the circuit").arg(d.id, d.port);
        } else {
            r.target = d.circuitPins.first();
        }
        m_rows << r;
    }
}

QStringList SchemeSync::files(const QList<SchemeRow>& rows)
{
    QStringList files;
    for (const SchemeRow& r : rows) {
        if (!files.contains(r.file)) files << r.file;
        if (r.toBlocks && r.kind == SchemeRow::newElement && !files.contains(r.other)) files << r.other;
    }
    return files;
}

bool SchemeSync::apply(CyberiadaSMModel* model, const QString& file, const ArchMetrics& metrics,
                       const QList<SchemeRow>& rows, QStringList* problems)
{
    const QString own = same(file);
    const int failed = problems->size();
    ArchEditor editor(model, metrics);
    QString error;
    auto fail = [&](const SchemeRow& r) { *problems << tr("%1, %2: %3").arg(r.label, r.element, error); };
    model->beginUndoStep(tr("sync schemes"));
    // a new element of the block diagram: the records are left to it
    for (const SchemeRow& r : rows) {
        if (r.toBlocks && r.kind == SchemeRow::newElement && same(r.other) == own && !editor.removeRecords(r.element, &error)) {
            fail(r);
        }
    }
    QList<SchemeRow> mine;
    for (const SchemeRow& r : rows) {
        if (same(r.file) == own) mine << r;
    }
    // the renames and the types first: the new elements may be wired to them
    for (const SchemeRow& r : mine) {
        if (r.kind == SchemeRow::renamedElement &&
            (!editor.renameElement(r.element, r.target, &error) || !editor.removeRecords(r.target, &error))) fail(r);
        if (r.kind == SchemeRow::typeChange && !editor.setType(r.element, r.type, &error)) fail(r);
    }
    // the new ones, the boards first; the devices of a circuit round their board, wired when placed
    QList<SchemeRow> added;
    QMap<QString, QList<ImplicitArchitecture::Beside>> round;
    for (const bool boards : {true, false}) {
        for (const SchemeRow& r : mine) {
            if (r.kind != SchemeRow::newElement || r.board != boards) continue;
            const bool centred = r.toBlocks || r.board;
            if (!editor.newElement(r.type, r.element, centred ? &r.centre : nullptr, &error, nullptr, QString(),
                                   centred ? GRID_SPACING_DEFAULT : 0) ||
                !editor.setRecords(r.element, r.records, &error)) {
                fail(r);
                continue;
            }
            added << r;
            const QString board = r.links.isEmpty() ? QString() : r.links.first().second.section(PORT_SEPARATOR, 0, 0);
            const ArchLayout layout(model->rootDocument(), metrics);
            const ArchElementPlace* at = layout.element(board);
            if (r.toBlocks || r.board || !at || !at->board()) continue;
            ImplicitArchitecture::Beside beside;
            beside.id = r.element;
            for (const QPair<QString, QString>& link : r.links) {
                if (link.second.section(PORT_SEPARATOR, 0, 0) == board) beside.wires << qMakePair(link.first, pinName(link.second));
            }
            round[board] << beside;
        }
    }
    for (auto i = round.constBegin(); i != round.constEnd(); i++) ImplicitArchitecture::place(model, metrics, &editor, i.key(), i.value());
    QSet<QString> pending;
    for (const SchemeRow& r : added) {
        if (!r.board) pending.insert(r.element);
    }
    for (const SchemeRow& r : added) {
        if (r.board) continue;
        pending.remove(r.element);
        apart(model, metrics, &editor, r.element, pending);
    }
    QSet<QString> wired;
    for (const SchemeRow& r : added) {
        for (const QPair<QString, QString>& link : r.links) {
            ArchWireEnd from, to;
            from.element = r.element;
            from.port = link.first;
            QStringList ends = QStringList() << from.element + PORT_SEPARATOR + from.port << link.second;
            ends.sort();
            if (wired.contains(ends.join(' ')) || !ArchWireEnd::parse(link.second, &to)) continue;
            wired.insert(ends.join(' '));
            if (!editor.newWire(from, to, QPolygonF(), &error)) {
                error = tr("the line to %1: %2").arg(link.second, error);
                fail(r);
            }
        }
    }
    // a pin: the end of the line on the board moved
    for (const SchemeRow& r : mine) {
        if (r.kind != SchemeRow::pinChange || r.target.isEmpty()) continue;
        const ArchLayout layout(model->rootDocument(), metrics);
        ArchWireEnd to;
        bool moved = !ArchWireEnd::parse(r.target, &to);
        for (const ArchWirePlace& wire : layout.wires()) {
            QString element[2], port[2];
            const std::string ends[2] = { wire.connection->source_element_id(), wire.connection->target_element_id() };
            for (int i = 0; i < 2; i++) layout.portOf(str(ends[i]), &element[i], &port[i]);
            for (int i = 0; i < 2 && !moved; i++) {
                if (element[i] != r.element || port[i] != r.port) continue;
                const ArchElementPlace* other = layout.element(element[1 - i]);
                if (!other || !other->board()) continue;
                moved = true;
                if (!editor.rewire(str(wire.connection->get_id()), i == 1, to, &error)) fail(r);
            }
        }
        if (!moved) {
            error = tr("no line to a board");
            fail(r);
        }
    }
    model->endUndoStep();
    return problems->size() == failed;
}

QString SchemeSync::defaultFile(const QString& file, ArchScheme scheme)
{
    const QFileInfo info(file);
    QString name = info.completeBaseName();
    for (const char* suffix : {SUFFIX_ARCHITECTURE, SUFFIX_BLOCKS, SUFFIX_CIRCUIT}) {
        if (name.endsWith(suffix)) {
            name.chop(QString(suffix).size());
            break;
        }
    }
    return info.absoluteDir().filePath(name + (scheme == ArchScheme::Block ? SUFFIX_BLOCKS : SUFFIX_CIRCUIT) +
                                       SUFFIX_GRAPHML);
}

bool SchemeSync::createCircuit(CyberiadaSMModel* model, const ArchMetrics& metrics, const Cyberiada::Document* blocks,
                               const QString& blocksFile, const QString& file, QString* error, QStringList* problems)
{
    if (!ArchEditor::newDocument(model, metrics, str(blocks->get_name()),
                                 str(blocks->meta().get_string(CYBERIADA_META_PLATFORM)), QString(), nullptr, error)) {
        return false;
    }
    const QString refines = QDir::fromNativeSeparators(QFileInfo(file).absoluteDir().relativeFilePath(blocksFile));
    if (!ArchEditor(model, metrics).setRefines(refines, error)) return false;
    QList<SchemeRow> rows;
    const SchemeSync sync(blocks, blocksFile, model->rootDocument(), file);
    for (const SchemeRow& r : sync.rows()) {
        if (r.ticked()) rows << r;
    }
    apply(model, file, metrics, rows, problems);
    return true;
}

bool SchemeSync::createBlockDiagram(CyberiadaSMModel* model, const ArchMetrics& metrics,
                                    const Cyberiada::Document* circuit, const QString& circuitFile,
                                    const QString& file, QList<SchemeRow>* rows, QString* error, QStringList* problems)
{
    if (!ArchEditor::newDocument(model, metrics, str(circuit->get_name()),
                                 str(circuit->meta().get_string(CYBERIADA_META_PLATFORM)), QString(), nullptr, error,
                                 ArchScheme::Block)) {
        return false;
    }
    rows->clear();
    const SchemeSync sync(model->rootDocument(), file, circuit, circuitFile);
    for (const SchemeRow& r : sync.rows()) {
        if (r.ticked() && r.toBlocks) *rows << r;
    }
    apply(model, file, metrics, *rows, problems);
    return true;
}

bool SchemeSync::refineBy(CyberiadaSMModel* circuit, const ArchMetrics& metrics, const QString& circuitFile,
                          const QString& file, const QList<SchemeRow>& rows, QStringList* problems)
{
    const int failed = problems->size();
    circuit->beginUndoStep(tr("create block diagram"));
    const QString refines = QDir::fromNativeSeparators(QFileInfo(circuitFile).absoluteDir().relativeFilePath(file));
    QString reason;
    if (!ArchEditor(circuit, metrics).setRefines(refines, &reason)) *problems << reason;
    else apply(circuit, circuitFile, metrics, rows, problems);
    circuit->endUndoStep();
    return problems->size() == failed;
}
