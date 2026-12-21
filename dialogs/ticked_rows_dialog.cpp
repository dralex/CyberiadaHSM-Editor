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

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "ticked_rows_dialog.h"

// the rows shown without a scroll bar
static const int ROWS_SHOWN = 16;
// the width of a value in characters, the rest is in the tooltip
static const int VALUE_CHARACTERS = 32;

TickedRowsDialog::TickedRowsDialog(const QString& name, const QString& title, const QStringList& headers,
                                   const QString& apply, const QList<Row>& rows, const QList<int>& values,
                                   QWidget* parent):
    QDialog(parent), m_rows(rows), m_values(values)
{
    setObjectName(name + "Dialog");
    setWindowTitle(title);
    QVBoxLayout* layout = new QVBoxLayout(this);
    m_table = new QTreeWidget(this);
    m_table->setObjectName(name + "Table");
    m_table->setRootIsDecorated(false);
    m_table->setUniformRowHeights(true);
    m_table->setAllColumnsShowFocus(true);
    m_table->setHeaderLabels(headers);
    for (const Row& r : m_rows) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_table);
        for (int c = 0; c < r.cells.size(); c++) {
            item->setText(c, r.cells.at(c));
            item->setToolTip(c, r.tip);
        }
        if (r.applicable) {
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(0, r.ticked ? Qt::Checked : Qt::Unchecked);
        } else {
            item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
            item->setIcon(0, style()->standardIcon(QStyle::SP_MessageBoxWarning));
        }
    }
    layout->addWidget(m_table);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_apply = buttons->addButton(apply, QDialogButtonBox::AcceptRole);
    m_apply->setObjectName(name + "Apply");
    m_apply->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_table, &QTreeWidget::itemChanged, this, &TickedRowsDialog::updateButtons);
    fit();
    updateButtons();
}

void TickedRowsDialog::fit()
{
    const int character = m_table->fontMetrics().averageCharWidth();
    const int most = character * VALUE_CHARACTERS;
    int width = 0;
    for (int c = 0; c < m_table->columnCount(); c++) {
        m_table->resizeColumnToContents(c);
        const int wide = m_table->columnWidth(c) + character;
        m_table->setColumnWidth(c, m_values.contains(c) ? qMin(wide, most) : wide);
        width += m_table->columnWidth(c);
    }
    const int row = m_rows.isEmpty() ? 0 : m_table->visualItemRect(m_table->topLevelItem(0)).height();
    const int frame = 2 * m_table->frameWidth();
    m_table->setMinimumHeight(m_table->header()->sizeHint().height() + frame + row * qMin(m_rows.size(), ROWS_SHOWN));
    width += frame + m_table->verticalScrollBar()->sizeHint().width();
    resize(width + layout()->contentsMargins().left() + layout()->contentsMargins().right(), sizeHint().height());
}

QList<int> TickedRowsDialog::chosenRows() const
{
    QList<int> rows;
    for (int i = 0; i < m_rows.size(); i++) {
        if (m_rows.at(i).applicable && m_table->topLevelItem(i)->checkState(0) == Qt::Checked) rows << i;
    }
    return rows;
}

void TickedRowsDialog::updateButtons()
{
    m_apply->setEnabled(!chosenRows().isEmpty());
}
