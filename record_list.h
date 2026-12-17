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

#ifndef RECORD_LIST_H
#define RECORD_LIST_H

#include <functional>

#include <QAbstractTableModel>
#include <QDateTime>
#include <QList>
#include <QSharedPointer>
#include <QStringList>

#include "record.h"
#include "record_series.h"
#include "record_store.h"

struct RecordItem {
    QString     store;
    QString     id;
    // empty in a store without files
    QString     file;
    // the lines only of a drawn one and of the one being recorded
    Record      record;
    // why it cannot be read
    QString     error;
    // the files of the project that changed since it
    QStringList changes;
    bool        recording = false;
    // the number of its colour; -1 for one that is not drawn
    int         color = -1;
    // of the file when it was read
    qint64      size = -1;
    QDateTime   time;

    bool        isDrawn() const { return color >= 0; }
    QDateTime   started() const;
    // "<store>/<id>"
    QString     name() const { return store + "/" + id; }
    // "12-13 14:30:05 1a9c09e", the name of the legend
    QString     label() const;
    // what `!` marks: DATA-15, the changes, the error
    QStringList findings() const;
};

// The list of the Records tab (docs/DATA.md), the newest first. No GUI but the colours
class RecordList: public QAbstractTableModel {
Q_OBJECT
public:
    enum Column { columnDraw = 0, columnProgram, columnStarted, columnRows, columnBuild, columnSource, columnNote,
                  columnsTotal };
    typedef QList<QSharedPointer<RecordStore>> Stores;
    // the changed files of the records, by their commits and the files they name
    typedef std::function<QStringList(const Record& record)> Changes;

    explicit RecordList(QObject* parent = nullptr): QAbstractTableModel(parent) {}

    int                      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int                      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant                 data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant                 headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags            flags(const QModelIndex& index) const override;
    bool                     setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

    // the stores as they are now; the ticks and the record being recorded stay
    void                     read(const Stores& stores, const Changes& changes);
    const QList<RecordItem>& items() const { return m_items; }
    // of "[<store>/]<id>", in the first store without one; -1 for none
    int                      find(const QString& name) const;
    // false when it has no rows to read or all the colours are taken
    bool                     setDrawn(int row, bool on, QString* error = nullptr);
    void                     clearDrawn();
    QList<PlotSource>        drawn() const;

    // a record being recorded, with what came before
    void                     begin(const QString& store, const QString& id, const QString& file, const Record& record);
    void                     append(const RecordEntry& entry);
    bool                     isRecording() const { return live() >= 0; }
    // the entries that came are shown
    void                     refresh();
    void                     end();

signals:
    // the drawn records or their rows
    void                     drawnChanged();

private:
    int                      live() const;
    bool                     readLines(RecordItem* item) const;

    Stores                   m_stores;
    QList<RecordItem>        m_items;
    bool                     m_dirty = false;
};

#endif
