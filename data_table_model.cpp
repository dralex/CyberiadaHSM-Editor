/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The table of a data description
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

#include "data_table_model.h"
#include "data_description.h"
#include "data_edit.h"
#include "si_units.h"

namespace {

// no value of a field that is there to fill
const char* const EMPTY = "\xe2\x80\x93";
const char* const PLUS_MINUS = " \xc2\xb1 ";
const char* const FROM_ARROW = " \xe2\x86\x90 ";
const char* const TIMES = "\xc3\x97";
const char* const TO_ARROW = "\xe2\x86\x92 ";
// the key of the group of the names of the programs, no name of a quantity
const char* const NAMES_KEY = "#programs";

// the field of the format a column of a row holds
const char* const QUANTITY_FIELDS[DataTableModel::columnCount_] = { "", "tex", "title", "value", "unit", "kind", "" };
const char* const CODE_FIELDS[DataTableModel::columnCount_] = { "", "role", "type", "", "unit", "scale", "" };

const char* const FIELD_RANGE = "range";
const char* const FIELD_SOURCE = "source";
const char* const FIELD_ONTOLOGY = "ontology";
const char* const FIELD_STORAGE = "storage";
const char* const ROLE_VARIABLE = "variable";

QString utf8(const char* text)
{
    return QString::fromUtf8(text);
}

} // namespace

DataTableModel::DataTableModel(DataDescription* description, QObject* parent):
    DataTreeModel(description, parent), m_units(SiUnit::names())
{
    connect(description, &DataDescription::changed, this, &DataTableModel::rebuild);
    rebuild();
}

int DataTableModel::columnCount(const QModelIndex&) const
{
    return columnCount_;
}

QVariant DataTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return QVariant();
    switch (section) {
    case columnId:       return tr("Id");
    case columnSymbol:   return tr("Symbol");
    case columnTitle:    return tr("Title");
    case columnValue:    return tr("Value");
    case columnUnit:     return tr("Unit");
    case columnKind:     return tr("Kind");
    case columnPrograms: return tr("Programs");
    default:             return QVariant();
    }
}

QVariant DataTableModel::data(const QModelIndex& index, int role) const
{
    const DataRow* r = row(index);
    if (!r) return QVariant();
    if (role == FormulaRole) return index.column() == columnSymbol && r->kind == rowQuantity;
    if (role == ProgramsRole) {
        return index.column() == columnPrograms ? QVariant::fromValue(programs(*r)) : QVariant();
    }
    return DataTreeModel::data(index, role);
}

bool DataTableModel::isNew(const DataRow* row)
{
    return row && (row->kind == rowNewCode || row->kind == rowNewQuantity);
}

DataPrograms DataTableModel::programs(const DataRow& row) const
{
    if (row.kind == rowCode) return m_context.programs.value(row.key);
    DataPrograms all;
    if (row.kind == rowProgramName) {
        for (const ProgramName& n : m_context.names) {
            for (int i = 0; n.name == row.key && i < n.places.size(); i++) {
                DataProgram p;
                p.file = n.places.at(i).file;
                p.label = n.places.at(i).label;
                p.name = n.name;
                p.element = n.places.at(i).element;
                p.column = n.source == ProgramName::column;
                // what the program has: none of a name declared nowhere
                p.now = n.source == ProgramName::constantLine ? n.literal : n.source == ProgramName::variable ? n.type : QString();
                all << p;
            }
        }
        return all;
    }
    if (row.kind != rowQuantity) return all;
    for (const DataCode& c : description()->model().code()) {
        if (c.quantity == row.key) all << m_context.programs.value(c.name);
    }
    return all;
}

void DataTableModel::setContext(const DataContext& context)
{
    m_context = context;
    rebuild();
}

// ---------------------------------------------------------------------------- the rows

void DataTableModel::rebuild()
{
    // a text that is broken now keeps the rows it had
    if (!description()->isValid()) {
        if (rowCount()) emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount_ - 1));
        return;
    }
    const DataModel& model = description()->model();
    QList<DataRow> rows;
    for (const DataQuantity& q : model.quantities()) rows << quantityRow(q);
    // a code name of no quantity has its place too
    for (const DataCode& c : model.code()) {
        if (c.quantity.isEmpty()) rows << codeRow(c);
    }
    if (description()->isEditable()) {
        DataRow add;
        add.kind = rowNewQuantity;
        add.cells.resize(columnCount_);
        add.cells[columnId] = DataCell(tr("+ new quantity"), DataCell::line);
        add.cells[columnId].edit.clear();
        add.cells[columnId].grey = true;
        rows << add;
    }
    if (!m_context.names.isEmpty()) {
        DataRow group;
        group.kind = rowNames;
        group.key = NAMES_KEY;
        group.cells.resize(columnCount_);
        group.cells[columnId] = DataCell(tr("In the programs"));
        group.cells[columnId].grey = true;
        for (const ProgramName& n : m_context.names) group.children << nameRow(n);
        rows << group;
    }
    setRows(rows);
}

