/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A record of a measurement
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

#include <limits>

#include <QRegularExpression>

#include "record.h"
#include "repository_status.h"
#include "si_units.h"

const char* const RECORD_ID = "id";
const char* const RECORD_BUILD = "build";
const char* const RECORD_PROJECT = "project";
const char* const RECORD_PROGRAM = "program";
const char* const RECORD_ARCHITECTURE = "architecture";
const char* const RECORD_DATA = "data";
const char* const RECORD_SOURCE = "source";
const char* const RECORD_STARTED = "started";
const char* const RECORD_STOPPED = "stopped";
const char* const RECORD_COLUMN = "column";
const char* const RECORD_CONSTANT = "constant";
const char* const RECORD_NOTE = "note";
const char* const RECORD_UNKNOWN = "unknown";

namespace {

const char* const FORMAT_LINE = "# Cyberiada-Record-";
const char* const FORMAT_VERSION = "0.1";

const char* const keys[] = {
    RECORD_ID, RECORD_BUILD, RECORD_PROJECT, RECORD_PROGRAM, RECORD_ARCHITECTURE, RECORD_DATA, RECORD_SOURCE,
    RECORD_STARTED, RECORD_STOPPED, RECORD_COLUMN, RECORD_CONSTANT, RECORD_NOTE
};

const QChar SEPARATOR(';');
const QChar COMMENT('#');
// a line of the device that is neither a row nor a comment
const char* const TEXT_MARK = "#>";
const char* const BUILD_WORD = "cyberiada ";
const char* const CHANGED = "+";
const char* const NO_ENTRY = "?";
const char* const ASSIGN = " = ";

// the text of a comment: "# text", "#text"
QString commentText(const QString& line)
{
    return line.mid(1).trimmed();
}

// "key: value" of a known key
bool isField(const QString& comment, QString* key, QString* value)
{
    const int colon = comment.indexOf(':');
    if (colon <= 0) return false;
    for (const char* k : keys) {
        if (comment.leftRef(colon) != QLatin1String(k)) continue;
        *key = k;
        *value = comment.mid(colon + 1).trimmed();
        return true;
    }
    return false;
}

QStringList split(const QString& text)
{
    QStringList fields;
    for (const QString& f : text.split(SEPARATOR)) fields << f.trimmed();
    return fields;
}

bool areNames(const QStringList& fields)
{
    static const QRegularExpression name("\\A[A-Za-z_]\\w*\\z");
    for (const QString& f : fields) {
        if (!name.match(f).hasMatch()) return false;
    }
    return true;
}

// the values of a row of a table of so many columns; a single number is a row only of a table of one
// column, an empty field a value the program did not print
bool areValues(const QStringList& fields, int columns)
{
    if (columns == 0 || (fields.size() == 1 && columns > 1)) return false;
    bool some = false;
    for (const QString& f : fields) {
        double value;
        if (Record::number(f, &value)) some = true;
        else if (!f.isEmpty()) return false;
    }
    return some;
}

QString scaleText(double scale)
{
    return QString::number(scale, 'g', std::numeric_limits<double>::digits10);
}

} // namespace

RecordEntry RecordEntry::header(const QString& key, const QString& value)
{
    RecordEntry e;
    e.kind = field;
    e.key = key;
    // a line of the file
    e.value = value.simplified();
    return e;
}

RecordEntry RecordEntry::column(const QString& name, const RecordMeaning& meaning)
{
    return header(RECORD_COLUMN, name + ASSIGN + meaning.text());
}

RecordEntry RecordEntry::device(const QString& line, int columns, const ColumnTest& isColumn)
{
    RecordEntry e;
    e.value = line;
    if (line.startsWith(COMMENT)) {
        const QString comment = commentText(line);
        const QStringList fields = split(comment);
        QString key, value;
        // it would be read as a field of the header
        if (line.startsWith(TEXT_MARK) || line.startsWith(FORMAT_LINE) || isField(comment, &key, &value)) return e;
        if (areNames(fields) && (fields.size() > 1 || isColumn(fields.first()))) e.kind = table;
        else if (areValues(fields, columns)) e.kind = summary;
        else e.kind = comment.isEmpty() ? text : RecordEntry::comment;
        if (e.kind == table || e.kind == summary) e.fields = fields;
        if (e.kind == RecordEntry::comment) e.value = comment;
        return e;
    }
    const QStringList fields = split(line);
    if (areValues(fields, columns)) {
        e.kind = row;
        e.fields = fields;
    }
    return e;
}

