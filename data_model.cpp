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

#include <algorithm>
#include <cfloat>
#include <cmath>

#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include "data_model.h"
#include "arch_edit.h"
#include "json_text.h"
#include "si_units.h"
#include "tex_symbol.h"

const char* const SOURCE_RECORD = "record:";

const char* const DATA_KIND_MEASURED = "measured";
const char* const DATA_KIND_OBSERVED = "observed";

namespace {

const char* const DATA_FORMAT = "Cyberiada-Data-0.1";
const char* const DATA_FORMAT_NAME = "\"format\"\\s*:\\s*\"Cyberiada-Data-";

const char* const SEVERITY_ERROR = "error";
const char* const SEVERITY_WARNING = "warning";

const char* const RULE_SCHEMA = "DATA-1";
const char* const RULE_NAME = "DATA-2";
const char* const RULE_UNIT = "DATA-3";
const char* const RULE_STORE = "DATA-13";

const char* const KIND_GIVEN = "given";
const char* const KIND_DERIVED = "derived";
const char* const KINDS[] = { KIND_GIVEN, DATA_KIND_MEASURED, "method", DATA_KIND_OBSERVED, KIND_DERIVED };
const char* const ROLE_CONSTANT = "constant";
const char* const ROLE_VARIABLE = "variable";
const char* const ROLES[] = { ROLE_CONSTANT, ROLE_VARIABLE, "column" };
const char* const STORAGES[] = { "build", "persistent" };
const char* const STORE_DRIVER_CSV = "csv";
const char* const STORE_DRIVERS[] = { STORE_DRIVER_CSV };
// the store of a description that names none
const char* const STORE_DEFAULT = "local";
const char* const STORE_DEFAULT_PATH = "data";

const char* const ROOT_FIELDS[] = { "format", "quantities", "code", "stores" };
const char* const QUANTITY_FIELDS[] = { "tex", "title", "unit", "kind", "value", "uncertainty", "range",
                                        "source", "from", "ontology", "storage" };
const char* const CODE_FIELDS[] = { "quantity", "role", "type", "unit", "scale" };
const char* const STORE_FIELDS[] = { "driver", "path" };

// [<file>#]<element>.<parameter>
const char* const FROM_PATTERN = "\\A(?:[^#]+#)?[^#.\\s]+\\.[^#.\\s]+\\z";

const char* const SIZE_INT = "int";
const char* const SIZE_LONG = "long";

struct TypeRow {
    const char* name;
    const char* suffix;
    bool        integer;
    bool        isSigned;
    int         bits;
    const char* sizeOf;
};
const TypeRow TYPES[] = {
    { "int",           "",   true,  true,  0,  SIZE_INT },
    { "long",          "L",  true,  true,  0,  SIZE_LONG },
    { "unsigned",      "U",  true,  false, 0,  SIZE_INT },
    { "unsigned long", "UL", true,  false, 0,  SIZE_LONG },
    { "int8_t",        "",   true,  true,  8,  "" },
    { "int16_t",       "",   true,  true,  16, "" },
    { "int32_t",       "",   true,  true,  32, "" },
    { "uint8_t",       "U",  true,  false, 8,  "" },
    { "uint16_t",      "U",  true,  false, 16, "" },
    { "uint32_t",      "U",  true,  false, 32, "" },
    { "float",         "f",  false, true,  0,  "" },
    { "double",        "",   false, true,  0,  "" }
};

template <size_t N>
bool listed(const char* const (&list)[N], const QString& value)
{
    return std::any_of(std::begin(list), std::end(list), [&value](const char* item) { return value == item; });
}

template <size_t N>
QStringList strings(const char* const (&list)[N])
{
    QStringList items;
    for (const char* item : list) items << item;
    return items;
}

template <size_t N>
QString choices(const char* const (&list)[N])
{
    return strings(list).join(", ");
}

} // namespace

bool DataQuantity::isComputed(const QString& kind)
{
    return kind == DATA_KIND_OBSERVED || kind == KIND_DERIVED;
}

bool DataCode::isConstant() const
{
    return role == ROLE_CONSTANT;
}

bool DataCode::isVariable() const
{
    return role == ROLE_VARIABLE;
}

