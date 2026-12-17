/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The review of the changes of the programs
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

#ifndef CYBERIADA_SYNC_DIALOG
#define CYBERIADA_SYNC_DIALOG

#include <QDialog>

#include "sync_engine.h"

class QPushButton;
class QTreeWidget;

// Project > Sync Configuration... (EDIT-PROJ-7): a tick a row; a row that cannot be applied has
// none and tells the reason
class SyncDialog: public QDialog {
Q_OBJECT
public:
    enum Column { columnProgram = 0, columnComponent, columnParameter, columnNow, columnNew, columnSource, columnCount };

    explicit SyncDialog(const QList<SyncRow>& rows, QWidget* parent = nullptr);

    // the ticked rows in their order
    QList<SyncRow>  chosen() const;
    QTreeWidget*    table() const { return m_table; }

private slots:
    void            updateButtons();

private:
    void            fit();

    QList<SyncRow>  m_rows;
    QTreeWidget*    m_table;
    QPushButton*    m_apply;
};

#endif
