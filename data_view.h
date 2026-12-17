/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The table of a data description and its Properties: the cells edited in place (EDIT-DATA-11)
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

#ifndef DATA_VIEW_H
#define DATA_VIEW_H

#include <QComboBox>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QTreeView>

#include "data_context.h"

class QLineEdit;
class DataTreeModel;

// the list of a cell: a choice of its popup is the value at once, the arrows only show it
class DataListEdit: public QComboBox {
Q_OBJECT
public:
    explicit DataListEdit(QWidget* parent);

    void         showPopup() override;

signals:
    void         chosen();

protected:
    void         keyPressEvent(QKeyEvent* event) override;

private:
    bool         m_popup = false;
};

// the folder of a cell, typed or browsed
class DataFolderEdit: public QWidget {
Q_OBJECT
public:
    // the path is relative to the folder
    DataFolderEdit(const QString& folder, QWidget* parent);

    QLineEdit*   line() const { return m_line; }
    // its dialog is open: the cell stays
    bool         isBrowsing() const { return m_browsing; }

private:
    void         browse();

    QLineEdit*   m_line;
    QString      m_folder;
    bool         m_browsing = false;
};

// Draws the formulas and the icons of the programs, edits a cell by its kind. A value that
// cannot be taken keeps the editor open with the reason
class DataCellDelegate: public QStyledItemDelegate {
Q_OBJECT
public:
    explicit DataCellDelegate(QObject* parent = nullptr);

    // the folder of the paths typed in the cells
    void         setFolder(const QString& folder) { m_folder = folder; }

    void         paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize        sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QWidget*     createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void         setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void         setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void         updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool         helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                           const QModelIndex& index) override;

    // the cell an editor is of, invalid for another widget
    static QModelIndex  cellOf(const QWidget* editor);
    // what is typed can be the value; false with the reason
    static bool         canTake(QWidget* editor, QString* error);
    // what is typed becomes the value, the step is that of accepted(); a value that cannot be
    // taken shows its reason under the cell
    void         accept(QWidget* editor, int step);
    // the programs of one icon of the cell, one icon per program; empty beside them
    static DataPrograms programAt(const QModelIndex& index, const QRect& cell, const QPoint& position);

signals:
    // the value can be taken: commit and close, then the next (+1) or the previous (-1) cell
    void         accepted(QWidget* editor, int step);

protected:
    bool         eventFilter(QObject* object, QEvent* event) override;

private:
    static QString editorText(QWidget* editor);

    QString      m_folder;
};

class DataView: public QTreeView {
Q_OBJECT
public:
    explicit DataView(DataTreeModel* model, QWidget* parent = nullptr);

    DataTreeModel* cells() const { return m_cells; }
    void         setFolder(const QString& folder) { m_delegate->setFolder(folder); }
    // the cell current and in view, its rows above expanded
    void         showCell(const QModelIndex& index);
    // the text of the current cell; of several selected rows all their cells, apart by tabs
    QString      copyText() const;
    // the editor of a cell, nullptr for none
    QWidget*     openEditor() const;
    // what is typed in it becomes the value when it can: before a save
    void         commitEdit();

signals:
    // an icon of the column Programs was clicked
    void         programActivated(const DataProgram& program);
    // another selection or current cell, a cell opened or closed
    void         stateChanged();
    // Delete was pressed
    void         deleteRequested();

protected:
    // the keys that edit a cell are no shortcuts of the window here
    bool         event(QEvent* event) override;
    bool         edit(const QModelIndex& index, EditTrigger trigger, QEvent* event) override;
    void         closeEditor(QWidget* editor, QAbstractItemDelegate::EndEditHint hint) override;
    void         currentChanged(const QModelIndex& current, const QModelIndex& previous) override;
    void         keyPressEvent(QKeyEvent* event) override;
    void         mouseDoubleClickEvent(QMouseEvent* event) override;
    void         mouseReleaseEvent(QMouseEvent* event) override;
    void         mouseMoveEvent(QMouseEvent* event) override;
    // Tab goes over the cells that are edited
    QModelIndex  moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override;
    void         selectionChanged(const QItemSelection& selected, const QItemSelection& deselected) override;

private:
    using QTreeView::edit;
    void         finish(QWidget* editor, int step);
    // the key opens the current cell with its character
    bool         isTyping(const QKeyEvent* event) const;
    QModelIndex  nextCell(const QModelIndex& from, int step) const;
    // the list of the edited cell opens
    void         openList();

    DataTreeModel*        m_cells;
    DataCellDelegate*     m_delegate;
    // the cell the last edit left
    QPersistentModelIndex m_edited;
};

#endif