// ---------------------------------------------------------------------------- the types

DataType DataType::read(const QString& name)
{
    DataType type;
    for (const TypeRow& row : TYPES) {
        if (name != row.name) continue;
        type.name = name;
        type.suffix = row.suffix;
        type.integer = row.integer;
        type.isSigned = row.isSigned;
        type.bits = row.bits;
        type.sizeOf = row.sizeOf;
    }
    return type;
}

QStringList DataType::names()
{
    QStringList names;
    for (const TypeRow& row : TYPES) names << row.name;
    return names;
}

int DataType::size(const QMap<QString, int>& sizes) const
{
    return bits > 0 ? bits : sizes.value(sizeOf);
}

bool DataType::holds(double value, int size) const
{
    if (!integer || size <= 0) return true;
    const double rounded = std::round(value);
    // 2^bits is exact in a double
    const double limit = std::ldexp(1.0, isSigned ? size - 1 : size);
    return rounded < limit && rounded >= (isSigned ? -limit : 0);
}

// ---------------------------------------------------------------------------- the values

static bool codeUnits(const DataQuantity& quantity, const DataCode& code, SiUnit* own, SiUnit* inCode)
{
    *own = SiUnit::read(quantity.unit);
    *inCode = code.unit.isEmpty() ? *own : SiUnit::read(code.unit);
    return own->isValid() && own->dimension == inCode->dimension;
}

bool DataModel::codeValue(const DataQuantity& quantity, const DataCode& code, double value, double* result)
{
    SiUnit own, inCode;
    if (!codeUnits(quantity, code, &own, &inCode)) return false;
    *result = own.convert(value, inCode) * code.scale;
    return true;
}

bool DataModel::quantityValue(const DataQuantity& quantity, const DataCode& code, double value, double* result)
{
    SiUnit own, inCode;
    if (!codeUnits(quantity, code, &own, &inCode) || code.scale == 0) return false;
    *result = inCode.convert(value / code.scale, own);
    return true;
}

QString DataModel::literal(const QString& name, double value)
{
    const DataType type = DataType::read(name);
    if (!type.isValid()) return QString();
    // no exponent of an integer; + 0.0 drops the sign of a zero
    if (type.integer) return QString::number(std::round(value) + 0.0, 'f', 0) + type.suffix;
    QString text = QString::number(value, 'g', name == "float" ? FLT_DIG : DBL_DIG);
    // 3f is no literal of C
    if (!text.contains('.') && !text.contains('e')) text += ".0";
    return text + type.suffix;
}

// ---------------------------------------------------------------------------- the text

bool DataModel::isDataDescription(const QString& text)
{
    static const QRegularExpression format(DATA_FORMAT_NAME);
    return format.match(text).hasMatch();
}

DataModel DataModel::parse(const QString& text)
{
    DataModel model;
    model.m_text = text;
    const JsonCheck check = checkJson(text);
    if (!check.ok) {
        model.report(RULE_SCHEMA, SEVERITY_ERROR, check.position, check.message);
        return model;
    }
    const JsonNode root = readJson(text);
    if (root.kind != JsonNode::object) {
        model.report(RULE_SCHEMA, SEVERITY_ERROR, 0, tr("not a JSON object"));
        return model;
    }
    model.read(root);
    std::stable_sort(model.m_findings.begin(), model.m_findings.end(),
                     [](const DataFinding& a, const DataFinding& b) { return a.position < b.position; });
    return model;
}

const DataQuantity* DataModel::quantity(const QString& id) const
{
    for (const DataQuantity& q : m_quantities) {
        if (q.id == id) return &q;
    }
    return nullptr;
}

const DataCode* DataModel::codeName(const QString& name) const
{
    for (const DataCode& c : m_code) {
        if (c.name == name) return &c;
    }
    return nullptr;
}

QList<DataStore> DataModel::storesInUse() const
{
    if (!m_stores.isEmpty()) return m_stores;
    DataStore store;
    store.name = STORE_DEFAULT;
    store.driver = STORE_DRIVER_CSV;
    store.path = STORE_DEFAULT_PATH;
    return QList<DataStore>() << store;
}

