/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The architecture a program tells of itself (docs/ARCH.md, The implicit view)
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

#ifndef IMPLICIT_ARCHITECTURE_H
#define IMPLICIT_ARCHITECTURE_H

#include <QCoreApplication>
#include <QList>
#include <QPair>
#include <QString>

#include "arch_layout.h"
#include "execution_context.h"

class ArchEditor;
class CyberiadaSMModel;

// No GUI: the board of the platform, an element per part of the program and the wires its
// values tell (EDIT-ARCH-16), made by the edits of ArchEditor
class ImplicitArchitecture {
    Q_DECLARE_TR_FUNCTIONS(ImplicitArchitecture)
public:
    // what the program has and the document has not: fan1, display.address
    struct Missing {
        QString part;
        QString reason;
    };

    // the element type of the board of the program's platform; empty: it has no view
    static QString boardOf(const Cyberiada::Document* program);
    // an element of the architecture of the file runs the program
    static bool runs(const Cyberiada::Document* architecture, const QString& file, const QString& program)
                { return !runner(architecture, file, program).isEmpty(); }
    // the id of that element, empty without one
    static QString runner(const Cyberiada::Document* architecture, const QString& file, const QString& program);

    // <program>-arch.graphml beside it
    static QString defaultFile(const QString& program);
    // why a new architecture cannot be written there; empty when it can
    static QString fileProblem(const QString& file);

    // the empty model becomes the architecture; file: of the program, empty for one not saved;
    // run: its path as the architecture names it, empty for none
    bool make(CyberiadaSMModel* model, const ArchMetrics& metrics, const Cyberiada::Document* program,
              const QString& file, const QString& run, QString* error);
    const QList<Missing>& missing() const { return m_missing; }

    // a part placed beside a board: a port of it to a pin of the board
    struct Beside {
        QString     id;
        QList<QPair<QString, QString>> wires;
    };
    // the parts in rows and columns round the board, each at the side of its first pin (Sync
    // Schemes... and Create Circuit... too)
    static void place(CyberiadaSMModel* model, const ArchMetrics& metrics, ArchEditor* editor, const QString& board,
                      const QList<Beside>& parts);

private:
    struct Part: Beside {
        QString     type;
        QString     title;
        NamedValues parameters;
    };

    void read(const PlatformDescription& platform, const ElementDefinition& board,
              const Cyberiada::StateMachine* machine);
    void readPart(const PlatformDescription& platform, const ElementDefinition& board,
                  const PlatformComponent& driver, const ProgramComponent& component);
    void fill(ArchEditor* editor, const QString& board, const PlatformDescription& platform);

    QList<Part>    parts;
    // the built-ins, the timers and the ports of the board
    QList<BoardPart> boardParts;
    // <component>.<parameter> of the modules the board does not draw
    NamedValues    settings;
    QList<Missing> m_missing;
};

#endif
