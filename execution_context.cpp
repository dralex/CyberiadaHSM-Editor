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


#include <QRegularExpression>

#include "execution_context.h"
#include "arch_layout.h"
#include "cyberiada_constants.h"

namespace {

const char* const TYPE_PARAMETER = "type";
const char* const TITLE_PARAMETER = "name";
const char* const CONSTANTS_TYPE = "constants";

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// the "name/ value" parameters of a component body, parted by blank lines (PNST 1044 6.9)
NamedValues bodyValues(const QString& body)
{
    static const QRegularExpression blank("\\r?\\n[ \\t]*\\r?\\n");
    NamedValues values;
    for (const QString& block : body.split(blank)) {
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
    nets(nets)
{
    for (const ArchElementPlace& place : layout.elements()) {
        if (!place.known) continue;
        const QStringList& series = place.definition.series;
        if (!series.isEmpty()) {
            const QString part = str(place.element->get_id());
            const int a = nets.portNet(part, series.first()), b = nets.portNet(part, series.last());
            if (a >= 0 && b >= 0 && a != b) {
                behind[a] << b;
                behind[b] << a;
            }
        }
        if (place.definition.kind != ELEMENT_KIND_BOARD) continue;
        const bool own = place.definition.id == platform.board;
        const QString id = str(place.element->get_id());
        for (const ArchPortPlace& port : place.ports) {
            BoardPin pin;
            pin.number = own ? platform.pins.value(port.name, port.definition.number) : port.definition.number;
            if (pin.number < 0) continue;
            pin.element = id;
            pin.port = port.name;
            pin.capabilities = port.definition.capabilities;
            pins[nets.portNet(id, port.name)] << pin;
        }
    }
}

QList<BoardPin> BoardPins::of(const ArchElementPlace& place, const QString& port) const
{
    QList<BoardPin> found;
    const int start = nets.portNet(str(place.element->get_id()), port);
    if (start < 0) return found;
    const bool device = place.definition.kind == ELEMENT_KIND_DEVICE;
    QList<int> reached;
    reached << start;
    for (int i = 0; i < reached.size(); i++) {
        const int net = reached.at(i);
        // a pin ends the way: what is behind it is of its own
        found << pins.value(net);
        if (!device || pins.contains(net)) continue;
        const QString kind = nets.kind(net);
        if (kind == PORT_KIND_POWER || kind == PORT_KIND_GROUND) continue;
        for (int next : behind.value(net)) {
            if (!reached.contains(next)) reached << next;
        }
    }
    return found;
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
                                             const BoardPins& pins)
{
    const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
    ContextInstance instance;
    instance.id = instance.element = str(element->get_id());
    instance.type = driver.name;
    instance.title = str(element->get_title());
    instance.driver = driver;
    for (const PlatformParameter& parameter : driver.parameters) {
        if (parameter.port.isEmpty()) {
            const std::string name = parameter.name.toStdString();
            if (element->has_record(name)) instance.values << qMakePair(parameter.name, str(element->get_record(name)));
            continue;
        }
        const QList<BoardPin> found = pins.of(place, parameter.port);
        if (found.size() == 1) instance.values << qMakePair(parameter.name, QString::number(found.first().number));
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
