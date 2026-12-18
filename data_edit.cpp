/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of a data description by name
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

#include <cmath>

#include <QRegularExpression>

#include "data_edit.h"
#include "arch_edit.h"
#include "si_units.h"

namespace {

const char* const QUANTITIES = "quantities";
const char* const CODE = "code";
const char* const STORES = "stores";

const char* const FIELD_TEX = "tex";
const char* const FIELD_TITLE = "title";
const char* const FIELD_UNIT = "unit";
const char* const FIELD_KIND = "kind";
const char* const FIELD_VALUE = "value";
const char* const FIELD_UNCERTAINTY = "uncertainty";
const char* const FIELD_RANGE = "range";
const char* const FIELD_SOURCE = "source";
const char* const FIELD_FROM = "from";
const char* const FIELD_ONTOLOGY = "ontology";
const char* const FIELD_STORAGE = "storage";
const char* const FIELD_QUANTITY = "quantity";
const char* const FIELD_ROLE = "role";
const char* const FIELD_TYPE = "type";
const char* const FIELD_SCALE = "scale";
const char* const FIELD_DRIVER = "driver";
const char* const FIELD_PATH = "path";

const char* const KIND_GIVEN = "given";
const char* const ROLE_COLUMN = "column";
// the type of a code name that is given none: no overflow on a board of 16 bits
const char* const TYPE_DEFAULT = "long";

const int NUMBER_DIGITS = 10;

// the number as JSON has it: 1, 4.883, -1e-3
const char* const JSON_NUMBER = "\\A-?(?:0|[1-9][0-9]*)(?:\\.[0-9]+)?(?:[eE][+-]?[0-9]+)?\\z";
const char* const UNCERTAIN = "\\A(.+?)\\s*(?:\\x{00B1}|\\+/?-)\\s*(.+)\\z";
const char* const RANGE = "\\A\\[?\\s*(\\S+?)\\s*(?:,|;|\\x{2026}|\\.\\.+)\\s*(\\S+?)\\s*\\]?\\z";

} // namespace

DataEdit::DataEdit(const QString& text): json(text), m_model(DataModel::parse(text))
{
    if (!json.isValid()) m_error = tr("the text is not valid JSON");
}

bool DataEdit::fail(const QString& error)
{
    m_error = error;
    return false;
}

bool DataEdit::done(bool ok)
{
    if (!ok) return fail(tr("the text is not valid JSON"));
    m_error.clear();
    m_model = DataModel::parse(json.text());
    return true;
}

QString DataEdit::numberText(double value)
{
    return QString::number(value, 'g', NUMBER_DIGITS);
}

QString DataEdit::rangeText(double min, double max)
{
    return numberText(min) + " ... " + numberText(max);
}

bool DataEdit::isName(const QString& name)
{
    return ArchEditor::formalName(name) || fail(tr("'%1' is not a name of letters, digits and _").arg(name));
}

bool DataEdit::hasQuantity(const QString& id)
{
    return m_model.quantity(id) || fail(tr("no quantity '%1'").arg(id));
}

bool DataEdit::hasCode(const QString& name)
{
    return m_model.codeName(name) || fail(tr("no code name '%1'").arg(name));
}

bool DataEdit::listed(const QStringList& list, const QString& field, const QString& value)
{
    return list.contains(value) || fail(tr("the %1 '%2' is not one of: %3").arg(field, value, list.join(", ")));
}

bool DataEdit::number(const QString& text, QString* result)
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    if (!ok || !std::isfinite(value)) return fail(tr("'%1' is not a number").arg(text));
    static const QRegularExpression written(JSON_NUMBER);
    *result = written.match(text).hasMatch() ? text : numberText(value);
    return true;
}

void DataEdit::drop(const QString& id, const char* field)
{
    json.remove(QStringList() << QUANTITIES << id << field);
}

// ---------------------------------------------------------------------------- the quantities

bool DataEdit::newQuantity(const QString& id)
{
    return newQuantity(id, id, QString(), UNIT_ONE, KIND_GIVEN);
}

bool DataEdit::newQuantity(const QString& id, const QString& tex, const QString& title, const QString& unit, const QString& kind)
{
    if (!isName(id)) return false;
    if (m_model.quantity(id)) return fail(tr("the quantity '%1' is there already").arg(id));
    if (!SiUnit::read(unit).isValid()) return fail(tr("unknown unit '%1'").arg(unit));
    if (!listed(DataModel::kinds(), FIELD_KIND, kind)) return false;
    JsonEdit::Members members;
    members << qMakePair(QString(FIELD_TEX), JsonEdit::quoted(tex));
    if (!title.isEmpty()) members << qMakePair(QString(FIELD_TITLE), JsonEdit::quoted(title));
    members << qMakePair(QString(FIELD_UNIT), JsonEdit::quoted(unit)) << qMakePair(QString(FIELD_KIND), JsonEdit::quoted(kind));
    return done(json.add(QStringList() << QUANTITIES << id, members));
}

