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

#ifndef CYBERIADA_SM_EDITOR_DOCUMENT
#define CYBERIADA_SM_EDITOR_DOCUMENT

#include <QObject>
#include <QString>

#include <QHash>
#include <QMap>
#include <QPointer>

#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_view.h"
#include "plugin_conditions.h"
#include "editor_document.h"
#include "implicit_architecture.h"

class PluginRunner;
class DiagramFind;

// A diagram tab of the window (docs/WINDOW.md): the model owns the undo stack
// and the file identity, the scene draws it, the view is the page of the
// document stack. The window keeps the global parts. The modes are HSM and
// HSM inspection, a document read as stored (docs/MODES.md)
class CyberiadaSMEditorDocument: public EditorDocument {
Q_OBJECT
public:
    CyberiadaSMEditorDocument(QObject* parent = nullptr);
    ~CyberiadaSMEditorDocument();

    CyberiadaSMModel*        model() const { return m_model; }
    CyberiadaSMEditorScene*  scene() const { return m_scene; }
    CyberiadaSMGraphicsView* view() const { return m_view; }

    QString                  mode() const override;
    // and no plugin run locks the document (EDIT-PLUG-22/41)
    bool                     isEditable() const override;
    QWidget*                 page() const override;
    QUndoStack*              undoStack() const override { return m_model->undoStack(); }

    // load the file into the model and the scene; the saved viewport is kept
    // pending until the view has a laid-out size (restoreView); an inspected
    // document is read as stored, never reconstructed (EDIT-INSPECT-2/3)
    bool                     load(const QString& path, QString* error,
                                  bool reconstruct = false, bool reconstruct_sm = false,
                                  bool strict = false, bool inspect = false);
    // the file read again with the options of its load, the view kept (EDIT-DOC-14)
    bool                     reload(QString* error) override;
    // a clean diagram is read from its new path, an edited one is saved first (EDIT-GIT-11)
    bool                     followFile(const QString& path, QString* error) override;
    // inspect the snapshot of an unsaved document, titled as its source (EDIT-MODE-6)
    void                     inspectSnapshot(const std::string& snapshot, const QString& sourceTitle,
                                             const QString& viewState);
    // the architecture a program tells of itself (EDIT-ARCH-16); made again in the same tab;
    // program: its tab, null without one; file: empty for a program not saved
    void                     showImplicit(const std::string& snapshot, CyberiadaSMEditorDocument* program,
                                          const QString& file, const QString& title,
                                          const QList<ImplicitArchitecture::Missing>& missing);
    bool                     isImplicit() const override { return m_implicit; }
    QString                  markerPart() const override;
    CyberiadaSMEditorDocument* program() const { return m_program; }
    // the file of the program now
    QString                  programFile() const { return m_program ? m_program->filePath() : m_programFile; }
    QString                  baseFile() const override { return m_implicit ? programFile() : filePath(); }
    const QList<ImplicitArchitecture::Missing>& missing() const { return m_missing; }
    // HSM on an inspection tab: the editing layout and the recovery (EDIT-INSPECT-4)
    void                     leaveInspection();
    bool                     save(QString* error) override;
    bool                     saveAs(const QString& path, Cyberiada::DocumentFormat format,
                                    bool round, bool skip_geometry, bool check_initial,
                                    bool strict_actions, bool skip_empty_behavior,
                                    QString* error);
    // File > New: an empty document with a clean history
    void                     clear();

    // a new diagram gets the file it is to be saved to, as TextDocument::followFile
    void                     followFile(const QString& path);
    // the absolute file path, empty for an untitled document
    QString                  filePath() const override;
    // the file basename, else the title of the source of an inspected snapshot,
    // else "[document name]", else "untitled" (EDIT-DOC-10)
    QString                  title() const override;
    QString                  platform() const override;
    // the meta name of the document, empty without one
    QString                  documentName() const;
    bool                     isClean() const override;
    // an empty editable tab that a new or an opened document may take (EDIT-DOC-2)
    bool                     isUntitled() const;

    // apply the pending viewport if the view is laid out; true when nothing is pending
    bool                     restoreView();
    bool                     hasPendingView() const { return !pendingViewState.isEmpty(); }

    // the content is kept until the document changes, the selection is read each time
    PluginDocumentFacts      pluginFacts() const override;

    // the drawn texts are searched (EDIT-FIND-6..8, docs/FIND.md)
    bool                     canFind() const override { return true; }
    void                     setFindQuery(const FindQuery& query, bool navigate) override;
    void                     moveFind(int step) override;
    void                     clearFind(bool keep) override;
    // the selection of a canvas text being edited
    QString                  findSeed() const override;
    DiagramFind*             diagramFind() const { return m_find; }

signals:
    // saved with other names of its boundary ports, old to new (EDIT-ARCH-26)
    void                     boundariesRenamed(const QHash<QString, QString>& names);

protected:
    void                     applyReadOnlyFlag(bool on) override;

private slots:
    // the title of an unsaved document follows its name (a rename, an undo, a reset)
    void                     refreshTitle();
    // the mode follows the document: type/ fa set or removed, an undo (EDIT-MODE-5)
    void                     refreshMode();
    void                     dropPluginFacts() { m_pluginFactsValid = false; }

private:
    void                     announceTitle();
    // against the file as it is before the save
    QHash<QString, QString>  renamedBoundaryPorts() const;

    QString                  lastTitle;
    QString                  lastPlatform;
    QString                  lastMode;
    QString                  m_sourceTitle;
    bool                     m_implicit = false;
    QPointer<CyberiadaSMEditorDocument> m_program;
    QString                  m_programFile;
    QList<ImplicitArchitecture::Missing> m_missing;
    CyberiadaSMModel*        m_model;
    CyberiadaSMEditorScene*  m_scene;
    CyberiadaSMGraphicsView* m_view;
    DiagramFind*             m_find;
    QString                  pendingViewState;
    // the options of the last load, for a reload
    bool                     m_loadReconstruct = false;
    bool                     m_loadReconstructSM = false;
    bool                     m_loadStrict = false;
    mutable PluginDocumentFacts m_pluginFacts;
    mutable bool             m_pluginFactsValid = false;
};

#endif
