/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The rows of a data description as cells that are edited in place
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
#include <QColor>
#include <QPalette>

#include "data_tree_model.h"
#include "data_description.h"

// a light red over the light and the dark schemes alike
static const QColor MARK_COLOR(255, 0, 0, 50);

DataTreeModel::DataTreeModel(DataDescription* description, QObject* parent):
    QAbstractItemModel(parent), m_description(description), m_root(new Node)
{
}

DataTreeModel::~DataTreeModel()
{
    delete m_root;
}

DataTreeModel::Node* DataTreeModel::node(const QModelIndex& index) const
{
    return index.isValid() ? static_cast<Node*>(index.internalPointer()) : m_root;
}

const DataRow* DataTreeModel::row(const QModelIndex& index) const
{
    return index.isValid() ? &node(index)->row : nullptr;
}

QModelIndex DataTreeModel::index(int row, int column, const QModelIndex& parent) const
{
    const Node* p = node(parent);
    if (row < 0 || row >= p->children.size() || column < 0 || column >= columnCount(parent)) return QModelIndex();
    return createIndex(row, column, p->children.at(row));
}

QModelIndex DataTreeModel::parent(const QModelIndex& index) const
{
    Node* p = index.isValid() ? node(index)->parent : nullptr;
    if (!p || p == m_root) return QModelIndex();
    return createIndex(p->parent->children.indexOf(p), 0, p);
}

int DataTreeModel::rowCount(const QModelIndex& parent) const
{
    return parent.column() > 0 ? 0 : node(parent)->children.size();
}

Qt::ItemFlags DataTreeModel::flags(const QModelIndex& index) const
{
    if (!index.isValid()) return Qt::NoItemFlags;
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (m_description->isEditable() && node(index)->row.cells.at(index.column()).editor != DataCell::none) {
        flags |= Qt::ItemIsEditable;
    }
    return flags;
}

QVariant DataTreeModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()) return QVariant();
    const DataCell& cell = node(index)->row.cells.at(index.column());
    const QString mark = cell.place < 0 ? QString() : m_marks.value(cell.place);
    switch (role) {
    case Qt::DisplayRole:
        return cell.text;
    case Qt::EditRole:
        return cell.edit;
    case Qt::ToolTipRole:
        return mark.isEmpty() ? QVariant() : mark;
    case Qt::BackgroundRole:
        return mark.isEmpty() ? QVariant() : QVariant(MARK_COLOR);
    case Qt::ForegroundRole:
        // the rows of a text that is broken now are the last ones that were read
        if (!cell.grey && m_description->isValid()) return QVariant();
        return QApplication::palette().color(QPalette::Disabled, QPalette::Text);
    case EditorRole:
        return cell.editor;
    case ChoicesRole:
        return cell.choices;
    default:
        return QVariant();
    }
}

bool DataTreeModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (role != Qt::EditRole || !(flags(index) & Qt::ItemIsEditable)) return false;
    const Node* n = node(index);
    const DataRow row = n->row;
    const QString text = value.toString();
    // the same text is no edit, but a new row asks for one
    if (text == row.cells.at(index.column()).edit) return true;
    const QPersistentModelIndex cell(index);
    QString error;
    if (!edit(row, n->parent == m_root ? nullptr : &n->parent->row, index.column(), text, false, &error)) return false;
    QModelIndex place = cell;
    if (row.key.isEmpty()) {
        const QModelIndex parent = cell.parent();
        for (int i = 0; i < rowCount(parent); i++) {
            if (this->row(this->index(i, 0, parent))->key == text.trimmed()) place = this->index(i, 0, parent);
        }
    }
    emit edited(place);
    return true;
}

bool DataTreeModel::canSet(const QModelIndex& index, const QString& text, QString* error) const
{
    const Node* n = node(index);
    if (!index.isValid() || text == n->row.cells.at(index.column()).edit) return true;
    return const_cast<DataTreeModel*>(this)->edit(n->row, n->parent == m_root ? nullptr : &n->parent->row, index.column(),
                                                  text, true, error);
}

