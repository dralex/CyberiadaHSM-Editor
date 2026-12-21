/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The implicit view and Create Architecture of the window (docs/ARCH.md)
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
#include <QMessageBox>
#include <QTimer>

#include "smeditor_window.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_arch_items.h"
#include "dialogs/create_architecture_dialog.h"
#include "implicit_architecture.h"
#include "implicit_bar.h"
#include "markdown_tools.h"
#include "project_files.h"
#include "text_document.h"

// the program of the active tab: its diagram, or the one an implicit view is of
struct CyberiadaSMEditorWindow::ActiveProgram {
    const Cyberiada::Document*                 document = nullptr;
    // null when the view outlived the tab of its program
    CyberiadaSMEditorDocument*                 tab = nullptr;
    // absolute; empty for a program not saved
    QString                                    file;
    QString                                    title;
    // read from the file without a tab
    QSharedPointer<Cyberiada::LocalDocument>   read;
};

// a tab may name its file relative to the folder of the run
static QString absoluteFile(const QString& file)
{
    return file.isEmpty() ? file : QDir::cleanPath(QFileInfo(file).absoluteFilePath());
}

CyberiadaSMEditorWindow::ActiveProgram CyberiadaSMEditorWindow::activeProgram() const
{
    ActiveProgram program;
    if (!current) return program;
    if (!current->isImplicit()) {
        if (current->model()->isArchitecture()) return program;
        program.tab = current;
        program.file = absoluteFile(current->filePath());
    } else {
        program.tab = current->program();
        program.file = absoluteFile(current->programFile());
        program.title = current->title();
        if (!program.tab && !program.file.isEmpty()) program.tab = findDocument(program.file, false);
    }
    if (program.tab) {
        program.document = program.tab->model()->rootDocument();
        program.title = program.tab->title();
    } else if (!program.file.isEmpty()) {
        program.read = ProjectFiles::readDocument(program.file);
        program.document = program.read.data();
    }
    return program;
}

QList<ProjectProgram> CyberiadaSMEditorWindow::runPrograms() const
{
    if (!current || !model()->isArchitecture()) return QList<ProjectProgram>();
    ProjectFiles files = projectFiles();
    if (current->isImplicit()) {
        const ActiveProgram program = activeProgram();
        files.addProgram(program.document, program.file);
    } else {
        files.readRuns(model()->rootDocument(), ProjectFiles::clean(current->filePath()));
    }
    return files.programs();
}

void CyberiadaSMEditorWindow::updateArchitectureActions()
{
    if (!m_projectMenu) return;
    const bool board = current && (current->isImplicit() ||
                                   !ImplicitArchitecture::boardOf(current->model()->rootDocument()).isEmpty());
    actionProjectArchitecture->setEnabled(board || !project().entries(ProjectRole::architecture).isEmpty());
    actionCreateArchitecture->setEnabled(board);
}

QString CyberiadaSMEditorWindow::architectureOf(const QString& program) const
{
    for (const ProjectEntry& entry : project().entries(ProjectRole::architecture)) {
        if (entry.missing || entry.file.isEmpty()) continue;
        const CyberiadaSMEditorDocument* tab = findDocument(entry.file, false);
        QSharedPointer<Cyberiada::LocalDocument> read;
        if (!tab) read = ProjectFiles::readDocument(entry.file);
        const Cyberiada::Document* document = tab ? tab->model()->rootDocument() : read.data();
        if (document && ImplicitArchitecture::runs(document, entry.file, program)) return entry.file;
    }
    return QString();
}

bool CyberiadaSMEditorWindow::openArchitecture(QString* error)
{
    const ActiveProgram program = activeProgram();
    if (program.document) {
        const QString file = program.file.isEmpty() ? QString() : architectureOf(program.file);
        if (!file.isEmpty()) return openFile(file, error);
        if (!ImplicitArchitecture::boardOf(program.document).isEmpty()) return showImplicit(program, error);
    }
    for (int i = 0; i < project().entries().size(); i++) {
        // a copy: the project is read again as the tab changes
        const ProjectEntry entry = project().entries().at(i);
        if (entry.role != ProjectRole::architecture) continue;
        if (!entry.missing && !entry.file.isEmpty()) return openFile(entry.file, error);
        *error = project().messages(i).join('\n');
        return false;
    }
    *error = tr("the program has no platform with a board");
    return false;
}

bool CyberiadaSMEditorWindow::showImplicit(const ActiveProgram& program, QString* error)
{
    CyberiadaSMModel model(nullptr);
    ImplicitArchitecture implicit;
    if (!implicit.make(&model, ArchElementItem::metrics(), program.document, program.file,
                       QFileInfo(program.file).fileName(), error)) return false;
    bool ok = true;
    const std::string snapshot = model.snapshot(&ok);
    if (!ok) {
        *error = tr("the document cannot be encoded");
        return false;
    }
    // made again in the tab it has
    CyberiadaSMEditorDocument* view = current->isImplicit() ? current : nullptr;
    for (EditorDocument* tab : documents) {
        CyberiadaSMEditorDocument* doc = qobject_cast<CyberiadaSMEditorDocument*>(tab);
        if (view || !doc || !doc->isImplicit()) continue;
        if (program.file.isEmpty() ? doc->program() == program.tab : absoluteFile(doc->programFile()) == program.file) view = doc;
    }
    const bool fresh = !view;
    if (fresh) view = newDocument();
    // before it is shown: the project of the tab is the program's
    view->showImplicit(snapshot, program.tab, program.file, program.title, implicit.missing());
    setCurrentDocument(view);
    updateImplicitBar();
    // the window may not be laid out yet
    if (fresh) QMetaObject::invokeMethod(this, [this]() { slotFitContent(); }, Qt::QueuedConnection);
    return true;
}

