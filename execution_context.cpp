/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What a program sees of its platform and its hardware (docs/ARCH.md, ExecutionContext)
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


#include <algorithm>

#include <QRegularExpression>

#include "execution_context.h"
#include "arch_layout.h"
#include "cyberiada_constants.h"

namespace {

const char* const TYPE_PARAMETER = "type";
const char* const TITLE_PARAMETER = "name";
const char* const CONSTANTS_TYPE = "constants";
const char* const ALIASES_TYPE = "aliases";
// the records of hsmd a component may have beside its own
const char* const SERVICE_RECORDS[] = { TYPE_PARAMETER, "priority", "shared" };

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// what parts the "name/ value" parameters of a component body (PNST 1044 6.9)
const QRegularExpression& blankLine()
{
    static const QRegularExpression blank("\\r?\\n[ \\t]*\\r?\\n");
    return blank;
}

// a record of a body: its block, the line breaks around it aside
struct BodyRecord {
    QString name;
    int     first = 0;
    int     last = 0;
    // of the block, before the blank line
    int     end = 0;
};

QList<BodyRecord> bodyRecords(const QString& body)
{
    QList<BodyRecord> records;
    for (int begin = 0; begin <= body.size();) {
        const QRegularExpressionMatch blank = blankLine().match(body, begin);
        const int end = blank.hasMatch() ? blank.capturedStart() : body.size();
        BodyRecord r;
        const QString block = body.mid(begin, end - begin);
        const int slash = block.indexOf('/');
        r.name = slash < 0 ? QString() : block.left(slash).trimmed();
        r.first = begin;
        r.last = end;
        while (r.first < r.last && body.at(r.first).isSpace()) r.first++;
        while (r.last > r.first && body.at(r.last - 1).isSpace()) r.last--;
        r.end = end;
        records << r;
        if (!blank.hasMatch()) break;
        begin = blank.capturedEnd();
    }
    return records;
}

NamedValues bodyValues(const QString& body)
{
    NamedValues values;
    for (const QString& block : body.split(blankLine())) {
        const int slash = block.indexOf('/');
        if (slash < 0) continue;
        values << qMakePair(block.left(slash).trimmed(), block.mid(slash + 1).trimmed());
    }
    return values;
}

QString take(NamedValues* values, const QString& name)
{
    for (int i = 0; i < values->size(); i++) {
        if (values->at(i).first == name) return values->takeAt(i).second;
    }
    return QString();
}

void collect(const Cyberiada::ElementCollection* parent, QList<ProgramComponent>* list)
{
    // the name of a component comment: CGML_COMPONENT <id>
    const int prefix = int(sizeof(CYBERIADA_COMPONENT_NODE_TITLE)) - 1;
    for (const Cyberiada::Element* e : parent->get_children()) {
        const QString name = str(e->get_name());
        if (e->get_type() == Cyberiada::elementFormalComment && name.startsWith(CYBERIADA_COMPONENT_NODE_TITLE " ")) {
            ProgramComponent c;
            c.id = name.mid(prefix).trimmed();
            c.values = bodyValues(str(static_cast<const Cyberiada::Comment*>(e)->get_body()));
            c.type = take(&c.values, TYPE_PARAMETER);
            c.element = str(e->get_id());
            *list << c;
        } else if (e->get_type() == Cyberiada::elementSimpleState ||
                   e->get_type() == Cyberiada::elementCompositeState) {
            collect(static_cast<const Cyberiada::ElementCollection*>(e), list);
        }
    }
}

} // namespace

BoardPins::BoardPins(const ArchLayout& layout, const ArchNets& nets, const PlatformDescription& platform):
    nets(nets), block(layout.scheme() == ArchScheme::Block)
{
    for (const ArchElementPlace& place : layout.elements()) {
        if (!place.known) continue;
        const QStringList& series = place.definition.series;
        if (!series.isEmpty()) {
            const QString part = str(place.element->get_id());
            const int a = nets.portNet(part, series.first()), b = nets.portNet(part, series.last());
            if (a >= 0 && b >= 0 && a != b) {
                behind[a] << qMakePair(b, part);
                behind[b] << qMakePair(a, part);
            }
        }
        if (place.definition.kind != ELEMENT_KIND_BOARD) continue;
        const QString id = str(place.element->get_id());
        for (const ArchPortPlace& port : place.ports) {
            for (const QString& member : port.definition.members) {
                const ElementPort* definition = place.definition.port(member);
                BoardPin pin;
                pin.number = platform.pinNumber(place.definition, member);
                pin.element = id;
                pin.port = member;
                if (definition) pin.capabilities = definition->capabilities;
                buses[nets.portNet(id, port.name)] << pin;
            }
            BoardPin pin;
            pin.number = platform.pinNumber(place.definition, port.name);
            if (pin.number < 0) continue;
            pin.element = id;
            pin.port = port.name;
            pin.capabilities = port.definition.capabilities;
            pins[nets.portNet(id, port.name)] << pin;
        }
    }
}

