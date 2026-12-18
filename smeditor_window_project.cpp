/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The window side of a project: the dock, the menu, Open Project (docs/ARCH.md)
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
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>

#include "smeditor_window.h"
#include "comparison_document.h"
#include "cyberiada_constants.h"
#include "element_library.h"
#include "dialogs/new_project_dialog.h"
#include "project_maker.h"
#include "project_service.h"
#include "project_view.h"
#include "settings_manager.h"

void CyberiadaSMEditorWindow::createProjectDock()
{
    m_projectService = new ProjectService(this);
    connect(m_projectService, &ProjectService::changed, this, &CyberiadaSMEditorWindow::projectChanged);
    // a program changed on the disk may be out of sync too
    connect(m_projectService, &ProjectService::refreshed, this, &CyberiadaSMEditorWindow::scheduleSyncMarks);
    m_projectView = new ProjectView();
    m_projectView->setObjectName("projectView");
    // after the event: a tab opened may change the project under the tree (EDIT-PROJ-2)
    connect(m_projectView, &ProjectView::overviewRequested, this, &CyberiadaSMEditorWindow::openOverview,
            Qt::QueuedConnection);
    connect(m_projectView, &ProjectView::entryRequested, this, &CyberiadaSMEditorWindow::openProjectEntry,
            Qt::QueuedConnection);
    projectDock = new QDockWidget(tr("Project"), this);
    projectDock->setObjectName("projectDock");
    projectDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    projectDock->setWidget(m_projectView);
    addDockWidget(Qt::RightDockWidgetArea, projectDock, Qt::Vertical);
    actionProject = projectDock->toggleViewAction();
    actionProject->setObjectName("actionProjectPane");
}

const ProjectModel& CyberiadaSMEditorWindow::project() const
{
    return m_projectService->project();
}

void CyberiadaSMEditorWindow::updateProject()
{
    if (!m_projectService) return;
    // the batch reads by its verbs and dumps, so a script runs the same everywhere
    m_projectService->setWatching(!qApp->property("batchMode").toBool());
    m_projectService->setFile(gitFilePath(active));
    updateProjectMarks();
    updateArchitectureActions();
    updateQuantities();
}

void CyberiadaSMEditorWindow::projectChanged()
{
    m_projectView->setProject(project());
    updateProjectMarks();
    applyDocks();
    updateProjectActions();
    if (m_projectFitted || projectDock->isHidden()) return;
    // the first project of the window shows all its entries; then the height is the user's
    QMetaObject::invokeMethod(this, [this]() {
        if (m_projectFitted || !projectDock->isVisible()) return;
        m_projectFitted = true;
        int frame = projectDock->height() - m_projectView->height();
        resizeDocks(QList<QDockWidget*>() << projectDock, QList<int>() << frame + m_projectView->fullHeight(), Qt::Vertical);
    }, Qt::QueuedConnection);
}

void CyberiadaSMEditorWindow::updateProjectMarks()
{
    if (!m_projectView) return;
    QHash<QString, bool> open;
    for (EditorDocument* doc : documents) {
        if (!doc->hasFile() || qobject_cast<ComparisonDocument*>(doc)) continue;
        QString path = QDir::cleanPath(QFileInfo(doc->filePath()).absoluteFilePath());
        open[path] = open.value(path) || doc->hasEdits();
    }
    QString file = gitFilePath(active);
    m_projectView->setOpenFiles(open, file.isEmpty() ? file : QDir::cleanPath(QFileInfo(file).absoluteFilePath()));
}

