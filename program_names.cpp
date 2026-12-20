/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The names of the programs that no data description has (docs/DATA.md)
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
#include <cstring>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include "data_edit.h"
#include "program_names.h"
#include "si_units.h"

namespace {

const char* const ROLE_CONSTANT = "constant";
const char* const ROLE_VARIABLE = "variable";
const char* const ROLE_COLUMN = "column";
// the type of a constant the code declares nowhere, as a new code entry has it
const char* const TYPE_DEFAULT = "long";
const char* const KIND_GIVEN = "given";
const char* const KIND_OBSERVED = "observed";
const char* const FIELD_UNIT = "unit";
const char* const FIELD_SCALE = "scale";
const char* const FIELD_VALUE = "value";
const char* const FIELD_ONTOLOGY = "ontology";
// a choice of the cell that names a new quantity: new:SAMPLE
const char* const NEW_PREFIX = "new:";
const char NAME_SEPARATOR = '_';
// a part of a name that is a scale: X1000
const char* const SCALE_PART = "\\A[Xx](\\d+)\\z";
// a literal of C and its suffix
const char* const LITERAL = "\\A[-+]?(\\d+\\.?\\d*(?:[eE][-+]?\\d+)?|\\.\\d+(?:[eE][-+]?\\d+)?)([uUlLfF]*)\\z";

// the kinds a value is written of
bool takesValue(const DataQuantity& q)
{
    return !q.computed() && q.from.isEmpty();
}

int lowercase(const QString& text)
{
    int count = 0;
    for (const QChar c : text) count += c.isLower() ? 1 : 0;
    return count;
}

// the number of a literal, false for another text
bool literalNumber(const QString& literal, double* value)
{
    static const QRegularExpression re(LITERAL);
    const QRegularExpressionMatch m = re.match(literal.trimmed());
    if (!m.hasMatch()) return false;
    bool ok = false;
    *value = literal.trimmed().left(literal.trimmed().size() - m.captured(2).size()).toDouble(&ok);
    return ok;
}

} // namespace

QString ProgramName::choiceText(const QString& id, Proposal proposal)
{
    switch (proposal) {
    case ontology: return tr("%1 (ontology)").arg(id);
    case fresh:    return tr("new %1").arg(id);
    default:       return id;
    }
}

ProgramNames::ProgramNames(const ProjectFiles& files, const QString& description, const QList<OntologyRow>& added):
    m_added(added)
{
    for (const ProjectDataFile& d : files.dataFiles()) {
        if (d.file == description) model = d.model;
    }
    const QSet<QString> data = dataNames(files.dataFiles());
    for (const ProjectProgram& p : files.programs()) {
        for (const ProgramCode& machine : p.machines) {
            ProgramName n;
            if (p.inC) {
                const ProgramComponent* lines = machine.constants();
                for (int i = 0; lines && i < lines->values.size(); i++) {
                    const QPair<QString, QString>& line = lines->values.at(i);
                    if (data.contains(line.first) || ExecutionContext::isServiceRecord(line.first)) continue;
                    n = ProgramName();
                    n.name = line.first;
                    n.source = ProgramName::constantLine;
                    n.literal = line.second;
                    add(n, p, lines->element);
                }
                for (const QString& g : machine.globals()) {
                    const ProgramCode::Declaration* d = machine.declaration(g);
                    if (data.contains(g) || !d || !DataType::read(d->type).isValid()) continue;
                    n = ProgramName();
                    n.name = g;
                    n.source = ProgramName::variable;
                    n.type = d->type;
                    add(n, p, d->element);
                }
            }
            for (const QString& c : machine.columnNames()) {
                if (data.contains(c)) continue;
                n = ProgramName();
                n.name = c;
                n.source = ProgramName::column;
                add(n, p, machine.columnElement(c));
            }
            if (!p.inC || !p.description.readable) continue;
            for (const QString& l : lost(machine, p.description, data + scriptNames(machine, p.file, files))) {
                n = ProgramName();
                n.name = l;
                n.source = ProgramName::undeclared;
                add(n, p, machine.element(l));
            }
        }
    }
    for (ProgramName& n : m_names) {
        propose(&n);
        n.choices = choices(n);
    }
}

const ProgramName* ProgramNames::name(const QString& name) const
{
    for (const ProgramName& n : m_names) {
        if (n.name == name) return &n;
    }
    return nullptr;
}