RecordEntry RecordEntry::stored(const QString& line, int columns, const ColumnTest& isColumn)
{
    QString key, value;
    if (line.startsWith(TEXT_MARK)) {
        RecordEntry e;
        e.value = line.mid(int(qstrlen(TEXT_MARK)));
        if (e.value.startsWith(' ')) e.value.remove(0, 1);
        return e;
    }
    if (line.startsWith(COMMENT) && isField(commentText(line), &key, &value)) return header(key, value);
    return device(line, columns, isColumn);
}

QString RecordEntry::line() const
{
    switch (kind) {
    case field:
        return QString("# %1: %2").arg(key, value);
    case comment:
        return "# " + value;
    case text:
        return value.isEmpty() ? QString(TEXT_MARK) : QString("%1 %2").arg(TEXT_MARK, value);
    case table:
    case row:
    case summary:
        break;
    }
    return value;
}

bool RecordBuild::isCommit() const
{
    static const QRegularExpression hash("\\A[0-9a-f]+\\z");
    return hash.match(revision).hasMatch();
}

QString RecordBuild::text() const
{
    const QString tail = revision + (changed ? CHANGED : "");
    return program.isEmpty() ? tail : program + " " + tail;
}

RecordBuild RecordBuild::read(const QString& text)
{
    RecordBuild b;
    const int space = text.lastIndexOf(' ');
    b.program = text.left(qMax(0, space));
    b.revision = text.mid(space + 1);
    b.changed = b.revision.endsWith(CHANGED);
    if (b.changed) b.revision.chop(int(qstrlen(CHANGED)));
    if (b.revision.isEmpty()) b.revision = RECORD_UNKNOWN;
    return b;
}

bool RecordBuild::read(const RecordEntry& entry, RecordBuild* build)
{
    if (entry.kind != RecordEntry::comment || !entry.value.startsWith(BUILD_WORD)) return false;
    const QString text = entry.value.mid(int(qstrlen(BUILD_WORD))).trimmed();
    // a program and its revision
    if (!text.contains(' ')) return false;
    *build = read(text);
    return true;
}

QString RecordMeaning::text() const
{
    if (!isKnown()) return NO_ENTRY;
    QString s = QString("%1 [%2]").arg(quantity, unit);
    if (scale != 1) s += " x" + scaleText(scale);
    return title.isEmpty() ? s : s + " " + title;
}

RecordMeaning RecordMeaning::read(const QString& text)
{
    static const QRegularExpression known("\\A(\\S+) \\[([^\\]]*)\\](?: x([0-9.eE+-]+)(?= |\\z))?(?: (.*))?\\z");
    RecordMeaning m;
    const QRegularExpressionMatch match = known.match(text);
    if (!match.hasMatch()) return m;
    m.quantity = match.captured(1);
    m.unit = match.captured(2);
    if (!match.captured(3).isEmpty()) m.scale = match.captured(3).toDouble();
    m.title = match.captured(4);
    return m;
}

QString RecordConstant::text() const
{
    return name + ASSIGN + literal + " " + meaning.text();
}

bool RecordConstant::read(const QString& text, RecordConstant* constant)
{
    // the literal is a text of C: the meaning is at the end
    static const QRegularExpression line("\\A(\\S+) = (.*?) (\\?|\\S+ \\[[^\\]]*\\](?: x[0-9.eE+-]+)?)\\z");
    const QRegularExpressionMatch m = line.match(text);
    if (!m.hasMatch()) return false;
    constant->name = m.captured(1);
    constant->literal = m.captured(2);
    constant->meaning = RecordMeaning::read(m.captured(3));
    return true;
}

