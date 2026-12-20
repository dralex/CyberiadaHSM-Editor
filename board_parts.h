/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The timers of a board: its parts of no hardware (docs/ARCH.md, The timers of a board)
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


#ifndef BOARD_PARTS_H
#define BOARD_PARTS_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

struct ElementDefinition;
struct PlatformDescription;

// what a board gives its programs: a built-in component (serial, led13), a timer, a port on one
// of its pins (in15 on A1). Its declaration is the records <id>.type/, <id>.name/,
// <id>.description/ and <id>.<parameter>/ of the board (ARCH-extension 4.4)
struct BoardPart {
    enum Kind { Builtin, Timer, Port };

    Kind    kind = Timer;
    QString id;
    QString type;
    QString title;
    QString description;
    // the parameters of the driver as written
    QList<QPair<QString, QString>> values;

    // empty for none
    QString                 value(const QString& name) const;
    // of a port: the name of its pin
    QString                 pin() const { return value(PIN); }

    // those declared by a type, in the order of the records
    static QList<BoardPart> of(const Cyberiada::ArchElement* board);
    // told by the platform what they are, with the built-ins that have settings and no type (the
    // files before 0.6 of the format)
    static QList<BoardPart> of(const Cyberiada::ArchElement* board, const ElementDefinition& definition,
                               const PlatformDescription& platform);
    static const BoardPart* find(const QList<BoardPart>& parts, const QString& id);
    // <board>.<id>, as the verbs and the selection name it
    static QString          path(const QString& board, const QString& id);
    // the part and the field of a record, false when its name has no dot
    static bool             split(const QString& record, QString* part, QString* field);
    // a record of the part changed, or put beside its other ones: the type first, the title after it
    static void             set(Cyberiada::ArchElement* board, const QString& id, const QString& field,
                                const QString& value);
    static void             rename(Cyberiada::ArchElement* board, const QString& id, const QString& newId);
    static void             remove(Cyberiada::ArchElement* board, const QString& id);

    // "PWM output" of pwm-out: what a port is for; another type by its name
    static QString          useTitle(const QString& type);

    static const char* const PIN;
};

// a block of the hardware of a board, gray until the system uses its component (EDIT-ARCH-33)
struct BoardHardware {
    // the component of the platform, serial; empty for hardware no program sees
    QString     id;
    // its type in the declaration
    QString     type;
    // of the hardware in the interface language, of all the blocks of the component
    QString     title;
    // the pins of the board it takes
    QStringList ports;
    bool        used = false;

    // in the order of the definition, a block a component
    static QList<BoardHardware> of(const ElementDefinition& definition, const PlatformDescription& platform,
                                   const QList<BoardPart>& parts);
    static const BoardHardware* find(const QList<BoardHardware>& hardware, const QString& id);
    // the type a declaration of the component has: the module, the type of the instance; empty for
    // no component
    static QString              typeOf(const PlatformDescription& platform, const QString& id);
};

#endif
