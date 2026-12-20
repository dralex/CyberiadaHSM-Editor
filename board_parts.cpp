/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The timers of a board: its parts of no hardware (implementation)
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


#include "board_parts.h"

#include <algorithm>

static const QChar FIELD_SEPARATOR = '.';

QString BoardPart::path(const QString& board, const QString& id)
{
    return board + FIELD_SEPARATOR + id;
}

bool BoardPart::split(const QString& record, QString* part, QString* field)
{
    const int dot = record.indexOf(FIELD_SEPARATOR);
    if (dot < 0) return false;
    *part = record.left(dot);
    *field = record.mid(dot + 1);
    return true;
}

const BoardPart* BoardPart::find(const QList<BoardPart>& parts, const QString& id)
{
    for (const BoardPart& part : parts) {
        if (part.id == id) return &part;
    }
    return nullptr;
}

QList<BoardPart> BoardPart::of(const Cyberiada::ArchElement* board)
{
    QList<BoardPart> parts;
    QString id, field;
    for (const Cyberiada::Record& record : board->get_records()) {
        if (!split(QString::fromStdString(record.name), &id, &field) || field != CYBERIADA_ARCH_RECORD_TYPE ||
            find(parts, id)) {
            continue;
        }
        BoardPart part;
        part.id = id;
        part.type = QString::fromStdString(record.value).trimmed();
        parts << part;
    }
    if (parts.isEmpty()) return parts;
    for (const Cyberiada::Record& record : board->get_records()) {
        if (!split(QString::fromStdString(record.name), &id, &field) || field == CYBERIADA_ARCH_RECORD_TYPE) continue;
        auto part = std::find_if(parts.begin(), parts.end(), [&id](const BoardPart& p) { return p.id == id; });
        // of a built-in component: serial.baud
        if (part == parts.end()) continue;
        const QString value = QString::fromStdString(record.value).trimmed();
        if (field == CYBERIADA_ARCH_RECORD_NAME) part->title = value;
        else if (field == CYBERIADA_ARCH_RECORD_DESCRIPTION) part->description = value;
        else part->values << qMakePair(field, value);
    }
    return parts;
}

void BoardPart::set(Cyberiada::ArchElement* board, const QString& id, const QString& field, const QString& value)
{
    const Cyberiada::Record changed{ path(id, field).toStdString(), value.toStdString() };
    if (board->has_record(changed.name)) {
        board->set_record(changed.name, changed.value);
        return;
    }
    Cyberiada::Records records = board->get_records();
    auto place = records.end();
    QString part, name;
    for (auto record = records.begin(); record != records.end(); ++record) {
        if (!split(QString::fromStdString(record->name), &part, &name) || part != id) continue;
        place = record + 1;
        if (field == CYBERIADA_ARCH_RECORD_NAME && name == CYBERIADA_ARCH_RECORD_TYPE) break;
    }
    records.insert(place, changed);
    board->set_records(records);
}

void BoardPart::rename(Cyberiada::ArchElement* board, const QString& id, const QString& newId)
{
    Cyberiada::Records records = board->get_records();
    QString part, field;
    for (Cyberiada::Record& record : records) {
        if (split(QString::fromStdString(record.name), &part, &field) && part == id) {
            record.name = path(newId, field).toStdString();
        }
    }
    board->set_records(records);
}

void BoardPart::remove(Cyberiada::ArchElement* board, const QString& id)
{
    Cyberiada::Records records = board->get_records();
    records.erase(std::remove_if(records.begin(), records.end(), [&id](const Cyberiada::Record& record) {
        QString part, field;
        return split(QString::fromStdString(record.name), &part, &field) && part == id;
    }), records.end());
    board->set_records(records);
}
