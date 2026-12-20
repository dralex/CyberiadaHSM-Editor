/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The programs written from the architecture and the data (docs/ARCH.md, SyncEngine)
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

#include <QCoreApplication>
#include <QDockWidget>
#include <QMessageBox>
#include <QTimer>

#include "smeditor_window.h"
#include "cyberiadasm_editor_arch_items.h"
#include "data_description.h"
#include "data_document.h"
#include "execution_context.h"
#include "dialogs/data_update_dialog.h"
#include "dialogs/sync_dialog.h"
#include "ontology_symbols.h"
#include "project_files.h"
#include "project_model.h"
#include "project_root.h"
#include "program_edit.h"
#include "project_view.h"
#include "sync_engine.h"
#include "text_document.h"
#include "timing_log.h"

// the marks of the dock wait for the typing to pause
static const int SYNC_DELAY_MS = 500;
// the first line of a component comment
static const char* const TYPE_PARAMETER = "type";
// the findings with a fix (EDIT-PROJ-19)
static const char* const RULE_NOWHERE = "PROG-6";
static const char* const RULE_UNDECLARED = "DATA-11";
// the comment of the global code of a program (hsmd conventions)
static const char* const SECTION_INIT = "Global Initialization";

QList<SyncRow> CyberiadaSMEditorWindow::syncRows() const
{
    if (!project().isValid()) return QList<SyncRow>();
    ProjectFiles files = projectFiles();
    files.read(project());
    QList<SyncRow> rows = SyncEngine(files).rows();
    for (SyncRow& r : rows) {
        const CyberiadaSMEditorDocument* tab = findDocument(r.file(), false);
        if (!tab || !tab->model()->readOnly() || !r.problem.isEmpty()) continue;
        r.problem = r.architecture.isEmpty() ? tr("the program is read-only") : tr("the architecture is read-only");
    }
    return rows;
}

bool CyberiadaSMEditorWindow::applySync(const QList<SyncRow>& rows, QString* error)
{
    commitPendingEdit();
    QPointer<EditorDocument> before(active);
    QList<CyberiadaSMEditorDocument*> changed;
    QStringList problems, files;
    for (const SyncRow& r : rows) {
        if (!files.contains(r.file())) files << r.file();
    }
    for (const QString& file : files) {
        QList<SyncRow> own;
        for (const SyncRow& r : rows) {
            if (r.file() == file && r.problem.isEmpty()) own << r;
        }
        QString problem;
        if (own.isEmpty()) continue;
        if (!openFile(file, &problem) || !current) {
            problems << tr("Cannot open %1:\n%2").arg(file, problem);
        } else if (!SyncEngine::apply(current->model(), ArchElementItem::metrics(), own)) {
            problems << tr("%1 was not changed as shown").arg(file);
        } else {
            changed << current;
        }
    }
    // the changes are seen: a changed tab is the active one
    CyberiadaSMEditorDocument* active_program = qobject_cast<CyberiadaSMEditorDocument*>(before.data());
    if (changed.contains(active_program)) setCurrentDocument(active_program);
    else if (!changed.isEmpty()) setCurrentDocument(changed.first());
    if (!problems.isEmpty() && error) *error = problems.join('\n');
    return problems.isEmpty();
}

QList<PluginMetaNote> CyberiadaSMEditorWindow::writeConstants(EditorDocument* doc)
{
    QList<PluginMetaNote> notes;
    CyberiadaSMEditorDocument* program = qobject_cast<CyberiadaSMEditorDocument*>(doc);
    if (!program || program->isImplicit() || program->filePath().isEmpty()) return notes;
    commitPendingEdit();
    // the project of the program, whatever tab is active
    const QString file = ProjectFiles::clean(program->filePath()), root = projectRoot(file);
    const ProjectModel model = root.isEmpty() ? ProjectModel() : ProjectModel::read(root);
    if (!model.isValid()) return notes;
    ProjectFiles files = projectFiles();
    files.read(model);
    QList<SyncRow> own;
    const QList<SyncRow> rows = SyncEngine(files).rows();
    for (const SyncRow& r : rows) {
        if (r.rule == SyncEngine::RULE_CONSTANTS && ProjectFiles::clean(r.program) == file && r.problem.isEmpty()) own << r;
    }
    const bool written = !own.isEmpty() && !program->model()->readOnly() &&
                         SyncEngine::apply(program->model(), ArchElementItem::metrics(), own);
    for (const SyncRow& r : own) {
        PluginMetaNote note;
        note.kind = written ? PluginMetaNote::constantWritten : PluginMetaNote::constantSkipped;
        note.key = r.parameter;
        note.value = r.next;
        note.declared = r.source;
        notes << note;
    }
    return notes;
}

