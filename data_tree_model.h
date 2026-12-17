/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The rows of a data description as cells that are edited in place (docs/ARCH.md, DataModel)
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

#ifndef DATA_TREE_MODEL_H
#define DATA_TREE_MODEL_H

#include <QAbstractItemModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

class DataDescription;

// what a cell shows and how it is edited
struct DataCell {
    enum Editor { none, line, list, folder };

    QString     text;
    // what the editor starts with
    QString     edit;
    Editor      editor = none;
    // of a list; of a line, its completions
    QStringList choices;
    // no value of its own, or none of this kind
    bool        grey = false;
    // of its value in the text, -1 for none
    int         place = -1;

    DataCell() {}
    DataCell(const QString& text, Editor editor = none): text(text), edit(text), editor(editor) {}
};

struct DataRow {
    // tells the rows of a parent apart; empty for a row that asks for the name of a new one
    QString           key;
    int               kind = 0;
    // of the entry in the text
    int               begin = -1;
    int               end = -1;
    QVector<DataCell> cells;
    QList<DataRow>    children;
};

// The rows built anew from the description after its every change; those that stay keep their
// place in the views
class DataTreeModel: public QAbstractItemModel {
Q_OBJECT
public:
    enum Roles {
        // DataCell::Editor
        EditorRole = Qt::UserRole,
        ChoicesRole,
        // the cell shows a formula: the text is its TeX
        FormulaRole,
        // DataPrograms
        ProgramsRole
    };

    DataTreeModel(DataDescription* description, QObject* parent = nullptr);
    ~DataTreeModel();

    DataDescription* description() const { return m_description; }
    // nullptr for the root
    const DataRow*   row(const QModelIndex& index) const;

    QModelIndex      index(int row, int column, const QModelIndex& parent = QModelIndex()) const override;
    QModelIndex      parent(const QModelIndex& index) const override;
    int              rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant         data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    bool             setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;
    Qt::ItemFlags    flags(const QModelIndex& index) const override;

    // the text taken for the cell; false with the reason, the cell as it was
    bool             canSet(const QModelIndex& index, const QString& text, QString* error) const;
    // the row of the kind and the key under the parent, invalid for none
    QModelIndex      rowOf(int kind, const QString& key, const QModelIndex& parent = QModelIndex()) const;
    // the cell of the place in the text, its entry's first one for a place of no cell; invalid
    // for a place of no row
    QModelIndex      indexAt(int position) const;
    // the cells of the places marked with their messages until the next call (EDIT-DATA-1)
    void             setMarks(const QHash<int, QString>& marks);

signals:
    // a cell took its text, the rows are the new ones; the cell, of a row that asked for a name
    // the row made
    void             edited(const QModelIndex& index);

protected:
    // the change of the description the text of a cell makes, with the label of its undo step
    virtual bool     edit(const DataRow& row, const DataRow* parent, int column, const QString& text, bool dry,
                          QString* error) = 0;
    void             setRows(const QList<DataRow>& rows);

private:
    struct Node {
        DataRow      row;
        Node*        parent = nullptr;
        QList<Node*> children;
        ~Node() { qDeleteAll(children); }
    };

    Node*            node(const QModelIndex& index) const;
    static Node*     make(const DataRow& row, Node* parent);
    void             update(Node* node, const QModelIndex& index, const QList<DataRow>& rows);
    QModelIndex      find(const QModelIndex& parent, int position, QModelIndex* entry) const;

    DataDescription* m_description;
    Node*            m_root;
    // the marked cells by their places
    QHash<int, QString> m_marks;
};

#endif
