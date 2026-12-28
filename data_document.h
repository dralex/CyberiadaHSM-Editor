/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The table tab of a data description (EDIT-DATA-9, docs/ARCH.md, DataModel)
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

#ifndef DATA_DOCUMENT_H
#define DATA_DOCUMENT_H

#include <functional>

#include "data_context.h"
#include "editor_document.h"
#include "notice_bar.h"

class DataDescription;
class DataTableModel;
class DataView;
class TextDocument;

// what the checks say of a place in the text
struct DataMark {
    int     line = 0;
    int     column = 0;
    QString message;
};

// The error of a text that cannot be shown as a table, and the way to it
class DataErrorBar: public NoticeBar {
Q_OBJECT
public:
    explicit DataErrorBar(QWidget* parent = nullptr);

    // empty hides the bar
    void             setError(const QString& error);

signals:
    void             showRequested();
};

// A view of the text of a data description: the file, the history, the flag and the state of the
// disk are those of the text, which has a tab of its own or none
class DataDocument: public EditorDocument {
Q_OBJECT
public:
    // what the project says of the description; the files are read when the table is shown
    typedef std::function<DataContext(const DataModel&, const QString& file)> ContextReader;

    DataDocument(TextDocument* text, const ContextReader& reader, QObject* parent = nullptr);
    ~DataDocument();

    EditorDocument*  source() const override;
    TextDocument*    text() const { return m_text; }
    DataDescription* data() const { return m_data; }
    DataView*        view() const { return m_view; }
    DataTableModel*  table() const { return m_table; }

    QString          mode() const override { return MODE_DATA; }
    QString          title() const override;
    QString          filePath() const override;
    bool             isClean() const override;
    bool             isEditable() const override;
    bool             save(QString* error) override;
    bool             reload(QString* error) override;
    bool             followFile(const QString& path, QString* error) override;
    QWidget*         page() const override { return m_page; }
    QUndoStack*      undoStack() const override;

    // the text and the files of the project read now
    void             refresh();
    // a file of the project changed: read again when the table is shown, at once when it is
    void             projectChanged();

    // the cell of the place in the text current and in view; false when no row has it
    bool             showPlace(int line, int column);
    // the cell Kind of the name in the group In the programs current and in view; false when the group
    // has no such name
    bool             showName(const QString& name);
    // the place in the text of the current cell, of its entry without one; false for none
    bool             currentPlace(int* line, int* column) const;
    // the cells of the findings marked until the next edit (EDIT-DATA-1)
    void             setMarks(const QList<DataMark>& marks);

    // the measured quantity of a row or of its parent, empty for another one
    QString          measuredAt(const QModelIndex& index) const;
    bool             canRemove() const;
    bool             removeSelected(QString* error);

signals:
    // the selection, the current cell or the editing of one
    void             viewChanged();
    void             programActivated(const DataProgram& program);
    // of a measured quantity
    void             calibrateRequested(const QString& quantity);
    // the error of the text is to be shown there
    void             showErrorRequested();

protected:
    bool             eventFilter(QObject* object, QEvent* event) override;

private:
    void             descriptionChanged();
    void             readContext();
    int              positionOf(int line, int column) const;
    void             showMenu(const QPoint& position);

    TextDocument*    m_text;
    DataDescription* m_data;
    QWidget*         m_page;
    DataErrorBar*    m_bar;
    DataTableModel*  m_table;
    DataView*        m_view;
    ContextReader    m_reader;
    // the context is of an earlier text or of earlier files
    bool             m_contextOld = true;
};

#endif
