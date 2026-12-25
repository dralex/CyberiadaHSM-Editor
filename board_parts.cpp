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
#include "element_library.h"
#include "platform_catalog.h"

#include <algorithm>

#include <QCoreApplication>

static const QChar FIELD_SEPARATOR = '.';
static const char* const TITLE_SEPARATOR = ", ";

const char* const BoardPart::PIN = "pin";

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

QString BoardPart::value(const QString& name) const
{
    for (const QPair<QString, QString>& v : values) {
        if (v.first == name) return v.second;
    }
    return QString();
}

QString BoardPart::useTitle(const QString& type)
{
    static const struct {
        const char* type;
        const char* title;
    } USES[] = {
        { "digital-in", QT_TRANSLATE_NOOP("BoardPart", "digital input") },
        { "digital-out", QT_TRANSLATE_NOOP("BoardPart", "digital output") },
        { "analog-in", QT_TRANSLATE_NOOP("BoardPart", "analog input") },
        { "pwm-out", QT_TRANSLATE_NOOP("BoardPart", "PWM output") },
        { "touch-in", QT_TRANSLATE_NOOP("BoardPart", "touch input") },
        { "tone-out", QT_TRANSLATE_NOOP("BoardPart", "tone") },
        { "servo-out", QT_TRANSLATE_NOOP("BoardPart", "servo") },
    };
    for (const auto& use : USES) {
        if (type == use.type) return QCoreApplication::translate("BoardPart", use.title);
    }
    return type;
}

const BoardPart* BoardPart::find(const QList<BoardPart>& parts, const QString& id)
{
    for (const BoardPart& part : parts) {
        if (part.id == id) return &part;
    }
    return nullptr;
}

// the fields of the parts found by their ids
static void readFields(const Cyberiada::ArchElement* board, QList<BoardPart>* parts)
{
    QString id, field;
    for (const Cyberiada::Record& record : board->get_records()) {
        if (!BoardPart::split(QString::fromStdString(record.name), &id, &field) || field == CYBERIADA_ARCH_RECORD_TYPE) {
            continue;
        }
        auto part = std::find_if(parts->begin(), parts->end(), [&id](const BoardPart& p) { return p.id == id; });
        // of a component with no declaration: clock.tickMs
        if (part == parts->end()) continue;
        const QString value = QString::fromStdString(record.value).trimmed();
        if (field == CYBERIADA_ARCH_RECORD_NAME) part->title = value;
        else if (field == CYBERIADA_ARCH_RECORD_DESCRIPTION) part->description = value;
        else part->values << qMakePair(field, value);
    }
}

static QList<BoardPart> declared(const Cyberiada::ArchElement* board)
{
    QList<BoardPart> parts;
    QString id, field;
    for (const Cyberiada::Record& record : board->get_records()) {
        if (!BoardPart::split(QString::fromStdString(record.name), &id, &field) || field != CYBERIADA_ARCH_RECORD_TYPE ||
            BoardPart::find(parts, id)) {
            continue;
        }
        BoardPart part;
        part.id = id;
        part.type = QString::fromStdString(record.value).trimmed();
        parts << part;
    }
    return parts;
}

QList<BoardPart> BoardPart::of(const Cyberiada::ArchElement* board)
{
    QList<BoardPart> parts = declared(board);
    readFields(board, &parts);
    for (BoardPart& part : parts) {
        if (!part.pin().isEmpty()) part.kind = Port;
    }
    return parts;
}

QList<BoardPart> BoardPart::of(const Cyberiada::ArchElement* board, const ElementDefinition& definition,
                               const PlatformDescription& platform)
{
    if (!platform.readable) return of(board);
    QList<BoardPart> parts = declared(board);
    QString id, field;
    for (const Cyberiada::Record& record : board->get_records()) {
        if (!split(QString::fromStdString(record.name), &id, &field) || find(parts, id) ||
            definition.id != platform.board || !platform.onBoard(id)) {
            continue;
        }
        BoardPart part;
        part.id = id;
        part.type = BoardHardware::typeOf(platform, id);
        if (!part.type.isEmpty()) parts << part;
    }
    readFields(board, &parts);
    for (BoardPart& part : parts) {
        const QString builtin = BoardHardware::typeOf(platform, part.id);
        const PlatformComponent* driver = platform.driver(part.type);
        // a timer of the name of a component is still one (ARCH-14)
        if (driver && driver->software && part.type != builtin) part.kind = driver->pin() ? Port : Timer;
        else if (!builtin.isEmpty()) part.kind = Builtin;
        else if (!part.pin().isEmpty()) part.kind = Port;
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
        if (field == CYBERIADA_ARCH_RECORD_TYPE) {
            place = record;
            break;
        }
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

// ---------------------------------------------------------------------------- the hardware

QString BoardHardware::typeOf(const PlatformDescription& platform, const QString& id)
{
    if (platform.module(id)) return id;
    const PlatformInstance* instance = platform.instance(id);
    return instance ? instance->type : QString();
}

const BoardHardware* BoardHardware::find(const QList<BoardHardware>& hardware, const QString& id)
{
    for (const BoardHardware& h : hardware) {
        if (!id.isEmpty() && h.id == id) return &h;
    }
    return nullptr;
}

QList<BoardHardware> BoardHardware::of(const ElementDefinition& definition, const PlatformDescription& platform,
                                       const QList<BoardPart>& parts)
{
    ElementLibrary& library = ElementLibrary::instance();
    QList<BoardHardware> hardware;
    for (const ElementInternal& internal : definition.internal) {
        BoardHardware h;
        h.title = library.text(definition, internal.title.isEmpty() ? internal.name : internal.title);
        h.ports = internal.ports;
        if (platform.readable && definition.id == platform.board) {
            for (const QPair<QString, QString>& builtin : platform.builtins) {
                if (builtin.first != internal.name) continue;
                h.type = typeOf(platform, builtin.second);
                if (!h.type.isEmpty()) h.id = builtin.second;
            }
        }
        auto same = std::find_if(hardware.begin(), hardware.end(),
                                 [&h](const BoardHardware& o) { return !h.id.isEmpty() && o.id == h.id; });
        if (same != hardware.end()) {
            same->title += TITLE_SEPARATOR + h.title;
            same->ports << h.ports;
            continue;
        }
        const BoardPart* part = BoardPart::find(parts, h.id);
        h.used = part && part->kind == BoardPart::Builtin;
        hardware << h;
    }
    return hardware;
}