void ProgramNames::add(const ProgramName& name, const ProjectProgram& program, const QString& element)
{
    ProgramNamePlace place;
    place.file = program.file;
    place.label = program.label;
    place.element = element;
    for (ProgramName& n : m_names) {
        if (n.name != name.name) continue;
        if (std::none_of(n.places.begin(), n.places.end(), [&place](const ProgramNamePlace& p) { return p.file == place.file; })) {
            n.places << place;
        }
        return;
    }
    m_names << name;
    m_names.last().places << place;
}

void ProgramNames::propose(ProgramName* n) const
{
    switch (n->source) {
    case ProgramName::constantLine:
        n->role = ROLE_CONSTANT;
        n->type = literalType(n->literal);
        if (n->type.isEmpty()) n->type = TYPE_DEFAULT;
        break;
    case ProgramName::variable:
        n->role = ROLE_VARIABLE;
        break;
    case ProgramName::column:
        n->role = ROLE_COLUMN;
        break;
    case ProgramName::undeclared:
        n->role = n->name.toUpper() == n->name ? ROLE_CONSTANT : ROLE_VARIABLE;
        n->type = TYPE_DEFAULT;
        break;
    }
    unitOf(n->name, &n->unit, &n->scale);
    // the first part names the quantity: K_UV_DEFAULT, k_uv, U_mV
    const QString first = n->name.section(NAME_SEPARATOR, 0, 0, QString::SectionSkipEmpty);
    for (Qt::CaseSensitivity cs : { Qt::CaseSensitive, Qt::CaseInsensitive }) {
        for (const DataQuantity& q : model.quantities()) {
            if (q.id.compare(first, cs) != 0 && q.tex.compare(first, cs) != 0) continue;
            n->quantity = q.id;
            n->proposal = ProgramName::existing;
            return;
        }
        for (const OntologyRow& r : m_added) {
            if (r.id.compare(first, cs) != 0 && r.tex.compare(first, cs) != 0) continue;
            n->quantity = r.id;
            n->proposal = ProgramName::ontology;
            return;
        }
    }
    n->quantity = first.isEmpty() ? n->name : first;
    n->proposal = ProgramName::fresh;
}

QStringList ProgramNames::choices(const ProgramName& name) const
{
    QStringList result;
    result << ProgramName::choiceText(name.quantity, name.proposal);
    for (const DataQuantity& q : model.quantities()) {
        if (!result.contains(q.id)) result << q.id;
    }
    for (const OntologyRow& r : m_added) {
        const QString text = ProgramName::choiceText(r.id, ProgramName::ontology);
        if (!result.contains(text)) result << text;
    }
    if (name.proposal != ProgramName::fresh) result << ProgramName::choiceText(name.name, ProgramName::fresh);
    return result;
}

QStringList ProgramNames::lost(const ProgramCode& code, const PlatformDescription& platform, const QSet<QString>& data)
{
    QStringList result;
    for (const QString& name : code.undeclared()) {
        if (code.componentIds().contains(name) || data.contains(name) || platform.module(name) ||
            platform.instance(name) || platform.givesName(name)) continue;
        result << name;
    }
    return result;
}

QSet<QString> ProgramNames::scriptNames(const ProgramCode& code, const QString& file, const ProjectFiles& files)
{
    QSet<QString> names;
    const QDir folder = QFileInfo(file).absoluteDir();
    for (const QString& script : code.scripts()) {
        names += ProgramCode::declaredIn(files.text(ProjectFiles::clean(folder.filePath(script))), code.codeLanguage());
    }
    return names;
}

QSet<QString> ProgramNames::dataNames(const QList<ProjectDataFile>& descriptions)
{
    QSet<QString> names;
    for (const ProjectDataFile& d : descriptions) {
        for (const DataCode& c : d.model.code()) names.insert(c.name);
    }
    return names;
}

QString ProgramNames::literalType(const QString& literal)
{
    static const QRegularExpression re(LITERAL);
    const QRegularExpressionMatch m = re.match(literal.trimmed());
    if (!m.hasMatch()) return QString();
    const QString suffix = m.captured(2).toLower();
    const bool floating = m.captured(1).contains(QRegularExpression("[.eE]"));
    if (suffix == "f") return "float";
    if (floating) return suffix.isEmpty() ? "double" : QString();
    const bool isUnsigned = suffix.contains('u');
    const int longs = suffix.count('l');
    if (longs > 1 || suffix.contains('f')) return QString();
    if (longs == 1) return isUnsigned ? "unsigned long" : "long";
    return isUnsigned ? "unsigned" : "int";
}

