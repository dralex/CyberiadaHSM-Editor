/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The review of the changes of a block diagram and its circuit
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

#ifndef CYBERIADA_SCHEMES_DIALOG
#define CYBERIADA_SCHEMES_DIALOG

#include "scheme_sync.h"
#include "ticked_rows_dialog.h"

// Document > Sync Schemes... (EDIT-ARCH-41): a tick a row, a pin unticked; a row that cannot be
// applied has none and tells the reason
class SchemesDialog: public TickedRowsDialog {
Q_OBJECT
public:
    enum Column { columnFile = 0, columnElement, columnWhat, columnNow, columnNew, columnSource, columnCount };

    explicit SchemesDialog(const QList<SchemeRow>& rows, QWidget* parent = nullptr);

    // the ticked rows in their order
    QList<SchemeRow> chosen() const;

private:
    static QList<Row> tableRows(const QList<SchemeRow>& rows);

    QList<SchemeRow> m_rows;
};

#endif
