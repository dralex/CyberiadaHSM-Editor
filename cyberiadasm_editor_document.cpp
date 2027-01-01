/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The editor document: the model, the scene and the canvas view of one file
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

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QScrollBar>

#include "cyberiadasm_editor_document.h"
#include "arch_reference.h"
#include "cyberiada_constants.h"
#include "diagram_find.h"
#include "editable_text_item.h"
#include "plugin_runner.h"
#include "project_files.h"

CyberiadaSMEditorDocument::CyberiadaSMEditorDocument(QObject* parent):
    EditorDocument(parent)
{
    m_model = new CyberiadaSMModel(this);
    m_scene = new CyberiadaSMEditorScene(m_model, this);
    m_view = new CyberiadaSMGraphicsView();
    m_view->setScene(m_scene);
    m_find = new DiagramFind(m_model, m_scene, this);
    connect(m_find, &DiagramFind::resultChanged, this, &EditorDocument::findResultChanged);
    connect(m_model, &QAbstractItemModel::dataChanged, this, &CyberiadaSMEditorDocument::refreshTitle);
    connect(m_model, &QAbstractItemModel::modelReset, this, &CyberiadaSMEditorDocument::refreshTitle);
    connect(m_model, &QAbstractItemModel::modelReset, this, &CyberiadaSMEditorDocument::dropPluginFacts);
    connect(m_model->undoStack(), &QUndoStack::indexChanged, this, &CyberiadaSMEditorDocument::dropPluginFacts);
    connect(m_model, &QAbstractItemModel::dataChanged, this, &CyberiadaSMEditorDocument::refreshMode);
    connect(m_model, &QAbstractItemModel::modelReset, this, &CyberiadaSMEditorDocument::refreshMode);
    connect(m_model, &QAbstractItemModel::rowsInserted, this, &CyberiadaSMEditorDocument::refreshMode);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, &CyberiadaSMEditorDocument::refreshMode);
    connect(m_model, &CyberiadaSMModel::inspectedChanged, this, &CyberiadaSMEditorDocument::refreshMode);
    connect(m_model, &CyberiadaSMModel::documentTypeChanged, this, &CyberiadaSMEditorDocument::refreshMode);
    lastTitle = title();
    lastPlatform = platform();
    lastMode = mode();
}

void CyberiadaSMEditorDocument::refreshMode()
{
    QString now = mode();
    if (now == lastMode) return;
    lastMode = now;
    emit modeChanged();
}

// the view goes first (it paints the scene), the scene before the model
CyberiadaSMEditorDocument::~CyberiadaSMEditorDocument()
{
    delete m_find;
    delete m_view;
    delete m_scene;
    delete m_model;
}

void CyberiadaSMEditorDocument::setFindQuery(const FindQuery& query, bool navigate)
{
    m_find->setQuery(query, navigate);
}

void CyberiadaSMEditorDocument::moveFind(int step)
{
    m_find->move(step);
}

void CyberiadaSMEditorDocument::clearFind(bool keep)
{
    m_find->clear(keep);
}

QString CyberiadaSMEditorDocument::findSeed() const
{
    EditableTextItem* text = dynamic_cast<EditableTextItem*>(m_scene->focusItem());
    if (!text || !text->isEditing()) return QString();
    return findSeedOf(text->textCursor().selectedText());
}

QString CyberiadaSMEditorDocument::mode() const
{
    if (m_model->isArchitecture()) return MODE_ARCH;
    if (m_model->inspected()) return MODE_INSPECTION;
    return m_model->isFA() ? MODE_FA : MODE_HSM;
}

QString CyberiadaSMEditorDocument::markerPart() const
{
    if (!m_model->isArchitecture() || archSchemeOf(m_model->rootDocument()) != ArchScheme::Block) return QString();
    return QCoreApplication::translate("DocumentMode", "block");
}

bool CyberiadaSMEditorDocument::isEditable() const
{
    return EditorDocument::isEditable() && !m_model->isLocked();
}

QWidget* CyberiadaSMEditorDocument::page() const
{
    return m_view;
}

void CyberiadaSMEditorDocument::applyReadOnlyFlag(bool on)
{
    m_model->setReadOnlyFlag(on);
}

