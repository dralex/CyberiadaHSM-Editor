/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * Where the records of a project are kept: the CSV files of a folder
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

#ifndef RECORD_STORE_H
#define RECORD_STORE_H

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

#include "data_model.h"
#include "record.h"

// A store of a data description (docs/DATA.md, Stores), one per driver. No GUI. A record is written
// by one object: begin, the entries as they come, end
class RecordStore {
    Q_DECLARE_TR_FUNCTIONS(RecordStore)
public:
    virtual ~RecordStore() {}

    // folder: of the data description; null for a driver this editor has not
    static QSharedPointer<RecordStore> make(const DataStore& store, const QString& folder);

    const QString&      name() const { return m_name; }
    // "local (csv, data)", what the user chooses
    QString             title() const;
    // the records, by their names: the oldest of a program first
    virtual QStringList ids() const = 0;
    virtual bool        read(const QString& id, Record* record, QString* error) const = 0;
    // the file of a record; empty in a store without files
    virtual QString     file(const QString& id) const = 0;

    // a record of no entry yet; false with the reason, for an id the store has too
    virtual bool        begin(const QString& id, QString* error) = 0;
    // kept at once: a crash leaves what was received
    virtual bool        append(const RecordEntry& entry, QString* error) = 0;
    virtual void        end() = 0;

    // <program>-<YYYY-MM-DD-HHMMSS>, with a number when the store has it
    QString             freeId(const QString& program, const QDateTime& started) const;

protected:
    explicit RecordStore(const DataStore& store): m_name(store.name), m_driver(store.driver), m_path(store.path) {}

    QString m_name;
    QString m_driver;
    QString m_path;
};

// a file per record in a folder
class CsvStore: public RecordStore {
    Q_DECLARE_TR_FUNCTIONS(CsvStore)
public:
    CsvStore(const DataStore& store, const QString& folder);

    QStringList ids() const override;
    bool        read(const QString& id, Record* record, QString* error) const override;
    QString     file(const QString& id) const override;
    bool        begin(const QString& id, QString* error) override;
    bool        append(const RecordEntry& entry, QString* error) override;
    void        end() override;

    // a file of any place: its first line names the format
    static bool isRecord(const QString& path);
    static bool readFile(const QString& path, Record* record, QString* error);

private:
    bool        writeLine(const QString& line, QString* error);

    QString     m_folder;
    QFile       m_file;
};

#endif
