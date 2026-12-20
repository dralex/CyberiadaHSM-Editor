/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The events and the methods of a program with their uses (docs/ARCH.md, The interface of a program)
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


#ifndef PROGRAM_INTERFACE_H
#define PROGRAM_INTERFACE_H

#include <QList>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

#include "execution_context.h"

class ArchLayout;
class ArchNets;
class ProgramCode;
struct CodeLanguage;
struct ProjectProgram;

// a program that has the name, in its triggers or its code
struct InterfaceUse {
    // of an architecture: the program, absolute, and its file name without the suffix; empty in a
    // program itself
    QString     file;
    QString     program;
    // the aliases of the event there
    QStringList aliases;
    // the elements with the name itself, one for each trigger or text
    QStringList elements;
    // the first element with the name or an alias
    QString     first;

    bool        used() const { return !first.isEmpty(); }
};

struct InterfaceRow {
    enum Kind { Alias, Event, Method, Unknown };

    Kind                kind = Event;
    // as a program writes it: START, ok.CLICK, timer.every, hal_print
    QString             name;
    // as listed: the arguments of a method by their names
    QString             text;
    // of a method as in C: "timer.every(unsigned long ms)", its result
    QString             signature;
    QString             returns;
    QString             description;
    // of an alias the event, of an unknown name the nearest one; may be empty
    QString             event;
    // empty lists for a name not in use; of a program one
    QList<InterfaceUse> uses;

    bool                used() const;
    QStringList         aliases() const;
    // the names the uses are searched by: the event and its aliases
    QStringList         names() const;
};

struct InterfaceGroup {
    enum Kind { Aliases, Parts, Platform, Typed, Unknown, Used, Component };

    Kind                  kind = Component;
    // of a component: its id and its type; of an architecture the id of its block
    QString               id;
    QString               type;
    QString               title;
    QString               description;
    QString               element;
    // of a board: the programs it runs
    QStringList           programs;
    QList<InterfaceRow>   rows;
    QList<InterfaceGroup> groups;
};

// What a program may use and does, computed when asked; a value, no GUI
class ProgramInterface {
public:
    ProgramInterface() = default;

    static ProgramInterface ofProgram(const PlatformDescription& platform, const Cyberiada::StateMachine* machine,
                                      const CodeLanguage* language);
    // programs: those its boards run, read already
    static ProgramInterface ofArchitecture(const PlatformDescription& platform, const ArchLayout& layout,
                                           const ArchNets& nets, const QList<ProjectProgram>& programs);

    const QList<InterfaceGroup>& groups() const { return m_groups; }
    // the event or the method of the name, an alias aside; nullptr for none
    const InterfaceRow*          row(const QString& name) const;

private:
    QList<InterfaceGroup> m_groups;
};

#endif
