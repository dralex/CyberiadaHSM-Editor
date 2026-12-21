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

#include <QDir>

#include "schemes_dialog.h"

// no value
static const QString NO_VALUE = QString(QChar(0x2013));

SchemesDialog::SchemesDialog(const QList<SchemeRow>& rows, QWidget* parent):
    TickedRowsDialog("schemes", tr("Sync Schemes"),
                     QStringList() << tr("File") << tr("Element") << tr("What") << tr("Now") << tr("New")
                                   << tr("Source"),
                     tr("Apply"), tableRows(rows), QList<int>() << columnNow << columnNew, parent),
    m_rows(rows)
{
}

QList<TickedRowsDialog::Row> SchemesDialog::tableRows(const QList<SchemeRow>& rows)
{
    QList<Row> table;
    QString file;
    for (const SchemeRow& r : rows) {
        Row row;
        row.cells << (r.file != file ? r.label : QString()) << r.element << r.whatText()
                  << (r.now.isEmpty() ? NO_VALUE : r.now) << (r.next.isEmpty() ? NO_VALUE : r.next)
                  << (r.problem.isEmpty() ? r.source : r.problem);
        file = r.file;
        row.applicable = r.problem.isEmpty();
        row.ticked = r.ticked();
        QStringList tip;
        tip << QDir::toNativeSeparators(r.file) << tr("From %1").arg(QDir::toNativeSeparators(r.other));
        for (const QPair<QString, QString>& link : r.links) tip << link.first + " \u2500\u2500 " + link.second;
        for (const QPair<QString, QString>& record : r.records) tip << record.first + "/ " + record.second;
        row.tip = tip.join('\n');
        table << row;
    }
    return table;
}

QList<SchemeRow> SchemesDialog::chosen() const
{
    QList<SchemeRow> rows;
    for (int i : chosenRows()) rows << m_rows.at(i);
    return rows;
}
