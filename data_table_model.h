/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The table of a data description (EDIT-DATA-10, docs/DATA.md, The table)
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

#ifndef DATA_TABLE_MODEL_H
#define DATA_TABLE_MODEL_H

#include "data_context.h"
#include "data_tree_model.h"

// A row per quantity in the order of the file; under it its other fields and its code names
class DataTableModel: public DataTreeModel {
Q_OBJECT
public:
    enum Column {
        columnId = 0,
        columnSymbol,
        columnTitle,
        columnValue,
        columnUnit,
        columnKind,
        columnPrograms,
        columnCount_
    };
    enum RowKind { rowQuantity, rowField, rowCode, rowNewCode, rowNewQuantity, rowNames, rowProgramName };

    explicit DataTableModel(DataDescription* description, QObject* parent = nullptr);

    // the rows of the description, with what the project says of them
    void        setContext(const DataContext& context);

    int         columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant    headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    QVariant    data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

    // the row asks for a name: + new quantity, + new code name
    static bool isNew(const DataRow* row);
    // the rows that are quantities and code names, deleted as one undo step; a quantity with its
    // code names
    bool        canRemove(const QModelIndexList& indexes) const;
    bool        remove(const QModelIndexList& indexes, QString* error);

protected:
    bool        edit(const DataRow& row, const DataRow* parent, int column, const QString& text, bool dry,
                     QString* error) override;

private:
    void        rebuild();
    DataRow     quantityRow(const DataQuantity& quantity) const;
    DataRow     fieldRow(const DataQuantity& quantity, const char* field, const QString& text, const QStringList& choices,
                         DataCell::Editor editor) const;
    DataRow     codeRow(const DataCode& code) const;
    // a name of the programs no description has (EDIT-DATA-17)
    DataRow     nameRow(const ProgramName& name) const;
    // the programs of the code name, or of all those of the quantity
    DataPrograms programs(const DataRow& row) const;

    DataContext m_context;
    QStringList m_units;
};

#endif