bool CyberiadaSMEditorDocument::load(const QString& path, QString* error,
                                     bool reconstruct, bool reconstruct_sm, bool strict,
                                     bool inspect)
{
    bool wasInspected = m_model->inspected();
    // the flag goes first: the load itself skips the recovery (EDIT-INSPECT-2)
    m_model->setInspected(inspect);
    if (!m_model->loadDocument(path, reconstruct && !inspect, reconstruct_sm && !inspect, strict)) {
        if (error) *error = m_model->loadError();
        m_model->setInspected(wasInspected);
        return false;
    }
    m_sourceTitle.clear();
    m_loadReconstruct = reconstruct;
    m_loadReconstructSM = reconstruct_sm;
    m_loadStrict = strict;
    refreshMode();
    if (m_model->firstSMIndex().isValid() || m_model->isArchitecture()) {
        m_scene->loadScene();
    }
    pendingViewState = m_model->editorView();
    rememberDisk();
    announceTitle();
    return true;
}

bool CyberiadaSMEditorDocument::followFile(const QString& path, QString* error)
{
    // the library keeps the path of the file it read: the edits would be written to the old one
    if (hasEdits()) {
        if (error) *error = tr("%1 has unsaved edits: save it before renaming it").arg(title());
        return false;
    }
    QString view = m_view->viewState();
    if (!load(path, error, m_loadReconstruct, m_loadReconstructSM, m_loadStrict, mode() == MODE_INSPECTION)) {
        return false;
    }
    m_model->setReadOnlyFlag(readOnlyFlag());
    if (!view.isEmpty()) pendingViewState = view;
    return true;
}

bool CyberiadaSMEditorDocument::reload(QString* error)
{
    if (!hasFile()) return false;
    QString view = m_view->viewState();
    if (!load(filePath(), error, m_loadReconstruct, m_loadReconstructSM, m_loadStrict,
              mode() == MODE_INSPECTION)) {
        return false;
    }
    m_model->setReadOnlyFlag(readOnlyFlag());
    // the zoom and the scroll stay where they were
    if (!view.isEmpty()) pendingViewState = view;
    return true;
}

void CyberiadaSMEditorDocument::inspectSnapshot(const std::string& snapshot,
                                                const QString& sourceTitle,
                                                const QString& viewState)
{
    m_model->setInspected(true);
    m_model->restoreSnapshot(snapshot);
    m_model->undoStack()->clear();
    m_sourceTitle = sourceTitle;
    pendingViewState = viewState;
    refreshMode();
    announceTitle();
}

void CyberiadaSMEditorDocument::showImplicit(const std::string& snapshot, CyberiadaSMEditorDocument* program,
                                             const QString& file, const QString& title,
                                             const QList<ImplicitArchitecture::Missing>& missing)
{
    m_implicit = true;
    m_program = program;
    m_programFile = file;
    m_sourceTitle = title;
    m_missing = missing;
    // the project and the links are the program's
    m_model->setBaseFile(file);
    m_model->restoreSnapshot(snapshot);
    m_model->undoStack()->clear();
    setReadOnlyFlag(true);
    refreshMode();
    announceTitle();
}

void CyberiadaSMEditorDocument::leaveInspection()
{
    if (!m_model->inspected()) return;
    // the model reset reloads the scene in the editing layout, which adopts the regions
    m_model->leaveInspection();
    // an unsaved snapshot becomes an untitled document of its own
    m_sourceTitle.clear();
    refreshMode();
    announceTitle();
}

QHash<QString, QString> CyberiadaSMEditorDocument::renamedBoundaryPorts() const
{
    if (m_model->boundaryRenames().isEmpty() || !hasFile()) return QHash<QString, QString>();
    const QSharedPointer<Cyberiada::LocalDocument> saved = ProjectFiles::readDocument(filePath());
    if (!saved) return QHash<QString, QString>();
    return renamedBoundaries(saved.data(), m_model->rootDocument(), m_model->boundaryRenames());
}

bool CyberiadaSMEditorDocument::save(QString* error)
{
    if (!hasFile()) return false;
    const QHash<QString, QString> renamed = renamedBoundaryPorts();
    // the save refreshes the actions, which look for the .git directory anew
    dropGitFact();
    try {
        m_scene->migrateLabelsToRect();                 // point labels become rects
        // a new diagram may be in a new folder (EDIT-LLM-34)
        QDir().mkpath(QFileInfo(filePath()).absolutePath());
        // persist the current view; without a window it is not the user's (EDIT-LLM-27)
        if (!qApp->property("keepView").toBool()) m_model->setEditorView(m_view->viewState());
        m_model->saveDocument();
    } catch (const Cyberiada::Exception& e) {
        if (error) *error = QString(e.str().c_str());
        return false;
    }
    rememberDisk();
    if (!renamed.isEmpty()) emit boundariesRenamed(renamed);
    return true;
}

