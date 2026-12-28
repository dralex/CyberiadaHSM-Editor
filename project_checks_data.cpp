/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The checks of the data descriptions (docs/DATA.md, Checks)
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
#include <cmath>

#include <QFileInfo>
#include <QRegularExpression>

#include "calibration.h"
#include "project_checks.h"
#include "project_model.h"
#include "record_store.h"
#include "si_units.h"
#include "tex_symbol.h"

namespace {

const char* const SEVERITY_ERROR = "error";
const char* const SEVERITY_WARNING = "warning";
const char* const SEVERITY_INFO = "info";

const char* const RULE_NAME = "DATA-2";
const char* const RULE_NO_VALUE = "DATA-5";
const char* const RULE_RANGE = "DATA-6";
const char* const RULE_OVERFLOW = "DATA-7";
const char* const RULE_ROUNDING = "DATA-8";
const char* const RULE_LINK = "DATA-9";
const char* const RULE_VARIABLE = "DATA-11";
const char* const RULE_UNUSED = "DATA-12";
const char* const RULE_RECORD = "DATA-14";
const char* const RULE_NO_QUANTITY = "DATA-16";
const char* const RULE_NO_LINK = "DATA-17";
const char* const RULE_CONSTANT = "DATA-18";
const char* const RULE_OTHER_VALUE = "DATA-19";
const char* const RULE_CALIBRATION = "DATA-20";

// a source that is a file: a path without spaces that ends with a suffix, no address
const char* const SOURCE_FILE = "\\A(?!\\w{2,}:)\\S+\\.[A-Za-z]\\w*\\z";
// the digits of a number in a message, and the share of an uncertainty a rounding may pass it by
const int    MESSAGE_DIGITS = 10;
const double ROUNDING_SLACK = 1e-9;

QString numberText(double value)
{
    return QString::number(value, 'g', MESSAGE_DIGITS);
}

} // namespace

// ---------------------------------------------------------------------------- a description

QList<CheckFinding> ProjectChecks::checkData(const QString& text, const QString& path, const ProjectModel& project)
{
    findings.clear();
    ontology.clear();
    files.read(project);
    ProjectDataFile description;
    description.file = ProjectFiles::clean(path);
    description.label = QFileInfo(path).fileName();
    description.model = DataModel::parse(text);
    QList<ProjectDataFile> others;
    bool linked = false;
    for (const ProjectDataFile& d : files.dataFiles()) {
        if (d.file != description.file) {
            others << d;
            continue;
        }
        linked = true;
        description.label = d.label;
    }
    // a description the project does not link is no data of its programs
    if (linked) files.setData(description);
    else files.clear();
    data(description, others);
    if (linked) dataSymbols(QList<ProjectDataFile>() << description << others);
    syncRows = SyncEngine(files).rows();
    for (const ProjectProgram& p : files.programs()) {
        file = p.file;
        synced(p.file, false);
        programData(p.file);
    }
    return findings;
}

void ProjectChecks::reportAt(const char* rule, const char* severity, const DataModel& model, int position,
                             const QString& message)
{
    report(rule, severity, QString(), message);
    model.place(position, &findings.last().line, &findings.last().column);
}

void ProjectChecks::data(const ProjectDataFile& description, const QList<ProjectDataFile>& others)
{
    file = description.file;
    const int first = findings.size();
    const DataModel& model = description.model;
    for (const DataFinding& f : model.findings()) {
        reportAt(f.rule.toLatin1().constData(), f.severity.toLatin1().constData(), model, f.position, f.message);
    }
    dataNames(description, others);
    for (const DataQuantity& q : model.quantities()) dataQuantity(description, q);
    for (const DataCode& c : model.code()) {
        const DataQuantity* q = model.quantity(c.quantity);
        if (!q) continue;
        if (c.isConstant()) dataConstant(description, c, *q);
        else if (c.isVariable()) dataVariable(description, c, *q);
    }
    dataPages(description);
    std::stable_sort(findings.begin() + first, findings.end(), [](const CheckFinding& a, const CheckFinding& b) {
        return a.line < b.line || (a.line == b.line && a.column < b.column);
    });
}