bool DataEdit::renameQuantity(const QString& id, const QString& to)
{
    if (!hasQuantity(id) || !isName(to)) return false;
    if (to == id) return done();
    if (m_model.quantity(to)) return fail(tr("the quantity '%1' is there already").arg(to));
    if (!json.rename(QStringList() << QUANTITIES << id, to)) return done(false);
    for (const DataCode& c : m_model.code()) {
        if (c.text(FIELD_QUANTITY) == id) json.set(QStringList() << CODE << c.name << FIELD_QUANTITY, JsonEdit::quoted(to));
    }
    return done();
}

bool DataEdit::setValue(const QString& id, const QString& text)
{
    const DataQuantity& q = *m_model.quantity(id);
    const QStringList path = QStringList() << QUANTITIES << id;
    if (text.isEmpty()) {
        drop(id, FIELD_VALUE);
        drop(id, FIELD_UNCERTAINTY);
        drop(id, FIELD_FROM);
        return done();
    }
    if (q.computed()) return fail(tr("a quantity of the kind %1 has no value").arg(q.kind));
    static const QRegularExpression uncertain(UNCERTAIN);
    const QRegularExpressionMatch parts = uncertain.match(text);
    const QString first = parts.hasMatch() ? parts.captured(1) : text;
    bool isNumber = false;
    first.toDouble(&isNumber);
    if (!isNumber && !parts.hasMatch() && DataModel::isParameter(text)) {
        if (q.kind != KIND_GIVEN) return fail(tr("only a given quantity takes a parameter of the architecture"));
        drop(id, FIELD_UNCERTAINTY);
        // the parameter takes the place of the number
        if (json.node(path + QStringList(FIELD_VALUE)) && !json.node(path + QStringList(FIELD_FROM))) {
            json.rename(path + QStringList(FIELD_VALUE), FIELD_FROM);
        }
        drop(id, FIELD_VALUE);
        return done(json.set(path + QStringList(FIELD_FROM), JsonEdit::quoted(text)));
    }
    QString value, uncertainty;
    if (!number(first, &value)) return false;
    if (parts.hasMatch()) {
        if (!number(parts.captured(2), &uncertainty)) return false;
        if (uncertainty.toDouble() < 0) return fail(tr("a negative uncertainty"));
    }
    if (json.node(path + QStringList(FIELD_FROM)) && !json.node(path + QStringList(FIELD_VALUE))) {
        json.rename(path + QStringList(FIELD_FROM), FIELD_VALUE);
    }
    drop(id, FIELD_FROM);
    json.set(path + QStringList(FIELD_VALUE), value);
    if (uncertainty.isEmpty()) drop(id, FIELD_UNCERTAINTY);
    else json.set(path + QStringList(FIELD_UNCERTAINTY), uncertainty);
    return done();
}

bool DataEdit::setRange(const QString& id, const QString& text)
{
    static const QRegularExpression range(RANGE);
    const QRegularExpressionMatch m = range.match(text);
    QString min, max;
    if (!m.hasMatch()) return fail(tr("'%1' is not a range: 0 ... 1023").arg(text));
    if (!number(m.captured(1), &min) || !number(m.captured(2), &max)) return false;
    if (min.toDouble() > max.toDouble()) return fail(tr("%1 is more than %2").arg(min, max));
    return done(json.set(QStringList() << QUANTITIES << id << FIELD_RANGE, "[" + min + ", " + max + "]"));
}

bool DataEdit::setKind(const QString& id, const QString& kind)
{
    if (!listed(DataModel::kinds(), FIELD_KIND, kind)) return false;
    json.set(QStringList() << QUANTITIES << id << FIELD_KIND, JsonEdit::quoted(kind));
    if (DataQuantity::isComputed(kind)) {
        drop(id, FIELD_VALUE);
        drop(id, FIELD_UNCERTAINTY);
    }
    if (kind != KIND_GIVEN) drop(id, FIELD_FROM);
    return done();
}

