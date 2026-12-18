/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of a data description by name (docs/DATA.md, The two tabs)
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

#ifndef DATA_EDIT_H
#define DATA_EDIT_H

#include <QCoreApplication>
#include <QString>

#include "data_model.h"
#include "json_edit.h"

// The quantities, the code names and the stores of a description changed as its table, its
// Properties and the batch verbs change them, without a GUI. A value that cannot be taken is
// refused: false, the reason in error(), nothing changed
class DataEdit {
    Q_DECLARE_TR_FUNCTIONS(DataEdit)
public:
    explicit DataEdit(const QString& text);

    const DataModel& model() const { return m_model; }
    const QString&   error() const { return m_error; }
    const QString&   text() const { return json.text(); }
    const QList<TextReplacement>& replacements() const { return json.replacements(); }

    // given, of the unit 1, its symbol is the id
    bool             newQuantity(const QString& id);
    // the title may be empty
    bool             newQuantity(const QString& id, const QString& tex, const QString& title, const QString& unit,
                                 const QString& kind);
    // in the code entries too
    bool             renameQuantity(const QString& id, const QString& to);
    // a field of the format, an empty value removes it. `value` as its cell takes it: 4.883,
    // 4.883 ± 0.005 or a parameter of the architecture, written as `from`. What the kind does not
    // allow goes with it
    bool             setQuantity(const QString& id, const QString& field, const QString& value);
    // with its code names
    bool             removeQuantity(const QString& id);

    bool             newCode(const QString& name, const QString& quantity, const QString& role, const QString& type = QString());
    bool             renameCode(const QString& name, const QString& to);
    bool             setCode(const QString& name, const QString& field, const QString& value);
    bool             removeCode(const QString& name);

    // the first edit of a description without stores writes the one it has then
    bool             newStore(const QString& id, const QString& driver, const QString& path);
    // in the sources that name it too
    bool             renameStore(const QString& id, const QString& to);
    bool             setStore(const QString& id, const QString& field, const QString& value);
    bool             setDefaultStore(const QString& id);
    // its records stay on the disk
    bool             removeStore(const QString& id);

    // the text of a range as its cell shows it
    static QString   rangeText(double min, double max);
    static QString   numberText(double value);

private:
    bool             fail(const QString& error);
    // the text is read again after the change
    bool             done(bool ok = true);
    bool             isName(const QString& name);
    bool             hasQuantity(const QString& id);
    bool             hasCode(const QString& name);
    bool             listed(const QStringList& list, const QString& field, const QString& value);
    // a number as JSON writes it
    bool             number(const QString& text, QString* json);
    bool             setValue(const QString& id, const QString& text);
    bool             setRange(const QString& id, const QString& text);
    bool             setKind(const QString& id, const QString& kind);
    // the member removed when it is there
    void             drop(const QString& id, const char* field);
    bool             hasStore(const QString& id);
    void             writeStores();

    JsonEdit         json;
    DataModel        m_model;
    QString          m_error;
};

#endif