void ProjectChecks::dataNames(const ProjectDataFile& description, const QList<ProjectDataFile>& others)
{
    const DataModel& model = description.model;
    for (const ProjectDataFile& other : others) {
        for (const DataQuantity& q : model.quantities()) {
            if (other.model.quantity(q.id)) {
                reportAt(RULE_NAME, SEVERITY_ERROR, model, q.position, tr("the quantity '%1' is in %2 too").arg(q.id, other.label));
            }
            const QString key = texSymbolKey(q.tex);
            for (const DataQuantity& o : other.model.quantities()) {
                if (key.isEmpty() || texSymbolKey(o.tex) != key || o.id == q.id) continue;
                reportAt(RULE_NAME, SEVERITY_ERROR, model, q.place("tex"),
                         tr("%1: the symbol %2 is of %3 in %4 too").arg(q.id, q.tex, o.id, other.label));
            }
        }
        for (const DataCode& c : model.code()) {
            const QList<DataCode>& code = other.model.code();
            if (std::any_of(code.begin(), code.end(), [&c](const DataCode& o) { return o.name == c.name; })) {
                reportAt(RULE_NAME, SEVERITY_ERROR, model, c.position, tr("the code name '%1' is in %2 too").arg(c.name, other.label));
            }
        }
    }
}

void ProjectChecks::dataQuantity(const ProjectDataFile& description, const DataQuantity& q)
{
    const DataModel& model = description.model;
    const ProjectFiles::Value value = files.value(description.file, q);
    if (!value.rule.isEmpty()) {
        reportAt(value.rule.toLatin1().constData(), SEVERITY_ERROR, model, q.place("from"), value.message);
    }
    if (value.known && q.hasRange && (value.number < q.min || value.number > q.max)) {
        reportAt(RULE_RANGE, SEVERITY_WARNING, model, q.place(q.hasValue ? "value" : "from"),
                 tr("%1: %2 is out of the range %3 ... %4")
                     .arg(q.id, numberText(value.number), numberText(q.min), numberText(q.max)));
    }
    // DATA-5 tells it of a constant of the code
    if (!q.kind.isEmpty() && !q.computed() && !q.hasValue && q.from.isEmpty() &&
        std::none_of(model.code().begin(), model.code().end(),
                     [&q](const DataCode& c) { return c.isConstant() && c.quantity == q.id; })) {
        reportAt(RULE_CONSTANT, SEVERITY_INFO, model, q.position, tr("%1: a constant without a value").arg(q.id));
    }
    static const QRegularExpression sourceFile(SOURCE_FILE);
    if (!description.file.isEmpty() && sourceFile.match(q.source).hasMatch() &&
        !QFileInfo::exists(ProjectFiles::beside(description.file, q.source))) {
        reportAt(RULE_LINK, SEVERITY_WARNING, model, q.place("source"), tr("%1: no source file %2").arg(q.id, q.source));
    } else if (files.isValid() && !description.file.isEmpty() && sourceFile.match(q.source).hasMatch()) {
        dataCalibration(description, q);
    }
    if (!description.file.isEmpty() && q.source.startsWith(SOURCE_RECORD)) dataRecord(description, q);
    if (!description.file.isEmpty() && !q.ontology.isEmpty()) dataOntology(description, q);
}

void ProjectChecks::dataCalibration(const ProjectDataFile& description, const DataQuantity& q)
{
    const QString text = files.text(ProjectFiles::beside(description.file, q.source));
    if (!Calibration::isCalibration(text, q.source)) return;
    auto differs = [&](const QString& message) {
        reportAt(RULE_CALIBRATION, SEVERITY_WARNING, description.model, q.place("source"), message);
    };
    Calibration calibration;
    QString error;
    if (!Calibration::read(text, &calibration, &error)) {
        differs(tr("%1: %2 is no calibration: %3").arg(q.id, q.source, error));
        return;
    }
    const CalibrationResult* found = calibration.result(q.id);
    if (!found) {
        differs(tr("%1: %2 did not find it").arg(q.id, q.source));
        return;
    }
    const ProjectFiles::Value value = files.value(description.file, q);
    if (value.known && !Calibration::isSame(value.number, q.unit, found->value, found->unit)) {
        differs(tr("%1: the calibration found %2").arg(q.id, found->fullText()));
    }
    const QList<OntologyLaw>& laws = ontology.laws();
    if (std::none_of(laws.begin(), laws.end(), [&calibration](const OntologyLaw& l) { return l.key() == calibration.law.law.key(); })) {
        differs(tr("%1: the ontology has the law %2 of the calibration no more").arg(q.id, calibration.law.law.tex));
    }
    for (auto k = calibration.known.begin(); k != calibration.known.end(); ++k) {
        const DataQuantity* known = description.model.quantity(k.key());
        const ProjectFiles::Value now = known ? files.value(description.file, *known) : ProjectFiles::Value();
        const QString unit = calibration.units.value(k.key());
        if (now.known && Calibration::isSame(now.number, known->unit, k.value(), unit)) continue;
        differs(tr("%1: calibrated with %2 = %3 %4").arg(q.id, k.key(), numberText(k.value()), unit));
    }
}

