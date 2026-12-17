/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A data description, data.json (docs/DATA.md; docs/ARCH.md, DataModel)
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

#ifndef DATA_MODEL_H
#define DATA_MODEL_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QMap>
#include <QString>

struct JsonNode;
struct SiUnit;

// what is wrong with the text: the rules DATA-n of docs/DATA.md
struct DataFinding {
    QString rule;
    // "error", "warning", "info"
    QString severity;
    // in the text
    int     position = 0;
    QString message;
};

// the fields of an entry with the places of their values in the text
struct DataFields {
    // of the key of the entry
    int                 position = 0;
    QHash<QString, int> places;

    // of the value of a field, of the entry without it
    int place(const QString& field) const { return places.value(field, position); }
};

struct DataQuantity: public DataFields {
    QString id;
    QString tex;
    QString title;
    QString unit;
    // a known one or empty
    QString kind;
    bool    hasValue = false;
    double  value = 0;
    bool    hasUncertainty = false;
    double  uncertainty = 0;
    bool    hasRange = false;
    double  min = 0;
    double  max = 0;
    QString source;
    // [<architecture file>#]<element>.<parameter>
    QString from;
    QString ontology;

    // read or computed at run time: no value to write
    bool    computed() const;
};

struct DataCode: public DataFields {
    QString name;
    QString quantity;
    // a known one or empty
    QString role;
    QString type;
    // empty for the one of the quantity
    QString unit;
    double  scale = 1;

    bool    isConstant() const;
    bool    isVariable() const;
};

struct DataStore: public DataFields {
    QString name;
    QString driver;
    QString path;
};

// a type of C a constant or a variable may have
struct DataType {
    QString name;
    // of the literal
    QString suffix;
    bool    integer = false;
    bool    isSigned = true;
    // the fixed size, else the type whose size the platform gives: int, long; empty for a
    // floating type
    int     bits = 0;
    QString sizeOf;

    bool    isValid() const { return !name.isEmpty(); }
    // the size with the sizes of a platform, 0 when they do not tell it
    int     size(const QMap<QString, int>& sizes) const;
    // the integer type of the size holds the value
    bool    holds(double value, int size) const;

    static DataType read(const QString& name);
};

// a value; a text that is not JSON or no data description has no entries
class DataModel {
    Q_DECLARE_TR_FUNCTIONS(DataModel)
public:
    static DataModel           parse(const QString& text);
    // the text names the format, broken or not
    static bool                isDataDescription(const QString& text);

    const QList<DataQuantity>& quantities() const { return m_quantities; }
    const QList<DataCode>&     code() const { return m_code; }
    const QList<DataStore>&    stores() const { return m_stores; }
    // the rules of the format: DATA-1..3, 13
    const QList<DataFinding>&  findings() const { return m_findings; }
    const DataQuantity*        quantity(const QString& id) const;
    // the line and the column of a position, from 1
    void                       place(int position, int* line, int* column) const;

    // the value of the quantity as the entry holds it in the code, not rounded; false when a unit
    // is unknown or of another dimension
    static bool                codeValue(const DataQuantity& quantity, const DataCode& code, double value,
                                         double* result);
    // the inverse: what the value of the code means in the unit of the quantity
    static bool                quantityValue(const DataQuantity& quantity, const DataCode& code, double value,
                                             double* result);
    // the literal of the type, rounded for an integer one; empty for an unknown type
    static QString             literal(const QString& type, double value);

private:
    void                       report(const char* rule, const char* severity, int position, const QString& message);
    void                       read(const JsonNode& root);
    void                       quantity(const JsonNode& node);
    void                       code(const JsonNode& node);
    void                       store(const JsonNode& node);
    void                       units();
    // the fields of an entry: the places, the unknown ones reported
    template <size_t N>
    bool                       fields(const JsonNode& node, const QString& where, const char* const (&known)[N],
                                      DataFields* entry);
    // a field of the JSON type; false when it is missing or of another one, which is reported
    bool                       string(const JsonNode& node, const char* field, const QString& where, bool required,
                                      QString* value);
    bool                       number(const JsonNode& node, const char* field, const QString& where, double* value);
    // a string of a list; left empty when it is not
    template <size_t N>
    void                       choice(const JsonNode& node, const char* field, const QString& where, bool required,
                                      const char* const (&list)[N], QString* value);

    QString                    m_text;
    QList<DataQuantity>        m_quantities;
    QList<DataCode>            m_code;
    QList<DataStore>           m_stores;
    QList<DataFinding>         m_findings;
};

#endif
