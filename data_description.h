/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The data description a text holds, for its table and its Properties (docs/ARCH.md, DataModel)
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

#ifndef DATA_DESCRIPTION_H
#define DATA_DESCRIPTION_H

#include <functional>

#include <QObject>
#include <QString>

#include "data_edit.h"
#include "data_model.h"
#include "json_text.h"

class QTimer;
class TextDocument;

// The text is the document: this is what it says, read a while after its last change, and the
// edits of the cells written back into it as undo steps (EDIT-DATA-9, EDIT-DATA-12)
class DataDescription: public QObject {
Q_OBJECT
public:
    typedef std::function<bool(DataEdit&)> Change;

    explicit DataDescription(TextDocument* text);

    TextDocument*    document() const { return m_text; }
    // of the last text that was a JSON object
    const DataModel& model() const { return m_model; }
    // the text is one now
    bool             isValid() const { return m_valid; }
    // why not, with the line and the column
    const JsonCheck& error() const { return m_error; }
    // the text can be edited and is valid
    bool             isEditable() const;
    // read the text now when it changed since
    void             refresh();

    // one undo step of the label; false with the reason
    bool             edit(const Change& change, const QString& label, QString* error);
    // the same without the change
    bool             canEdit(const Change& change, QString* error) const;

signals:
    // read again, or the text can be edited and could not, or the other way round
    void             changed();

private:
    TextDocument*    m_text;
    QTimer*          m_timer;
    DataModel        m_model;
    JsonCheck        m_error;
    bool             m_valid = false;
    int              m_revision = -1;
};

#endif