void ProjectChecks::dataRecord(const ProjectDataFile& description, const DataQuantity& q)
{
    const QString source = q.source.mid(int(qstrlen(SOURCE_RECORD)));
    const int slash = source.indexOf('/');
    const QString name = source.left(qMax(0, slash)), id = source.mid(slash + 1);
    for (const DataStore& store : description.model.storesInUse()) {
        // the first one is the default
        if (slash >= 0 && store.name != name) continue;
        const QString folder = QFileInfo(description.file).absolutePath();
        const QSharedPointer<RecordStore> records = RecordStore::make(store, folder);
        // a store of another driver tells nothing here
        if (!records) return;
        const QString key = description.file + '\n' + store.name;
        if (!recordIds.contains(key)) recordIds.insert(key, records->ids());
        if (recordIds.value(key).contains(id)) return;
        break;
    }
    reportAt(RULE_RECORD, SEVERITY_WARNING, description.model, q.place("source"), tr("%1: no record %2").arg(q.id, source));
}

void ProjectChecks::dataOntology(const ProjectDataFile& description, const DataQuantity& q)
{
    QString message;
    switch (ontology.link(description.file, q).state) {
    case OntologySymbols::Link::noFile:
        message = tr("%1: no ontology file %2").arg(q.id, q.ontology.section('#', 0, 0));
        break;
    case OntologySymbols::Link::noHeading:
        message = tr("%1: no heading for %2").arg(q.id, q.ontology);
        break;
    case OntologySymbols::Link::noSymbol:
        message = tr("%1: %2 has no symbol %3").arg(q.id, q.ontology, q.tex);
        break;
    default:
        return;
    }
    reportAt(RULE_LINK, SEVERITY_WARNING, description.model, q.place("ontology"), message);
}

void ProjectChecks::dataPages(const ProjectDataFile& description)
{
    const DataModel& model = description.model;
    for (const OntologyRow& row : ontology.rows(QList<ProjectDataFile>() << description)) {
        const DataQuantity* q = model.quantity(row.id);
        if (!q) continue;
        if (row.change == OntologyRow::section && q->ontology.isEmpty()) {
            reportAt(RULE_NO_LINK, SEVERITY_INFO, model, q->position, row.message());
        } else if (row.change == OntologyRow::value && !row.now.isEmpty()) {
            reportAt(RULE_OTHER_VALUE, SEVERITY_WARNING, model, q->place(q->hasValue ? "value" : "from"),
                     QString("%1 (%2:%3)").arg(row.message(), files.label(row.place.file)).arg(row.place.line));
        }
    }
}

void ProjectChecks::dataSymbols(const QList<ProjectDataFile>& descriptions)
{
    if (descriptions.isEmpty()) return;
    const QList<OntologySymbol> symbols = ontology.undescribed(descriptions);
    for (int i = 0; i < symbols.size();) {
        const OntologyPlace& first = symbols.at(i).place;
        QStringList names;
        for (; i < symbols.size() && symbols.at(i).place.file == first.file; i++) names << symbols.at(i).tex;
        file = first.file;
        report(RULE_NO_QUANTITY, SEVERITY_INFO, QString(), tr("no quantity for %1").arg(names.join(", ")));
        findings.last().line = first.line;
        findings.last().column = first.column;
    }
}

