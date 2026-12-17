/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Properties of a data description: its format and its stores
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

#include "data_stores_model.h"
#include "data_context.h"
#include "data_description.h"
#include "text_document.h"

namespace {

const char* const FIELD_DRIVER = "driver";
const char* const FIELD_PATH = "path";

DataRow makeRow(int kind, const QString& key, const DataCell& name, const DataCell& value)
{
    DataRow row;
    row.kind = kind;
    row.key = key;
    row.cells.resize(DataStoresModel::columnCount_);
    row.cells[DataStoresModel::columnName] = name;
    row.cells[DataStoresModel::columnValue] = value;
    return row;
}

} // namespace

DataStoresModel::DataStoresModel(DataDescription* description, QObject* parent): DataTreeModel(description, parent)
{
    connect(description, &DataDescription::changed, this, &DataStoresModel::rebuild);
    rebuild();
}

int DataStoresModel::columnCount(const QModelIndex&) const
{
    return columnCount_;
}

QVariant DataStoresModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return QVariant();
    return section == columnName ? tr("Property") : tr("Value");
}

int DataStoresModel::records(const DataStore& store)
{
    const QString folder = description()->document()->baseDir();
    const QString key = folder + '\n' + store.path;
    if (!m_records.contains(key)) m_records.insert(key, DataContext::recordsOf(store, folder).size());
    return m_records.value(key);
}

void DataStoresModel::readRecords()
{
    m_records.clear();
    rebuild();
}

void DataStoresModel::rebuild()
{
    if (!description()->isValid()) {
        if (rowCount()) emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount_ - 1));
        return;
    }
    const DataModel& model = description()->model();
    QList<DataRow> rows;
    rows << makeRow(rowFormat, "format", tr("Format"), model.format());
    DataRow stores = makeRow(rowStores, "stores", tr("Stores"), DataCell());
    bool first = true;
    for (const DataStore& s : model.storesInUse()) {
        DataRow store = makeRow(rowStore, s.name, DataCell(s.name, DataCell::line), first ? tr("(default)") : QString());
        store.begin = s.position;
        store.end = s.end;
        store.cells[columnName].place = s.position;
        store.cells[columnValue].grey = true;
        first = false;
        DataCell driver(s.driver, DataCell::list);
        driver.choices = DataModel::drivers();
        driver.place = s.places.value(FIELD_DRIVER, -1);
        DataCell path(s.path, DataCell::folder);
        path.place = s.places.value(FIELD_PATH, -1);
        store.children << makeRow(rowDriver, FIELD_DRIVER, tr("Driver"), driver)
                       << makeRow(rowPath, FIELD_PATH, tr("Path"), path)
                       << makeRow(rowRecords, "records", tr("Records"), QString::number(records(s)));
        stores.children << store;
    }
    if (description()->isEditable()) {
        DataCell add(tr("+ new store"), DataCell::line);
        add.edit.clear();
        add.grey = true;
        stores.children << makeRow(rowNewStore, QString(), add, DataCell());
    }
    rows << stores;
    setRows(rows);
}

bool DataStoresModel::edit(const DataRow& row, const DataRow* parent, int, const QString& text, bool dry, QString* error)
{
    const QString value = text.trimmed();
    DataDescription::Change change;
    QString label;
    const QString key = row.key;
    if (row.kind == rowNewStore) {
        if (value.isEmpty()) return true;
        label = tr("new store");
        // a folder of its name, until it is edited
        change = [value](DataEdit& e) { return e.newStore(value, DataModel::drivers().first(), value); };
    } else if (row.kind == rowStore) {
        label = tr("rename store");
        change = [key, value](DataEdit& e) { return e.renameStore(key, value); };
    } else {
        const QString store = parent->key;
        label = tr("edit store");
        change = [store, key, value](DataEdit& e) { return e.setStore(store, key, value); };
    }
    return dry ? description()->canEdit(change, error) : description()->edit(change, label, error);
}

QString DataStoresModel::storeOf(const QModelIndex& index) const
{
    for (QModelIndex i = index; i.isValid(); i = i.parent()) {
        if (row(i)->kind == rowStore) return row(i)->key;
    }
    return QString();
}

bool DataStoresModel::canMakeDefault(const QString& store) const
{
    return description()->isEditable() && !store.isEmpty() && description()->model().storesInUse().first().name != store;
}

bool DataStoresModel::canRemove(const QString& store) const
{
    // the one a description without stores has cannot go
    return description()->isEditable() && !store.isEmpty() && !description()->model().stores().isEmpty();
}

bool DataStoresModel::makeDefault(const QString& store, QString* error)
{
    return description()->edit([store](DataEdit& e) { return e.setDefaultStore(store); }, tr("default store"), error);
}

bool DataStoresModel::remove(const QString& store, QString* error)
{
    return description()->edit([store](DataEdit& e) { return e.removeStore(store); }, tr("delete store"), error);
}
