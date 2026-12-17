/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * Where the records of a project are kept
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

#include <QDir>
#include <QFileInfo>

#include "record_store.h"

namespace {

const char* const DRIVER_CSV = "csv";
const char* const CSV_SUFFIX = ".csv";
const char* const ID_TIME = "yyyy-MM-dd-HHmmss";

} // namespace

QSharedPointer<RecordStore> RecordStore::make(const DataStore& store, const QString& folder)
{
    if (store.driver != DRIVER_CSV || store.path.isEmpty() || folder.isEmpty()) return QSharedPointer<RecordStore>();
    return QSharedPointer<RecordStore>(new CsvStore(store, folder));
}

QString RecordStore::title() const
{
    return QString("%1 (%2, %3)").arg(m_name, m_driver, m_path);
}

QString RecordStore::freeId(const QString& program, const QDateTime& started) const
{
    const QString id = program + "-" + started.toString(ID_TIME);
    const QStringList used = ids();
    QString name = id;
    for (int i = 2; used.contains(name); i++) name = id + "-" + QString::number(i);
    return name;
}

CsvStore::CsvStore(const DataStore& store, const QString& folder):
    RecordStore(store), m_folder(QDir::cleanPath(QDir(folder).absoluteFilePath(store.path)))
{
}

QStringList CsvStore::ids() const
{
    QStringList list;
    for (const QFileInfo& f : QDir(m_folder).entryInfoList(QStringList() << QString("*") + CSV_SUFFIX, QDir::Files, QDir::Name)) {
        if (isRecord(f.filePath())) list << f.completeBaseName();
    }
    return list;
}

QString CsvStore::file(const QString& id) const
{
    return QDir(m_folder).filePath(id + CSV_SUFFIX);
}

bool CsvStore::read(const QString& id, Record* record, QString* error) const
{
    return readFile(file(id), record, error);
}

bool CsvStore::isRecord(const QString& path)
{
    QFile f(path);
    const QByteArray line = Record::formatLine().toUtf8();
    // of any version: the reading tells a wrong one
    return f.open(QIODevice::ReadOnly) && Record::isFormat(QString::fromUtf8(f.read(line.size())));
}

bool CsvStore::readFile(const QString& path, Record* record, QString* error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    return Record::read(QString::fromUtf8(f.readAll()), record, error);
}

bool CsvStore::begin(const QString& id, QString* error)
{
    if (!QDir().mkpath(m_folder)) {
        if (error) *error = tr("cannot make the folder %1").arg(QDir::toNativeSeparators(m_folder));
        return false;
    }
    m_file.setFileName(file(id));
    // another file of the name is left alone
    if (m_file.exists()) {
        if (error) *error = tr("the file %1 exists").arg(QDir::toNativeSeparators(m_file.fileName()));
        return false;
    }
    if (!m_file.open(QIODevice::WriteOnly)) {
        if (error) *error = m_file.errorString();
        return false;
    }
    return writeLine(Record::formatLine(), error);
}

bool CsvStore::append(const RecordEntry& entry, QString* error)
{
    return writeLine(entry.line(), error);
}

bool CsvStore::writeLine(const QString& line, QString* error)
{
    const QByteArray bytes = line.toUtf8() + '\n';
    if (m_file.write(bytes) == bytes.size() && m_file.flush()) return true;
    if (error) *error = m_file.errorString();
    return false;
}

void CsvStore::end()
{
    m_file.close();
}
