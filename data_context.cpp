/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What the project says of a data description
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

#include <QDir>
#include <QFileInfo>

#include "data_context.h"
#include "element_library.h"
#include "markdown_tools.h"
#include "project_model.h"
#include "project_root.h"
#include "sync_engine.h"

namespace {

// the first characters of a record (docs/DATA.md, Records), the version aside
const char* const RECORD_MARK = "# Cyberiada-Record-";
const char* const RECORD_PATTERN = "*.csv";
const char* const SOURCE_RECORD = "record:";

// no value yet
const QChar NO_VALUE(0x2013);

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

const QString* valueOf(const ProgramComponent* component, const QString& name)
{
    if (!component) return nullptr;
    for (const auto& value : component->values) {
        if (value.first == name) return &value.second;
    }
    return nullptr;
}

DataPrograms programsOf(const DataCode& code, const QList<ProjectProgram>& programs, const QList<SyncRow>& rows)
{
    DataPrograms found;
    for (const ProjectProgram& p : programs) {
        for (const ProgramCode& machine : p.machines) {
            DataProgram use;
            use.file = p.file;
            use.label = p.label;
            use.name = code.name;
            if (code.isConstant()) {
                const ProgramComponent* lines = machine.constants();
                const QString* now = valueOf(lines, code.name);
                if (!now && !machine.uses(code.name)) continue;
                use.element = now ? lines->element : machine.element(code.name);
                if (now) use.now = *now;
            } else if (code.isVariable()) {
                if (!machine.uses(code.name)) continue;
                const ProgramCode::Declaration* declared = machine.declaration(code.name);
                use.element = declared ? declared->element : machine.element(code.name);
                if (declared) use.now = declared->type;
            } else {
                use.element = machine.columnElement(code.name);
                if (use.element.isNull()) continue;
                use.column = true;
            }
            for (const SyncRow& r : rows) {
                if (!code.isConstant() || r.program != p.file || r.parameter != code.name) continue;
                use.outOfSync = true;
                use.wanted = r.next;
                break;
            }
            found << use;
            break;
        }
    }
    return found;
}

// the numbers of the architectures: those with a unit; the files relative to the folder
QStringList parametersOf(ProjectFiles& files, const QDir& folder)
{
    // an element two architectures have is named with its file
    QHash<QString, QStringList> places;
    QHash<QString, QStringList> names;
    QStringList ids;
    QString error;
    for (const QString& file : files.architectures()) {
        const Cyberiada::Document* doc = files.document(file, &error);
        if (!doc || !doc->is_architecture()) continue;
        const ProjectLibraryScope library(projectRoot(file));
        for (const Cyberiada::Element* e : doc->get_architecture()->find_elements_by_type(Cyberiada::elementArchElement)) {
            const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(e);
            const ElementDefinition* definition = ElementLibrary::instance().definition(str(element->get_element_type()));
            if (!definition || !definition->readable) continue;
            QStringList own;
            for (const ElementParameter& p : definition->parameters) {
                if (!p.unit.isEmpty()) own << p.name;
            }
            if (own.isEmpty()) continue;
            const QString id = str(element->get_id());
            if (!ids.contains(id)) ids << id;
            places[id] << file;
            names[file + '#' + id] = own;
        }
    }
    QStringList result;
    for (const QString& id : ids) {
        for (const QString& file : places.value(id)) {
            const QString prefix = places.value(id).size() > 1 ? folder.relativeFilePath(file) + '#' : QString();
            for (const QString& name : names.value(file + '#' + id)) result << prefix + id + '.' + name;
        }
    }
    return result;
}

} // namespace

QString DataProgram::text() const
{
    if (column) return tr("%1: the column %2").arg(label, name);
    const QString head = label + ": ";
    if (!outOfSync) return head + (now.isEmpty() ? name : name + " " + now);
    return head + tr("%1 %2, out of sync: %3 here").arg(name, now.isEmpty() ? QString(NO_VALUE) : now, wanted);
}

QStringList DataContext::recordsOf(const DataStore& store, const QString& folder)
{
    QStringList ids;
    if (folder.isEmpty() || store.path.isEmpty()) return ids;
    const QDir records(QDir(folder).absoluteFilePath(store.path));
    const QByteArray mark(RECORD_MARK);
    for (const QFileInfo& f : records.entryInfoList(QStringList() << RECORD_PATTERN, QDir::Files, QDir::Name)) {
        QFile file(f.filePath());
        if (file.open(QIODevice::ReadOnly) && file.read(mark.size()) == mark) ids << f.completeBaseName();
    }
    return ids;
}

DataContext DataContext::read(ProjectFiles files, const ProjectModel& project, const DataModel& model, const QString& path)
{
    DataContext context;
    const QString file = ProjectFiles::clean(path);
    files.read(project);
    bool linked = false;
    for (const ProjectDataFile& d : files.dataFiles()) linked = linked || d.file == file;
    if (linked) {
        ProjectDataFile description;
        description.file = file;
        description.label = files.label(file);
        description.model = model;
        files.setData(description);
    } else {
        // a description the project does not link is no data of its programs
        files.clear();
    }
    for (const DataQuantity& q : model.quantities()) context.values.insert(q.id, files.value(file, q));
    const QList<DataStore> stores = model.storesInUse();
    for (int i = 0; i < stores.size() && !file.isEmpty(); i++) {
        const QString prefix = SOURCE_RECORD + (i > 0 ? stores.at(i).name + '/' : QString());
        for (const QString& id : recordsOf(stores.at(i), QFileInfo(file).absolutePath())) context.records << prefix + id;
    }
    if (!linked) return context;
    const QList<SyncRow> rows = SyncEngine(files).rows();
    for (const DataCode& code : model.code()) context.programs.insert(code.name, programsOf(code, files.programs(), rows));
    const QDir folder = QFileInfo(file).absoluteDir();
    context.parameters = parametersOf(files, folder);
    for (const ProjectEntry& e : project.entries(ProjectRole::ontology)) {
        if (e.missing || e.file.isEmpty()) continue;
        const QString ontology = folder.relativeFilePath(e.file);
        for (const MarkdownHeading& h : markdownHeadings(files.text(e.file))) context.headings << ontology + '#' + h.anchor;
    }
    return context;
}