void ProgramNames::unitOf(const QString& name, QString* unit, double* scale)
{
    unit->clear();
    *scale = 1;
    static const QRegularExpression scalePart(SCALE_PART);
    // split without the flag: Qt 5.12 has no Qt::SkipEmptyParts, 5.15 deprecates the other
    QStringList parts = name.split(NAME_SEPARATOR);
    parts.removeAll(QString());
    const QStringList units = SiUnit::names();
    bool found = false;
    for (int i = parts.size() - 1; i > 0; i--) {
        const QRegularExpressionMatch m = scalePart.match(parts.at(i));
        if (m.hasMatch() && *scale == 1) {
            *scale = m.captured(1).toDouble();
            continue;
        }
        if (found) continue;
        QString best;
        for (const QString& u : units) {
            if (u.compare(parts.at(i), Qt::CaseInsensitive) != 0) continue;
            if (best.isEmpty() || lowercase(u) > lowercase(best)) best = u;
        }
        if (best.isEmpty()) continue;
        *unit = best;
        found = true;
    }
}

bool ProgramNames::describe(DataEdit& edit, const ProgramName& name, const QString& choice,
                            const QList<OntologyRow>& added, const QString& description)
{
    QString id = choice.trimmed();
    ProgramName::Proposal kind = ProgramName::existing;
    const OntologyRow* symbol = nullptr;
    if (id.isEmpty() || id == ProgramName::choiceText(name.quantity, name.proposal)) {
        id = name.quantity;
        kind = name.proposal;
    } else if (id.startsWith(NEW_PREFIX)) {
        id = id.mid(int(strlen(NEW_PREFIX)));
        kind = ProgramName::fresh;
    } else if (!edit.model().quantity(id)) {
        kind = ProgramName::fresh;
        for (const OntologyRow& r : added) {
            if (id != r.id && id != ProgramName::choiceText(r.id, ProgramName::ontology)) continue;
            id = r.id;
            kind = ProgramName::ontology;
        }
        if (kind == ProgramName::fresh && id == ProgramName::choiceText(name.name, ProgramName::fresh)) id = name.name;
    }
    for (const OntologyRow& r : added) {
        if (kind == ProgramName::ontology && r.id == id) symbol = &r;
    }
    const bool constant = name.role == ROLE_CONSTANT;
    const QString kindOfNew = constant ? KIND_GIVEN : KIND_OBSERVED;
    const QString unitOfNew = name.unit.isEmpty() ? QString(UNIT_ONE) : name.unit;
    bool ok = true;
    if (kind == ProgramName::ontology && symbol) {
        OntologyRow row = *symbol;
        // a constant has a value to write
        if (row.kind.isEmpty() || (constant && DataQuantity::isComputed(row.kind))) row.kind = kindOfNew;
        if (row.unit.isEmpty()) row.unit = unitOfNew;
        if (DataQuantity::isComputed(row.kind)) row.number.clear();
        ok = edit.newQuantity(row.id, row.tex, row.title, row.unit, row.kind) &&
             (row.number.isEmpty() || edit.setQuantity(row.id, FIELD_VALUE, row.number)) &&
             edit.setQuantity(row.id, FIELD_ONTOLOGY, OntologySymbols::target(row.place, description));
    } else if (kind != ProgramName::existing || !edit.model().quantity(id)) {
        ok = edit.newQuantity(id, id, QString(), unitOfNew, kindOfNew);
    }
    if (!ok || !edit.newCode(name.name, id, name.role, name.type)) return false;
    const DataQuantity* q = edit.model().quantity(id);
    if (!q) return false;
    if (!name.unit.isEmpty() && SiUnit::read(name.unit).isValid() && name.unit != q->unit &&
        !edit.setCode(name.name, FIELD_UNIT, name.unit)) return false;
    if (name.scale != 1 && !edit.setCode(name.name, FIELD_SCALE, DataEdit::numberText(name.scale))) return false;
    // the value of the literal, when the quantity has none
    q = edit.model().quantity(id);
    const DataCode* code = edit.model().codeName(name.name);
    double number = 0, value = 0;
    if (constant && q && code && !q->hasValue && takesValue(*q) && literalNumber(name.literal, &number) &&
        DataModel::quantityValue(*q, *code, number, &value)) {
        return edit.setQuantity(id, FIELD_VALUE, DataEdit::numberText(value));
    }
    return true;
}