DataRow DataTableModel::nameRow(const ProgramName& n) const
{
    DataRow row;
    row.kind = rowProgramName;
    row.key = n.name;
    row.cells.resize(columnCount_);
    row.cells[columnId] = DataCell(n.name);
    row.cells[columnSymbol] = DataCell(n.role);
    row.cells[columnTitle] = DataCell(n.type);
    row.cells[columnValue] = DataCell(n.literal);
    QString unit = n.unit;
    if (n.scale != 1) unit += (unit.isEmpty() ? QString() : QString(" ")) + utf8(TIMES) + DataEdit::numberText(n.scale);
    row.cells[columnUnit] = DataCell(unit);
    for (DataCell& c : row.cells) c.grey = true;
    // the quantity it goes to: a choice binds it
    DataCell& kind = row.cells[columnKind];
    kind = DataCell(utf8(TO_ARROW) + ProgramName::choiceText(n.quantity, n.proposal));
    kind.edit = n.choices.value(0);
    kind.choices = n.choices;
    kind.editor = description()->isEditable() ? DataCell::list : DataCell::none;
    return row;
}

DataRow DataTableModel::quantityRow(const DataQuantity& q) const
{
    DataRow row;
    row.kind = rowQuantity;
    row.key = q.id;
    row.begin = q.position;
    row.end = q.end;
    row.cells.resize(columnCount_);
    row.cells[columnId] = DataCell(q.id, DataCell::line);
    row.cells[columnId].place = q.position;
    for (int c = columnSymbol; c < columnPrograms; c++) {
        const QString field = QUANTITY_FIELDS[c];
        row.cells[c] = DataCell(q.text(field), DataCell::line);
        row.cells[c].place = q.places.value(field, -1);
    }
    row.cells[columnUnit].choices = m_units;
    row.cells[columnKind].editor = DataCell::list;
    row.cells[columnKind].choices = DataModel::kinds();

    DataCell& value = row.cells[columnValue];
    const QString from = q.text("from");
    if (!from.isEmpty() && !q.has("value")) {
        // the context of another unit or parameter is not read yet
        const ProjectFiles::Value given = m_context.values.value(q.id);
        value.edit = from;
        value.text = (given.known ? DataEdit::numberText(given.number) : QString("?")) + utf8(FROM_ARROW) + from;
        value.place = q.place("from");
    } else if (q.has("uncertainty")) {
        value.text += utf8(PLUS_MINUS) + q.text("uncertainty");
        value.edit = value.text;
        if (value.place < 0) value.place = q.place("uncertainty");
    }
    if (q.kind == "given") value.choices = m_context.parameters;
    if (q.computed() && value.edit.isEmpty()) {
        value.editor = DataCell::none;
        value.grey = true;
    }

    const QString range = q.hasRange ? DataEdit::rangeText(q.min, q.max) : q.text(FIELD_RANGE);
    row.children << fieldRow(q, FIELD_RANGE, range, QStringList(), DataCell::line)
                 << fieldRow(q, FIELD_SOURCE, q.text(FIELD_SOURCE), m_context.records, DataCell::line)
                 << fieldRow(q, FIELD_ONTOLOGY, q.text(FIELD_ONTOLOGY), m_context.headings, DataCell::line);
    if (q.has(FIELD_STORAGE)) {
        row.children << fieldRow(q, FIELD_STORAGE, q.text(FIELD_STORAGE), DataModel::storages(), DataCell::list);
    }
    for (const DataCode& c : description()->model().code()) {
        if (c.quantity == q.id) row.children << codeRow(c);
    }
    if (description()->isEditable()) {
        DataRow add;
        add.kind = rowNewCode;
        add.cells.resize(columnCount_);
        add.cells[columnId] = DataCell(tr("+ new code name"), DataCell::line);
        add.cells[columnId].edit.clear();
        add.cells[columnId].grey = true;
        row.children << add;
    }
    return row;
}

DataRow DataTableModel::fieldRow(const DataQuantity& q, const char* field, const QString& text, const QStringList& choices,
                                 DataCell::Editor editor) const
{
    DataRow row;
    row.kind = rowField;
    row.key = field;
    row.cells.resize(columnCount_);
    row.cells[columnId] = DataCell(field);
    DataCell& cell = row.cells[columnTitle];
    cell = DataCell(text, editor);
    cell.choices = choices;
    cell.place = q.places.value(field, -1);
    if (text.isEmpty()) {
        cell.text = utf8(EMPTY);
        cell.grey = true;
    }
    return row;
}

