/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The rows of a record, table by table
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

#ifndef RECORD_ROWS_MODEL_H
#define RECORD_ROWS_MODEL_H

#include <QAbstractTableModel>
#include <QVector>

#include "record.h"

// The tables of a record one after the other: the names of the columns, their quantities, the rows
// and the summaries. The lines of words are not here
class RecordRowsModel: public QAbstractTableModel {
Q_OBJECT
public:
    enum RowKind { rowNames = 0, rowQuantities, rowValues, rowSummary };

    // the record grows, update() shows what came
    explicit RecordRowsModel(const Record* record, QObject* parent = nullptr);

    // another record in the same place
    void          reset();
    void          update();

    RowKind       rowKind(int row) const { return m_rows.at(row).kind; }

    int           rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int           columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant      data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant      headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    struct Row {
        RowKind kind;
        int     table;
        // of the record
        int     entry;
        // in its table, from 1
        int     number;
    };

    const Record* m_record;
    QVector<Row>  m_rows;
    int           m_columns = 0;
    // the entries and the tables shown
    int           m_entries = 0;
    int           m_tables = 0;
    int           m_number = 0;
};

#endif
