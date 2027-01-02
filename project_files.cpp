/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The files of a project as edited, read for the checks and the sync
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

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "project_files.h"
#include "arch_edit.h"
#include "arch_layout.h"
#include "code_highlighter.h"
#include "cyberiada_constants.h"
#include "diagram_guard.h"
#include "element_library.h"
#include "execution_context.h"
#include "project_model.h"
#include "project_root.h"
#include "si_units.h"

namespace {

// the rules of a value the architecture does not give (docs/DATA.md)
const char* const RULE_UNIT = "DATA-3";
const char* const RULE_FROM = "DATA-4";

const char* const LANGUAGE_C = "c";

// the diagrams of a folder; the record of an implementing circuit in its text
const char* const GRAPHML_PATTERN = "*.graphml";
const char* const IMPLEMENTS_MARK = ARCH_META_IMPLEMENTS "/";

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

} // namespace

bool ProjectProgram::uses(const QString& name) const
{
    return std::any_of(machines.begin(), machines.end(), [&name](const ProgramCode& m) { return m.uses(name); });
}

ProjectFiles::ProjectFiles(const OpenDocuments& tabs, const OpenTexts& texts): tabs(tabs), texts(texts)
{
}

QString ProjectFiles::clean(const QString& file)
{
    return file.isEmpty() ? file : QDir::cleanPath(QFileInfo(file).absoluteFilePath());
}

QString ProjectFiles::beside(const QString& file, const QString& path)
{
    return QDir::cleanPath(QFileInfo(file).absoluteDir().absoluteFilePath(path));
}

QSharedPointer<Cyberiada::LocalDocument> ProjectFiles::readDocument(const QString& path)
{
    QSharedPointer<Cyberiada::LocalDocument> read(new Cyberiada::LocalDocument());
    try {
        read->open(path.toStdString(), Cyberiada::formatDetect, Cyberiada::geometryFormatQt,
                   false, false, false, false, false, false, true);
        DiagramGuard::check(*read);
    } catch (const Cyberiada::Exception&) {
        read.reset();
    }
    return read;
}

QSharedPointer<Cyberiada::LocalDocument> ProjectFiles::decodeDocument(const QByteArray& bytes)
{
    QSharedPointer<Cyberiada::LocalDocument> read(new Cyberiada::LocalDocument());
    Cyberiada::DocumentFormat format = Cyberiada::formatDetect;
    Cyberiada::String name;
    try {
        read->decode(bytes.toStdString(), format, name, Cyberiada::geometryFormatQt,
                     false, false, false, false, false, false, true);
        DiagramGuard::check(*read);
    } catch (const Cyberiada::Exception&) {
        read.reset();
    }
    return read;
}

const Cyberiada::Document* ProjectFiles::document(const QString& path, QString* error)
{
    const Cyberiada::Document* edited = tabs ? tabs(path) : nullptr;
    if (edited) return edited;
    if (failed.contains(path)) {
        *error = failed.value(path);
        return nullptr;
    }
    QSharedPointer<Cyberiada::LocalDocument>& read = files[path];
    if (!read) read = readDocument(path);
    if (!read) *error = failed[path] = tr("the file cannot be read as a diagram");
    return read.data();
}

static QStringList entriesOf(const ProjectModel& project, ProjectRole role);

QString ProjectFiles::implementedFile(const Cyberiada::Document* document, const QString& file)
{
    if (!document || !document->is_architecture() || archSchemeOf(document) != ArchScheme::Circuit) return QString();
    const QString implements = QString::fromStdString(document->meta().get_string(ARCH_META_IMPLEMENTS));
    if (implements.isEmpty() || (file.isEmpty() && QFileInfo(implements).isRelative())) return QString();
    return file.isEmpty() ? clean(implements) : beside(file, implements);
}

QStringList ProjectFiles::implementingCircuits(const QString& blockDiagram)
{
    QStringList circuits;
    if (blockDiagram.isEmpty()) return circuits;
    const QString target = clean(blockDiagram);
    QStringList candidates;
    const QString root = projectRoot(target);
    const ProjectModel project = root.isEmpty() ? ProjectModel() : ProjectModel::read(root);
    if (project.isValid()) {
        candidates = entriesOf(project, ProjectRole::architecture);
    } else {
        const QDir folder = QFileInfo(target).absoluteDir();
        for (const QString& name : folder.entryList(QStringList() << GRAPHML_PATTERN, QDir::Files, QDir::Name)) {
            candidates << clean(folder.absoluteFilePath(name));
        }
    }
    for (const QString& candidate : candidates) {
        if (candidate == target) continue;
        // a file of the disk without the record is passed unread
        if (!(tabs && tabs(candidate))) {
            QFile f(candidate);
            if (!f.open(QIODevice::ReadOnly) || !f.readAll().contains(IMPLEMENTS_MARK)) continue;
        }
        QString error;
        if (implementedFile(document(candidate, &error), candidate) == target) circuits << candidate;
    }
    return circuits;
}