QStringList DataModel::kinds()
{
    return strings(KINDS);
}

QStringList DataModel::roles()
{
    return strings(ROLES);
}

QStringList DataModel::storages()
{
    return strings(STORAGES);
}

QStringList DataModel::drivers()
{
    return strings(STORE_DRIVERS);
}

bool DataModel::isParameter(const QString& from)
{
    static const QRegularExpression pattern(FROM_PATTERN);
    return pattern.match(from).hasMatch();
}

void DataModel::place(int position, int* line, int* column) const
{
    *line = m_text.leftRef(position).count('\n') + 1;
    *column = position - (position > 0 ? m_text.lastIndexOf('\n', position - 1) + 1 : 0) + 1;
}

void DataModel::report(const char* rule, const char* severity, int position, const QString& message)
{
    DataFinding f;
    f.rule = rule;
    f.severity = severity;
    f.position = position;
    f.message = message;
    m_findings << f;
}

template <size_t N>
bool DataModel::fields(const JsonNode& node, const QString& where, const char* const (&known)[N], DataFields* entry)
{
    entry->position = node.keyEnd > 0 ? node.keyBegin : node.begin;
    entry->end = node.end;
    if (node.kind != JsonNode::object) {
        report(RULE_SCHEMA, SEVERITY_ERROR, entry->position, tr("%1: not an object").arg(where));
        return false;
    }
    for (const JsonNode& field : node.children) {
        if (entry->places.contains(field.key)) {
            report(RULE_SCHEMA, SEVERITY_ERROR, field.keyBegin, tr("%1: the field '%2' twice").arg(where, field.key));
        } else if (!listed(known, field.key)) {
            report(RULE_SCHEMA, SEVERITY_WARNING, field.keyBegin, tr("%1: unknown field '%2'").arg(where, field.key));
        }
        entry->places.insert(field.key, field.begin);
        const bool scalar = field.kind != JsonNode::array && field.kind != JsonNode::object;
        entry->texts.insert(field.key, scalar ? field.text : m_text.mid(field.begin, field.end - field.begin));
    }
    return true;
}

bool DataModel::string(const JsonNode& node, const char* field, const QString& where, bool required, QString* value)
{
    const JsonNode* found = node.member(field);
    if (!found) {
        if (required) {
            report(RULE_SCHEMA, SEVERITY_ERROR, node.keyEnd > 0 ? node.keyBegin : node.begin,
                   tr("%1: no field '%2'").arg(where, field));
        }
        return false;
    }
    if (found->kind != JsonNode::string || (required && found->text.trimmed().isEmpty())) {
        report(RULE_SCHEMA, SEVERITY_ERROR, found->begin,
               found->kind == JsonNode::string ? tr("%1: '%2' is empty").arg(where, field)
                                               : tr("%1: '%2' is not a string").arg(where, field));
        return false;
    }
    *value = found->text;
    return true;
}

bool DataModel::number(const JsonNode& node, const char* field, const QString& where, double* value)
{
    const JsonNode* found = node.member(field);
    if (!found) return false;
    if (found->kind != JsonNode::number) {
        report(RULE_SCHEMA, SEVERITY_ERROR, found->begin, tr("%1: '%2' is not a number").arg(where, field));
        return false;
    }
    *value = found->text.toDouble();
    return true;
}

template <size_t N>
void DataModel::choice(const JsonNode& node, const char* field, const QString& where, bool required,
                       const char* const (&list)[N], QString* value)
{
    QString text;
    if (!string(node, field, where, required, &text)) return;
    if (listed(list, text)) {
        *value = text;
        return;
    }
    report(RULE_SCHEMA, SEVERITY_ERROR, node.member(field)->begin,
           tr("%1: the %2 '%3' is not one of: %4").arg(where, field, text, choices(list)));
}

