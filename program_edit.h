/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of the events of a program and of its names of them (docs/ARCH.md, The interface of a program)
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


#ifndef PROGRAM_EDIT_H
#define PROGRAM_EDIT_H

#include <QCoreApplication>
#include <QString>

#include "cyberiadamlpp.h"

class CyberiadaSMModel;
struct PlatformDescription;

// The edits of one machine, each one undo step; a refused one changes nothing and tells why.
// No GUI: the Interface dock and the batch verbs call them
class ProgramEdit {
    Q_DECLARE_TR_FUNCTIONS(ProgramEdit)
public:
    // platform: of the program, not readable without a description
    ProgramEdit(CyberiadaSMModel* model, const PlatformDescription& platform, const Cyberiada::ID& machine);

    // the machine of an element, the first one of the document for none
    static Cyberiada::ID machineOf(const CyberiadaSMModel* model, const Cyberiada::Element* element);

    // the trigger of a transition, a new internal transition of a state
    bool insertEvent(Cyberiada::Element* element, const QString& name, QString* error);
    // use: the triggers of the event take the alias
    bool newAlias(const QString& name, const QString& event, bool use, QString* error);
    // the triggers with the alias too
    bool renameAlias(const QString& name, const QString& newName, QString* error);
    bool setAlias(const QString& name, const QString& event, QString* error);
    // its triggers get the event back
    bool deleteAlias(const QString& name, QString* error);
    // why the event cannot be named by the alias, empty when it can
    QString eventProblem(const QString& event, const QString& alias) const;
    // in the triggers
    bool replaceEvent(const QString& event, const QString& newEvent, QString* error);

    // a comment of a new component, the last one of the machine
    static bool newComponent(CyberiadaSMModel* model, const Cyberiada::ID& machine, const QString& id, const QString& body);
    // a formal comment of the title, the last one of the machine
    static bool newFormalComment(CyberiadaSMModel* model, const Cyberiada::ID& machine, const QString& title,
                                 const QString& body);
    // the line appended to the formal comment of the title of the machine, made when missing
    static bool appendToSection(CyberiadaSMModel* model, const Cyberiada::ID& machine, const QString& title,
                                const QString& line);
    // the title of the comment of a component
    static QString componentTitle(const QString& id);

private:
    Cyberiada::StateMachine* stateMachine() const;
    // the comment of the aliases with the record of the name, nullptr for none; any: without it
    Cyberiada::Comment*      aliasComment(const QString& name, bool any = false) const;
    QString                  eventOf(const QString& alias) const;
    bool                     editable(QString* error) const;
    bool                     updateBody(Cyberiada::Comment* comment, const QString& body);
    bool                     replaceTriggers(const QString& event, const QString& newEvent);

    CyberiadaSMModel*          model;
    const PlatformDescription& platform;
    Cyberiada::ID              machine;
};

#endif
