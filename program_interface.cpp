/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The events and the methods of a program with their uses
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

#include <QFileInfo>

#include "program_interface.h"
#include "arch_layout.h"
#include "cyberiada_constants.h"
#include "program_code.h"
#include "program_events.h"
#include "project_files.h"

namespace {

// a program and the code of its machines
struct Code {
    QString                   file;
    QString                   program;
    QList<const ProgramCode*> machines;
};

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// the uses of a name in the programs, those of none left out
QList<InterfaceUse> usesOf(const QList<Code>& programs, const QString& name, bool event)
{
    QList<InterfaceUse> uses;
    for (const Code& program : programs) {
        InterfaceUse use;
        use.file = program.file;
        use.program = program.program;
        for (const ProgramCode* code : program.machines) {
            use.elements += event ? code->triggerElements(name) : code->callElements(name);
            if (!event) continue;
            for (const QPair<QString, QString>& alias : code->aliases()) {
                if (alias.second != name) continue;
                use.aliases << alias.first;
                const QStringList elements = code->triggerElements(alias.first);
                if (use.first.isEmpty() && !elements.isEmpty()) use.first = elements.first();
            }
        }
        if (!use.elements.isEmpty()) use.first = use.elements.first();
        if (use.used() || !use.aliases.isEmpty()) uses << use;
    }
    return uses;
}

// "unsigned long ms" is ms
QString argumentName(const QString& parameter)
{
    int from = parameter.size();
    while (from > 0 && (parameter.at(from - 1).isLetterOrNumber() || parameter.at(from - 1) == '_')) from--;
    return from == parameter.size() ? parameter : parameter.mid(from);
}

// owner: of an instance and of the object of a module, empty for plain names
InterfaceGroup component(const PlatformComponent& c, const QString& owner, const QList<Code>& programs)
{
    InterfaceGroup group;
    group.description = c.description;
    for (const PlatformEvent& e : c.events) {
        InterfaceRow row;
        row.kind = InterfaceRow::Event;
        row.name = row.text = owner.isEmpty() ? e.name : owner + "." + e.name;
        row.description = e.description;
        row.uses = usesOf(programs, row.name, true);
        group.rows << row;
    }
    for (const PlatformMethod& m : c.methods) {
        const QString object = owner.isEmpty() && m.object ? c.name : owner;
        const QString prefix = object.isEmpty() ? QString() : object + ".";
        QStringList arguments;
        for (const QString& parameter : m.parameters) arguments << argumentName(parameter);
        InterfaceRow row;
        row.kind = InterfaceRow::Method;
        row.name = prefix + m.name;
        row.text = row.name + "(" + arguments.join(", ") + ")";
        row.signature = prefix + m.signature();
        row.returns = m.returns;
        row.description = m.description;
        row.uses = usesOf(programs, row.name, false);
        group.rows << row;
    }
    return group;
}

InterfaceGroup instance(const ContextInstance& i, const QList<Code>& programs)
{
    InterfaceGroup group = component(i.driver, i.id, programs);
    group.id = i.id;
    group.type = i.type;
    group.title = i.title;
    group.element = i.element;
    return group;
}

// a plain name of a module is of one group: the one a program declares again
InterfaceGroup module(const PlatformComponent& m, const QList<Code>& programs)
{
    InterfaceGroup group = component(m, QString(), programs);
    group.id = m.name;
    return group;
}

InterfaceGroup section(InterfaceGroup::Kind kind, const QString& type = QString())
{
    InterfaceGroup group;
    group.kind = kind;
    group.type = type;
    return group;
}

void collect(const QList<InterfaceGroup>& groups, const QString& name, const InterfaceRow** found)
{
    for (const InterfaceGroup& group : groups) {
        for (const InterfaceRow& row : group.rows) {
            if (!*found && row.name == name && row.kind != InterfaceRow::Alias) *found = &row;
        }
        if (!*found) collect(group.groups, name, found);
    }
}

} // namespace

bool InterfaceRow::used() const
{
    return std::any_of(uses.begin(), uses.end(), [](const InterfaceUse& use) { return use.used(); });
}

QStringList InterfaceRow::aliases() const
{
    QStringList list;
    for (const InterfaceUse& use : uses) {
        for (const QString& alias : use.aliases) {
            if (!list.contains(alias)) list << alias;
        }
    }
    return list;
}

QStringList InterfaceRow::names() const
{
    return QStringList(name) + aliases();
}