void DataModel::read(const JsonNode& root)
{
    DataFields top;
    fields(root, tr("the description"), ROOT_FIELDS, &top);
    if (string(root, "format", tr("the description"), true, &m_format) && m_format != DATA_FORMAT) {
        report(RULE_SCHEMA, SEVERITY_ERROR, top.place("format"),
               tr("the format '%1' is not known: %2 is").arg(m_format, DATA_FORMAT));
    }
    typedef void (DataModel::*Reader)(const JsonNode&);
    struct Section {
        const char* name;
        bool        required;
        Reader      read;
    };
    const Section sections[] = { { "quantities", true, &DataModel::quantity }, { "code", true, &DataModel::code },
                                 { "stores", false, &DataModel::store } };
    for (const Section& section : sections) {
        const JsonNode* node = root.member(section.name);
        if (!node) {
            if (section.required) {
                report(RULE_SCHEMA, SEVERITY_ERROR, root.begin, tr("no section '%1'").arg(section.name));
            }
            continue;
        }
        if (node->kind != JsonNode::object) {
            report(RULE_SCHEMA, SEVERITY_ERROR, node->begin, tr("%1: not an object").arg(section.name));
            continue;
        }
        QSet<QString> seen;
        for (const JsonNode& entry : node->children) {
            if (seen.contains(entry.key)) {
                report(RULE_NAME, SEVERITY_ERROR, entry.keyBegin, tr("%1: '%2' is there twice").arg(section.name, entry.key));
                continue;
            }
            seen.insert(entry.key);
            (this->*section.read)(entry);
        }
    }
    units();
}

void DataModel::quantity(const JsonNode& node)
{
    DataQuantity q;
    q.id = node.key;
    if (!ArchEditor::formalName(q.id)) {
        report(RULE_NAME, SEVERITY_ERROR, node.keyBegin, tr("the quantity '%1' is not a name of letters, digits and _").arg(q.id));
    }
    if (!fields(node, q.id, QUANTITY_FIELDS, &q)) return;
    string(node, "tex", q.id, true, &q.tex);
    string(node, "title", q.id, false, &q.title);
    string(node, "unit", q.id, true, &q.unit);
    choice(node, "kind", q.id, true, KINDS, &q.kind);
    q.hasValue = number(node, "value", q.id, &q.value);
    q.hasUncertainty = number(node, "uncertainty", q.id, &q.uncertainty);
    if (q.hasUncertainty && q.uncertainty < 0) {
        report(RULE_SCHEMA, SEVERITY_ERROR, q.place("uncertainty"), tr("%1: a negative uncertainty").arg(q.id));
        q.hasUncertainty = false;
    }
    if (const JsonNode* range = node.member("range")) {
        const QList<JsonNode>& limits = range->children;
        q.hasRange = range->kind == JsonNode::array && limits.size() == 2 && limits.first().kind == JsonNode::number &&
            limits.last().kind == JsonNode::number && limits.first().text.toDouble() <= limits.last().text.toDouble();
        if (q.hasRange) {
            q.min = limits.first().text.toDouble();
            q.max = limits.last().text.toDouble();
        } else {
            report(RULE_SCHEMA, SEVERITY_ERROR, range->begin, tr("%1: the range is not [min, max]").arg(q.id));
        }
    }
    string(node, "source", q.id, false, &q.source);
    string(node, "ontology", q.id, false, &q.ontology);
    choice(node, "storage", q.id, false, STORAGES, &q.storage);
    if (string(node, "from", q.id, false, &q.from)) {
        if (!isParameter(q.from)) {
            report(RULE_SCHEMA, SEVERITY_ERROR, q.place("from"),
                   tr("%1: '%2' is not <element>.<parameter>").arg(q.id, q.from));
            q.from.clear();
        } else if (!q.kind.isEmpty() && q.kind != KIND_GIVEN) {
            report(RULE_SCHEMA, SEVERITY_ERROR, q.place("from"), tr("%1: only a given quantity has 'from'").arg(q.id));
            q.from.clear();
        } else if (q.hasValue) {
            report(RULE_SCHEMA, SEVERITY_ERROR, q.place("value"), tr("%1: both 'value' and 'from'").arg(q.id));
        }
    }
    if (q.hasValue && q.computed()) {
        report(RULE_SCHEMA, SEVERITY_ERROR, q.place("value"), tr("%1: a quantity of the kind %2 has no value").arg(q.id, q.kind));
        q.hasValue = false;
    }
    const QString key = texSymbolKey(q.tex);
    for (const DataQuantity& other : m_quantities) {
        if (key.isEmpty() || texSymbolKey(other.tex) != key) continue;
        report(RULE_NAME, SEVERITY_ERROR, q.place("tex"), tr("%1: the symbol %2 is of %3 too").arg(q.id, q.tex, other.id));
        break;
    }
    m_quantities << q;
}