static bool isSupply(const QString& kind)
{
    return kind == PORT_KIND_POWER || kind == PORT_KIND_GROUND;
}

QList<int> BoardPins::reached(const ArchElementPlace& place, const QString& port) const
{
    QList<int> found;
    const int start = nets.portNet(str(place.element->get_id()), port);
    if (start < 0) return found;
    const bool device = place.definition.kind == ELEMENT_KIND_DEVICE;
    found << start;
    for (int i = 0; device && i < found.size(); i++) {
        const int net = found.at(i);
        // a pin ends the way: what is behind it is of its own
        if (pins.contains(net) || isSupply(nets.kind(net))) continue;
        for (const QPair<int, QString>& next : behind.value(net)) {
            if (!found.contains(next.first)) found << next.first;
        }
    }
    return found;
}

QList<BoardPins::Joined> BoardPins::joined(const QString& element, const QString& port) const
{
    QList<Joined> found;
    const int start = nets.portNet(element, port);
    if (start < 0) return found;
    bool pin = false;
    for (const BoardPin& p : pins.value(start)) pin |= p.element == element && p.port == port;
    QSet<int> seen = { start };
    found << Joined{ start, QStringList() };
    for (int i = 0; i < found.size(); i++) {
        const Joined at = found.at(i);
        if (isSupply(nets.kind(at.net)) || (pins.contains(at.net) && !(pin && i == 0))) continue;
        for (const QPair<int, QString>& next : behind.value(at.net)) {
            if (seen.contains(next.first)) continue;
            seen.insert(next.first);
            found << Joined{ next.first, at.through + QStringList(next.second) };
        }
    }
    return found;
}

QList<BoardPin> BoardPins::of(const ArchElementPlace& place, const QString& port) const
{
    QList<BoardPin> found;
    for (int net : reached(place, port)) found << pins.value(net);
    return found;
}

QList<BoardPin> BoardPins::bus(const ArchElementPlace& place, const QString& port) const
{
    const int net = nets.portNet(str(place.element->get_id()), port);
    return net < 0 ? QList<BoardPin>() : buses.value(net);
}

QString BoardPins::port(const ArchElementPlace& place, const QStringList& ports, BoardPin* pin) const
{
    for (const QString& name : ports) {
        const QList<BoardPin> found = of(place, name);
        if (found.size() != 1) continue;
        *pin = found.first();
        return name;
    }
    return QString();
}

QString BoardPins::supply(const ArchElementPlace& place, const QString& port) const
{
    const QList<int> found = reached(place, port);
    QString kind;
    for (int i = 0; i < found.size(); i++) {
        const QString other = pins.contains(found.at(i)) ? QString() : nets.kind(found.at(i));
        if (!isSupply(other)) continue;
        // its own net is what it is wired to
        if (i == 0) return other;
        if (!kind.isEmpty() && kind != other) return QString();
        kind = other;
    }
    return kind;
}

QStringList BoardPins::users(const ArchLayout& layout, const ArchNets& nets, const PlatformDescription& platform,
                             const QString& board, const QString& pin)
{
    QStringList found;
    const BoardPins pins(layout, nets, platform);
    for (const ArchElementPlace& place : layout.elements()) {
        const QString id = str(place.element->get_id());
        if (id == board) {
            for (const BoardHardware& hardware : place.hardware) {
                if (hardware.used && hardware.ports.contains(pin)) found << hardware.id;
            }
            continue;
        }
        if (place.element->get_type() != Cyberiada::elementArchElement || !platform.driver(place.definition.id)) continue;
        for (const ArchPortPlace& port : place.ports) {
            const QList<BoardPin> on = pins.of(place, port.name) + pins.bus(place, port.name);
            const bool here = std::any_of(on.begin(), on.end(), [&board, &pin](const BoardPin& p) {
                return p.element == board && p.port == pin;
            });
            if (!here) continue;
            found << id + "." + port.name;
            break;
        }
    }
    return found;
}

