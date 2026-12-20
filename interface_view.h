/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The contents of the Interface dock (docs/ARCH.md, The interface of a program)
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


#ifndef CYBERIADA_INTERFACE_VIEW
#define CYBERIADA_INTERFACE_VIEW

#include <QHash>
#include <QSet>
#include <QWidget>

#include "program_interface.h"

class QAction;
class QLineEdit;
class QMenu;
class QTreeWidget;
class QTreeWidgetItem;

// The events and the methods a program may use, with their uses; the window gives the interface of
// the active tab and does what is asked for (EDIT-PROJ-16..18)
class InterfaceView: public QWidget {
Q_OBJECT
public:
    enum Column { columnName = 0, columnUses, columnCount };
    // a program: edited or read; an architecture is read
    enum Mode { modeEditing, modeReading, modeArchitecture };
    enum Request { requestInsert, requestUses, requestAlias, requestReplace, requestRename, requestEvent, requestDelete };

    explicit InterfaceView(QWidget* parent = nullptr);

    // the rows are made again, the current one, the closed groups and the place kept
    void                  setInterface(const ProgramInterface& interface, Mode mode);
    const ProgramInterface& interface() const { return m_interface; }
    // the row of a trigger made current and shown
    void                  follow(const QString& name);
    // the group of an item of the canvas: <id>, of a part of a board <board>.<id>
    void                  followItem(const QString& item);
    // a click takes no focus from a text being edited on the canvas
    void                  setTextEdited(bool on);

    QTreeWidget*          tree() const { return m_tree; }
    QLineEdit*            filter() const { return m_filter; }
    // nullptr for a group and for none
    const InterfaceRow*   currentRow() const;
    // the row of the name as listed, nullptr for none
    QTreeWidgetItem*      itemOf(const QString& name) const;
    // the actions by the current row, as the context menu shows them
    const QList<QAction*>& actions() const { return m_actions; }
    QAction*              action(Request request) const;

signals:
    void                  requested(InterfaceView::Request request, const InterfaceRow& row);
    // a group of a block of an architecture clicked: its item
    void                  itemRequested(const QString& item);

protected:
    bool                  eventFilter(QObject* watched, QEvent* event) override;
    void                  changeEvent(QEvent* event) override;

private:
    void                  addAction(Request request, const QString& text, int key = 0);
    void                  fill();
    void                  addGroup(QTreeWidgetItem* parent, const InterfaceGroup& group, const QString& path,
                                   const QString& board);
    void                  addRow(QTreeWidgetItem* parent, const InterfaceRow& row, const QString& path);
    void                  updateActions();
    void                  request(Request request);
    void                  makeCurrent(QTreeWidgetItem* item);
    bool                  passes(const InterfaceRow& row) const;
    bool                  passes(const QString& text) const;
    QString               usesText(const InterfaceRow& row) const;

    ProgramInterface      m_interface;
    Mode                  m_mode = modeReading;
    QLineEdit*            m_filter;
    QTreeWidget*          m_tree;
    // into m_interface
    QHash<QTreeWidgetItem*, const InterfaceRow*> m_rows;
    // the groups the user closed
    QSet<QString>         m_closed;
    QList<QAction*>       m_actions;
};

#endif
