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

#include <QDialogButtonBox>
#include <QDir>
#include <QHeaderView>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "sync_dialog.h"

// no value
static const QString NO_VALUE = QString(QChar(0x2013));
// the rows shown without a scroll bar
static const int ROWS_SHOWN = 16;
// the width of a value in characters, the rest is in the tooltip
static const int VALUE_CHARACTERS = 32;

SyncDialog::SyncDialog(const QList<SyncRow>& rows, QWidget* parent): QDialog(parent), m_rows(rows)
{
    setObjectName("syncDialog");
    setWindowTitle(tr("Sync Configuration"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    m_table = new QTreeWidget(this);
    m_table->setObjectName("syncTable");
    m_table->setRootIsDecorated(false);
    m_table->setUniformRowHeights(true);
    m_table->setAllColumnsShowFocus(true);
    m_table->setHeaderLabels(QStringList() << tr("Program") << tr("Component") << tr("Parameter") << tr("Now")
                                           << tr("New") << tr("Source"));
    QString program;
    for (const SyncRow& r : m_rows) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_table);
        // the program once, above its rows
        if (r.program != program) item->setText(columnProgram, r.label);
        program = r.program;
        item->setText(columnComponent, r.component);
        item->setText(columnParameter, r.parameterText());
        item->setText(columnNow, r.now.isEmpty() ? NO_VALUE : r.now);
        item->setText(columnNew, r.next.isEmpty() ? NO_VALUE : r.next);
        item->setText(columnSource, r.problem.isEmpty() ? r.source : r.problem);
        if (r.problem.isEmpty()) {
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(columnProgram, r.ticked() ? Qt::Checked : Qt::Unchecked);
        } else {
            item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
            item->setIcon(columnProgram, style()->standardIcon(QStyle::SP_MessageBoxWarning));
        }
        QStringList tip;
        tip << QDir::toNativeSeparators(r.program) << r.message() << tr("From %1").arg(r.origin);
        if (!r.source.isEmpty()) tip << r.source;
        for (const QPair<QString, QString>& value : r.values) tip << value.first + "/ " + value.second;
        for (int c = 0; c < columnCount; c++) item->setToolTip(c, tip.join('\n'));
    }
    layout->addWidget(m_table);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_apply = buttons->addButton(tr("Apply"), QDialogButtonBox::AcceptRole);
    m_apply->setObjectName("syncApply");
    m_apply->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_table, &QTreeWidget::itemChanged, this, &SyncDialog::updateButtons);
    fit();
    updateButtons();
}

void SyncDialog::fit()
{
    const int character = m_table->fontMetrics().averageCharWidth();
    const int most = character * VALUE_CHARACTERS;
    int width = 0;
    for (int c = 0; c < columnCount; c++) {
        m_table->resizeColumnToContents(c);
        const int wide = m_table->columnWidth(c) + character;
        m_table->setColumnWidth(c, c == columnNow || c == columnNew ? qMin(wide, most) : wide);
        width += m_table->columnWidth(c);
    }
    const int row = m_rows.isEmpty() ? 0 : m_table->visualItemRect(m_table->topLevelItem(0)).height();
    const int frame = 2 * m_table->frameWidth();
    m_table->setMinimumHeight(m_table->header()->sizeHint().height() + frame + row * qMin(m_rows.size(), ROWS_SHOWN));
    width += frame + m_table->verticalScrollBar()->sizeHint().width();
    resize(width + layout()->contentsMargins().left() + layout()->contentsMargins().right(), sizeHint().height());
}

QList<SyncRow> SyncDialog::chosen() const
{
    QList<SyncRow> rows;
    for (int i = 0; i < m_rows.size(); i++) {
        if (m_rows.at(i).problem.isEmpty() && m_table->topLevelItem(i)->checkState(columnProgram) == Qt::Checked) {
            rows << m_rows.at(i);
        }
    }
    return rows;
}

void SyncDialog::updateButtons()
{
    m_apply->setEnabled(!chosen().isEmpty());
}
