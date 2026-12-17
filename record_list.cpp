/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The records of the stores of a project, the ones drawn ticked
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

#include <algorithm>

#include <QApplication>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPalette>
#include <QStyle>

#include "record_list.h"
#include "cyberiada_constants.h"
#include "repository_status.h"

static const char* const TIME_FORMAT = "MM-dd HH:mm:ss";
static const char* const LONG_TIME_FORMAT = "yyyy-MM-dd HH:mm:ss";
static const char* const DEVICE_SOURCE = "device";
// a build of files that were not committed
static const char* const CHANGED_BUILD = "+";
// the size of the line of a drawn record
static const QSize LINE_SIZE(20, 12);
static const int LINE_WIDTH = 3;

static QString buildText(const RecordBuild& build)
{
    return build.isCommit() ? build.revision.left(GIT_SHORT_HASH) + (build.changed ? CHANGED_BUILD : "") : QString();
}

QDateTime RecordItem::started() const
{
    return QDateTime::fromString(record.value(RECORD_STARTED), Qt::ISODate);
}

QString RecordItem::label() const
{
    const QDateTime time = started();
    QStringList parts;
    parts << (time.isValid() ? time.toString(TIME_FORMAT) : id);
    if (record.build().isCommit()) parts << buildText(record.build());
    return parts.join(' ');
}

QStringList RecordItem::findings() const
{
    if (!error.isEmpty()) return QStringList() << error;
    QStringList list = record.findings();
    if (!changes.isEmpty()) {
        list << RecordList::tr("Changed since %1: %2").arg(record.value(RECORD_PROJECT).left(GIT_SHORT_HASH), changes.join(", "));
    }
    return list;
}

int RecordList::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

int RecordList::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : columnsTotal;
}

// "device uno /dev/ttyACM0": the board; else the kind of the source
static QString sourceText(const Record& record)
{
    const QStringList words = record.value(RECORD_SOURCE).split(' ');
    return words.size() > 1 && words.first() == DEVICE_SOURCE ? words.at(1) : words.first();
}

static QIcon lineIcon(int color)
{
    const QColor back = QApplication::palette().color(QPalette::Base);
    const bool dark = back.lightness() < QApplication::palette().color(QPalette::Text).lightness();
    QPixmap picture(LINE_SIZE);
    // on the background of the plot: the selected row may have the colour of the line
    picture.fill(back);
    QPainter painter(&picture);
    painter.fillRect(LINE_WIDTH, (LINE_SIZE.height() - LINE_WIDTH) / 2, LINE_SIZE.width() - 2 * LINE_WIDTH, LINE_WIDTH,
                     Plot::color(color, dark));
    QIcon icon(picture);
    // not tinted in the selected row
    icon.addPixmap(picture, QIcon::Selected);
    return icon;
}

QVariant RecordList::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()) return QVariant();
    const RecordItem& item = m_items.at(index.row());
    const Record& record = item.record;
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case columnProgram: {
            const QString program = record.value(RECORD_PROGRAM);
            return program.isEmpty() ? item.id : QFileInfo(program).completeBaseName();
        }
        case columnStarted: return item.started().toString(TIME_FORMAT);
        case columnRows: return item.error.isEmpty() ? QVariant(record.rows()) : QVariant();
        case columnBuild: return buildText(record.build());
        case columnSource: return sourceText(record);
        case columnNote: return record.value(RECORD_NOTE);
        }
        return QVariant();
    case Qt::CheckStateRole:
        return index.column() == columnDraw ? QVariant(item.isDrawn() ? Qt::Checked : Qt::Unchecked) : QVariant();
    case Qt::DecorationRole:
        if (index.column() == columnDraw && item.isDrawn()) return lineIcon(item.color);
        if (index.column() == columnProgram && !item.findings().isEmpty()) {
            return QApplication::style()->standardIcon(QStyle::SP_MessageBoxWarning);
        }
        return QVariant();
    case Qt::TextAlignmentRole:
        return index.column() == columnRows ? QVariant(int(Qt::AlignRight | Qt::AlignVCenter)) : QVariant();
    case Qt::ToolTipRole: {
        if (index.column() == columnDraw && !item.isDrawn() && !(flags(index) & Qt::ItemIsUserCheckable)) {
            return item.error.isEmpty() ? tr("%1 records are drawn together at most").arg(RECORD_COLORS) : item.error;
        }
        QStringList lines = QStringList() << item.name();
        const QDateTime time = item.started();
        if (time.isValid()) lines << time.toString(LONG_TIME_FORMAT);
        const QString source = record.value(RECORD_SOURCE);
        if (!source.isEmpty()) lines << source;
        return (lines + item.findings()).join('\n');
    }
    }
    return QVariant();
}

QVariant RecordList::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return QVariant();
    switch (section) {
    case columnProgram: return tr("Program");
    case columnStarted: return tr("Started");
    case columnRows: return tr("Rows");
    case columnBuild: return tr("Build");
    case columnSource: return tr("Source");
    case columnNote: return tr("Note");
    }
    return QVariant();
}

Qt::ItemFlags RecordList::flags(const QModelIndex& index) const
{
    Qt::ItemFlags f = QAbstractTableModel::flags(index);
    if (!index.isValid() || index.column() != columnDraw) return f;
    const RecordItem& item = m_items.at(index.row());
    const bool free = item.isDrawn() || drawn().size() < RECORD_COLORS;
    return item.error.isEmpty() && free ? f | Qt::ItemIsUserCheckable : f;
}