void DataModel::code(const JsonNode& node)
{
    DataCode c;
    c.name = node.key;
    if (!ArchEditor::formalName(c.name)) {
        report(RULE_NAME, SEVERITY_ERROR, node.keyBegin, tr("the code name '%1' is not a name of letters, digits and _").arg(c.name));
    }
    if (!fields(node, c.name, CODE_FIELDS, &c)) return;
    if (string(node, "quantity", c.name, true, &c.quantity) && !quantity(c.quantity)) {
        report(RULE_SCHEMA, SEVERITY_ERROR, c.place("quantity"), tr("%1: no quantity '%2'").arg(c.name, c.quantity));
        c.quantity.clear();
    }
    choice(node, "role", c.name, true, ROLES, &c.role);
    // a macro of C: a lowercase one replaces the identifiers of its name in the generated code
    if (c.isConstant() && c.name != c.name.toUpper()) {
        report(RULE_NAME, SEVERITY_WARNING, node.keyBegin, tr("the constant '%1' is not in upper case: it is a macro of C "
                                                              "that replaces each identifier of its name").arg(c.name));
    }
    if (string(node, "type", c.name, c.isConstant() || c.isVariable(), &c.type) && !DataType::read(c.type).isValid()) {
        report(RULE_SCHEMA, SEVERITY_ERROR, c.place("type"), tr("%1: unknown type '%2'").arg(c.name, c.type));
        c.type.clear();
    }
    string(node, "unit", c.name, false, &c.unit);
    if (number(node, "scale", c.name, &c.scale) && c.scale == 0) {
        report(RULE_SCHEMA, SEVERITY_ERROR, c.place("scale"), tr("%1: the scale is 0").arg(c.name));
    }
    m_code << c;
}

void DataModel::store(const JsonNode& node)
{
    DataStore s;
    s.name = node.key;
    if (!fields(node, s.name, STORE_FIELDS, &s)) return;
    const JsonNode* driver = node.member("driver");
    const JsonNode* path = node.member("path");
    s.driver = driver ? driver->text : QString();
    s.path = path ? path->text : QString();
    if (!driver || driver->kind != JsonNode::string || !listed(STORE_DRIVERS, s.driver)) {
        report(RULE_STORE, SEVERITY_ERROR, s.place("driver"),
               tr("the store %1: the driver '%2' is not one of: %3").arg(s.name, s.driver, choices(STORE_DRIVERS)));
    }
    if (!path || path->kind != JsonNode::string || s.path.trimmed().isEmpty()) {
        report(RULE_STORE, SEVERITY_ERROR, s.place("path"), tr("the store %1 has no path").arg(s.name));
    }
    m_stores << s;
}

void DataModel::units()
{
    for (const DataQuantity& q : m_quantities) {
        if (!q.unit.isEmpty() && !SiUnit::read(q.unit).isValid()) {
            report(RULE_UNIT, SEVERITY_ERROR, q.place("unit"), tr("%1: unknown unit '%2'").arg(q.id, q.unit));
        }
    }
    for (const DataCode& c : m_code) {
        if (c.unit.isEmpty()) continue;
        const SiUnit unit = SiUnit::read(c.unit);
        const DataQuantity* q = quantity(c.quantity);
        const SiUnit own = q ? SiUnit::read(q->unit) : SiUnit();
        if (!unit.isValid()) {
            report(RULE_UNIT, SEVERITY_ERROR, c.place("unit"), tr("%1: unknown unit '%2'").arg(c.name, c.unit));
        } else if (own.isValid() && own.dimension != unit.dimension) {
            report(RULE_UNIT, SEVERITY_ERROR, c.place("unit"),
                   tr("%1: %2 is not a unit of %3 (%4)").arg(c.name, c.unit, q->id, q->unit));
        }
    }
}
