/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Records tab of a project: the list of the records and their plot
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

#ifndef RECORDS_DOCUMENT_H
#define RECORDS_DOCUMENT_H

#include <QTableView>
#include <QTimer>

#include "data_model.h"
#include "editor_document.h"
#include "record_list.h"
#include "record_series.h"

class QComboBox;
class QPushButton;
class RecordPlot;

// the space ticks the selected record, Enter opens it
class RecordListView: public QTableView {
Q_OBJECT
public:
    explicit RecordListView(QWidget* parent = nullptr): QTableView(parent) {}

signals:
    void             tickRequested(int row);
    void             openRequested(int row);

protected:
    void             keyPressEvent(QKeyEvent* event) override;
};

// The list on the left ticks what the plot on the right draws (EDIT-DATA-7/8). It has no file and
// nothing to save; one a project
class RecordsDocument: public EditorDocument {
Q_OBJECT
public:
    // projectFile: the CYBERIADA.md
    explicit RecordsDocument(const QString& projectFile, QObject* parent = nullptr);
    ~RecordsDocument();

    // the project as it is now; at first the newest record is ticked
    void             read(const QString& title, const DataModel& model, const RecordList::Stores& stores,
                          const RecordList::Changes& changes);
    // a recording: its record so far, the entries as they come, its end
    void             begin(const QString& store, const QString& id, const QString& file, const Record& record);
    void             append(const RecordEntry& entry);
    void             end();

    RecordList*      list() const { return m_list; }
    QTableView*      view() const { return m_view; }
    RecordPlot*      plotView() const { return m_plotView; }
    const Plot&      plot() const { return m_plot; }
    // an axis the ticked records have not is refused
    bool             setOptions(const PlotOptions& options, QString* error);
    // the record under the cursor; nullptr for none
    const RecordItem* currentItem() const;

    QString          mode() const override { return MODE_RECORDS; }
    QString          title() const override { return m_title; }
    QString          filePath() const override { return QString(); }
    QString          baseFile() const override { return m_projectFile; }
    bool             isClean() const override { return true; }
    QWidget*         page() const override { return m_page; }
    QUndoStack*      undoStack() const override { return m_undo; }

signals:
    void             openRequested(const QString& file);
    // with the record that is drawn, empty for none
    void             calibrateRequested(const QString& record);
    void             currentChanged();
    // the plot was drawn anew: an empty one is not exported
    void             plotChanged();

private:
    void             updatePlot();
    void             showAxes(const QList<PlotAxis>& axes);
    void             axisChosen();
    void             open(int row);

    QString          m_projectFile;
    QString          m_title;
    DataModel        m_model;
    RecordList*      m_list;
    Plot             m_plot;
    PlotOptions      m_options;
    QStringList      m_axes;
    bool             m_wasRead = false;
    QUndoStack*      m_undo;
    QWidget*         m_page;
    RecordListView*  m_view;
    RecordPlot*      m_plotView;
    QComboBox*       m_x;
    QComboBox*       m_y;
    QComboBox*       m_draw;
    QPushButton*     m_fit;
    QPushButton*     m_calibrate;
    QTimer           m_timer;
};

#endif
