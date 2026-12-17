/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A record of a measurement: what the device printed and what it means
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

#ifndef RECORD_H
#define RECORD_H

#include <functional>

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// the keys of the header (docs/DATA.md, Records)
extern const char* const RECORD_ID;
extern const char* const RECORD_BUILD;
extern const char* const RECORD_PROJECT;
extern const char* const RECORD_PROGRAM;
extern const char* const RECORD_ARCHITECTURE;
extern const char* const RECORD_DATA;
extern const char* const RECORD_SOURCE;
extern const char* const RECORD_STARTED;
extern const char* const RECORD_STOPPED;
extern const char* const RECORD_COLUMN;
extern const char* const RECORD_CONSTANT;
extern const char* const RECORD_NOTE;
// the revision of a program that tells none
extern const char* const RECORD_UNKNOWN;

struct RecordMeaning;

// a field of the header or a line of the device: what every store keeps, in this order
struct RecordEntry {
    enum Kind {
        field = 0,
        // "# a;b": the names of the columns of the rows after it
        table,
        // "1;2"
        row,
        // "# 1;2"
        summary,
        // "# text"
        comment,
        // any other line of the device
        text
    };

    Kind        kind = text;
    // of a field
    QString     key;
    // the value of a field, the line as printed, of a comment without its #
    QString     value;
    // the names of a table, the values of a row
    QStringList fields;

    static RecordEntry header(const QString& key, const QString& value);
    static RecordEntry column(const QString& name, const RecordMeaning& meaning);
    // a line the device printed; columns: of the current table, 0 before the first one. A single
    // word names a column only when isColumn says so, else it is a comment
    typedef std::function<bool(const QString& name)> ColumnTest;
    static RecordEntry device(const QString& line, int columns, const ColumnTest& isColumn);
    // a line of a file
    static RecordEntry stored(const QString& line, int columns, const ColumnTest& isColumn);
    // the line of a file
    QString            line() const;
};

// "instrument.graphml 2edb105": the program a device runs
struct RecordBuild {
    QString program;
    // a commit, or RECORD_UNKNOWN
    QString revision;
    // built from files that were not committed
    bool    changed = false;

    bool    isCommit() const;
    QString text() const;
    static RecordBuild read(const QString& text);
    // the build line "# cyberiada <program> <revision>" of a program; false for another entry
    static bool        read(const RecordEntry& entry, RecordBuild* build);
};

// what a column or a constant of the program means: "k [uV] x1000 title", "?" without an entry of
// the data description
struct RecordMeaning {
    QString quantity;
    QString unit;
    double  scale = 1;
    // of a column
    QString title;

    bool    isKnown() const { return !quantity.isEmpty(); }
    QString text() const;
    static RecordMeaning read(const QString& text);
};

struct RecordConstant {
    QString       name;
    QString       literal;
    RecordMeaning meaning;

    QString       text() const;
    static bool   read(const QString& text, RecordConstant* constant);
};

struct RecordTable {
    QStringList          names;
    // as many as the names
    QList<RecordMeaning> columns;
    int                  rows = 0;

    // "N", "U, mV"; the name of a column without an entry
    QString              title(int column) const;
};

// A value that grows entry by entry, while it is recorded and while it is read
class Record {
    Q_DECLARE_TR_FUNCTIONS(Record)
public:
    // the first line of a file
    static QString              formatLine();
    // the first characters name the format, of any version
    static bool                 isFormat(const QString& text);
    // the text of a file; false with the reason for one that is no record
    static bool                 read(const QString& text, Record* record, QString* error);

    void                        add(const RecordEntry& entry);

    // of the header, empty without one
    QString                     value(const char* key) const { return m_values.value(key); }
    RecordBuild                 build() const { return RecordBuild::read(value(RECORD_BUILD)); }
    const QList<RecordConstant>& constants() const { return m_constants; }
    // the lines of the device: the entries without the fields
    const QList<RecordEntry>&   entries() const { return m_entries; }
    // the names printed again begin another table
    const QList<RecordTable>&   tables() const { return m_tables; }
    // the header and the tables stay, the rows are read again from the store
    void                        forgetLines() { m_entries.clear(); }
    // the rows of all the tables, without the summaries
    int                         rows() const { return m_rows; }
    // of the current table, 0 before the first one
    int                         currentColumns() const { return m_tables.isEmpty() ? 0 : m_tables.last().names.size(); }
    bool                        knows(const QString& column) const { return m_columns.contains(column); }
    // the names of the columns without an entry, each once
    QStringList                 unknownColumns() const;
    // of DATA-15
    QStringList                 findings() const;

    // a value as printed, with a point or a comma; false for an empty field
    static bool                 number(const QString& field, double* value);

private:
    QHash<QString, QString>     m_values;
    QHash<QString, RecordMeaning> m_columns;
    QList<RecordConstant>       m_constants;
    QList<RecordEntry>          m_entries;
    QList<RecordTable>          m_tables;
    int                         m_rows = 0;
};

#endif