bool DataEdit::setQuantity(const QString& id, const QString& field, const QString& given)
{
    const QString value = given.trimmed();
    if (!hasQuantity(id)) return false;
    const QStringList path = QStringList() << QUANTITIES << id << field;
    if (field == FIELD_VALUE) return setValue(id, value);
    const bool required = field == FIELD_TEX || field == FIELD_UNIT || field == FIELD_KIND;
    const bool known = required || field == FIELD_TITLE || field == FIELD_UNCERTAINTY || field == FIELD_RANGE ||
        field == FIELD_SOURCE || field == FIELD_FROM || field == FIELD_ONTOLOGY || field == FIELD_STORAGE;
    if (!known) return fail(tr("a quantity has no field '%1'").arg(field));
    if (value.isEmpty()) {
        if (required) return fail(tr("a quantity needs its %1").arg(field));
        json.remove(path);
        return done();
    }
    const DataQuantity& q = *m_model.quantity(id);
    if (field == FIELD_KIND) return setKind(id, value);
    if (field == FIELD_RANGE) return setRange(id, value);
    if (field == FIELD_FROM) return DataModel::isParameter(value) ? setValue(id, value)
                                                                  : fail(tr("'%1' is not <element>.<parameter>").arg(value));
    if (field == FIELD_UNIT && !SiUnit::read(value).isValid()) return fail(tr("unknown unit '%1'").arg(value));
    if (field == FIELD_STORAGE && !listed(DataModel::storages(), field, value)) return false;
    if (field == FIELD_UNCERTAINTY) {
        QString uncertainty;
        if (q.computed()) return fail(tr("a quantity of the kind %1 has no value").arg(q.kind));
        if (!number(value, &uncertainty)) return false;
        if (uncertainty.toDouble() < 0) return fail(tr("a negative uncertainty"));
        return done(json.set(path, uncertainty));
    }
    return done(json.set(path, JsonEdit::quoted(value)));
}

bool DataEdit::removeQuantity(const QString& id)
{
    if (!hasQuantity(id)) return false;
    for (const DataCode& c : m_model.code()) {
        if (c.quantity == id) json.remove(QStringList() << CODE << c.name);
    }
    return done(json.remove(QStringList() << QUANTITIES << id));
}

// ---------------------------------------------------------------------------- the code names

bool DataEdit::newCode(const QString& name, const QString& quantity, const QString& role, const QString& type)
{
    if (!isName(name) || !hasQuantity(quantity) || !listed(DataModel::roles(), FIELD_ROLE, role)) return false;
    if (m_model.codeName(name)) return fail(tr("the code name '%1' is there already").arg(name));
    const bool column = role == ROLE_COLUMN;
    if (column && !type.isEmpty()) return fail(tr("a column has no type"));
    const QString typed = type.isEmpty() ? QString(TYPE_DEFAULT) : type;
    if (!listed(DataType::names(), FIELD_TYPE, typed)) return false;
    JsonEdit::Members members;
    members << qMakePair(QString(FIELD_QUANTITY), JsonEdit::quoted(quantity)) << qMakePair(QString(FIELD_ROLE), JsonEdit::quoted(role));
    if (!column) members << qMakePair(QString(FIELD_TYPE), JsonEdit::quoted(typed));
    return done(json.add(QStringList() << CODE << name, members));
}

bool DataEdit::renameCode(const QString& name, const QString& to)
{
    if (!hasCode(name) || !isName(to)) return false;
    if (to != name && m_model.codeName(to)) return fail(tr("the code name '%1' is there already").arg(to));
    return done(json.rename(QStringList() << CODE << name, to));
}