QString ProjectFiles::text(const QString& path) const
{
    const QString edited = texts ? texts(path) : QString();
    if (!edited.isNull()) return edited;
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QString ProjectFiles::label(const QString& file) const
{
    return QDir(folder).relativeFilePath(file);
}

const ProjectProgram* ProjectFiles::program(const QString& file) const
{
    for (const ProjectProgram& p : m_programs) {
        if (p.file == file) return &p;
    }
    return nullptr;
}

void ProjectFiles::setData(const ProjectDataFile& description)
{
    m_dataFiles = QList<ProjectDataFile>() << description;
}

void ProjectFiles::clear()
{
    valid = false;
    folder.clear();
    m_architectures.clear();
    m_ontologies.clear();
    m_programs.clear();
    m_dataFiles.clear();
}

// the files of the role that are there
static QStringList entriesOf(const ProjectModel& project, ProjectRole role)
{
    QStringList list;
    for (const ProjectEntry& e : project.entries(role)) {
        const QString path = ProjectFiles::clean(e.file);
        if (!e.missing && QFileInfo(path).isFile() && !list.contains(path)) list << path;
    }
    return list;
}

void ProjectFiles::readData(const ProjectModel& project)
{
    clear();
    if (!project.isValid()) return;
    valid = true;
    folder = project.folder();
    for (const QString& path : entriesOf(project, ProjectRole::data)) {
        ProjectDataFile d;
        d.file = path;
        d.label = label(path);
        d.model = DataModel::parse(text(path));
        m_dataFiles << d;
    }
    m_architectures = entriesOf(project, ProjectRole::architecture);
    m_ontologies = entriesOf(project, ProjectRole::ontology);
}

// the programs the elements of the architecture run that are there
static void addRuns(const Cyberiada::Document* architecture, const QString& file, QStringList* paths)
{
    if (!architecture || !architecture->is_architecture()) return;
    for (const Cyberiada::Element* element :
             architecture->get_architecture()->find_elements_by_type(Cyberiada::elementArchElement)) {
        const QString run = str(static_cast<const Cyberiada::ArchElement*>(element)->get_run());
        const QString target = run.isEmpty() ? run : ProjectFiles::beside(file, run);
        if (QFileInfo(target).isFile() && !paths->contains(target)) *paths << target;
    }
}

void ProjectFiles::read(const ProjectModel& project)
{
    readData(project);
    QStringList paths = entriesOf(project, ProjectRole::program);
    QString error;
    for (const QString& path : m_architectures) addRuns(document(path, &error), path, &paths);
    for (const QString& path : paths) addProgram(document(path, &error), path);
}

void ProjectFiles::readRuns(const Cyberiada::Document* architecture, const QString& file)
{
    clear();
    QStringList paths;
    QString error;
    addRuns(architecture, file, &paths);
    for (const QString& path : paths) addProgram(document(path, &error), path);
}

void ProjectFiles::addProgram(const Cyberiada::Document* doc, const QString& path)
{
    if (!doc || doc->is_architecture() || doc->is_fa()) return;
    ProjectProgram p;
    p.file = path;
    p.label = label(path);
    const CodeLanguage* language =
        CodeStyle::instance().find(str(doc->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
    p.inC = language && language->id == LANGUAGE_C;
    const PlatformDescription platform = ExecutionContext::platformOf(doc, path);
    if (platform.readable) {
        p.platform = platform.id;
        p.types = platform.types;
        p.description = platform;
    }
    for (const Cyberiada::StateMachine* machine : doc->get_state_machines()) {
        p.machines << ProgramCode(machine, language);
    }
    m_programs << p;
}

ProjectFiles::Value ProjectFiles::value(const QString& description, const DataQuantity& quantity)
{
    Value value;
    value.known = quantity.hasValue;
    value.number = quantity.value;
    if (value.known || quantity.from.isEmpty() || !valid) return value;

    const int hash = quantity.from.lastIndexOf('#');
    const QString path = quantity.from.mid(hash + 1);
    const QString id = path.section('.', 0, 0), name = path.section('.', 1);
    auto fail = [&value](const char* rule, const QString& message) {
        value.rule = rule;
        value.message = message;
        return value;
    };
    QStringList files = m_architectures;
    if (hash >= 0) {
        files = QStringList(beside(description, quantity.from.left(hash)));
        if (!m_architectures.contains(files.first())) {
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
