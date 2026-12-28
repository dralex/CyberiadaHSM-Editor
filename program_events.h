/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The events a program may wait for and its names of them (docs/ARCH.md, The interface of a program)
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


#ifndef PROGRAM_EVENTS_H
#define PROGRAM_EVENTS_H

#include <QCoreApplication>
#include <QHash>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

#include "execution_context.h"

// The events of one machine: of the modules, of the parts and typed in (hsm-to-c D37), with the
// aliases of the author (D41). A value, no GUI
class ProgramEvents {
    Q_DECLARE_TR_FUNCTIONS(ProgramEvents)
public:
    enum Raised {
        raised,
        // <id>.<EVENT> of no part of the program, of a part without the event
        noPart,
        noEvent,
        // a plain name of no module, not typed in
        nobody,
        // of a pin that is a port of the program
        pinTaken
    };

    // of a platform without a description the aliases and the events typed in are unknown too
    ProgramEvents(const PlatformDescription& platform, const Cyberiada::ElementCollection* machine);

    const ExecutionContext& context() const { return m_context; }
    // the modules, the parts, those typed in
    const QStringList&      names() const { return m_names; }
    // the names of events/, the modules that read them
    const QStringList&      typed() const { return m_typed; }
    const QStringList&      readers() const { return m_readers; }
    const NamedValues&      aliases() const { return m_aliases; }

    // a trigger of any event, of one without a handler or without an event
    static bool             isSpecial(const QString& event);
    Raised                  source(const QString& event) const;
    // the port on the pin the event of a module is of, null for none; pin: its number
    const ContextInstance*  portOf(const QString& event, QString* pin = nullptr) const;
    // the event of the closest spelling, empty when none is close
    QString                 nearest(const QString& event) const;
    // the nearest of the names to a misspelt one, empty for none near enough
    static QString          nearestOf(const QString& name, const QStringList& names);
    // why the name cannot be an alias, empty when it can; another: the alias it replaces
    QString                 aliasProblem(const QString& name, const QString& another = QString()) const;
    // the names of a value of an alias: one is right
    static QStringList      eventsOf(const QString& value);

private:
    ExecutionContext        m_context;
    QStringList             m_names;
    QStringList             m_typed;
    QStringList             m_readers;
    NamedValues             m_aliases;
    // a plain event to its module
    QHash<QString, QString> modules;
    // an event of a pin to its number
    QHash<QString, QString> pins;
    // an event typed in to the component that lists it
    QHash<QString, QString> listed;
};

#endif
