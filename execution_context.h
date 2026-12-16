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


#ifndef EXECUTION_CONTEXT_H
#define EXECUTION_CONTEXT_H

#include <QHash>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

#include "platform_catalog.h"

class ArchLayout;
class ArchNets;
struct ArchElementPlace;

typedef QList<QPair<QString, QString>> NamedValues;

// a numbered pin of a board in a net
struct BoardPin {
    QString     element;
    QString     port;
    // the platform's when it numbers the pin itself, else the definition's
    int         number = -1;
    QStringList capabilities;

    QString text() const { return element + "." + port; }
};

// the numbered board pins of the nets of an architecture
class BoardPins {
public:
    BoardPins(const ArchLayout& layout, const ArchNets& nets, const PlatformDescription& platform);

    // the pins a port is on: those of its net, else of a device those behind the parts in series
    // with it (D2 - R1 - LED), never through a supply or the ground (ARCH-extension 4.5)
    QList<BoardPin> of(const ArchElementPlace& place, const QString& port) const;

private:
    const ArchNets& nets;
    QHash<int, QList<BoardPin>> pins;
    // a net to the nets behind its series parts
    QHash<int, QList<int>> behind;
};

// a part the program uses by its name: keyOk, led13
struct ContextInstance {
    QString           id;
    QString           type;
    QString           title;
    // of the platform, declared in the program or not
    bool              builtin = false;
    PlatformComponent driver;
    // the values set, as written; the pins of an architecture by its nets
    NamedValues       values;
    // the comment or the element; empty for a built-in not declared
    QString           element;
};

// a CGML_COMPONENT of a program
struct ProgramComponent {
    QString     id;
    QString     type;
    NamedValues values;
    // the id of the comment
    QString     element;
};

// computed when asked, never stored; a value
class ExecutionContext {
public:
    // the platform the document names, with the project HAL of the file; not readable when the
    // platform has no description or is of another language than the document's
    static PlatformDescription platformOf(const Cyberiada::Document* document, const QString& file);
    // platformOf() is readable but for the project HAL, which is not read
    static bool described(const Cyberiada::Document* document);
    // the component comments of a machine, those of its states included
    static QList<ProgramComponent> components(const Cyberiada::ElementCollection* machine);
    // the component type open to any constant of the program
    static bool isConstants(const QString& type);

    static ExecutionContext ofProgram(const PlatformDescription& platform,
                                      const Cyberiada::ElementCollection* machine);
    static ExecutionContext ofArchitecture(const PlatformDescription& platform, const ArchLayout& layout,
                                           const ArchNets& nets);
    // what the programs see of a driven element; its type has a driver
    static ContextInstance instanceOf(const PlatformComponent& driver, const ArchElementPlace& place,
                                      const BoardPins& pins);

    // the built-ins of the platform, then the instances in the order of the document
    // a copy (shared data): the context is often a temporary
    QList<ContextInstance> instances() const { return parts; }
    const ContextInstance* instance(const QString& id) const;
    const PlatformDescription& platform() const { return description; }

private:
    explicit ExecutionContext(const PlatformDescription& platform);
    void add(const ContextInstance& instance);

    PlatformDescription    description;
    QList<ContextInstance> parts;
};

#endif