QString CyberiadaSMEditorWindow::keptBody(const CyberiadaSMEditorDocument* doc, const Cyberiada::Comment* comment,
                                          const QString& body, QStringList* kept) const
{
    const NamedValues before = ExecutionContext::valuesOf(QString::fromStdString(comment->get_body()));
    const bool constants = std::any_of(before.begin(), before.end(), [](const QPair<QString, QString>& v) {
        return v.first == TYPE_PARAMETER && ExecutionContext::isConstants(v.second);
    });
    if (!constants || doc->isImplicit() || doc->filePath().isEmpty()) return body;
    const QString file = ProjectFiles::clean(doc->filePath()), root = projectRoot(file);
    const ProjectModel model = root.isEmpty() ? ProjectModel() : ProjectModel::read(root);
    if (!model.isValid()) return body;
    ProjectFiles files = projectFiles();
    files.read(model);
    const SyncEngine engine(files);
    const NamedValues after = ExecutionContext::valuesOf(body);
    auto valueOf = [](const NamedValues& values, const QString& name, QString* value) {
        for (const QPair<QString, QString>& v : values) {
            if (v.first != name) continue;
            *value = v.second;
            return true;
        }
        return false;
    };
    QString result = body;
    for (const SyncRow& r : engine.constantLines()) {
        if (!r.problem.isEmpty() || r.next.isEmpty() || r.element != QString::fromStdString(comment->get_id()) ||
            ProjectFiles::clean(r.program) != file) continue;
        // a line the edit leaves as it is stays, out of sync too
        QString was, now;
        const bool had = valueOf(before, r.parameter, &was), has = valueOf(after, r.parameter, &now);
        if ((has && now == r.next) || (had == has && now == was)) continue;
        result = ExecutionContext::withValue(result, r.parameter, r.next);
        *kept << r.parameter + "/ " + r.next;
    }
    return result;
}

bool CyberiadaSMEditorWindow::fixFinding(const QString& rule, const QString& subject, const QString& file,
                                         const QString& elementId, QString* error)
{
    commitPendingEdit();
    const QString root = file.isEmpty() ? QString() : projectRoot(file);
    const ProjectModel model = root.isEmpty() ? ProjectModel() : ProjectModel::read(root);
    if (rule == RULE_NOWHERE) {
        const QList<ProjectEntry> data = model.entries(ProjectRole::data);
        const auto entry = std::find_if(data.begin(), data.end(), [](const ProjectEntry& e) { return !e.missing; });
        if (entry == data.end()) {
            *error = tr("The project has no data description");
            return false;
        }
        if (!openTable(entry->file, error)) return false;
        if (currentData() && currentData()->showName(subject)) return true;
        *error = tr("The data has no row of %1").arg(subject);
        return false;
    }
    if (!openFile(file, error)) return false;
    if (!current || current->model()->readOnly()) {
        *error = tr("The program cannot be changed");
        return false;
    }
    if (rule == SyncEngine::RULE_CONSTANTS) {
        const QList<PluginMetaNote> notes = writeConstants(current);
        if (notes.isEmpty()) *error = tr("The program has the constants of the data");
        return !notes.isEmpty();
    }
    // the type of the code name of the data
    ProjectFiles files = projectFiles();
    files.readData(model);
    QString type;
    for (const ProjectDataFile& d : files.dataFiles()) {
        const DataCode* code = d.model.codeName(subject);
        if (code && type.isEmpty()) type = code->type;
    }
    if (rule != RULE_UNDECLARED || type.isEmpty()) {
        *error = tr("The finding has no fix");
        return false;
    }
    CyberiadaSMModel* program = current->model();
    const Cyberiada::Element* element = elementId.isEmpty() ? nullptr : program->idToElement(elementId);
    program->beginUndoStep(tr("Declare %1").arg(subject));
    const bool done = ProgramEdit::appendToSection(program, ProgramEdit::machineOf(program, element), SECTION_INIT,
                                                   type + " " + subject + ";");
    program->endUndoStep();
    return done;
}

void CyberiadaSMEditorWindow::slotSyncConfiguration()
{
    commitPendingEdit();
    if (!project().isValid()) return;
    const QList<SyncRow> rows = syncRows();
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Sync Configuration"),
                                 tr("The programs agree with the architecture and the data."));
        return;
    }
    SyncDialog dialog(rows, this);
    if (dialog.exec() != QDialog::Accepted) return;
    QString error;
    if (!applySync(dialog.chosen(), &error)) QMessageBox::warning(this, tr("Sync Configuration"), error);
}

