/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The whole header of a record, in the Properties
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

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QHeaderView>

#include "record_properties_view.h"
#include "record.h"

enum Column { columnName = 0, columnValue, columnsTotal };

RecordPropertiesView::RecordPropertiesView(QWidget* parent): QTreeWidget(parent)
{
    setColumnCount(columnsTotal);
    setHeaderLabels(QStringList() << tr("Property") << tr("Value"));
    setAlternatingRowColors(true);
    setUniformRowHeights(true);
    header()->setSectionResizeMode(columnName, QHeaderView::ResizeToContents);
    // a commit is taken from here to the git of a terminal
    QAction* copy = new QAction(tr("Copy"), this);
    copy->setShortcut(QKeySequence::Copy);
    copy->setShortcutContext(Qt::WidgetShortcut);
    connect(copy, &QAction::triggered, this, [this]() {
        if (currentItem()) QApplication::clipboard()->setText(currentItem()->text(columnValue));
    });
    addAction(copy);
    setContextMenuPolicy(Qt::ActionsContextMenu);
}

QTreeWidgetItem* RecordPropertiesView::add(QTreeWidgetItem* parent, const QString& name, const QString& value)
{
    QTreeWidgetItem* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(this);
    item->setText(columnName, name);
    item->setText(columnValue, value);
    item->setToolTip(columnValue, value);
    return item;
}

void RecordPropertiesView::setRecord(const Record* record)
{
    clear();
    if (!record) return;
    const QPair<const char*, QString> fields[] = {
        { RECORD_ID, tr("Id") },
        { RECORD_BUILD, tr("Build") },
        { RECORD_PROJECT, tr("Project") },
        { RECORD_PROGRAM, tr("Program") },
        { RECORD_ARCHITECTURE, tr("Architecture") },
        { RECORD_DATA, tr("Data") },
        { RECORD_SOURCE, tr("Source") },
        { RECORD_STARTED, tr("Started") },
        { RECORD_STOPPED, tr("Stopped") },
        { RECORD_NOTE, tr("Note") }
    };
    for (const QPair<const char*, QString>& f : fields) {
        const QString value = record->value(f.first);
        if (!value.isEmpty()) add(nullptr, f.second, value);
    }
    QTreeWidgetItem* columns = nullptr;
    QStringList known;
    for (const RecordTable& t : record->tables()) {
        for (int c = 0; c < t.names.size(); c++) {
            if (known.contains(t.names.at(c))) continue;
            known << t.names.at(c);
            if (!columns) columns = add(nullptr, tr("Columns"), QString());
            add(columns, t.names.at(c), t.columns.at(c).text());
        }
    }
    QTreeWidgetItem* constants = nullptr;
    for (const RecordConstant& c : record->constants()) {
        if (!constants) constants = add(nullptr, tr("Constants"), QString());
        add(constants, c.name, c.literal + " " + c.meaning.text());
    }
    expandAll();
}