bool RecordList::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (!index.isValid() || index.column() != columnDraw || role != Qt::CheckStateRole) return false;
    return setDrawn(index.row(), value.toInt() == Qt::Checked);
}

bool RecordList::readLines(RecordItem* item) const
{
    for (const QSharedPointer<RecordStore>& store : m_stores) {
        if (store->name() == item->store) return store->read(item->id, &item->record, &item->error);
    }
    return false;
}

void RecordList::read(const Stores& stores, const Changes& changes)
{
    QList<RecordItem> items;
    for (const QSharedPointer<RecordStore>& store : stores) {
        for (const QString& id : store->ids()) {
            RecordItem item;
            item.store = store->name();
            item.id = id;
            item.file = store->file(id);
            const int known = find(item.name());
            if (known >= 0 && m_items.at(known).recording) continue;
            const QFileInfo info(item.file);
            if (known >= 0 && !item.file.isEmpty() && m_items.at(known).file == item.file &&
                m_items.at(known).size == info.size() && m_items.at(known).time == info.lastModified()) {
                item = m_items.at(known);
            } else {
                if (known >= 0) item.color = m_items.at(known).color;
                item.size = info.size();
                item.time = info.lastModified();
                if (!store->read(id, &item.record, &item.error)) item.color = -1;
                if (!item.isDrawn()) item.record.forgetLines();
            }
            item.changes = item.error.isEmpty() ? changes(item.record) : QStringList();
            items << item;
        }
    }
    if (live() >= 0) items << m_items.at(live());
    // a record without its time is an old one
    std::stable_sort(items.begin(), items.end(), [](const RecordItem& a, const RecordItem& b) {
        const QDateTime first = a.started(), second = b.started();
        if (first.isValid() != second.isValid()) return first.isValid();
        return first == second ? a.id > b.id : first > second;
    });
    beginResetModel();
    m_stores = stores;
    m_items = items;
    endResetModel();
    emit drawnChanged();
}

int RecordList::find(const QString& name) const
{
    // a name of the first store needs no prefix
    const QString whole = name.contains('/') || m_stores.isEmpty() ? name : m_stores.first()->name() + "/" + name;
    for (int i = 0; i < m_items.size(); i++) {
        if (m_items.at(i).name() == whole) return i;
    }
    return -1;
}

bool RecordList::setDrawn(int row, bool on, QString* error)
{
    RecordItem& item = m_items[row];
    if (item.isDrawn() == on) return true;
    if (on) {
        if (!item.error.isEmpty()) {
            if (error) *error = item.error;
            return false;
        }
        QList<int> taken;
        for (const RecordItem& i : m_items) taken << i.color;
        int color = 0;
        while (taken.contains(color)) color++;
        if (color >= RECORD_COLORS) {
            if (error) *error = tr("%1 records are drawn together at most").arg(RECORD_COLORS);
            return false;
        }
        if (!item.recording && !readLines(&item)) {
            if (error) *error = item.error;
            emit dataChanged(index(row, 0), index(row, columnsTotal - 1));
            return false;
        }
        item.color = color;
    } else {
        item.color = -1;
        if (!item.recording) item.record.forgetLines();
    }
    // a colour freed or taken opens or closes the ticks of the others
    emit dataChanged(index(0, 0), index(m_items.size() - 1, columnsTotal - 1));
    emit drawnChanged();
    return true;
}

void RecordList::clearDrawn()
{
    for (int i = 0; i < m_items.size(); i++) setDrawn(i, false);
}

QList<PlotSource> RecordList::drawn() const
{
    QList<PlotSource> list;
    for (const RecordItem& item : m_items) {
        if (!item.isDrawn()) continue;
        PlotSource source;
        source.id = item.name();
        source.name = item.label();
        source.color = item.color;
        source.record = &item.record;
        list << source;
    }
    return list;
}

int RecordList::live() const
{
    for (int i = 0; i < m_items.size(); i++) {
        if (m_items.at(i).recording) return i;
    }
    return -1;
}

void RecordList::begin(const QString& store, const QString& id, const QString& file, const Record& record)
{
    const int known = find(store + "/" + id);
    beginResetModel();
    // its file was read already
    if (known >= 0) m_items.removeAt(known);
    RecordItem item;
    item.store = store;
    item.id = id;
    item.file = file;
    item.record = record;
    item.recording = true;
    m_items.prepend(item);
    endResetModel();
}

void RecordList::append(const RecordEntry& entry)
{
    const int row = live();
    if (row < 0) return;
    m_items[row].record.add(entry);
    m_dirty = true;
}

void RecordList::refresh()
{
    const int row = live();
    if (row < 0 || !m_dirty) return;
    m_dirty = false;
    emit dataChanged(index(row, 0), index(row, columnsTotal - 1));
    if (m_items.at(row).isDrawn()) emit drawnChanged();
}

void RecordList::end()
{
    refresh();
    const int row = live();
    if (row < 0) return;
    RecordItem& item = m_items[row];
    item.recording = false;
    const QFileInfo info(item.file);
    item.size = info.size();
    item.time = info.lastModified();
    if (!item.isDrawn()) item.record.forgetLines();
    emit dataChanged(index(row, 0), index(row, columnsTotal - 1));
}
