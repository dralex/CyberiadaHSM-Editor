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

#include "cyberiadamlpp.h"

// a part of a software driver of the platform, a timer: its declaration is the records
// <id>.type/, <id>.name/, <id>.description/ and <id>.<parameter>/ of the board (ARCH-extension 4.4)
struct BoardPart {
    QString id;
    QString type;
    QString title;
    QString description;
    // the parameters of the driver as written
    QList<QPair<QString, QString>> values;

    // in the order of the records
    static QList<BoardPart> of(const Cyberiada::ArchElement* board);
    static const BoardPart* find(const QList<BoardPart>& parts, const QString& id);
    // <board>.<id>, as the verbs and the selection name it
    static QString          path(const QString& board, const QString& id);
    // the part and the field of a record, false when its name has no dot
    static bool             split(const QString& record, QString* part, QString* field);
    // a record of the part changed, or put beside its other ones: the title after the type
    static void             set(Cyberiada::ArchElement* board, const QString& id, const QString& field,
                                const QString& value);
    static void             rename(Cyberiada::ArchElement* board, const QString& id, const QString& newId);
    static void             remove(Cyberiada::ArchElement* board, const QString& id);
};

#endif
