/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Properties of a data description: its format and its stores (EDIT-DATA-13)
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

#ifndef DATA_STORES_MODEL_H
#define DATA_STORES_MODEL_H

#include <QHash>

#include "data_model.h"
#include "data_tree_model.h"

// The whole file in two columns, whatever quantity is selected
class DataStoresModel: public DataTreeModel {
Q_OBJECT
public:
    enum Column { columnName = 0, columnValue, columnCount_ };
    enum RowKind { rowFormat, rowStores, rowStore, rowDriver, rowPath, rowRecords, rowNewStore };

    explicit DataStoresModel(DataDescription* description, QObject* parent = nullptr);

    int         columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant    headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    // count the records on the disk again
    void        readRecords();

    // the store of the row or of the row it is in, empty for none
    QString     storeOf(const QModelIndex& index) const;
    bool        canMakeDefault(const QString& store) const;
    bool        canRemove(const QString& store) const;
    bool        makeDefault(const QString& store, QString* error);
    // its records stay on the disk
    bool        remove(const QString& store, QString* error);

protected:
    bool        edit(const DataRow& row, const DataRow* parent, int column, const QString& text, bool dry,
                     QString* error) override;

private:
    void        rebuild();
    // of a folder, read once
    int         records(const DataStore& store);

    QHash<QString, int> m_records;
};

#endif