bool CyberiadaSMEditorDocument::saveAs(const QString& path, Cyberiada::DocumentFormat format,
                                       bool round, bool skip_geometry, bool check_initial,
                                       bool strict_actions, bool skip_empty_behavior,
                                       QString* error)
{
    dropGitFact();
    if (m_implicit) {
        if (error) *error = tr("the implicit view is written by Create Architecture");
        return false;
    }
    // the diagrams around refer to this file, not to another one
    QHash<QString, QString> renamed;
    if (hasFile() && QFileInfo(path) == QFileInfo(filePath())) renamed = renamedBoundaryPorts();
    try {
        m_scene->migrateLabelsToRect();
        m_model->setEditorView(m_view->viewState());
        m_model->saveAsDocument(path, format, round, skip_geometry, check_initial,
                                strict_actions, skip_empty_behavior);
    } catch (const Cyberiada::Exception& e) {
        if (error) *error = QString(e.str().c_str());
        return false;
    }
    rememberDisk();
    announceTitle();
    if (!renamed.isEmpty()) emit boundariesRenamed(renamed);
    return true;
}

void CyberiadaSMEditorDocument::followFile(const QString& path)
{
    m_model->followFile(path);
    rememberDisk();
    announceTitle();
}

void CyberiadaSMEditorDocument::clear()
{
    m_model->reset();
    m_model->undoStack()->clear();
    pendingViewState.clear();
    announceTitle();
}

QString CyberiadaSMEditorDocument::filePath() const
{
    return m_model->documentPath();
}

QString CyberiadaSMEditorDocument::title() const
{
    if (hasFile()) return QFileInfo(filePath()).fileName();
    if (!m_sourceTitle.isEmpty()) return m_sourceTitle;
    QString name = documentName();
    return name.isEmpty() ? tr("untitled") : "[" + name + "]";
}

QString CyberiadaSMEditorDocument::documentName() const
{
    const Cyberiada::LocalDocument* root = m_model->rootDocument();
    return root ? QString::fromStdString(root->get_name()) : QString();
}

QString CyberiadaSMEditorDocument::platform() const
{
    const Cyberiada::LocalDocument* root = m_model->rootDocument();
    return root ? QString::fromStdString(root->meta().get_string(METAINFORMATION_KEY_PLATFORM)) : QString();
}

void CyberiadaSMEditorDocument::announceTitle()
{
    lastTitle = title();
    lastPlatform = platform();
    emit titleChanged();
}

void CyberiadaSMEditorDocument::refreshTitle()
{
    // the window title carries the platform too (EDIT-DOC-19)
    if (title() != lastTitle || platform() != lastPlatform) announceTitle();
}

PluginDocumentFacts CyberiadaSMEditorDocument::pluginFacts() const
{
    if (!m_pluginFactsValid) {
        PluginConditions::readDocument(m_model->rootDocument(), &m_pluginFacts);
        m_pluginFactsValid = true;
    }
    PluginDocumentFacts facts = m_pluginFacts;
    PluginDocumentFacts own = EditorDocument::pluginFacts();
    facts.git = own.git;
    facts.file = own.file;
    facts.saved = own.saved;
    facts.selection = !m_scene->selectedIds().isEmpty();
    int current = facts.machineIds.indexOf(m_scene->currentStateMachineId());
    if (current >= 0) facts.currentMachine = facts.machineNames.at(current);
    return facts;
}

bool CyberiadaSMEditorDocument::isClean() const
{
    // a file gone counts as modified until it is saved again (EDIT-DOC-16)
    return m_model->undoStack()->isClean() && diskStatus() != diskAbsent;
}

bool CyberiadaSMEditorDocument::isUntitled() const
{
    return !hasFile() && isClean() && mode() != MODE_INSPECTION && !readOnlyFlag() &&
           m_sourceTitle.isEmpty();
}

bool CyberiadaSMEditorDocument::restoreView()
{
    if (pendingViewState.isEmpty()) return true;
    // the scrollbar-based pan restores against the final width only
    if (m_view->viewport()->width() <= 0) return false;
    m_view->applyViewState(pendingViewState);
    pendingViewState.clear();
    return true;
}