QString RecordTable::title(int column) const
{
    const RecordMeaning& m = columns.at(column);
    if (!m.isKnown()) return names.at(column);
    QString unit = m.unit == UNIT_ONE ? QString() : m.unit;
    if (m.scale != 1) unit = (unit.isEmpty() ? QString() : unit + " ") + QChar(0x00d7) + scaleText(m.scale);
    return unit.isEmpty() ? m.quantity : m.quantity + ", " + unit;
}

QString Record::formatLine()
{
    return QString(FORMAT_LINE) + FORMAT_VERSION;
}

bool Record::isFormat(const QString& text)
{
    return text.startsWith(FORMAT_LINE);
}

bool Record::read(const QString& text, Record* record, QString* error)
{
    QStringList lines = text.split('\n');
    if (lines.last().isEmpty()) lines.removeLast();
    for (QString& line : lines) {
        if (line.endsWith('\r')) line.chop(1);
    }
    const QString format = lines.value(0).trimmed();
    if (!isFormat(format)) {
        if (error) *error = tr("the file does not start with %1").arg(formatLine());
        return false;
    }
    if (format != formatLine()) {
        if (error) *error = tr("the record is of another version: %1").arg(format.mid(1).trimmed());
        return false;
    }
    *record = Record();
    // the columns of a table are told before it
    auto isColumn = [record](const QString& name) { return record->knows(name); };
    for (int i = 1; i < lines.size(); i++) record->add(RecordEntry::stored(lines.at(i), record->currentColumns(), isColumn));
    return true;
}

void Record::add(const RecordEntry& entry)
{
    if (entry.kind == RecordEntry::field) {
        if (entry.key == RECORD_COLUMN) {
            const int at = entry.value.indexOf(ASSIGN);
            if (at > 0) m_columns.insert(entry.value.left(at), RecordMeaning::read(entry.value.mid(at + int(qstrlen(ASSIGN)))));
        } else if (entry.key == RECORD_CONSTANT) {
            RecordConstant c;
            if (RecordConstant::read(entry.value, &c)) m_constants << c;
        } else {
            m_values.insert(entry.key, entry.value);
        }
        return;
    }
    if (entry.kind == RecordEntry::table) {
        RecordTable t;
        t.names = entry.fields;
        for (const QString& name : t.names) t.columns << m_columns.value(name);
        m_tables << t;
    } else if (entry.kind == RecordEntry::row && !m_tables.isEmpty()) {
        m_tables.last().rows++;
        m_rows++;
    }
    m_entries << entry;
}

QStringList Record::unknownColumns() const
{
    QStringList names;
    for (const RecordTable& t : m_tables) {
        for (int c = 0; c < t.names.size(); c++) {
            if (!t.columns.at(c).isKnown() && !names.contains(t.names.at(c))) names << t.names.at(c);
        }
    }
    return names;
}

QStringList Record::findings() const
{
    QStringList list;
    const RecordBuild b = build();
    const QString commit = value(RECORD_PROJECT), program = value(RECORD_PROGRAM);
    // the header of a recording is not told yet
    if (value(RECORD_BUILD).isEmpty()) return list;
    if (!b.isCommit()) {
        list << tr("the revision of the program is unknown");
    } else {
        if (b.changed) list << tr("the program was built from files that were not committed");
        if (!commit.isEmpty() && !commit.startsWith(b.revision)) {
            list << tr("the program was built at %1, the project was at %2")
                    .arg(b.revision.left(GIT_SHORT_HASH), commit.left(GIT_SHORT_HASH));
        }
    }
    if (!b.program.isEmpty() && !program.isEmpty() && b.program != program) {
        list << tr("the device ran %1, not %2").arg(b.program, program);
    }
    const QStringList unknown = unknownColumns();
    if (!unknown.isEmpty()) list << tr("no entry of the data for the columns: %1").arg(unknown.join(", "));
    return list;
}

bool Record::number(const QString& field, double* value)
{
    static const QRegularExpression decimal("\\A[+-]?(?:\\d+(?:[.,]\\d*)?|[.,]\\d+)(?:[eE][+-]?\\d+)?\\z");
    if (!decimal.match(field).hasMatch()) return false;
    bool ok = false;
    *value = QString(field).replace(',', '.').toDouble(&ok);
    return ok;
}