DataRow DataTableModel::codeRow(const DataCode& c) const
{
    const DataQuantity* q = description()->model().quantity(c.quantity);
    DataRow row;
    row.kind = rowCode;
    row.key = c.name;
    row.begin = c.position;
    row.end = c.end;
    row.cells.resize(columnCount_);
    row.cells[columnId] = DataCell(c.name, DataCell::line);
    row.cells[columnId].place = c.position;
    for (int i = columnSymbol; i < columnPrograms; i++) {
        const QString field = CODE_FIELDS[i];
        if (field.isEmpty()) continue;
        row.cells[i] = DataCell(c.text(field), DataCell::line);
        row.cells[i].place = c.places.value(field, -1);
    }
    row.cells[columnSymbol].editor = DataCell::list;
    row.cells[columnSymbol].choices = DataModel::roles();
    DataCell& type = row.cells[columnTitle];
    type.editor = c.isConstant() || c.isVariable() || c.role.isEmpty() ? DataCell::list : DataCell::none;
    type.grey = type.editor == DataCell::none;
    type.choices = DataType::names();
    DataCell& unit = row.cells[columnUnit];
    unit.choices = m_units;
    if (!c.has("unit") && q) {
        unit.text = q->unit;
        unit.grey = true;
    }
    if (c.has("scale")) row.cells[columnKind].text.prepend(utf8(TIMES));
    // the literal the sync writes
    DataCell& value = row.cells[columnValue];
    value.grey = !c.isConstant();
    const ProjectFiles::Value given = m_context.values.value(c.quantity);
    double inCode = 0;
    if (c.isConstant() && q && !q->computed() && given.known && DataModel::codeValue(*q, c, given.number, &inCode)) {
        value.text = DataModel::literal(c.type, inCode);
    }
    return row;
}

// ---------------------------------------------------------------------------- the edits

bool DataTableModel::edit(const DataRow& row, const DataRow* parent, int column, const QString& text, bool dry, QString* error)
{
    const QString value = text.trimmed();
    DataDescription::Change change;
    QString label;
    const QString key = row.key;
    switch (row.kind) {
    case rowNewQuantity:
        // the row left empty asks for nothing
        if (value.isEmpty()) return true;
        label = tr("new quantity");
        change = [value](DataEdit& e) { return e.newQuantity(value); };
        break;
    case rowNewCode: {
        if (value.isEmpty()) return true;
        const QString quantity = parent->key;
        label = tr("new code name");
        change = [value, quantity](DataEdit& e) { return e.newCode(value, quantity, ROLE_VARIABLE); };
        break;
    }
    case rowQuantity:
        if (column == columnId) {
            label = tr("rename quantity");
            change = [key, value](DataEdit& e) { return e.renameQuantity(key, value); };
        } else {
            const QString field = QUANTITY_FIELDS[column];
            label = tr("edit quantity");
            change = [key, field, value](DataEdit& e) { return e.setQuantity(key, field, value); };
        }
        break;
    case rowField: {
        const QString quantity = parent->key;
        label = tr("edit quantity");
        change = [quantity, key, value](DataEdit& e) { return e.setQuantity(quantity, key, value); };
        break;
    }
    case rowNames:
        return false;
    case rowProgramName: {
        const auto name = std::find_if(m_context.names.begin(), m_context.names.end(),
                                       [&key](const ProgramName& n) { return n.name == key; });
        if (column != columnKind || name == m_context.names.end()) return false;
        const ProgramName described = *name;
        const QList<OntologyRow> added = m_context.added;
        const QString file = m_context.file;
        label = tr("describe name");
        change = [described, value, added, file](DataEdit& e) { return ProgramNames::describe(e, described, value, added, file); };
        break;
    }
    default:
        if (column == columnId) {
            label = tr("rename code name");
            change = [key, value](DataEdit& e) { return e.renameCode(key, value); };
        } else {
            const QString field = CODE_FIELDS[column];
            label = tr("edit code name");
            change = [key, field, value](DataEdit& e) { return e.setCode(key, field, value); };
        }
        break;
    }
    return dry ? description()->canEdit(change, error) : description()->edit(change, label, error);
}

bool DataTableModel::canRemove(const QModelIndexList& indexes) const
{
    return description()->isEditable() && std::any_of(indexes.begin(), indexes.end(), [this](const QModelIndex& i) {
        const DataRow* r = row(i);
        return r && (r->kind == rowQuantity || r->kind == rowCode);
    });
}

bool DataTableModel::remove(const QModelIndexList& indexes, QString* error)
{
    QStringList quantities, code;
    for (const QModelIndex& i : indexes) {
        const DataRow* r = row(i);
        if (!r || (r->kind != rowQuantity && r->kind != rowCode)) continue;
        QStringList& keys = r->kind == rowQuantity ? quantities : code;
        if (!keys.contains(r->key)) keys << r->key;
    }
    const int count = quantities.size() + code.size();
    if (!count) return false;
    const QString label = count > 1 ? tr("delete rows") : quantities.isEmpty() ? tr("delete code name") : tr("delete quantity");
    return description()->edit([&](DataEdit& e) {
        for (const QString& name : code) {
            if (!e.removeCode(name)) return false;
        }
        for (const QString& id : quantities) {
            if (!e.removeQuantity(id)) return false;
        }
        return true;
    }, label, error);
}