ProgramInterface ProgramInterface::ofProgram(const PlatformDescription& platform, const Cyberiada::StateMachine* machine,
                                             const CodeLanguage* language)
{
    const ProgramCode code(machine, language);
    const ProgramEvents events(platform, machine);
    Code self;
    self.machines << &code;
    const QList<Code> programs{ self };
    ProgramInterface result;

    InterfaceGroup aliases = section(InterfaceGroup::Aliases);
    for (const QPair<QString, QString>& alias : code.aliases()) {
        InterfaceRow row;
        row.kind = InterfaceRow::Alias;
        row.name = row.text = alias.first;
        row.event = alias.second;
        row.uses = usesOf(programs, alias.first, true);
        aliases.rows << row;
    }
    result.m_groups << aliases;

    auto plain = [&programs](const QString& name, InterfaceRow::Kind kind) {
        InterfaceRow row;
        row.kind = kind;
        row.name = row.text = name;
        row.uses = usesOf(programs, name, true);
        return row;
    };
    QStringList own;
    for (const QPair<QString, QString>& alias : code.aliases()) own << alias.first;
    if (!platform.readable) {
        InterfaceGroup used = section(InterfaceGroup::Used);
        for (const QString& name : code.triggerNames()) {
            if (!own.contains(name) && !ProgramEvents::isSpecial(name)) used.rows << plain(name, InterfaceRow::Event);
        }
        result.m_groups << used;
    } else {
        InterfaceGroup parts = section(InterfaceGroup::Parts), rest = section(InterfaceGroup::Platform, platform.id);
        for (const PlatformComponent& m : platform.modules) rest.groups << module(m, programs);
        for (const ContextInstance& i : events.context().instances()) {
            (i.builtin && i.element.isEmpty() ? rest : parts).groups << instance(i, programs);
        }
        InterfaceGroup typed = section(InterfaceGroup::Typed, events.readers().join(", "));
        for (const QString& name : events.typed()) typed.rows << plain(name, InterfaceRow::Event);
        InterfaceGroup unknown = section(InterfaceGroup::Unknown);
        for (const QString& name : code.triggerNames()) {
            if (own.contains(name) || ProgramEvents::isSpecial(name) || events.source(name) == ProgramEvents::raised) continue;
            InterfaceRow row = plain(name, InterfaceRow::Unknown);
            row.event = events.nearest(name);
            unknown.rows << row;
        }
        result.m_groups << parts << rest << typed << unknown;
    }
    result.m_groups.erase(std::remove_if(result.m_groups.begin(), result.m_groups.end(), [](const InterfaceGroup& g) {
        return g.rows.isEmpty() && g.groups.isEmpty();
    }), result.m_groups.end());
    return result;
}

ProgramInterface ProgramInterface::ofArchitecture(const PlatformDescription& platform, const ArchLayout& layout,
                                                  const ArchNets& nets, const QList<ProjectProgram>& programs)
{
    ProgramInterface result;
    if (!platform.readable) return result;
    QList<Code> codes;
    for (const ProjectProgram& p : programs) {
        Code code;
        code.file = p.file;
        code.program = QFileInfo(p.file).completeBaseName();
        for (const ProgramCode& machine : p.machines) code.machines << &machine;
        codes << code;
    }
    const ExecutionContext context = ExecutionContext::ofArchitecture(platform, layout, nets);
    QList<InterfaceGroup> devices, boards;
    InterfaceGroup rest = section(InterfaceGroup::Platform, platform.id);
    for (const PlatformComponent& m : platform.modules) rest.groups << module(m, codes);
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() != Cyberiada::elementArchElement) continue;
        const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
        const QString run = str(element->get_run());
        if (place.definition.kind != ELEMENT_KIND_BOARD) continue;
        InterfaceGroup board;
        board.id = board.element = str(element->get_id());
        board.type = str(element->get_element_type());
        board.title = str(element->get_title());
        if (!run.isEmpty()) board.programs << QFileInfo(run).completeBaseName();
        boards << board;
    }
    for (const ContextInstance& i : context.instances()) {
        const InterfaceGroup group = instance(i, codes);
        auto board = std::find_if(boards.begin(), boards.end(), [&i](const InterfaceGroup& b) { return b.id == i.element; });
        if (i.builtin && i.element.isEmpty()) rest.groups << group;
        else if (board != boards.end()) board->groups << group;
        else devices << group;
    }
    result.m_groups = devices + boards;
    result.m_groups << rest;
    return result;
}

const InterfaceRow* ProgramInterface::row(const QString& name) const
{
    const InterfaceRow* found = nullptr;
    collect(m_groups, name, &found);
    return found;
}