QList<OntologyRow> CyberiadaSMEditorWindow::ontologyRows(QString* notice) const
{
    if (!project().isValid()) return QList<OntologyRow>();
    ProjectFiles files = projectFiles();
    files.readData(project());
    if (notice) {
        for (const ProjectDataFile& d : files.dataFiles()) {
            if (OntologySymbols::isReadable(d.model)) continue;
            *notice = tr("%1 cannot be read: the new quantities are not shown").arg(d.label);
        }
    }
    QList<OntologyRow> rows = OntologySymbols(files).rows(files.dataFiles());
    for (OntologyRow& r : rows) {
        const TextDocument* tab = r.change == OntologyRow::added ? nullptr : findTextTab(r.file);
        if (tab && tab->isReadOnly() && r.problem.isEmpty()) r.problem = tr("the data description is read-only");
    }
    return rows;
}

bool CyberiadaSMEditorWindow::applyOntology(const QList<OntologyRow>& rows, QString* error)
{
    commitPendingEdit();
    QPointer<EditorDocument> before(active);
    QList<DataDocument*> changed;
    QStringList problems, descriptions;
    for (const OntologyRow& r : rows) {
        if (!descriptions.contains(r.file)) descriptions << r.file;
    }
    for (const QString& file : descriptions) {
        QString problem;
        if (!openTable(file, &problem) || !currentData()) {
            problems << tr("Cannot open %1:\n%2").arg(file, problem);
        } else if (!currentData()->data()->edit([&rows, &file](DataEdit& e) { return OntologySymbols::apply(e, rows, file); },
                                                tr("Update Data"), &problem)) {
            problems << tr("%1 was not changed:\n%2").arg(file, problem);
        } else {
            changed << currentData();
        }
    }
    // the changes are seen: a changed table is the active tab
    DataDocument* table = qobject_cast<DataDocument*>(before.data());
    if (changed.contains(table)) setCurrentDocument(table);
    else if (!changed.isEmpty()) setCurrentDocument(changed.first());
    if (!problems.isEmpty() && error) *error = problems.join('\n');
    return problems.isEmpty();
}

void CyberiadaSMEditorWindow::slotUpdateData()
{
    commitPendingEdit();
    if (!project().isValid()) return;
    QString notice;
    const QList<OntologyRow> rows = ontologyRows(&notice);
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Update Data"),
                                 notice.isEmpty() ? tr("The data agrees with the ontology.") : notice);
        return;
    }
    ProjectFiles files = projectFiles();
    files.readData(project());
    DataUpdateDialog dialog(rows, files, notice, this);
    if (dialog.exec() != QDialog::Accepted) return;
    QString error;
    if (!applyOntology(dialog.chosen(), &error)) QMessageBox::warning(this, tr("Update Data"), error);
}

void CyberiadaSMEditorWindow::scheduleSyncMarks()
{
    // the batch tells the rows by its verb and its dump
    if (qApp->property("batchMode").toBool()) return;
    if (!m_syncTimer) {
        m_syncTimer = new QTimer(this);
        m_syncTimer->setSingleShot(true);
        m_syncTimer->setInterval(SYNC_DELAY_MS);
        connect(m_syncTimer, &QTimer::timeout, this, &CyberiadaSMEditorWindow::updateSyncMarks);
        // out of date while it was hidden
        connect(projectDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
            if (visible) scheduleSyncMarks();
        });
    }
    m_syncTimer->start();
}

void CyberiadaSMEditorWindow::updateSyncMarks()
{
    for (EditorDocument* doc : documents) {
        if (DataDocument* table = qobject_cast<DataDocument*>(doc)) table->projectChanged();
    }
    updateQuantities();
    if (!projectDock->isVisible()) return;
    TimedStep step("sync marks");
    QHash<QString, QStringList> changed;
    for (const SyncRow& r : syncRows()) {
        if (r.used) changed[r.file()] << r.message();
    }
    m_projectView->setOutOfSync(changed);
    QHash<QString, QStringList> descriptions;
    QStringList added;
    for (const OntologyRow& r : ontologyRows()) {
        if (r.change == OntologyRow::added) added << r.message();
        else descriptions[r.file] << r.message();
    }
    // a new symbol alone is no mark: it may be no quantity
    for (QStringList& messages : descriptions) messages << added;
    m_projectView->setOntologyChanged(descriptions);
}
