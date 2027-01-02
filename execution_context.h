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

#include <QCoreApplication>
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
struct BoardPart;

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
    Q_DECLARE_TR_FUNCTIONS(BoardPins)
public:
    BoardPins(const ArchLayout& layout, const ArchNets& nets, const PlatformDescription& platform);

    // the pins a port is on: those of its net, else of a device those behind the parts in series
    // with it (D2 - R1 - LED), never through a supply or the ground (ARCH-extension 4.5)
    QList<BoardPin> of(const ArchElementPlace& place, const QString& port) const;
    // the first of the ports on exactly one pin, null for none; its pin
    QString         port(const ArchElementPlace& place, const QStringList& ports, BoardPin* pin) const;
    // the supply a port is on: PORT_KIND_POWER or PORT_KIND_GROUND of its net, else of a device
    // the only one behind the parts in series; empty for none and for both
    QString         supply(const ArchElementPlace& place, const QString& port) const;
    // what drives or takes the pin of the board: the driven elements wired to it (lamp.anode), the
    // built-ins the board uses (led13)
    static QStringList users(const ArchLayout& layout, const ArchNets& nets, const PlatformDescription& platform,
                             const QString& board, const QString& pin);
    // the nets a port of any element is joined with through the parts in series, its own first, up
    // to a pin or a supply; a pin asked itself goes on to the parts behind it. The parts passed to each
    struct Joined {
        int         net;
        QStringList through;
    };
    QList<Joined>   joined(const QString& element, const QString& port) const;
    // the numbered pins of a net
    QList<BoardPin> pinsOf(int net) const { return pins.value(net); }
    // of a bus port of a block diagram (I2C): the pins of the board's bus port it is linked to, in
    // the order of its members, none when it is linked to none (ARCH-12)
    QList<BoardPin> bus(const ArchElementPlace& place, const QString& port) const;
    // the first row that holds, nullptr when the wiring tells no value; why, in words
    const PlatformWiring* wiring(const ArchElementPlace& place, const PlatformParameter& parameter,
                                 QString* reason) const;

private:
    // the nets a port is on in their order: its own, of a device those behind the parts in
    // series too, up to a pin, a supply or the ground
    QList<int>      reached(const ArchElementPlace& place, const QString& port) const;

    const ArchNets& nets;
    // of a block diagram: no wiring
    bool            block = false;
    QHash<int, QList<BoardPin>> pins;
    // the net of a bus port of a board to the pins of its members
    QHash<int, QList<BoardPin>> buses;
    // a net to the nets behind its series parts, with those parts
    QHash<int, QList<QPair<int, QString>>> behind;
};

// a part the program uses by its name: keyOk, led13
struct ContextInstance {
    QString           id;
    QString           type;
    QString           title;
    // of the platform, declared in the program or not
    bool              builtin = false;
    PlatformComponent driver;
    // the values set, as written; the pins and the active level of an architecture by its nets
    NamedValues       values;
    // of an architecture: where a value comes from, uno.D4
    QHash<QString, QString> sources;
    // the comment, the element or the board of a timer, a port and a built-in; empty for a built-in
    // not declared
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
    // the component of the names the author gives the events: START/ ok.CLICK (hsm-to-c D41)
    static bool isAliases(const QString& type);
    // the records of a component that are no values of it: type, priority, shared
    static bool isServiceRecord(const QString& name);
    // the aliases of a machine with their events, in the order of the document
    static NamedValues aliases(const Cyberiada::ElementCollection* machine);
    // the body of a component with the value of a parameter; the other text stays as written
    static QString withValue(const QString& body, const QString& name, const QString& value);
    // the name/ value lines of a body of a component, the type too
    static NamedValues valuesOf(const QString& body);
    // the same with a parameter of another name, the value kept, and without the parameter
    static QString withName(const QString& body, const QString& name, const QString& newName);
    static QString withoutValue(const QString& body, const QString& name);

    static ExecutionContext ofProgram(const PlatformDescription& platform,
                                      const Cyberiada::ElementCollection* machine);
    static ExecutionContext ofArchitecture(const PlatformDescription& platform, const ArchLayout& layout,
                                           const ArchNets& nets);
    // what the programs see of a driven element; its type has a driver. A block diagram has no wiring:
    // the values of it (activeLow/) come from the element of the circuit implementing it, wired, else none
    static ContextInstance instanceOf(const PlatformComponent& driver, const ArchElementPlace& place,
                                      const BoardPins& pins, const ArchElementPlace* wired = nullptr,
                                      const BoardPins* wiredPins = nullptr);
    // of a timer or a port of the board: the pin of a port by its number
    static ContextInstance instanceOf(const PlatformDescription& platform, const PlatformComponent& driver,
                                      const ArchElementPlace& board, const BoardPart& part);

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