DataTreeModel::Node* DataTreeModel::make(const DataRow& row, Node* parent)
{
    Node* n = new Node;
    n->row = row;
    n->row.children.clear();
    n->parent = parent;
    for (const DataRow& child : row.children) n->children << make(child, n);
    return n;
}

void DataTreeModel::setRows(const QList<DataRow>& rows)
{
    update(m_root, QModelIndex(), rows);
}

// the rows of the same keys at both ends stay; a row between them renamed stays too
void DataTreeModel::update(Node* n, const QModelIndex& index, const QList<DataRow>& rows)
{
    auto same = [&](int before, int now) {
        const DataRow& a = n->children.at(before)->row;
        const DataRow& b = rows.at(now);
        return a.kind == b.kind && a.key == b.key;
    };
    const int before = n->children.size(), now = rows.size();
    int head = 0, tail = 0;
    while (head < qMin(before, now) && same(head, head)) head++;
    while (tail < qMin(before, now) - head && same(before - 1 - tail, now - 1 - tail)) tail++;
    const int kept = qMin(before, now) - head - tail;
    const int gone = before - head - tail - kept, come = now - head - tail - kept;
    const int from = head + kept;
    if (gone > 0) {
        beginRemoveRows(index, from, from + gone - 1);
        for (int i = 0; i < gone; i++) delete n->children.takeAt(from);
        endRemoveRows();
    }
    if (come > 0) {
        beginInsertRows(index, from, from + come - 1);
        for (int i = 0; i < come; i++) n->children.insert(from + i, make(rows.at(from + i), n));
        endInsertRows();
    }
    for (int i = 0; i < now; i++) {
        Node* child = n->children.at(i);
        const QList<DataRow> children = rows.at(i).children;
        child->row = rows.at(i);
        child->row.children.clear();
        update(child, createIndex(i, 0, child), children);
    }
    if (now > 0) emit dataChanged(this->index(0, 0, index), this->index(now - 1, columnCount(index) - 1, index));
}

QModelIndex DataTreeModel::rowOf(int kind, const QString& key, const QModelIndex& parent) const
{
    for (int i = 0; i < rowCount(parent); i++) {
        const QModelIndex found = index(i, 0, parent);
        if (row(found)->kind == kind && row(found)->key == key) return found;
    }
    return QModelIndex();
}

// the cell with the place, else the last entry around it
QModelIndex DataTreeModel::find(const QModelIndex& parent, int position, QModelIndex* entry) const
{
    for (int i = 0; i < rowCount(parent); i++) {
        const QModelIndex first = index(i, 0, parent);
        const DataRow& r = node(first)->row;
        for (int c = 0; c < r.cells.size(); c++) {
            if (r.cells.at(c).place == position) return first.sibling(i, c);
        }
        if (r.begin >= 0 && r.begin <= position && position < r.end) *entry = first;
        const QModelIndex child = find(first, position, entry);
        if (child.isValid()) return child;
    }
    return QModelIndex();
}

QModelIndex DataTreeModel::indexAt(int position) const
{
    QModelIndex entry;
    const QModelIndex cell = find(QModelIndex(), position, &entry);
    return cell.isValid() ? cell : entry;
}

void DataTreeModel::setMarks(const QHash<int, QString>& marks)
{
    if (marks.isEmpty() && m_marks.isEmpty()) return;
    m_marks.clear();
    for (auto it = marks.begin(); it != marks.end(); it++) {
        const QModelIndex cell = indexAt(it.key());
        if (!cell.isValid()) continue;
        QString& text = m_marks[node(cell)->row.cells.at(cell.column()).place];
        if (!text.isEmpty()) text += '\n';
        text += it.value();
    }
    emit layoutChanged();
}