void CyberiadaSMEditorWindow::initProjectMenu()
{
    m_projectMenu = new QMenu(tr("&Project"), this);
    m_projectMenu->setObjectName("menuProject");
    QMainWindow::menuBar()->insertMenu(menuView->menuAction(), m_projectMenu);
    auto add = [this](const QString& name, const QString& text) {
        QAction* action = m_projectMenu->addAction(text);
        action->setObjectName(name);
        return action;
    };
    QAction* create = add("actionNewProject", tr("New Project..."));
    create->setIcon(QIcon(":/Icons/images/document-new-project.png"));
    create->setToolTip(tr("New project"));
    // after the new diagram (EDIT-UI-10)
    mainToolBar->insertAction(actionNewMarkdown, create);
    connect(create, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotNewProject);
    connect(add("actionOpenProject", tr("Open Project...")), &QAction::triggered,
            this, &CyberiadaSMEditorWindow::slotOpenProject);
    m_projectMenu->addSeparator();
    actionOverview = add("actionProjectOverview", tr("Overview"));
    connect(actionOverview, &QAction::triggered, this, &CyberiadaSMEditorWindow::openOverview);
    actionProjectArchitecture = add("actionProjectArchitecture", tr("Architecture"));
    connect(actionProjectArchitecture, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotProjectArchitecture);
    actionProjectData = add("actionProjectData", tr("Data Description"));
    connect(actionProjectData, &QAction::triggered, this, [this]() { openFirstEntry(ProjectRole::data); });
    actionRecords = add("actionRecords", tr("Records"));
    connect(actionRecords, &QAction::triggered, this, [this]() {
        QString error;
        if (!openRecords(&error)) QMessageBox::warning(this, tr("Records"), error);
    });
    m_programsMenu = m_projectMenu->addMenu(tr("Programs"));
    m_programsMenu->setObjectName("menuPrograms");
    m_programsMenu->setToolTipsVisible(true);
    m_projectMenu->addSeparator();
    actionCreateArchitecture = add("actionCreateArchitecture", tr("Create Architecture..."));
    connect(actionCreateArchitecture, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotCreateArchitecture);
    actionUpdateData = add("actionUpdateData", tr("Update Data..."));
    actionUpdateData->setIcon(QIcon(":/Icons/images/update-data.png"));
    actionUpdateData->setToolTip(tr("Update the data from the ontology"));
    connect(actionUpdateData, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotUpdateData);
    actionSyncConfiguration = add("actionSyncConfiguration", tr("Sync Configuration..."));
    actionSyncConfiguration->setIcon(QIcon(":/Icons/images/sync-configuration.png"));
    actionSyncConfiguration->setToolTip(tr("Sync the programs with the architecture and the data"));
    connect(actionSyncConfiguration, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotSyncConfiguration);
    actionRecordMeasurements = add("actionRecordMeasurements", tr("Record Measurements..."));
    connect(actionRecordMeasurements, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotRecordMeasurements);
    actionCheckProject = add("actionCheckProject", tr("Check Project"));
    actionCheckProject->setIcon(QIcon(":/Icons/images/check-project.png"));
    connect(actionCheckProject, &QAction::triggered, this, &CyberiadaSMEditorWindow::slotCheckProject);
    // the commands that keep the files together (EDIT-PROJ-2)
    m_projectView->setActions(QList<QAction*>() << actionUpdateData << actionSyncConfiguration << actionCheckProject);
    updateProjectActions();
}

void CyberiadaSMEditorWindow::updateProjectActions()
{
    if (!m_projectMenu) return;
    const ProjectModel& p = project();
    actionOverview->setEnabled(p.isValid());
    actionCheckProject->setEnabled(p.isValid());
    actionRecords->setEnabled(p.isValid());
    actionSyncConfiguration->setEnabled(p.isValid() && !p.entries(ProjectRole::program).isEmpty());
    actionUpdateData->setEnabled(p.isValid() && !p.entries(ProjectRole::ontology).isEmpty() &&
                                 !p.entries(ProjectRole::data).isEmpty());
    actionRecordMeasurements->setEnabled(!m_recorder && actionSyncConfiguration->isEnabled());
    updateArchitectureActions();
    actionProjectData->setEnabled(!p.entries(ProjectRole::data).isEmpty());
    m_programsMenu->clear();
    for (int i = 0; i < p.entries().size(); i++) {
        const ProjectEntry& e = p.entries().at(i);
        if (e.role != ProjectRole::program) continue;
        // a & of a title is no key of the menu
        QString title = e.title.isEmpty() ? QFileInfo(e.target).fileName() : e.title;
        QAction* action = m_programsMenu->addAction(title.replace('&', "&&"));
        action->setToolTip(e.target);
        connect(action, &QAction::triggered, this, [this, i]() { openProjectEntry(i); }, Qt::QueuedConnection);
    }
    m_programsMenu->setEnabled(!m_programsMenu->isEmpty());
}

