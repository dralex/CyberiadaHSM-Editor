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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>

#include "project_checks.h"
#include "arch_edit.h"
#include "code_highlighter.h"
#include "cyberiada_constants.h"
#include "element_library.h"
#include "execution_context.h"
#include "project_model.h"
#include "project_root.h"
#include "si_units.h"
#include "tex_symbol.h"

namespace {

const char* const SEVERITY_ERROR = "error";
const char* const SEVERITY_WARNING = "warning";
const char* const SEVERITY_INFO = "info";

const char* const RULE_NAME = "DATA-2";
const char* const RULE_UNIT = "DATA-3";
const char* const RULE_FROM = "DATA-4";
const char* const RULE_NO_VALUE = "DATA-5";
const char* const RULE_RANGE = "DATA-6";
const char* const RULE_OVERFLOW = "DATA-7";
const char* const RULE_ROUNDING = "DATA-8";
const char* const RULE_LINK = "DATA-9";
const char* const RULE_SYNC = "DATA-10";
const char* const RULE_VARIABLE = "DATA-11";
const char* const RULE_UNUSED = "DATA-12";

const char* const LANGUAGE_C = "c";
// a source that is a file: a path without spaces that ends with a suffix, no address
const char* const SOURCE_FILE = "\\A(?!\\w{2,}:)\\S+\\.[A-Za-z]\\w*\\z";
// the digits of a number in a message, and the share of an uncertainty a rounding may pass it by
const int    MESSAGE_DIGITS = 10;
const double ROUNDING_SLACK = 1e-9;

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

QString cleanFile(const QString& file)
{
    return file.isEmpty() ? file : QDir::cleanPath(QFileInfo(file).absoluteFilePath());
}

// a path of a data description
QString besideFile(const QString& file, const QString& path)
{
    return QDir::cleanPath(QFileInfo(file).absoluteDir().absoluteFilePath(path));
}

QString numberText(double value)
{
    return QString::number(value, 'g', MESSAGE_DIGITS);
}

bool isMarkdown(const QString& file)
{
    const QString suffix = QFileInfo(file).suffix().toLower();
    return suffix == "md" || suffix == "markdown";
}

} // namespace

bool ProjectChecks::ProgramFile::uses(const QString& name) const
{
    return std::any_of(machines.begin(), machines.end(), [&name](const ProgramCode& m) { return m.uses(name); });
}

// ---------------------------------------------------------------------------- the project