void CyberiadaSMEditorWindow::updateImplicitBar()
{
    if (!m_implicitBar) return;
    if (current && current->isImplicit()) m_implicitBar->setView(current->title(), current->missing());
    else m_implicitBar->hide();
}

void CyberiadaSMEditorWindow::slotProjectArchitecture()
{
    commitPendingEdit();
    QString error;
    if (!openArchitecture(&error)) QMessageBox::warning(this, tr("Architecture"), error);
}

void CyberiadaSMEditorWindow::slotCreateArchitecture()
{
    commitPendingEdit();
    const ActiveProgram program = activeProgram();
    if (!program.document || ImplicitArchitecture::boardOf(program.document).isEmpty()) return;
    if (program.file.isEmpty()) {
        QMessageBox::information(this, tr("Create Architecture"),
                                 tr("Save the program first: its architecture names the file."));
        return;
    }
    const std::string platform = program.document->meta().get_string(CYBERIADA_META_PLATFORM);
    CreateArchitectureDialog dialog(program.file, QString::fromStdString(platform), project().folder(), this);
    if (dialog.exec() != QDialog::Accepted) return;
    QString error, notice;
    if (!createArchitecture(dialog.file(), dialog.link(), &error, &notice)) {
        QMessageBox::warning(this, tr("Create Architecture"), error);
    } else if (!notice.isEmpty()) {
        QMessageBox::warning(this, tr("Create Architecture"), notice);
    }
}

bool CyberiadaSMEditorWindow::createArchitecture(const QString& file, bool link, QString* error, QString* notice)
{
    const ActiveProgram program = activeProgram();
    if (!program.document || ImplicitArchitecture::boardOf(program.document).isEmpty()) {
        *error = tr("the program has no platform with a board");
        return false;
    }
    if (program.file.isEmpty()) {
        *error = tr("Save the program first: its architecture names the file.");
        return false;
    }
    const QString path = file.isEmpty() ? ImplicitArchitecture::defaultFile(program.file) : file;
    *error = ImplicitArchitecture::fileProblem(path);
    if (!error->isEmpty()) return false;
    CyberiadaSMModel model(nullptr);
    ImplicitArchitecture implicit;
    if (!implicit.make(&model, ArchElementItem::metrics(), program.document, program.file,
                       QFileInfo(path).absoluteDir().relativeFilePath(program.file), error)) return false;
    const QString name = QString::fromStdString(model.rootDocument()->get_name());
    try {
        model.saveAsDocument(path, Cyberiada::formatCyberiada10);
    } catch (const Cyberiada::Exception& e) {
        *error = tr("cannot write %1: %2").arg(QDir::toNativeSeparators(path), QString(e.str().c_str()));
        return false;
    }
    // the architecture is there: what fails after it is a notice
    QString reason;
    if (link && project().isValid() && !linkArchitecture(path, name, program.file, &reason)) {
        *notice = tr("The link is not added to %1: %2").arg(PROJECT_FILE, reason);
    }
    // the document takes the place of the view
    QPointer<CyberiadaSMEditorDocument> view = current->isImplicit() ? current : nullptr;
    if (!openFile(path, error)) return false;
    if (view) closeDocument(view, true);
    updateProject();
    return true;
}

bool CyberiadaSMEditorWindow::linkArchitecture(const QString& file, const QString& name, const QString& program,
                                               QString* error, ProjectRole role, bool after)
{
    const QDir folder(project().folder());
    if (!isInsideDirectory(file, folder.absolutePath())) {
        *error = tr("the file is not in the folder of the project");
        return false;
    }
    // the tab it is edited in, else the text read for this edit alone
    TextDocument unopened(MODE_MARKDOWN);
    TextDocument* text = findTextTab(project().file());
    if (!text) {
        text = &unopened;
        if (!text->load(project().file(), error)) return false;
    }
    const bool clean = text->isClean() && text->diskStatus() == EditorDocument::diskOk;
    const ProjectModel model = ProjectModel::parse(text->text(), folder.absolutePath());
    int entry = -1;
    for (int i = 0; i < model.entries().size() && entry < 0; i++) {
        if (model.entries().at(i).role == role && model.entries().at(i).file == program) entry = i;
    }
    // before the next entry, after the last one
    if (after && entry >= 0) entry = entry + 1 < model.entries().size() ? entry + 1 : -1;
    int position = 0;
    const QString item = model.linkItem(text->text(), projectLink(ProjectRole::architecture, name,
                                                                  folder.relativeFilePath(file)), entry, &position);
    if (!text->replaceRange(position, position, item, tr("architecture link"))) {
        *error = tr("the tab is read-only");
        return false;
    }
    // the edits of the user wait for their own save
    return !clean || text->save(error);
}
