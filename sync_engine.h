/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What the architecture and the data change in the programs (docs/ARCH.md, SyncEngine)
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

#ifndef SYNC_ENGINE_H
#define SYNC_ENGINE_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>

#include "element_library.h"
#include "execution_context.h"
#include "project_files.h"

class CyberiadaSMModel;
struct ArchMetrics;

// a change of a program or, of a built-in, a timer and a port, of its board: the row of Sync Configuration... and the
// finding PROG-4 or DATA-10
struct SyncRow {
    Q_DECLARE_TR_FUNCTIONS(SyncRow)
public:
    enum Kind {
        valueChange,    // a line of a component
        newInstance,
        renamedInstance
    };

    Kind        kind = valueChange;
    // the rule of the finding
    QString     rule;
    // absolute
    QString     program;
    // the architecture a part of the program goes to, absolute, and its board; empty of a change of
    // the program
    QString     architecture;
    QString     board;
    // the file changed, relative to the folder of the project
    QString     label;
    // the machine a new comment goes to
    QString     machine;
    // the comment of the component, empty when the program has none
    QString     element;
    // where the finding is told: the comment, else the code that uses the name
    QString     place;
    // the name in the program, of a new instance the one it gets
    QString     component;
    QString     type;
    QString     parameter;
    // empty for none
    QString     now;
    QString     next;
    // in words, and the file it is in
    QString     source;
    QString     origin;
    // the lines of a new instance but its type
    NamedValues values;
    // the program names the new instance
    bool        used = true;
    // why the row cannot be applied, empty when it can
    QString     problem;

    // the one the row changes
    const QString& file() const { return architecture.isEmpty() ? program : architecture; }
    bool        ticked() const { return used && problem.isEmpty(); }
    // the column Parameter: the name, (new) or (renamed)
    QString     parameterText() const;
    // the text of the finding
    QString     message() const;
};

// an instance of the program the architecture has no element of; never removed
struct SyncExtra {
    QString program;
    QString element;
    QString component;
    QString type;
};

// No GUI; computed at the construction over files already read
class SyncEngine {
    Q_DECLARE_TR_FUNCTIONS(SyncEngine)
public:
    explicit SyncEngine(ProjectFiles& files);

    // the rule of a line of the constants of the data
    static const char* const RULE_CONSTANTS;

    // in the order of the programs of the project
    const QList<SyncRow>&   rows() const { return m_rows; }
    const QList<SyncExtra>& extras() const { return m_extras; }
    // every line of the constants of the data the programs use, those in force too
    const QList<SyncRow>&   constantLines() const { return m_constantLines; }

    // the rows of one file as one undo step of its model
    static bool             apply(CyberiadaSMModel* model, const ArchMetrics& metrics, const QList<SyncRow>& rows);

private:
    // a value the project gives
    struct Wanted {
        QString name;
        QString value;
        QString source;
        QString origin;
        // two architectures differ
        QString problem;
    };
    // a component as the architectures want it
    struct WantedComponent {
        QString                 id;
        QString                 type;
        QString                 origin;
        QString                 problem;
        // of a timer and a port: uno.blink
        QString                 path;
        // a part, else a built-in, in the program without a comment too
        bool                    instance = true;
        // the board uses it, beside its settings
        bool                    onBoard = false;
        QList<Wanted>           values;
        // a value equal to the default is written only over another one
        QHash<QString, QString> defaults;
        // the parameters that are pins
        QStringList             pins;
    };
    // an architecture that runs the program, its first board that does and the parts there
    struct Runner {
        QString                 file;
        QString                 board;
        ElementDefinition       definition;
        QStringList             parts;
    };
    struct WantedProgram {
        PlatformDescription     platform;
        QList<WantedComponent>  components;
        QList<Runner>           runners;
    };
    // a component comment of a program
    struct Component: public ProgramComponent {
        QString                 machine;
    };

    void                    architecture(const QString& file);
    static bool             uses(const ProjectProgram& program, const PlatformDescription& platform, const QString& id);
    static WantedComponent  wantedInstance(const ContextInstance& instance, const QString& origin, const QString& path);
    void                    want(WantedProgram* program, const WantedComponent& component);
    void                    program(const ProjectProgram& program);
    void                    instances(const ProjectProgram& program, const WantedProgram& wanted,
                                      const QList<Component>& found, SyncRow row);
    // the timers, the ports and the built-ins of the program its architectures have not
    void                    boardParts(const ProjectProgram& program, const WantedProgram& wanted,
                                       const QList<const Component*>& software, const QList<Component>& found);
    void                    values(const WantedComponent& wanted, const Component* found, SyncRow row);
    void                    constants(const ProjectProgram& program, const QStringList& machines, SyncRow row);

    ProjectFiles&           files;
    QHash<QString, WantedProgram> wantedPrograms;
    QList<SyncRow>          m_rows;
    QList<SyncRow>          m_constantLines;
    // of the architectures, after those of the programs
    QList<SyncRow>          m_boardRows;
    QList<SyncExtra>        m_extras;
};

#endif
