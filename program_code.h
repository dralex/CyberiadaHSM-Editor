/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The names in the code of a program (docs/ARCH.md, DataModel)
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

#ifndef PROGRAM_CODE_H
#define PROGRAM_CODE_H

#include <QHash>
#include <QString>

#include "cyberiadamlpp.h"

#include "execution_context.h"

struct CodeLanguage;

// the code of a state machine: the actions, the guards and the formal comments that are no
// components, without the comments and the strings of the language
class ProgramCode {
public:
    // a variable of the code
    struct Declaration {
        // long, unsigned long, int [], int *
        QString type;
        // the id of the element with the text
        QString element;
    };

    // language: of the program, nullptr for an unknown one, whose texts are taken whole
    ProgramCode(const Cyberiada::StateMachine* machine, const CodeLanguage* language);

    // the id of the first element whose code has the name; null for none
    QString                element(const QString& name) const { return names.value(name); }
    bool                   uses(const QString& name) const { return names.contains(name); }
    // the code or a trigger names the part: ok.pressed(), ok.CLICK
    bool                   usesPart(const QString& id) const { return uses(id) || parts.contains(id); }
    // where it does first, empty for nowhere
    QString                partElement(const QString& id) const { return uses(id) ? element(id) : parts.value(id); }
    // where a built-in of the platform is used: by its name or, of a module, by one of its functions
    // or events; empty for nowhere
    QString                componentElement(const PlatformDescription& platform, const QString& id) const;
    // nullptr for a name the code declares not; read in a program of C
    const Declaration*     declaration(const QString& name) const;
    // the id of the first element that prints the name in the header of a table: "# t_ms;N"; null
    // for none
    QString                columnElement(const QString& name) const { return columns.value(name); }
    // the event of a trigger: without its parameters, of an alias the event it names
    static QString         eventName(const QString& trigger);
    QString                event(const QString& trigger) const;
    // the names of the triggers as written, each once, in the order of the document
    const QStringList&     triggerNames() const { return triggers; }
    // the elements of the triggers of the name as written, one for each trigger
    QStringList            triggerElements(const QString& name) const { return triggered.value(name); }
    // the elements that call a method (timer.every) or a function, one for each text that does
    QStringList            callElements(const QString& name) const { return called.value(name); }
    const NamedValues&     aliases() const { return aliasNames; }
    // the component of the constants, nullptr without one
    const ProgramComponent* constants() const { return hasConstants ? &constantLines : nullptr; }

private:
    void                   collect(const Cyberiada::ElementCollection* parent);
    void                   add(const QString& text, const Cyberiada::Element* element);
    void                   declarations(const QString& code, const QString& element);
    void                   tableHeader(const QString& string, const QString& element);

    const CodeLanguage*         language;
    QHash<QString, QString>     names;
    QHash<QString, QString>     columns;
    // of the events of the triggers, with the first element; those of no part as a whole
    QHash<QString, QString>     parts;
    QHash<QString, QString>     events;
    QStringList                 triggers;
    QHash<QString, QStringList> triggered;
    QHash<QString, QStringList> called;
    NamedValues                 aliasNames;
    QHash<QString, Declaration> declared;
    // the names declared in a function, hidden by one of the program
    QHash<QString, Declaration> local;
    bool                        hasConstants = false;
    ProgramComponent            constantLines;
};

#endif
