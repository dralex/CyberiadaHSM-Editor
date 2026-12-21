/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The rows of a review, a tick a row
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

#ifndef CYBERIADA_TICKED_ROWS_DIALOG
#define CYBERIADA_TICKED_ROWS_DIALOG

#include <QDialog>
#include <QList>
#include <QStringList>

class QPushButton;
class QTreeWidget;

// a tick a row; a row that cannot be applied has none, a warning icon and its reason; Apply while
// one is ticked (Sync Configuration..., Sync Schemes...)
class TickedRowsDialog: public QDialog {
Q_OBJECT
public:
    struct Row {
        // the first one empty under a row of the same file
        QStringList cells;
        QString     tip;
        bool        applicable = true;
        bool        ticked = true;
    };

    QTreeWidget*    table() const { return m_table; }
    // the ticked ones in their order, by their index
    QList<int>      chosenRows() const;

protected:
    // name: of the objects, <name>Dialog, <name>Table, <name>Apply; values: the columns cut to a width,
    // the rest in the tooltip
    TickedRowsDialog(const QString& name, const QString& title, const QStringList& headers, const QString& apply,
                     const QList<Row>& rows, const QList<int>& values, QWidget* parent);

private slots:
    void            updateButtons();

private:
    void            fit();

    QList<Row>      m_rows;
    QList<int>      m_values;
    QTreeWidget*    m_table;
    QPushButton*    m_apply;
};

#endif
