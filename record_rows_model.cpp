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

#include <QApplication>
#include <QFont>
#include <QPalette>

#include "record_rows_model.h"

// the row head of a summary
static const char* const SUMMARY_MARK = "#";

RecordRowsModel::RecordRowsModel(const Record* record, QObject* parent): QAbstractTableModel(parent), m_record(record)
{
    update();
}

void RecordRowsModel::reset()
{
    beginResetModel();
    m_rows.clear();
    m_columns = m_entries = m_tables = m_number = 0;
    endResetModel();
    update();
}

void RecordRowsModel::update()
{
    QVector<Row> rows;
    int columns = m_columns;
    const QList<RecordEntry>& entries = m_record->entries();
    for (; m_entries < entries.size(); m_entries++) {
        const RecordEntry& e = entries.at(m_entries);
        if (e.kind == RecordEntry::table) {
            m_tables++;
            m_number = 0;
            rows << Row{rowNames, m_tables - 1, m_entries, 0} << Row{rowQuantities, m_tables - 1, m_entries, 0};
        } else if (e.kind == RecordEntry::row) {
            rows << Row{rowValues, m_tables - 1, m_entries, ++m_number};
        } else if (e.kind == RecordEntry::summary) {
            rows << Row{rowSummary, m_tables - 1, m_entries, 0};
        } else {
            continue;
        }
        columns = qMax(columns, e.fields.size());
    }
    if (columns > m_columns) {
        beginInsertColumns(QModelIndex(), m_columns, columns - 1);
        m_columns = columns;
        endInsertColumns();
    }
    if (rows.isEmpty()) return;
    beginInsertRows(QModelIndex(), m_rows.size(), m_rows.size() + rows.size() - 1);
    m_rows += rows;
    endInsertRows();
}

int RecordRowsModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int RecordRowsModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_columns;
}

QVariant RecordRowsModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()) return QVariant();
    const Row& row = m_rows.at(index.row());
    const RecordTable& table = m_record->tables().at(row.table);
    const int c = index.column();
    // a row may have more fields than its table has names
    const RecordMeaning* meaning = c < table.columns.size() ? &table.columns.at(c) : nullptr;
    switch (role) {
    case Qt::DisplayRole:
        if (row.kind == rowQuantities) return meaning ? (meaning->isKnown() ? table.title(c) : meaning->text()) : QString();
        return m_record->entries().at(row.entry).fields.value(c);
    case Qt::TextAlignmentRole:
        return int(Qt::AlignRight | Qt::AlignVCenter);
    case Qt::FontRole:
        if (row.kind == rowNames) {
            QFont font;
            font.setBold(true);
            return font;
        }
        return QVariant();
    case Qt::ForegroundRole:
        return row.kind == rowQuantities ? QApplication::palette().brush(QPalette::Disabled, QPalette::Text) : QVariant();
    case Qt::ToolTipRole:
        if (!meaning || row.kind == rowValues) return QVariant();
        if (row.kind == rowSummary) return tr("A summary row of the device");
        return meaning->isKnown() ? meaning->title : tr("The data description has no entry of the column");
    }
    return QVariant();
}

QVariant RecordRowsModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal || role != Qt::DisplayRole) return QVariant();
    const Row& row = m_rows.at(section);
    if (row.kind == rowValues) return row.number;
    return row.kind == rowSummary ? QString(SUMMARY_MARK) : QString();
}