// DATA-7: told once, for the smallest size of the type
bool ProjectChecks::dataFits(const ProjectDataFile& description, const DataCode& code, double value)
{
    const DataType type = DataType::read(code.type);
    if (!type.isValid()) return true;
    int size = type.bits;
    QString platform;
    const bool used = std::any_of(files.programs().begin(), files.programs().end(),
                                  [&code](const ProjectProgram& p) { return p.uses(code.name); });
    for (const ProjectProgram& p : files.programs()) {
        if (type.bits > 0 || !p.inC || (used && !p.uses(code.name))) continue;
        const int bits = type.size(p.types);
        if (bits <= 0 || (size > 0 && bits >= size)) continue;
        size = bits;
        platform = p.platform;
    }
    if (type.holds(value, size)) return true;
    const QString number = DataModel::literal(code.type, value);
    reportAt(RULE_OVERFLOW, SEVERITY_WARNING, description.model, code.position,
             platform.isEmpty() ? tr("%1: %2 does not fit %3 of %4 bits").arg(code.name, number, code.type).arg(size)
                                : tr("%1: %2 does not fit %3 of %4 bits on %5").arg(code.name, number, code.type).arg(size).arg(platform));
    return false;
}

void ProjectChecks::dataConstant(const ProjectDataFile& description, const DataCode& code, const DataQuantity& q)
{
    const DataModel& model = description.model;
    if (q.computed() || (!q.hasValue && q.from.isEmpty())) {
        reportAt(RULE_NO_VALUE, SEVERITY_ERROR, model, code.position,
                 q.computed() ? tr("%1: a constant of the %2 quantity %3").arg(code.name, q.kind, q.id)
                              : tr("%1: the quantity %2 has no value").arg(code.name, q.id));
    }
    const ProjectFiles::Value value = files.value(description.file, q);
    double inCode = 0, back = 0;
    if (value.known && DataModel::codeValue(q, code, value.number, &inCode) && dataFits(description, code, inCode) &&
        DataType::read(code.type).integer && q.hasUncertainty &&
        DataModel::quantityValue(q, code, std::round(inCode), &back) &&
        qAbs(back - value.number) > q.uncertainty + ROUNDING_SLACK * qAbs(value.number)) {
        reportAt(RULE_ROUNDING, SEVERITY_WARNING, model, code.position,
                 tr("%1: %2 is %3 %4, more than %5 from %6").arg(code.name, DataModel::literal(code.type, inCode),
                                                                 numberText(back), q.unit, numberText(q.uncertainty),
                                                                 numberText(value.number)));
    }
    if (!files.isValid() || files.programs().isEmpty()) return;
    if (std::none_of(files.programs().begin(), files.programs().end(), [&code](const ProjectProgram& p) { return p.uses(code.name); })) {
        reportAt(RULE_UNUSED, SEVERITY_INFO, model, code.position, tr("%1: no program uses the constant").arg(code.name));
    }
}

void ProjectChecks::dataVariable(const ProjectDataFile& description, const DataCode& code, const DataQuantity& q)
{
    if (q.hasRange) {
        for (double limit : { q.max, q.min }) {
            double inCode = 0;
            if (DataModel::codeValue(q, code, limit, &inCode) && !dataFits(description, code, inCode)) break;
        }
    }
    if (!files.isValid() || files.programs().isEmpty()) return;
    if (std::none_of(files.programs().begin(), files.programs().end(), [&code](const ProjectProgram& p) { return p.uses(code.name); })) {
        reportAt(RULE_VARIABLE, SEVERITY_WARNING, description.model, code.position,
                 tr("%1: no program has the variable").arg(code.name));
    }
}

// ---------------------------------------------------------------------------- a program

void ProjectChecks::programData(const QString& path)
{
    const ProjectProgram* program = files.program(path);
    if (!program || !program->inC) return;
    for (const ProjectDataFile& d : files.dataFiles()) {
        for (const DataCode& code : d.model.code()) {
            const DataType type = DataType::read(code.type);
            if (!code.isVariable() || !d.model.quantity(code.quantity) || !type.isValid()) continue;
            for (const ProgramCode& machine : program->machines) {
                if (!machine.uses(code.name)) continue;
                const ProgramCode::Declaration* declared = machine.declaration(code.name);
                if (!declared) {
                    report(RULE_VARIABLE, SEVERITY_WARNING, machine.element(code.name),
                           tr("%1 is not declared, %2 has it as %3").arg(code.name, d.label, type.name));
                    findings.last().subject = code.name;
                } else if (declared->type != type.name) {
                    report(RULE_VARIABLE, SEVERITY_WARNING, declared->element,
                           tr("%1 is declared as %2, %3 has it as %4").arg(code.name, declared->type, d.label, type.name));
                }
            }
        }
    }
}
