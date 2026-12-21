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

#include <QDir>

#include "sync_dialog.h"

// no value
static const QString NO_VALUE = QString(QChar(0x2013));

SyncDialog::SyncDialog(const QList<SyncRow>& rows, QWidget* parent):
    TickedRowsDialog("sync", tr("Sync Configuration"),
                     QStringList() << tr("File") << tr("Component") << tr("Parameter") << tr("Now") << tr("New")
                                   << tr("Source"),
                     tr("Apply"), tableRows(rows), QList<int>() << columnNow << columnNew, parent),
    m_rows(rows)
{
}

QList<TickedRowsDialog::Row> SyncDialog::tableRows(const QList<SyncRow>& rows)
{
    QList<Row> table;
    QString file;
    for (const SyncRow& r : rows) {
        Row row;
        // the file once, above its rows
        row.cells << (r.file() != file ? r.label : QString()) << r.component << r.parameterText()
                  << (r.now.isEmpty() ? NO_VALUE : r.now) << (r.next.isEmpty() ? NO_VALUE : r.next)
                  << (r.problem.isEmpty() ? r.source : r.problem);
        file = r.file();
        row.applicable = r.problem.isEmpty();
        row.ticked = r.ticked();
        QStringList tip;
        tip << QDir::toNativeSeparators(r.file()) << r.message() << tr("From %1").arg(r.origin);
        if (!r.source.isEmpty()) tip << r.source;
        for (const QPair<QString, QString>& value : r.values) tip << value.first + "/ " + value.second;
        row.tip = tip.join('\n');
        table << row;
    }
    return table;
}

QList<SyncRow> SyncDialog::chosen() const
{
    QList<SyncRow> rows;
    for (int i : chosenRows()) rows << m_rows.at(i);
    return rows;
}
