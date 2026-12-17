/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The tab of a record, also while it is recorded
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

#ifndef RECORD_DOCUMENT_H
#define RECORD_DOCUMENT_H

#include <QTimer>

#include "editor_document.h"
#include "notice_bar.h"
#include "record.h"

class QPlainTextEdit;
class QPushButton;
class QTableView;
class RecordRowsModel;

// Where the record is from, and Stop while it is recorded
class RecordBar: public NoticeBar {
Q_OBJECT
public:
    explicit RecordBar(QWidget* parent = nullptr);

    void             setRecord(const Record& record, bool recording);

signals:
    void             stopRequested();

private:
    QPushButton*     m_stop;
};

// The files of the project that changed since the record, each compared by its button
class RecordChangesBar: public NoticeBar {
Q_OBJECT
public:
    explicit RecordChangesBar(QWidget* parent = nullptr): NoticeBar(parent) {}

    // no files hide the bar
    void             setChanges(const QString& commit, const QStringList& files);

signals:
    void             compareRequested(const QString& file);

private:
    QList<QPushButton*> m_buttons;
};

// what DATA-15 says of the record
class RecordFindingsBar: public NoticeBar {
Q_OBJECT
public:
    explicit RecordFindingsBar(QWidget* parent = nullptr): NoticeBar(parent) {}

    void             setFindings(const QStringList& findings);
};

// A record of a file, read-only (EDIT-DATA-6): the rows above, the words of the device below. It is
// its own copy of the record, so it stays when the recording ends
class RecordDocument: public EditorDocument {
Q_OBJECT
public:
    explicit RecordDocument(QObject* parent = nullptr);
    ~RecordDocument();

    bool             load(const QString& path, QString* error);
    // a record that begins: its header is told entry by entry
    void             begin(const QString& path);
    void             append(const RecordEntry& entry);
    void             end();
    bool             isRecording() const { return m_recording; }

    const Record&    record() const { return m_record; }
    // the entries that came shown now
    void             refresh();
    // the files that differ now from the commit of the project, relative to its folder
    void             setChanges(const QStringList& files);
    const QStringList& changes() const { return m_changes; }

    QString          mode() const override { return MODE_RECORD; }
    QString          title() const override;
    QString          markerDetail() const override;
    QString          filePath() const override { return m_path; }
    bool             isClean() const override { return true; }
    bool             reload(QString* error) override;
    QWidget*         page() const override { return m_page; }
    QUndoStack*      undoStack() const override { return m_undo; }

    QTableView*      view() const { return m_view; }
    QPlainTextEdit*  lines() const { return m_lines; }
    // of the part with the focus: the cells apart by tabs, or the text; empty for none
    QString          copyText() const;

signals:
    // the count of the marker
    void             countChanged();
    // a field came
    void             headerChanged();
    void             stopRequested();
    void             compareRequested(const QString& file);
    void             selectionChanged();

private:
    void             showLines();
    void             clear();

    QString          m_path;
    Record           m_record;
    bool             m_recording = false;
    // the entries whose words are shown
    int              m_shown = 0;
    bool             m_headerNew = false;
    QStringList      m_changes;
    QUndoStack*      m_undo;
    QWidget*         m_page;
    RecordBar*       m_bar;
    RecordFindingsBar* m_findings;
    RecordChangesBar* m_changesBar;
    RecordRowsModel* m_rows;
    QTableView*      m_view;
    QPlainTextEdit*  m_lines;
    QTimer           m_timer;
};

#endif