const PlatformWiring* BoardPins::wiring(const ArchElementPlace& place, const PlatformParameter& parameter,
                                        QString* reason) const
{
    // the circuit gives it (docs/ARCH.md, The active level)
    if (block) return nullptr;
    const QString id = str(place.element->get_id());
    for (const PlatformWiring& row : parameter.wiring) {
        QStringList reasons;
        BoardPin pin;
        if (!row.pin.isEmpty()) {
            if (port(place, QStringList(row.pin), &pin).isEmpty()) continue;
            reasons << tr("%1 is on %2").arg(id + "." + row.pin, pin.text());
        }
        if (!row.power.isEmpty()) {
            if (supply(place, row.power) != PORT_KIND_POWER) continue;
            reasons << tr("%1 is on the supply").arg(id + "." + row.power);
        }
        if (!row.ground.isEmpty()) {
            if (supply(place, row.ground) != PORT_KIND_GROUND) continue;
            reasons << tr("%1 is on the ground").arg(id + "." + row.ground);
        }
        *reason = reasons.join(", ");
        return &row;
    }
    return nullptr;
}

// the document is of the language the platform is described for, or of none
static bool sameLanguage(const Cyberiada::Document* document, const PlatformDescription& platform)
{
    const QString language = str(document->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE));
    return language.isEmpty() || language == platform.language;
}

bool ExecutionContext::described(const Cyberiada::Document* document)
{
    const PlatformDescription* platform =
        PlatformCatalog::instance().platform(str(document->meta().get_string(CYBERIADA_META_PLATFORM)));
    return platform && sameLanguage(document, *platform);
}

PlatformDescription ExecutionContext::platformOf(const Cyberiada::Document* document, const QString& file)
{
    const QString id = str(document->meta().get_string(CYBERIADA_META_PLATFORM));
    PlatformDescription platform = PlatformCatalog::instance().forFile(id, file);
    if (!sameLanguage(document, platform)) platform.readable = false;
    return platform;
}

QList<ProgramComponent> ExecutionContext::components(const Cyberiada::ElementCollection* machine)
{
    QList<ProgramComponent> list;
    collect(machine, &list);
    return list;
}

bool ExecutionContext::isConstants(const QString& type)
{
    return type == CONSTANTS_TYPE;
}

bool ExecutionContext::isAliases(const QString& type)
{
    return type == ALIASES_TYPE;
}

bool ExecutionContext::isServiceRecord(const QString& name)
{
    return std::any_of(std::begin(SERVICE_RECORDS), std::end(SERVICE_RECORDS),
                       [&name](const char* record) { return name == record; });
}

NamedValues ExecutionContext::aliases(const Cyberiada::ElementCollection* machine)
{
    NamedValues list;
    for (const ProgramComponent& c : components(machine)) {
        if (!isAliases(c.type)) continue;
        for (const QPair<QString, QString>& value : c.values) {
            if (!isServiceRecord(value.first)) list << value;
        }
    }
    return list;
}

QString ExecutionContext::withName(const QString& body, const QString& name, const QString& newName)
{
    for (const BodyRecord& r : bodyRecords(body)) {
        if (r.name == name) return body.left(r.first) + newName + body.mid(body.indexOf('/', r.first));
    }
    return body;
}

QString ExecutionContext::withoutValue(const QString& body, const QString& name)
{
    const QList<BodyRecord> records = bodyRecords(body);
    for (int i = 0; i < records.size(); i++) {
        const BodyRecord& r = records.at(i);
        if (r.name != name) continue;
        // the last one goes with the blank line before it
        if (i > 0 && i == records.size() - 1) return body.left(records.at(i - 1).last) + body.mid(r.last);
        return body.left(r.first) + body.mid(i == records.size() - 1 ? r.last : records.at(i + 1).first);
    }
    return body;
}

NamedValues ExecutionContext::valuesOf(const QString& body)
{
    return bodyValues(body);
}

QString ExecutionContext::withValue(const QString& body, const QString& name, const QString& value)
{
    const QString line = name + "/ " + value;
    // where a new line goes: the title after the type, another one to the end
    int after = -1;
    for (const BodyRecord& r : bodyRecords(body)) {
        // the line breaks around the block stay
        if (r.name == name) return body.left(r.first) + line + body.mid(r.last);
        if (r.name == TYPE_PARAMETER && name == TITLE_PARAMETER) after = r.end;
    }
    if (body.trimmed().isEmpty()) return line;
    if (after < 0) {
        after = body.size();
        while (after > 0 && body.at(after - 1).isSpace()) after--;
    }
    return body.left(after) + "\n\n" + line + body.mid(after);
}

ExecutionContext::ExecutionContext(const PlatformDescription& platform): description(platform)
{
    for (const PlatformInstance& i : platform.instances) {
        const PlatformComponent* driver = platform.driver(i.type);
        if (!driver) continue;
        ContextInstance instance;
        instance.id = i.id;
        instance.type = i.type;
        instance.builtin = true;
        instance.driver = *driver;
        instance.values = i.values;
        parts << instance;
    }
}