void CyberiadaSMEditorWindow::openOverview()
{
    if (project().isValid()) openLinkedFile(project().file(), QString());
}

void CyberiadaSMEditorWindow::openFirstEntry(ProjectRole role)
{
    const QList<ProjectEntry>& entries = project().entries();
    for (int i = 0; i < entries.size(); i++) {
        if (entries.at(i).role == role) {
            openProjectEntry(i);
            return;
        }
    }
}

void CyberiadaSMEditorWindow::openProjectEntry(int entry)
{
    // the project may have been read again since the click
    if (entry < 0 || entry >= project().entries().size()) return;
    const ProjectEntry e = project().entries().at(entry);
    if (e.missing || e.file.isEmpty() || QFileInfo(e.file).isDir()) {
        QMessageBox::warning(this, tr("Project"), project().messages(entry).join('\n'));
        return;
    }
    if (e.role == ProjectRole::data) {
        QString error;
        if (!openTable(e.file, &error)) QMessageBox::warning(this, tr("Project"), error);
        return;
    }
    openLinkedFile(e.file, e.fragment);
}

bool CyberiadaSMEditorWindow::openProject(const QString& path, QString* error)
{
    QFileInfo info(path);
    QFileInfo file(info.isDir() ? QDir(path).filePath(PROJECT_FILE) : path);
    if (file.fileName() != PROJECT_FILE) {
        *error = tr("%1 is not a folder or a %2").arg(QDir::toNativeSeparators(path), PROJECT_FILE);
        return false;
    }
    if (!file.isFile()) {
        *error = tr("%1 is no project: it has no %2").arg(QDir::toNativeSeparators(file.absolutePath()), PROJECT_FILE);
        return false;
    }
    return openFile(file.absoluteFilePath(), error);
}

bool CyberiadaSMEditorWindow::newProject(const NewProject& what, QString* error, QString* notice)
{
    ProjectMaker maker(what);
    if (!maker.make(error)) return false;
    if (notice) *notice = maker.notice();
    if (!maker.architecture().isEmpty() && !openFile(maker.architecture(), error)) return false;
    return openFile(maker.overview(), error);
}

void CyberiadaSMEditorWindow::slotNewProject()
{
    commitPendingEdit();
    SettingsManager& sm = SettingsManager::instance();
    // beside the project of the tab, else where the last one was made
    QString folder = project().isValid() ? QFileInfo(project().folder()).absolutePath() : sm.getProjectsFolder();
    NewProjectDialog dialog(folder.isEmpty() ? QDir::homePath() : folder, this);
    {
        // a new project has no elements of its own
        ProjectLibraryScope library{QString()};
        addBoardItems(dialog.boards());
        if (!addPlatformItems(dialog.platforms(), dialog.boards())) dialog.setPlatformNote(noPlatformsText());
    }
    if (dialog.exec() != QDialog::Accepted) return;
    NewProject what = dialog.project();
    QString error, notice;
    if (!newProject(what, &error, &notice)) {
        QMessageBox::warning(this, tr("New Project"), error);
        return;
    }
    sm.setProjectsFolder(QDir(what.folder).absolutePath());
    if (!notice.isEmpty()) QMessageBox::warning(this, tr("New Project"), notice);
}

void CyberiadaSMEditorWindow::slotOpenProject()
{
    QString folder = active && active->hasFile() ? QFileInfo(active->filePath()).absolutePath() : QString();
    if (project().isValid()) folder = project().folder();
    // no other file is shown, so the folders that are projects are seen (EDIT-PROJ-5)
    QString path = QFileDialog::getOpenFileName(this, tr("Open Project"), folder,
                                                tr("Projects (%1)").arg(PROJECT_FILE));
    QString error;
    if (!path.isEmpty() && !openProject(path, &error)) QMessageBox::warning(this, tr("Open Project"), error);
}