QString ProjectChecks::fileText(const QString& path) const
{
    const QString edited = texts ? texts(path) : QString();
    if (!edited.isNull()) return edited;
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

void ProjectChecks::readProject(const ProjectModel& project)
{
    architectures.clear();
    programFiles.clear();
    dataFiles.clear();
    textFiles.clear();
    inProject = project.isValid() && !project.entries(ProjectRole::data).isEmpty();
    // nothing to compare the programs with
    if (!inProject) return;
    auto files = [&project](ProjectRole role) {
        QStringList list;
        for (const ProjectEntry& e : project.entries(role)) {
            const QString path = cleanFile(e.file);
            if (!e.missing && QFileInfo(path).isFile() && !list.contains(path)) list << path;
        }
        return list;
    };
    const QDir folder(project.folder());
    for (const QString& path : files(ProjectRole::data)) {
        DataFile d;
        d.file = path;
        d.label = folder.relativeFilePath(path);
        d.model = DataModel::parse(fileText(path));
        dataFiles << d;
    }
    architectures = files(ProjectRole::architecture);
    QStringList paths = files(ProjectRole::program);
    QString error;
    for (const QString& path : architectures) {
        const Cyberiada::Document* doc = document(path, &error);
        if (!doc || !doc->is_architecture()) continue;
        for (const Cyberiada::Element* element : doc->get_architecture()->find_elements_by_type(Cyberiada::elementArchElement)) {
            const QString run = str(static_cast<const Cyberiada::ArchElement*>(element)->get_run());
            const QString target = run.isEmpty() ? run : besideFile(path, run);
            if (QFileInfo(target).isFile() && !paths.contains(target)) paths << target;
        }
    }
    for (const QString& path : paths) {
        const Cyberiada::Document* doc = document(path, &error);
        // an automaton has no code
        if (!doc || doc->is_architecture() || doc->is_fa()) continue;
        ProgramFile p;
        p.file = path;
        const CodeLanguage* language =
            CodeStyle::instance().find(str(doc->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
        p.inC = language && language->id == LANGUAGE_C;
        const PlatformDescription platform = ExecutionContext::platformOf(doc, path);
        if (platform.readable) {
            p.platform = platform.id;
            p.types = platform.types;
        }
        for (const Cyberiada::StateMachine* machine : doc->get_state_machines()) {
            p.machines << ProgramCode(machine, language);
        }
        programFiles << p;
    }
}

// ---------------------------------------------------------------------------- the value

ProjectChecks::Value ProjectChecks::valueOf(const DataFile& description, const DataQuantity& quantity)
{
    Value value;
    value.known = quantity.hasValue;
    value.number = quantity.value;
    if (value.known || quantity.from.isEmpty() || !inProject) return value;

    const int hash = quantity.from.lastIndexOf('#');
    const QString path = quantity.from.mid(hash + 1);
    const QString id = path.section('.', 0, 0), name = path.section('.', 1);
    auto fail = [&value](const char* rule, const QString& message) {
        value.rule = rule;
        value.message = message;
        return value;
    };
    QStringList files = architectures;
    if (hash >= 0) {
        files = QStringList(besideFile(description.file, quantity.from.left(hash)));
        if (!architectures.contains(files.first())) {
            return fail(RULE_FROM, tr("%1: %2 is not an architecture of the project")
                        .arg(quantity.id, quantity.from.left(hash)));
        }
    }
    const Cyberiada::ArchElement* element = nullptr;
    QString found, error;
    for (const QString& file : files) {
        const Cyberiada::Document* doc = document(file, &error);
        const Cyberiada::Element* e = doc && doc->is_architecture() ? doc->find_element_by_id(id.toStdString()) : nullptr;
        if (!e || e->get_type() != Cyberiada::elementArchElement) continue;
        if (element) {
            return fail(RULE_FROM, tr("%1: '%2' is in %3 and in %4, name the file").arg(
                            quantity.id, id, QFileInfo(found).fileName(), QFileInfo(file).fileName()));
        }
        element = static_cast<const Cyberiada::ArchElement*>(e);
        found = file;
    }
    if (!element) {
        return fail(RULE_FROM, hash < 0 ? tr("%1: no architecture of the project has the element '%2'").arg(quantity.id, id)
                                        : tr("%1: %2 has no element '%3'").arg(quantity.id, quantity.from.left(hash), id));
    }
    const ProjectLibraryScope library(projectRoot(found));
    const ElementDefinition* definition = ElementLibrary::instance().definition(str(element->get_element_type()));
    const ElementParameter* parameter = definition && definition->readable ? definition->parameter(name) : nullptr;
    if (!parameter) {
        return fail(RULE_FROM, tr("%1: the element '%2' (%3) has no parameter '%4'")
                    .arg(quantity.id, id, str(element->get_element_type()), name));
    }
    const std::string record = name.toStdString();
    const QString text = element->has_record(record) ? str(element->get_record(record)).trimmed()
                                                     : parameter->defaultValue.toVariant().toString();
    if (text.isEmpty()) return fail(RULE_FROM, tr("%1: %2 is not set").arg(quantity.id, path));
    double number = 0;
    QString written;
    if (!ArchEditor::quantity(text, parameter->unit, &number, &written)) {
        return fail(RULE_FROM, tr("%1: %2 is '%3', not a number").arg(quantity.id, path, text));
    }
    const SiUnit from = SiUnit::read(parameter->unit.isEmpty() ? QString(UNIT_ONE) : parameter->unit);
    const SiUnit to = SiUnit::read(quantity.unit);
    if (!to.isValid()) return value;      // DATA-3 of the description
    if (from.dimension != to.dimension) {
        return fail(RULE_UNIT, tr("%1: %2 is '%3', the quantity is in %4").arg(quantity.id, path, text, quantity.unit));
    }
    value.known = true;
    value.number = from.convert(number, to);
    return value;
}

// ---------------------------------------------------------------------------- a description

QList<CheckFinding> ProjectChecks::checkData(const QString& text, const QString& path, const ProjectModel& project)
{
    findings.clear();
    readProject(project);
    DataFile description;
    description.file = cleanFile(path);
    description.label = QFileInfo(path).fileName();
    description.model = DataModel::parse(text);
    QList<DataFile> others;
    bool linked = false;
    for (DataFile& d : dataFiles) {
        if (d.file != description.file) {
            others << d;
            continue;
        }
        linked = true;
        d.model = description.model;
        description = d;
    }
    // a description the project does not link is no data of its programs
    inProject = inProject && linked;
    data(description, others);
    if (!inProject) return findings;
    dataFiles = QList<DataFile>() << description;
    for (const ProgramFile& p : programFiles) {
        file = p.file;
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

void ProjectChecks::data(const DataFile& description, const QList<DataFile>& others)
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
    std::stable_sort(findings.begin() + first, findings.end(), [](const CheckFinding& a, const CheckFinding& b) {
        return a.line < b.line || (a.line == b.line && a.column < b.column);
    });
}

void ProjectChecks::dataNames(const DataFile& description, const QList<DataFile>& others)
{
    const DataModel& model = description.model;
    for (const DataFile& other : others) {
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

void ProjectChecks::dataQuantity(const DataFile& description, const DataQuantity& q)
{
    const DataModel& model = description.model;
    const Value value = valueOf(description, q);
    if (!value.rule.isEmpty()) {
        reportAt(value.rule.toLatin1().constData(), SEVERITY_ERROR, model, q.place("from"), value.message);
    }
    if (value.known && q.hasRange && (value.number < q.min || value.number > q.max)) {
        reportAt(RULE_RANGE, SEVERITY_WARNING, model, q.place(q.hasValue ? "value" : "from"),
                 tr("%1: %2 is out of the range %3 ... %4")
                     .arg(q.id, numberText(value.number), numberText(q.min), numberText(q.max)));
    }
    static const QRegularExpression sourceFile(SOURCE_FILE);
    if (!description.file.isEmpty() && sourceFile.match(q.source).hasMatch() &&
        !QFileInfo::exists(besideFile(description.file, q.source))) {
        reportAt(RULE_LINK, SEVERITY_WARNING, model, q.place("source"), tr("%1: no source file %2").arg(q.id, q.source));
    }
    if (!description.file.isEmpty() && !q.ontology.isEmpty()) dataOntology(description, q);
}

void ProjectChecks::dataOntology(const DataFile& description, const DataQuantity& q)
{
    const DataModel& model = description.model;
    const int place = q.place("ontology");
    const QString target = q.ontology.section('#', 0, 0);
    const QString anchor = QUrl::fromPercentEncoding(q.ontology.section('#', 1).toUtf8()).toLower();
    const QString path = besideFile(description.file, target);
    if (target.isEmpty() || !QFileInfo(path).isFile()) {
        reportAt(RULE_LINK, SEVERITY_WARNING, model, place, tr("%1: no ontology file %2").arg(q.id, target));
        return;
    }
    if (!isMarkdown(path)) return;
    TextFile& ontology = textFiles[path];
    if (!ontology.read) {
        ontology.read = true;
        ontology.text = fileText(path);
        ontology.headings = markdownHeadings(ontology.text);
        ontology.formulas = markdownSourceRanges(ontology.text).math;
    }
    // the lines of the section, its subsections included; from 1, 0 for no end
    int first = 1, last = 0;
    if (!anchor.isEmpty()) {
        const QList<MarkdownHeading>& headings = ontology.headings;
        auto heading = std::find_if(headings.begin(), headings.end(),
                                    [&anchor](const MarkdownHeading& h) { return h.anchor == anchor; });
        if (heading == headings.end()) {
            reportAt(RULE_LINK, SEVERITY_WARNING, model, place, tr("%1: no heading for %2").arg(q.id, q.ontology));
            return;
        }
        first = heading->line;
        const int level = heading->level;
        auto next = std::find_if(heading + 1, headings.end(),
                                 [level](const MarkdownHeading& h) { return h.level <= level; });
        if (next != headings.end()) last = next->line;
    }
    if (q.tex.isEmpty()) return;
    for (const MarkdownMathRange& m : ontology.formulas) {
        const int line = ontology.text.leftRef(m.begin).count('\n') + 1;
        if (line < first || (last > 0 && line >= last)) continue;
        if (texHasSymbol(ontology.text.mid(m.texBegin, m.texEnd - m.texBegin), q.tex)) return;
    }
    reportAt(RULE_LINK, SEVERITY_WARNING, model, place, tr("%1: %2 has no symbol %3").arg(q.id, q.ontology, q.tex));
}

// DATA-7: told once, for the smallest size of the type
bool ProjectChecks::dataFits(const DataFile& description, const DataCode& code, double value)
{
    const DataType type = DataType::read(code.type);
    if (!type.isValid()) return true;
    int size = type.bits;
    QString platform;
    const bool used = std::any_of(programFiles.begin(), programFiles.end(),
                                  [&code](const ProgramFile& p) { return p.uses(code.name); });
    for (const ProgramFile& p : programFiles) {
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

void ProjectChecks::dataConstant(const DataFile& description, const DataCode& code, const DataQuantity& q)
{
    const DataModel& model = description.model;
    if (q.computed() || (!q.hasValue && q.from.isEmpty())) {
        reportAt(RULE_NO_VALUE, SEVERITY_ERROR, model, code.position,
                 q.computed() ? tr("%1: a constant of the %2 quantity %3").arg(code.name, q.kind, q.id)
                              : tr("%1: the quantity %2 has no value").arg(code.name, q.id));
    }
    const Value value = valueOf(description, q);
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
    if (!inProject || programFiles.isEmpty()) return;
    if (std::none_of(programFiles.begin(), programFiles.end(), [&code](const ProgramFile& p) { return p.uses(code.name); })) {
        reportAt(RULE_UNUSED, SEVERITY_INFO, model, code.position, tr("%1: no program uses the constant").arg(code.name));
    }
}

void ProjectChecks::dataVariable(const DataFile& description, const DataCode& code, const DataQuantity& q)
{
    if (q.hasRange) {
        for (double limit : { q.max, q.min }) {
            double inCode = 0;
            if (DataModel::codeValue(q, code, limit, &inCode) && !dataFits(description, code, inCode)) break;
        }
    }
    if (!inProject || programFiles.isEmpty()) return;
    if (std::none_of(programFiles.begin(), programFiles.end(), [&code](const ProgramFile& p) { return p.uses(code.name); })) {
        reportAt(RULE_VARIABLE, SEVERITY_WARNING, description.model, code.position,
                 tr("%1: no program has the variable").arg(code.name));
    }
}

// ---------------------------------------------------------------------------- a program

void ProjectChecks::programData(const QString& path)
{
    auto program = std::find_if(programFiles.begin(), programFiles.end(),
                                [&path](const ProgramFile& p) { return p.file == path; });
    if (program == programFiles.end() || !program->inC) return;
    for (const DataFile& d : dataFiles) {
        for (const DataCode& code : d.model.code()) {
            const DataQuantity* q = d.model.quantity(code.quantity);
            const DataType type = DataType::read(code.type);
            if (!q || !type.isValid()) continue;
            for (const ProgramCode& machine : program->machines) {
                if (!machine.uses(code.name)) continue;
                if (code.isVariable()) {
                    const ProgramCode::Declaration* declared = machine.declaration(code.name);
                    if (!declared) {
                        report(RULE_VARIABLE, SEVERITY_WARNING, machine.element(code.name),
                               tr("%1 is not declared, %2 has it as %3").arg(code.name, d.label, type.name));
                    } else if (declared->type != type.name) {
                        report(RULE_VARIABLE, SEVERITY_WARNING, declared->element,
                               tr("%1 is declared as %2, %3 has it as %4").arg(code.name, declared->type, d.label, type.name));
                    }
                    continue;
                }
                const Value value = valueOf(d, *q);
                double inCode = 0;
                if (!code.isConstant() || !value.known || !DataModel::codeValue(*q, code, value.number, &inCode)) continue;
                // DATA-7 tells it, no value to write
                if (!type.holds(inCode, type.size(program->types))) continue;
                const QString literal = DataModel::literal(code.type, inCode);
                const ProgramComponent* constants = machine.constants();
                QString now;
                if (constants) {
                    for (const auto& line : constants->values) {
                        if (line.first == code.name) now = line.second;
                    }
                }
                if (now == literal) continue;
                report(RULE_SYNC, SEVERITY_WARNING, constants ? constants->element : machine.element(code.name),
                       now.isEmpty() ? tr("%1 is not among the constants, %2 gives %3").arg(code.name, d.label, literal)
                                     : tr("%1/ %2 is out of sync, %3 gives %4").arg(code.name, now, d.label, literal));
            }
        }
    }
}