void ExecutionContext::add(const ContextInstance& instance)
{
    for (ContextInstance& part : parts) {
        if (part.id != instance.id) continue;
        // a built-in declared: the values of the platform, then those of the program
        if (part.builtin && part.type == instance.type && part.element.isEmpty()) {
            part.title = instance.title;
            part.values += instance.values;
            for (auto i = instance.sources.begin(); i != instance.sources.end(); ++i) part.sources.insert(i.key(), i.value());
            part.element = instance.element;
        }
        return;
    }
    parts << instance;
}

ExecutionContext ExecutionContext::ofProgram(const PlatformDescription& platform,
                                             const Cyberiada::ElementCollection* machine)
{
    ExecutionContext context(platform);
    for (const ProgramComponent& c : components(machine)) {
        // a module of the name of a driver comes first, as in hsmc
        const PlatformComponent* driver = platform.module(c.type) ? nullptr : platform.driver(c.type);
        if (!driver) continue;
        ContextInstance instance;
        instance.id = c.id;
        instance.type = c.type;
        instance.driver = *driver;
        instance.values = c.values;
        instance.title = take(&instance.values, TITLE_PARAMETER);
        instance.element = c.element;
        context.add(instance);
    }
    return context;
}

ContextInstance ExecutionContext::instanceOf(const PlatformComponent& driver, const ArchElementPlace& place,
                                             const BoardPins& pins, const ArchElementPlace* wired,
                                             const BoardPins* wiredPins)
{
    // of an implementing circuit the title and the values of the block diagram (EDIT-ARCH-39)
    const Cyberiada::ArchElement* element = place.records();
    ContextInstance instance;
    instance.id = instance.element = str(place.element->get_id());
    instance.type = driver.name;
    instance.title = str(element->get_title());
    instance.driver = driver;
    auto add = [&instance](const PlatformParameter& parameter, const QString& value, const QString& source) {
        instance.values << qMakePair(parameter.name, value);
        instance.sources.insert(parameter.name, source);
    };
    for (const PlatformParameter& parameter : driver.parameters) {
        const std::string name = parameter.name.toStdString();
        BoardPin pin;
        QString reason;
        if (!parameter.ports.isEmpty()) {
            if (!pins.port(place, parameter.ports, &pin).isEmpty()) add(parameter, QString::number(pin.number), pin.text());
        } else if (const PlatformWiring* wiring = wired && wiredPins ? wiredPins->wiring(*wired, parameter, &reason)
                                                                     : pins.wiring(place, parameter, &reason)) {
            add(parameter, wiring->value, reason);
        } else if (element->has_record(name)) {
            add(parameter, str(element->get_record(name)), instance.id + "." + parameter.name);
        }
    }
    return instance;
}

ContextInstance ExecutionContext::instanceOf(const PlatformDescription& platform, const PlatformComponent& driver,
                                             const ArchElementPlace& board, const BoardPart& part)
{
    const PlatformParameter* pin = driver.pin();
    ContextInstance instance;
    instance.id = part.id;
    instance.element = str(board.element->get_id());
    instance.type = driver.name;
    instance.title = part.title;
    instance.driver = driver;
    for (const QPair<QString, QString>& value : part.values) {
        if (!driver.parameter(value.first)) continue;
        if (pin && pin->name == value.first) {
            // none: ARCH-12
            const int number = platform.pinNumber(board.definition, value.second);
            if (number < 0) continue;
            instance.values << qMakePair(value.first, QString::number(number));
            instance.sources.insert(value.first, BoardPart::path(instance.element, value.second));
            continue;
        }
        instance.values << value;
        instance.sources.insert(value.first, BoardPart::path(BoardPart::path(instance.element, part.id), value.first));
    }
    return instance;
}

ExecutionContext ExecutionContext::ofArchitecture(const PlatformDescription& platform, const ArchLayout& layout,
                                                  const ArchNets& nets)
{
    ExecutionContext context(platform);
    const BoardPins pins(layout, nets, platform);
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() != Cyberiada::elementArchElement) continue;
        const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
        const PlatformComponent* driver = platform.driver(str(element->get_element_type()));
        if (driver) context.add(instanceOf(*driver, place, pins));
        for (const BoardPart& part : place.parts) {
            const PlatformComponent* own = part.kind == BoardPart::Builtin ? nullptr : platform.driver(part.type);
            if (own && own->software) context.add(instanceOf(platform, *own, place, part));
            const PlatformInstance* builtin = part.kind == BoardPart::Builtin ? platform.instance(part.id) : nullptr;
            const PlatformComponent* hardware = builtin ? platform.driver(builtin->type) : nullptr;
            if (hardware) context.add(instanceOf(platform, *hardware, place, part));
        }
    }
    return context;
}

const ContextInstance* ExecutionContext::instance(const QString& id) const
{
    for (const ContextInstance& part : parts) {
        if (part.id == id) return &part;
    }
    return nullptr;
}