bool DataEdit::setCode(const QString& name, const QString& field, const QString& given)
{
    const QString value = given.trimmed();
    if (!hasCode(name)) return false;
    const DataCode& c = *m_model.codeName(name);
    const QStringList path = QStringList() << CODE << name << field;
    const bool column = c.role == ROLE_COLUMN;
    const bool required = field == FIELD_QUANTITY || field == FIELD_ROLE || (field == FIELD_TYPE && !column);
    if (!required && field != FIELD_TYPE && field != FIELD_UNIT && field != FIELD_SCALE) {
        return fail(tr("a code name has no field '%1'").arg(field));
    }
    if (value.isEmpty()) {
        if (required) return fail(tr("a code name needs its %1").arg(field));
        json.remove(path);
        return done();
    }
    if (field == FIELD_QUANTITY && !hasQuantity(value)) return false;
    if (field == FIELD_ROLE) {
        if (!listed(DataModel::roles(), field, value)) return false;
        json.set(path, JsonEdit::quoted(value));
        const QStringList type = QStringList() << CODE << name << FIELD_TYPE;
        if (value == ROLE_COLUMN) json.remove(type);
        else if (!json.node(type)) json.set(type, JsonEdit::quoted(TYPE_DEFAULT));
        return done();
    }
    if (field == FIELD_TYPE && column) return fail(tr("a column has no type"));
    if (field == FIELD_TYPE && !listed(DataType::names(), field, value)) return false;
    if (field == FIELD_UNIT) {
        const DataQuantity* q = m_model.quantity(c.quantity);
        const SiUnit unit = SiUnit::read(value), own = SiUnit::read(q ? q->unit : QString());
        if (!unit.isValid()) return fail(tr("unknown unit '%1'").arg(value));
        if (own.isValid() && own.dimension != unit.dimension) {
            return fail(tr("%1 is not a unit of %2 (%3)").arg(value, q->id, q->unit));
        }
    }
    if (field == FIELD_SCALE) {
        QString scale;
        // as the cell shows it: ×1000
        if (!number(value.startsWith(QChar(0x00D7)) ? value.mid(1).trimmed() : value, &scale)) return false;
        if (scale.toDouble() == 0) return fail(tr("the scale is 0"));
        return done(json.set(path, scale));
    }
    return done(json.set(path, JsonEdit::quoted(value)));
}

bool DataEdit::removeCode(const QString& name)
{
    return hasCode(name) && done(json.remove(QStringList() << CODE << name));
}

// ---------------------------------------------------------------------------- the stores

bool DataEdit::hasStore(const QString& id)
{
    for (const DataStore& s : m_model.storesInUse()) {
        if (s.name == id) return true;
    }
    return fail(tr("no store '%1'").arg(id));
}

void DataEdit::writeStores()
{
    if (!m_model.stores().isEmpty()) return;
    for (const DataStore& s : m_model.storesInUse()) {
        JsonEdit::Members members;
        members << qMakePair(QString(FIELD_DRIVER), JsonEdit::quoted(s.driver)) << qMakePair(QString(FIELD_PATH), JsonEdit::quoted(s.path));
        json.add(QStringList() << STORES << s.name, members);
    }
}

bool DataEdit::newStore(const QString& id, const QString& driver, const QString& path)
{
    if (!isName(id) || !listed(DataModel::drivers(), FIELD_DRIVER, driver)) return false;
    if (path.trimmed().isEmpty()) return fail(tr("a store needs its %1").arg(FIELD_PATH));
    if (hasStore(id)) return fail(tr("the store '%1' is there already").arg(id));
    writeStores();
    JsonEdit::Members members;
    members << qMakePair(QString(FIELD_DRIVER), JsonEdit::quoted(driver)) << qMakePair(QString(FIELD_PATH), JsonEdit::quoted(path.trimmed()));
    return done(json.add(QStringList() << STORES << id, members));
}

bool DataEdit::renameStore(const QString& id, const QString& to)
{
    if (!hasStore(id) || !isName(to)) return false;
    if (to == id) return done();
    if (hasStore(to)) return fail(tr("the store '%1' is there already").arg(to));
    writeStores();
    json.rename(QStringList() << STORES << id, to);
    const QString before = SOURCE_RECORD + id + "/";
    for (const DataQuantity& q : m_model.quantities()) {
        if (!q.source.startsWith(before)) continue;
        json.set(QStringList() << QUANTITIES << q.id << FIELD_SOURCE,
                 JsonEdit::quoted(SOURCE_RECORD + to + "/" + q.source.mid(before.size())));
    }
    return done();
}

bool DataEdit::setStore(const QString& id, const QString& field, const QString& given)
{
    const QString value = given.trimmed();
    if (!hasStore(id)) return false;
    if (field != FIELD_DRIVER && field != FIELD_PATH) return fail(tr("a store has no field '%1'").arg(field));
    if (value.isEmpty()) return fail(tr("a store needs its %1").arg(field));
    if (field == FIELD_DRIVER && !listed(DataModel::drivers(), field, value)) return false;
    writeStores();
    return done(json.set(QStringList() << STORES << id << field, JsonEdit::quoted(value)));
}

bool DataEdit::setDefaultStore(const QString& id)
{
    if (!hasStore(id)) return false;
    writeStores();
    return done(json.moveFirst(QStringList() << STORES << id));
}

bool DataEdit::removeStore(const QString& id)
{
    if (!hasStore(id)) return false;
    if (m_model.stores().isEmpty()) return fail(tr("a description without stores has the store '%1'").arg(id));
    // the last one goes with its section
    if (m_model.stores().size() == 1) return done(json.remove(QStringList() << STORES));
    return done(json.remove(QStringList() << STORES << id));
}
