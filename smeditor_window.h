/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The State Machine Editor Window
 *
 * Copyright (C) 2024 Alexey Fedoseev <aleksey@fedoseev.net>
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

#ifndef CYBERIADA_SM_WINDOW
#define CYBERIADA_SM_WINDOW

#include <QElapsedTimer>
#include <QPointer>
#include <QJsonObject>
#include <QMainWindow>
#include <QList>
#include <QSet>
#include "ui_smeditor_window.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_document.h"
#include "text_document.h"
#include "data_document.h"
#include "diff_document.h"
#include "interface_view.h"
#include "project_checks.h"
#include "project_model.h"
#include "repository_service.h"
#include "text_diff_document.h"
#include "plugin_context.h"
#include "plugin_runner.h"
#include "meta_choice_menu.h"
#include "record_list.h"
#include "record_request.h"

struct SchemeRow;
class QToolBar;
class QImage;
class QComboBox;
class QLineEdit;
class QMenu;
class QUndoGroup;
class QTabBar;
class PluginContextBox;
class QActionGroup;
class QTreeWidget;
class QTreeWidgetItem;
class PluginsMenu;
class PluginDock;
class PluginParameterDialog;
struct PluginModels;
class FindBar;
class DataPropertiesView;
class RecordDocument;
class RecordPropertiesView;
class RecordsDocument;
class Recorder;
struct RecordingSetup;
class DiskBar;
class RepositoryView;
struct NewProject;
class QComboBox;
class ImplicitBar;
class ProjectFiles;
class Calibration;
class CalibrationSource;
class ProjectService;
class ProjectView;
struct OntologyRow;
struct ProjectProgram;
struct SyncRow;
class HistoryView;
class AssistantLoop;
class AssistantSource;
class AssistantView;
struct AssistantItem;
struct AssistantContent;
struct AssistantDocument;
struct AssistantFile;
struct DocumentEdit;
struct LlmProfile;
class MergeDialog;
class QFileSystemWatcher;
class QTimer;
class ShortcutMap;
class PluginSession;
class PluginSessionTab;
class MarkdownOutlineView;

// The window holds the documents (docs/WINDOW.md): the menus, the toolbars,
// the clipboard and the armed tool are global; the structure tree, the
// properties panel and the actions target the active document.
class CyberiadaSMEditorWindow: public QMainWindow, public Ui_SMEditorWindow {
Q_OBJECT
public:
    CyberiadaSMEditorWindow(QWidget* parent = 0);

    ~CyberiadaSMEditorWindow();

    // load the file into the active document (the batch and test contract); an
    // inspected one is read as stored (EDIT-MODE-6)
    bool                    openDocument(const QString& fileName, QString* error = NULL,
                                         bool reconstruct = false, bool reconstruct_sm = false,
                                         bool strict = false, bool inspect = false);
    // the tab policy (EDIT-DOC-2): an open file activates its tab, a clean untitled
    // active document takes the file, anything else opens a new tab; the editing
    // and the inspection tab of a file are counted apart
    bool                    openFile(const QString& fileName, QString* error = NULL,
                                     bool reconstruct = false, bool reconstruct_sm = false,
                                     bool strict = false, bool inspect = false);
    // the command-line files, in order, the last one active; the failures are
    // collected in error and skipped
    bool                    openFiles(const QStringList& fileNames, QString* error = NULL,
                                      bool reconstruct = false, bool reconstruct_sm = false,
                                      bool strict = false, bool inspect = false);
    // MODES (docs/MODES.md): Document > Mode of a tab; the inspection opens a tab of
    // its own, HSM turns an inspection tab into an editing one, a text tab switches
    // between the text modes (EDIT-MODE-3/6/13)
    bool                    setDocumentMode(EditorDocument* doc, const QString& mode,
                                            QString* error = nullptr);
    // the inspection tab of a document: its file when saved, else its snapshot
    CyberiadaSMEditorDocument* inspectDocument(CyberiadaSMEditorDocument* source,
                                               QString* error = nullptr);
    // Document > Read-only of a tab (EDIT-MODE-4)
    void                    setDocumentReadOnly(EditorDocument* doc, bool on);
    // Document > Compare with...: a new diff tab of the diagram against the base (EDIT-MODE-10)
    DiffDocument*           compareDocument(CyberiadaSMEditorDocument* source, const DiffOrigin& base,
                                            QString* error = nullptr);
    // Document > Refresh: both sides again from their origins (EDIT-MODE-12)
    // a plugin base runs its action again: wait for the run, or leave it running
    bool                    refreshDiff(ComparisonDocument* diff, QString* error = nullptr, bool wait = false);
    // the change list of a diff tab, in the Changes dock (EDIT-MODE-11, EDIT-UI-6)
    QTreeWidget*            changeList() const { return m_changeList; }
    // a new untitled diagram in a new tab
    CyberiadaSMEditorDocument* newDocument();
    // a new untitled architecture of the platform in a new tab, the board placed when given
    // (EDIT-ARCH-1), a block diagram or a circuit (EDIT-ARCH-43); a board type not in the library is
    // refused with no tab
    bool                    newArchitectureDocument(const QString& platform, const QString& board,
                                                    QString* error = nullptr, ArchScheme scheme = ArchScheme::Circuit);
    // Delete in an architecture: the selected elements through ArchEditor, one undo step
    // (docs/ARCH.md, Input); a refusal changes nothing
    bool                    archDeleteSelected(QString* error);
    // a new untitled text tab in a text mode (EDIT-MODE-13)
    TextDocument*           newTextDocument(const QString& mode);
    // a text file in a text tab by its extension; a clean untitled tab gives way
    bool                    openTextFile(const QString& fileName, QString* error = nullptr);
    void                    setCurrentDocument(EditorDocument* doc);
    // the close prompt first (skipped with discard); the last document is
    // replaced by a fresh untitled one
    bool                    closeDocument(EditorDocument* doc, bool discard = false);

    // the active tab; its diagram, null for a text tab, and the diagram's parts
    EditorDocument*         currentTab() const { return active; }
    CyberiadaSMEditorDocument* currentDocument() const { return current; }
    // the other file of the pair of schemes of the active tab: the block diagram a circuit implements,
    // the circuit implementing a block diagram; empty for none (EDIT-ARCH-39)
    QString                    archPairFile();
    TextDocument*           currentText() const { return qobject_cast<TextDocument*>(active); }
    // the table of a data description (smeditor_window_data.cpp, EDIT-DATA-9)
    DataDocument*           currentData() const { return qobject_cast<DataDocument*>(active); }
    // the text of a text tab or of a table
    TextDocument*           currentFileText() const
                                { return active ? qobject_cast<TextDocument*>(active->source()) : nullptr; }
    // the open table of a text, null for none
    DataDocument*           tableOf(const TextDocument* text) const;
    // the table of the text, opened when there is none, and its text tab: made active
    DataDocument*           showTable(TextDocument* text);
    // what the project says of a description, the file, as its table shows it
    DataContext             dataContext(const DataModel& model, const QString& file) const;
    void                    showText(TextDocument* text);
    // a data description opens as its table, a file that is none as its text
    bool                    openTable(const QString& path, QString* error);
    // a file as the user opens it: a data description as its table, another one as openFile does;
    // Compare and the batch open take openFile, the text
    bool                    openFileOrTable(const QString& path, QString* error);
    // Document > Open as Table, Open as Text: of the active tab, at the same place
    bool                    openAsTable(QString* error);
    bool                    openAsText(QString* error);
    DataPropertiesView*     dataProperties() const { return m_dataProperties; }
    // the tab of a record (smeditor_window_record.cpp, EDIT-DATA-6)
    RecordDocument*         currentRecord() const;
    // a file with the header of a record
    bool                    openRecord(const QString& path, QString* error);
    RecordPropertiesView*   recordProperties() const { return m_recordProperties; }
    // the tab of the records of the project, opened or activated (EDIT-DATA-7)
    RecordsDocument*        currentRecords() const;
    bool                    openRecords(QString* error);
    // the other tab of the same document, null for none
    EditorDocument*         otherTab(const EditorDocument* doc) const;
    // Insert Image of a Markdown tab on a file, or on a pasted image when source is empty:
    // the dialog, the copy and the line (EDIT-MD-2/3)
    void                    insertImage(TextDocument* text, const QString& source, const QImage& pasted);
    // Update Diagram Images of a Markdown tab: the out-of-date ones, every one with all; the
    // results in Diagnostics, returned for the tests (EDIT-MD-7)
    QList<PluginDiagnostic> updateDiagramImages(TextDocument* text, bool all);
    // Check of a Markdown tab: the broken links in Diagnostics, returned for the tests (EDIT-MD-8)
    QList<PluginDiagnostic> checkMarkdown(TextDocument* text);
    // the rules of a data description and the programs of its project (EDIT-DATA-1)
    static bool             canCheckData(const TextDocument* text);
    QList<PluginDiagnostic> checkData(TextDocument* text);
    // F7 of a diagram tab: an architecture, an automaton, a program of a described platform
    // (EDIT-ARCH-15, EDIT-MODE-9, EDIT-PROJ-13); the findings shown
    bool                    canCheck() const;
    QList<PluginDiagnostic> checkDiagram();
    // CYBERIADA.md, its diagrams and the programs they run (EDIT-PROJ-6); the findings shown
    QList<PluginDiagnostic> checkProject();
    // Insert Formula of a Markdown tab at its cursor, or Edit Formula of the formula the cursor or
    // an end of the selection stands in (EDIT-MD-24/25)
    void                    insertFormula(TextDocument* text);
    // Edit Formula of the formula holding the character at the position (EDIT-MD-25)
    void                    editFormulaAt(TextDocument* text, int position);
    // the text tab of a file, null when it is not open
    TextDocument*           findTextTab(const QString& path) const;
    // the mode whose files File > Open shows first: the active tab's, a text diff's language
    // (EDIT-MODE-13)
    QString                 openFileMode() const;
    DiffDocument*           currentDiff() const { return qobject_cast<DiffDocument*>(active); }
    // a diff or a text diff tab
    ComparisonDocument*     currentComparison() const { return qobject_cast<ComparisonDocument*>(active); }
    TextDiffDocument*       currentTextDiff() const { return qobject_cast<TextDiffDocument*>(active); }
    // Document > Compare with... of a text tab: a new text diff tab (EDIT-MODE-19)
    TextDiffDocument*       compareText(TextDocument* source, const DiffOrigin& base,
                                        QString* error = nullptr);
    CyberiadaSMModel*       getModel() { return model(); }
    CyberiadaSMEditorScene* getScene() { return scene(); }
    int                     documentCount() const { return documents.size(); }
    EditorDocument*         tabAt(int i) const { return documents.value(i, nullptr); }
    // the diagram of a tab, null for a text tab
    CyberiadaSMEditorDocument* documentAt(int i) const {
        return qobject_cast<CyberiadaSMEditorDocument*>(documents.value(i, nullptr));
    }

    // the unsaved changes prompt: true when the document may go
    bool                    confirmDiscard();
    bool                    confirmDiscard(EditorDocument* doc);

    // the active document's canvas view (the tests address it by name)
    CyberiadaSMGraphicsView* sceneView = nullptr;
    QTabBar*                tabBar() const { return documentTabs; }
    // the find bar under the documents (EDIT-FIND-1, docs/FIND.md)
    FindBar*                findBar() const { return m_findBar; }
    // the disk check (EDIT-DOC-13..18, docs/GIT.md): the tab given, else every tab; follow
    // reads a clean tab again without the bar, after a git verb of the editor (EDIT-DOC-14)
    void                    checkDisk(EditorDocument* doc = nullptr, bool follow = false);
    // an answer of the bar of the active tab — reload, keep, compare, close; false with
    // the reason without a bar or with an answer it does not offer (EDIT-DOC-18)
    bool                    answerDiskBar(const QString& answer, QString* error);
    // the bar above the page of the active tab
    DiskBar*                diskBar() const { return m_diskBar; }

    // PROJ (EDIT-PROJ-1..5, docs/ARCH.md): the project of the active tab's file, invalid outside one
    const ProjectModel&     project() const;
    // it is read again for the active tab
    void                    updateProject();
    ProjectView*            projectView() const { return m_projectView; }
    QDockWidget*            projectDock = nullptr;
    QAction*                actionProject = nullptr;
    // the overview of a folder or of a CYBERIADA.md opened (EDIT-PROJ-5)
    bool                    openProject(const QString& path, QString* error);
    // the files of a new project made, its architecture and its overview opened (EDIT-PROJ-4)
    bool                    newProject(const NewProject& what, QString* error, QString* notice = nullptr);
    // the boards of the library added to a list by their titles, the type as the data
    static void             addBoardItems(QComboBox* combo);
    // the described platforms added to an editable list with the titles of their boards, empty
    // (none); one chosen or typed leaves its board alone in the filled list of the boards and
    // chooses it, a board chosen with no platform the one platform naming it (EDIT-PROJ-4);
    // false: none is described
    static bool             addPlatformItems(QComboBox* platforms, QComboBox* boards);
    // the line under the platforms when none is described
    static QString          noPlatformsText();
    // Project > Architecture: the one that runs the active program, else the implicit view of the
    // program, else the first of the project (EDIT-PROJ-3, EDIT-ARCH-16)
    bool                    openArchitecture(QString* error);
    // the implicit view of the active program written to the file, the default one when empty,
    // linked in the project and opened; notice: the link was not added
    bool                    createArchitecture(const QString& file, bool link, QString* error, QString* notice);
    // Sync Schemes... of the active block diagram or circuit and the other file of its pair (EDIT-ARCH-41)
    QList<SchemeRow>        schemeRows(QString* error);
    bool                    applySchemes(const QList<SchemeRow>& rows, QString* error);
    // Create Circuit... and Create Block Diagram... of the active architecture (EDIT-ARCH-42): file empty
    // for the default one; notice: what failed once the file is written
    bool                    createScheme(ArchScheme scheme, const QString& file, bool link, QString* error,
                                         QString* notice);
    // the bar above an implicit view
    ImplicitBar*            implicitBar() const { return m_implicitBar; }
    // what Sync Configuration... changes in the programs of the project (EDIT-PROJ-7)
    QList<SyncRow>          syncRows() const;
    // the rows written into the tabs of their programs, opened when needed and left unsaved
    bool                    applySync(const QList<SyncRow>& rows, QString* error);
    // the constants of the data the program uses written into it as one undo step (EDIT-PROJ-19)
    QList<PluginMetaNote>   writeConstants(EditorDocument* doc);
    // the fix of a finding (EDIT-PROJ-19): DATA-10 writes the constants of the program, the file, DATA-11 declares the
    // name in its Global Initialization, PROG-6 shows the name in the table of the data
    bool                    fixFinding(const QString& rule, const QString& subject, const QString& file,
                                       const QString& elementId, QString* error);
    // a new body of a component comment of the program with the lines the data gives kept
    QString                 keptBody(const CyberiadaSMEditorDocument* doc, const Cyberiada::Comment* comment,
                                     const QString& body, QStringList* kept) const;
    // what Update Data... changes in the data descriptions of the project (EDIT-DATA-15); the
    // notice: a description cannot be read
    QList<OntologyRow>      ontologyRows(QString* notice = nullptr) const;
    // the rows written into the tables of their descriptions, opened when needed and left unsaved
    bool                    applyOntology(const QList<OntologyRow>& rows, QString* error);
    // what Calibrate... works with (EDIT-DATA-18): the active table, else the first data description
    // of the project; null with the reason
    QSharedPointer<CalibrationSource> calibrationSource(QString* error) const;
    // a new calibration file, then the quantities as one undo step of the table, opened when needed
    // and left unsaved
    bool                    applyCalibration(const CalibrationSource& source, const Calibration& calibration,
                                             const QStringList& ids, QString* error);
    // Calibrate... of a quantity of the table or of a record, either empty
    void                    calibrate(const QString& quantity, const QString& record);
    // the one applied last; null for none
    QSharedPointer<Calibration> calibration() const { return m_calibration; }
    // what a recording of the program finds in the project (EDIT-DATA-3); the status is read
    RecordOptions           recordOptions(const QString& program);
    // Record Measurements...: false with the reason when it cannot start, else it ends with
    // recordingEnded; one at a time
    bool                    startRecording(const RecordRequest& request, QString* error);
    void                    stopRecording();
    // nullptr when nothing is recorded
    Recorder*               recorder() const { return m_recorder; }
    // an entry of the project by its index, opened in its mode
    void                    openProjectEntry(int entry);

    // GIT (EDIT-GIT-2/3, docs/GIT.md): the file of a tab for git, a diff tab's target's file
    QString                 gitFilePath(EditorDocument* doc) const;
    // the work tree of the tab, looked up anew with again; nullptr without one
    RepositoryService*      repositoryOf(EditorDocument* doc, bool again = false) const;
    // the line of the Repository dock for a tab without a work tree
    QString                 noRepositoryReason(EditorDocument* doc) const;
    // the Repository dock (EDIT-GIT-3..8, EDIT-UI-6): its contents, the dock, its View entry
    RepositoryView*         repositoryView() const { return m_repositoryView; }
    QDockWidget*            assistantDock = nullptr;
    QAction*                actionAssistant = nullptr;
    AssistantLoop*          assistant() const { return m_assistant; }
    AssistantView*          assistantView() const { return m_assistantView; }
    // the current text of an item: of its open tab, else of its file (EDIT-LLM-8)
    bool                    readAssistantItem(AssistantItem* item, AssistantContent* content, QString* error) const;
    // the documents for the tools (AssistantSource, assistant_context.h)
    bool                    assistantDocument(const AssistantItem& item, AssistantDocument* document, QString* error) const;
    // the same with what an edit would make of it
    bool                    changedDocument(const AssistantItem& item, const std::string* changed, AssistantDocument* document,
                                            QString* error) const;
    bool                    openAssistantItem(const AssistantItem& item, QString* error);
    bool                    applyAssistantEdit(const AssistantItem& item, const DocumentEdit& edit, const QString& step,
                                               QString* error);
    QStringList             checkAssistantItem(const AssistantItem& item, const std::string* changed, QString* error) const;
    // the findings with the document they are of, null for a text, and its file
    QList<CheckFinding>     findAssistantItem(const AssistantItem& item, const std::string* changed,
                                              QSharedPointer<Cyberiada::LocalDocument>* document, QString* file,
                                              QString* error) const;
    QJsonArray              assistantFindings(const AssistantItem& item, QString* error) const;
    bool                    hasAssistantInterface(const AssistantItem& item) const;
    QString                 assistantInterface(const AssistantItem& item, const std::string* changed, QString* error) const;
    QList<AssistantFile>    assistantProjectFiles(const QString& folder) const;
    // the first dialog, about the active document
    void                    startAssistant();
    // the profile of the dialog, else the default one; false without profiles
    bool                    updateAssistantProfile();
    // a dialog about the files, the selection, or the active document when there is neither
    // (EDIT-LLM-5)
    bool                    newAssistant(const QStringList& files, bool selection, QString* error);
    void                    showAssistant(const QString& message = QString());
    // about the project of the active document (EDIT-LLM-6), the dialog extended to its project
    bool                    newProjectAssistant(QString* error);
    bool                    extendAssistant(QString* error);
    // one kept earlier; of another user with less rights (EDIT-LLM-29)
    void                    openAssistantDialog(AssistantDialog dialog);
    // the proposal as a diff tab (EDIT-LLM-19)
    ComparisonDocument*     showAssistantDiff(int message, int call, QString* error);
    // the document beside what an edit makes of it
    ComparisonDocument*     showProposal(const AssistantDocument& document, const DocumentEdit& edit);
    bool                    addToAssistant(const QString& file, QString* error);
    bool                    removeFromAssistant(const QString& file, QString* error);
    // the permission to send the documents of the projects to a server (EDIT-LLM-3)
    bool                    isAssistantAllowed() const;
    void                    allowAssistant();
    QDockWidget*            repositoryDock = nullptr;
    QAction*                actionRepository = nullptr;
    // the work tree the dock shows, nullptr without one
    RepositoryService*      shownRepository() const { return m_repository.data(); }
    // the dock follows the active tab, its work tree looked up anew with again (EDIT-GIT-3)
    void                    updateRepositoryDock(bool again = false);
    // the History dock (EDIT-GIT-15): its contents, the dock, its View entry
    HistoryView*            historyView() const { return m_historyView; }
    // the Git menu (EDIT-GIT-16): the entries act on the file of the active tab
    QMenu*                  gitMenu() const { return m_gitMenu; }
    QAction*                actionGitStage = nullptr;
    QAction*                actionGitUnstage = nullptr;
    QAction*                actionGitDiscard = nullptr;
    QAction*                actionGitCompareHead = nullptr;
    QAction*                actionGitCompareIndex = nullptr;
    QAction*                actionGitCompareRevision = nullptr;
    QAction*                actionGitHistory = nullptr;
    QAction*                actionGitCommit = nullptr;
    QAction*                actionGitFetch = nullptr;
    QAction*                actionGitPull = nullptr;
    QAction*                actionGitPush = nullptr;
    QAction*                actionGitMerge = nullptr;
    QAction*                actionGitMergeAbort = nullptr;
    QAction*                actionGitRefresh = nullptr;

    // the git commands of the editor on the work tree of the active tab (EDIT-GIT-9..15,
    // docs/GIT.md, The verbs): the paths relative to its root, false with the reason; each
    // is written to the Git output, then the tabs are checked and the status read again
    bool                    gitStage(const QStringList& paths, QString* error);
    bool                    gitUnstage(const QStringList& paths, QString* error);
    bool                    gitDiscard(const QStringList& paths, QString* error);
    bool                    gitRename(const QString& from, const QString& to, QString* error);
    bool                    gitDelete(const QStringList& paths, QString* error);
    bool                    gitCommit(const QString& message, bool amend, QString* error);
    // the diff tab of a file against a revision, the index for an empty one; the file opened
    // first when it is not
    ComparisonDocument*     gitCompare(const QString& path, const QString& revision, QString* error);
    // the History dock on a file, the work tree for an empty path
    void                    gitHistory(const QString& path, bool repository);
    // the path of the active tab's file relative to its work tree, empty without one
    QString                 gitRelativePath(EditorDocument* doc) const;
    // the branches (EDIT-GIT-18..20): the switch saves the unsaved tabs of the work tree first
    // (the GUI asked), the files under the tabs are checked after it; a merge or a rebase in
    // progress refuses it
    bool                    gitSwitch(const QString& branch, QString* error);
    bool                    gitCreateBranch(const QString& name, const QString& start, bool switchTo,
                                            QString* error);
    bool                    gitDeleteBranch(const QString& name, QString* error);
    // the remotes (EDIT-GIT-24..27): waited in the batch mode; in the GUI started in the
    // background, true when started, the end applied when it comes; one at a time in the
    // window. Pull saves the unsaved tabs of the work tree first (the GUI asked) and ends as a
    // merge (EDIT-GIT-29); Push of a branch without an upstream sets one at the remote, origin
    // or the only remote when empty
    bool                    gitFetch(QString* error);
    bool                    gitPull(QString* error);
    bool                    gitPush(const QString& remote, QString* error);
    // the work tree of the command in the background, nullptr without one
    RepositoryService*      gitRunning() const { return m_gitRunning.data(); }
    // the merge (EDIT-GIT-28..31): the unsaved tabs of the work tree saved first, the merge
    // stopped before its commit (EDIT-GIT-29); summary: the words of its end for the user
    bool                    gitMerge(const QString& revision, QString* error, QString* summary = nullptr);
    bool                    gitMergeAbort(QString* error);
    // conflicted files resolved by a side, a side that deleted a file removes it (EDIT-GIT-30)
    bool                    gitTake(const QStringList& paths, bool theirs, QString* error);
    // the diff tab of a file between two sides (EDIT-GIT-12/28/30): head, index, base, ours,
    // theirs, merge-base or a revision; the tab of the file for an empty target
    ComparisonDocument*     gitCompareSides(const QString& path, const QString& base, const QString& target,
                                            QString* error);
    // the non-modal Merge dialog, nullptr when closed
    MergeDialog*            mergeDialog() const;
    // the menu of the branch button and Git > Branch, filled when it opens
    QMenu*                  gitBranchMenu() const { return m_branchMenu; }
    // the branch line (EDIT-GIT-18): the button text — devel, detached at 3f2a9c1, devel (no
    // commits); the upstream after it — → origin/devel ↑1 ↓2, no upstream, ", merging"; the
    // tooltip of both
    static QString          branchLabel(const RepositorySnapshot& snapshot);
    static QString          upstreamLabel(const RepositorySnapshot& snapshot);
    static QString          branchToolTip(const RepositorySnapshot& snapshot);
    // a Save may write the file: unchanged on disk since the tab read or wrote it, or
    // the user agreed; the batch refuses with the reason (EDIT-DOC-17)
    bool                    confirmDiskOverwrite(EditorDocument* doc, QString* error);
    // the keys of the built-in actions (docs/SHORTCUTS.md)
    ShortcutMap*            shortcuts() const { return m_shortcuts; }

    // the documents the next runs of an action with a context get, for the batch mode and the
    // dialog; none: the document of the action
    void                    setPluginContext(const PluginContextChoice* choice);
    // the same by the names of the batch mode: files or "project", ask|review|direct
    bool                    setPluginContext(const QStringList& files, const QString& edits, QString* error);
    // for the MCP mode: the documents given so, the source of their contents, the end of an edit:
    // the tab it opened is closed, after a save if asked
    QList<AssistantItem>    contextItems() const { return m_pluginChoice ? m_pluginChoice->items : QList<AssistantItem>(); }
    AssistantSource*        assistantSource() const { return m_assistantSource.data(); }
    EditorDocument*         assistantTab(const AssistantItem& item) const;
    // a tab of a file that is not there yet, its text one undo step
    bool                    createAssistantText(const QString& path, const DocumentEdit& edit, const QString& step, QString* error);
    bool                    closeEdited(const QString& path, bool save, QString* error);
    // the plugin actions the assistant may run (EDIT-PLUG-72); in batch mode those of all plugins or none
    void                    allowPluginTools(bool on) { m_pluginTools = on; }
    QList<LlmTool>          assistantPluginTools() const;
    bool                    startAssistantPlugin(const QString& tool, const AssistantItem& item, const QJsonObject& values,
                                                 const std::function<void(bool ok, const QString& text)>& done, QString* error);
    // the tool of an allowed plugin and the values of a model, checked; its plugin and action on demand
    bool                    assistantPluginValues(const QString& tool, const QJsonObject& given, PluginValues* values,
                                                  const PluginEntry** plugin, const PluginAction** chosen, QString* error) const;
    // the run of a card (EDIT-LLM-39): asked for in the dialog of the plugin, in batch with these values;
    // false without an error when the user cancelled it
    bool                    runAssistantCard(int message, int call, const PluginValues* batch, QString* error);
    PluginRunner*           assistantCardRun(int run) const { return m_assistantCards.key(run, nullptr); }
    // the outcome for the model; false with the reason of a failure
    bool                    assistantOutcome(PluginRunner* run, QString* text) const;
    void                    stopAssistantPlugins();
    void                    endAssistantPlugin(PluginRunner* run);
    // PLUGINS (docs/PLUGINS.md): start an action on the document, the active one by
    // default; nullptr with the reason when it cannot start; the result is applied
    // to the document the run started from (EDIT-PLUG-21); a diff result refreshes the
    // diff tab given (EDIT-PLUG-58)
    PluginRunner*           runPlugin(const QString& pluginId, const QString& actionId,
                                      const PluginValues& values, QString* error = nullptr,
                                      EditorDocument* doc = nullptr, ComparisonDocument* refresh = nullptr);
    // the batch and test form: run, wait in a local event loop, return the result
    PluginResult            runPluginAndWait(const QString& pluginId, const QString& actionId,
                                             const PluginValues& values,
                                             EditorDocument* doc = nullptr, ComparisonDocument* refresh = nullptr);
    // why the action cannot run on the document now; empty when it can
    QString                 pluginDisabledReason(const PluginEntry& plugin, const PluginAction& action,
                                                 EditorDocument* doc) const;
    // why it cannot run on any document
    bool                    isAssistantTool(const PluginEntry& plugin, const PluginAction& action) const;
    QString                 pluginUnusableReason(const PluginEntry& plugin, const PluginAction& action) const;
    // the values a GUI run starts from: the defaults, the stored persistent and
    // document values; needsDialog follows the click rule (EDIT-PLUG-7)
    PluginValues            pluginValues(const PluginEntry& plugin,
                                         const QList<const PluginParameter*>& parameters,
                                         EditorDocument* doc, bool* needsDialog = nullptr) const;
    void                    storePluginValues(const PluginEntry& plugin,
                                              const QList<const PluginParameter*>& parameters,
                                              EditorDocument* doc, const PluginValues& values);
    // the model profiles a dialog of the plugin offers (EDIT-LLM-21)
    PluginModels            pluginModels(const PluginDescriptor& plugin) const;
    PluginsMenu*            pluginsMenu() const { return pluginMenu; }
    PluginDock*             pluginDock() const { return pluginDockWidget; }
    // Plugins > Session: the session of the active document (EDIT-PLUG-46)
    QMenu*                  pluginSessionMenu() const { return sessionMenu; }
    PluginSession*          currentSession() const;
    // View > Structure tree / Properties / Changes: the toggle actions of the docks (EDIT-UI-6)
    QAction*                actionStructureTree = nullptr;
    QAction*                actionProperties = nullptr;
    QAction*                actionChanges = nullptr;
    // the change list of a diff tab (EDIT-MODE-11/22)
    QDockWidget*            changesDock = nullptr;
    // View > Outline and the outline of a Markdown tab (EDIT-MD-13..16)
    QAction*                actionOutline = nullptr;
    QDockWidget*            outlineDock = nullptr;
    MarkdownOutlineView*    outlineView() const { return m_outlineView; }
    // View > Interface: the events and the methods of a program or an architecture (EDIT-PROJ-16)
    QAction*                actionInterface = nullptr;
    QDockWidget*            interfaceDock = nullptr;
    InterfaceView*          interfaceView() const { return m_interfaceView; }
    // why the last double click of the list did nothing, empty after one that did
    QString                 interfaceMessage() const { return m_interfaceMessage; }
    // the programs the active architecture runs, as edited in their tabs; none for another tab
    QList<ProjectProgram>   runPrograms() const;
    // the last note of a row whose heading or image is gone, empty after a row shown (EDIT-MD-16)
    QString                 outlineMessage() const { return m_outlineMessage; }

signals:
    void                    pluginRunStarted(PluginRunner* run, EditorDocument* doc);
    // emitted after the result is applied; the runner is deleted later
    void                    pluginRunFinished(PluginRunner* run);
    // error: why it stopped or recorded nothing, empty for a good end
    void                    recordingEnded(const QString& error);

protected:
    void                    closeEvent(QCloseEvent* event) override;
    // the window activated: the files of the tabs are checked (EDIT-DOC-13)
    void                    changeEvent(QEvent* event) override;
    void                    showEvent(QShowEvent* event) override;
    bool                    eventFilter(QObject* watched, QEvent* event) override;

private:
    CyberiadaSMModel*       model() const { return current ? current->model() : nullptr; }
    CyberiadaSMEditorScene* scene() const { return current ? current->scene() : nullptr; }
    // Delete has something to act on: the selection of the canvas, else the row of the tree the
    // canvas does not show (EDIT-TOOL-19)
    bool                    canDelete() const;
    // the selected element of the tree that is not drawn, null for none
    Cyberiada::Element*     treeOnlyElement() const;

    void                    initializeTools();
    void                    updateTitle();
    void                    initPaneDocks();
    // the docks the active tab has, as View chose; the others hidden, their entries greyed
    void                    applyDocks();
    // the outline of the active Markdown tab in the tree, read while the dock shows it (EDIT-MD-14)
    void                    bindOutline();
    // the row of the source's cursor current, unless the outline is out of date (EDIT-MD-15)
    void                    followOutlineCursor();
    // a row made current or entered: its place shown after the event (EDIT-MD-15/16)
    void                    showOutlineRow(const QModelIndex& index, bool focus);
    // a note at the pointer over the list, else under its current row
    void                    showNoteAt(QAbstractItemView* view, const QString& text);
    void                    openOutlineDiagram(const QModelIndex& index);
    void                    openOutlineImage(const QModelIndex& index);
    // on load: expand the tree fully and widen the right panel to fit its content
    void                    expandAndWidenTree();
    // the File > Open Recent submenu, rebuilt from the stored recent-files list
    void                    rebuildRecentMenu();
    void                    openRecentFile(const QString& path);
    // a file a link of a text names, at the heading of its #fragment (EDIT-MD-10)
    void                    openLinkedFile(const QString& path, const QString& fragment);

    // the tab text: the title with the mode and the modified markers, the path as
    // the tooltip
    void                    updateTabTitle(EditorDocument* doc);
    // the tab line, the stack and the undo group take a new document
    void                    addTab(EditorDocument* doc);
    // the tab of a file, its editing or its inspection one
    CyberiadaSMEditorDocument* findDocument(const QString& fileName, bool inspection) const;
    // the actions of a text tab and of a diff tab (EDIT-MODE-15)
    void                    updateTextActions();
    void                    updateDiffActions();
    void                    updateDataActions();
    // the switches of the canvas view: off in a text tab (EDIT-MODE-15)
    void                    enableCanvasSwitches(bool on);
    // the inserts of a Markdown tab, the fill of a Markdown or a Plain text tab and their
    // groups on the text toolbar, the fill first (EDIT-MD-1/20)
    void                    updateMarkdownActions();
    void                    showTextTools(bool fill, bool markdown);
    // Fill Paragraph or Unfill Paragraph of the active text (EDIT-MD-20)
    void                    fillText(bool unfill);
    // Indent Region, or Convert Tabs to Spaces, of the active text tab (EDIT-INDENT-6)
    void                    indentText(bool untabify);
    // a text without a file is saved first, its folder holding the inserted files (EDIT-MD-4)
    bool                    ensureTextFile(TextDocument* text, const QString& title);
    // Find, Find Next and Find Previous and the bar follow the active tab (EDIT-FIND-9)
    void                    updateFindActions();
    // Open Terminal needs a tab with a file (EDIT-DOC-12)
    void                    updateTerminalAction();
    // the rendered text of a Markdown tab saved as a PDF (EDIT-MODE-18)
    void                    exportMarkdown(TextDocument* text);
    // the rows of the active diff tab
    void                    fillChangeList();
    // the row of the current change selected in the list (EDIT-MODE-22)
    void                    selectChange(int index);
    // a new comparison tab activated, its list bound to it
    // in a tab of its own
    void                    addComparison(ComparisonDocument* diff);
    void                    openComparison(ComparisonDocument* diff);
    // a side of a diff tab as a buffer; a closed source tab keeps the last one
    bool                    originBuffer(const DiffOrigin& origin, const std::string& last,
                                         std::string* buffer, QString* error) const;
    // the canvas tools and docks go with a text tab and come back with a diagram; the
    // toolbars follow the tab's kind (EDIT-MD-1)
    void                    showDiagramParts(bool on);
    void                    showModeBar(QToolBar* bar, bool on);
    // the options toolbar of the tool in hand, the others hidden
    void                    showToolOptions(bool on);
    // the Document menu: the modes, the flag (EDIT-MODE-3/4)
    void                    initDocumentMenu();
    void                    updateModeActions();
    // a mode or a flag changed: the tab, the title and the actions follow
    void                    documentStateChanged(EditorDocument* doc);
    // Edit > Language and Edit > Markup (EDIT-TEXT-9/12) follow the active document
    void                    initChoiceMenus();
    QList<MetaChoiceMenu::Entry> languageEntries() const;
    // Mode > Plain text, Markdown, Code > and File > New > Text file (EDIT-MODE-3/13)
    void                    rebuildTextModeMenus();
    void                    syncChoiceMenus();
    // the selection links between the tree and the active scene
    void                    bindDocument(CyberiadaSMEditorDocument* doc);
    void                    unbindDocument(CyberiadaSMEditorDocument* doc);
    // the run context of a document (the snapshot, the meta, the selection)
    // a text tab gives its text (EDIT-PLUG-57)
    bool                    pluginContext(EditorDocument* doc, PluginRunContext* context,
                                          QString* error) const;
    // the declared metainformation fills the keys the document lacks (EDIT-PLUG-34)
    QList<PluginMetaNote>   fillPluginMeta(EditorDocument* doc, const PluginAction& action);
    // save, cwd: document need the file to be current (EDIT-PLUG-25)
    bool                    savePluginDocument(EditorDocument* doc, QString* error);
    // the document the result went to: the run's own, the new one or the diff tab
    EditorDocument*         applyPluginResult(PluginRunner* run, EditorDocument* doc);
    // the files of an open result, each as Open opens it; the first one opened (EDIT-PLUG-65)
    EditorDocument*         openPluginDocuments(PluginResult* r);
    // Models... of the dialog: the Preferences, then the profiles read again (EDIT-LLM-21)
    void                    connectModels(PluginParameterDialog* dialog, const QString& pluginId);
    // on the active document, after the dialog of the plugin when it needs one; the values given, those of
    // a model, go over the stored ones and always show it, except with ask false; null without an error: cancelled
    PluginRunner*           startPluginByUser(const QString& pluginId, const QString& actionId, const PluginValues* given,
                                              bool ask, QString* error);
    // the documents of a run (EDIT-PLUG-70): the one of the action, unless others are chosen
    PluginContextChoice     pluginChoice(EditorDocument* doc) const;
    // the box of the plugin dialog
    void                    connectContext(PluginParameterDialog* dialog, PluginContextBox* box);
    // the tab waits for a replace result, or is read by a session (EDIT-PLUG-22/41)
    void                    setPluginLock(EditorDocument* doc, bool on, bool session);
    // the base label of a diff result: the string values, else the action label (EDIT-PLUG-58)
    QString                 pluginBaseLabel(const PluginEntry& plugin, const PluginAction& action,
                                            const PluginValues& values) const;

private slots:
    void                    slotModelReset();
    // restore the saved viewport once the window/splitter reach their final size
    void                    restoreSavedView();
    void                    slotUndoTextChanged(const QString& text);
    void                    slotRedoTextChanged(const QString& text);
    void                    slotCleanChanged(bool clean);
    // Document > Properties...: the Document element in the tree and the properties
    void                    slotDocumentProperties();
    // File > New > FA diagram: an untitled tab that becomes a finite automaton (EDIT-MODE-5)
    void                    slotFileNewFA();
    // File > New > Text file > <mode> (EDIT-MODE-13)
    void                    slotFileNewText(const QString& mode);
    // Document > Compare with...: the base chosen among the tabs, a file, the saved file
    void                    slotCompare();
    void                    slotChangeActivated(QTreeWidgetItem* item);
    void                    slotCompareText(TextDocument* text);
    // Document > Check: the EXT-FA findings of an FA tab in Diagnostics (EDIT-MODE-9)
    void                    slotCheck();
    void                    slotServiceObjectsChanged(bool on);
    void                    slotComponentCommentsChanged(bool on);
    void                    slotLoggingChanged(bool on);
    void                    activateDocument(int index);
    void                    closeTab(int index);
    void                    slotFileClose();
    // the system terminal in the folder of the active tab's file (EDIT-DOC-12)
    void                    slotOpenTerminal();
    void                    slotNextDocument();
    void                    slotPreviousDocument();
    // enable cut/copy/paste/delete only for a fitting selection (and an editable tab)
    void                    updateEditActions();
    void                    slotPluginFinished();
    // the enabled state and the tooltips of the plugin actions (EDIT-PLUG-4)
    void                    updatePluginActions();
    // the Session menu follows the active document's session
    void                    updateSessionActions();
    void                    slotPluginsScanned();
    // the interpreters changed: the plugins are scanned again (EDIT-PLUG-31)
    void                    slotPluginSettingsChanged();
    // the switch of the plugin manager: greyed at once, then the scan rebuilds (EDIT-PLUG-30)
    void                    slotPluginSwitchesChanged();
    // undo and redo wait for a read-only tab and a plugin lock (EDIT-MODE-4, EDIT-PLUG-22)
    void                    updateUndoActions();
    // Edit > Find, Find Next, Find Previous and the bar (EDIT-FIND-1..3)
    void                    slotFind();
    void                    slotGoToLine();
    // View > Close Panel: one level back each time (EDIT-KEYS-13, docs/SHORTCUTS.md)
    void                    slotClosePanel();
    // Edit > Insert Image... (EDIT-MD-2)
    void                    slotInsertImage();
    // Edit > Insert Diagram... (EDIT-MD-5)
    void                    slotInsertDiagram();
    // Edit > Insert Link... (EDIT-MD-9)
    void                    slotInsertLink();
    // Edit > Insert Formula... (EDIT-MD-24)
    void                    slotInsertFormula();
    // Document > Update Diagram Images (EDIT-MD-7)
    void                    slotUpdateDiagramImages();
    void                    slotFindStep(int step);
    void                    slotFindQueryChanged(const FindQuery& query);
    void                    slotFindClosed();

public slots:
    // a click on a plugin action: the dialog when needed, then the run
    void                    slotPluginTriggered(const QString& pluginId, const QString& actionId);
    void                    slotAssistantCard(const QString& action, int message, int call);
    void                    slotPluginSettings(const QString& pluginId);
    void                    slotPluginManager();
    // a finding was clicked: select and centre its element (EDIT-PLUG-15)
    void                    slotDiagnosticActivated(EditorDocument* doc, const QString& elementId);
    void                    slotLineActivated(EditorDocument* doc, int line, int column);
    void                    slotFindingActivated(const QString& file, const QString& elementId, int line, int column);
    // a file of a files result: opened in a tab
    void                    slotFileActivated(const QString& path);

public slots:
	void                    slotFileNew();
	void                    slotFileOpen();
    void                    slotFileSave();
    void                    slotFileSaveAs();
    void                    slotFileExport();
    void                    slotShowTransitionActionTriggered(bool on);
    void                    slotSnapModeTriggered(bool on);
    void                    slotToolSelected(QAction *action);
    void                    slotSceneToolChanged(ToolType tool);
    void                    slotFitContent();
    void                    slotZoomToSM();
    void                    slotZoomScaleChanged(qreal scale);
    void                    slotZoomComboActivated();
    void                    slotPreferences();
    void                    slotModels();
    void                    slotAbout();
    void                    slotGridVisibilityTriggered(bool on);
    void                    slotServiceObjectsTriggered(bool on);
    void                    slotComponentCommentsTriggered(bool on);
    void                    slotLogSessionTriggered(bool on);

    void                    slotNewSM();
    void                    slotNewState();
    void                    slotNewInitial();
    void                    slotNewFinal();
    void                    slotNewTerminate();
    void                    slotNewShallowHistory();
    void                    slotNewDeepHistory();
    void                    slotNewSubmachineState();
    void                    slotNewEntryPoint();
    void                    slotNewExitPoint();
    void                    slotNewComment();
    void                    slotNewFormalComment();
    void                    slotNewChoise();

    void                    slotDeleteElement();
    void                    slotReconstructGeometry();
    void                    slotUpdateGeometry();
    void                    slotCenterElement(Qt::Orientation orientation);
    void                    slotCopy();
    void                    slotCut();
    void                    slotPaste();

private:
    QList<EditorDocument*>  documents;
    // the connections of a tab end with it: a text and its table share their signals
    QHash<EditorDocument*, QObject*> m_tabLinks;
    // one tab of each document: a text and its table are one
    QList<EditorDocument*>  sourceTabs() const;
    // the clean untitled tab the user is in, with no plugin run: it gives way to an opened file
    EditorDocument*         untitledTab() const;
    // a text without a tab yet
    TextDocument*           createTextDocument(const QString& mode);
    void                    deleteDocument(EditorDocument* doc);
    // the table of data (smeditor_window_data.cpp)
    DataPropertiesView*     m_dataProperties = nullptr;
    QAction*                actionOpenAsTable = nullptr;
    QAction*                actionOpenAsText = nullptr;
    void                    initDataTabs();
    void                    updateDataTabActions();
    // a value is being typed in the table or in the Properties: saved with the others
    bool                    isCellOpen() const;
    void                    updateDataProperties();
    void                    showDataError(DataDocument* table);
    // the records (smeditor_window_record.cpp)
    RecordPropertiesView*   m_recordProperties = nullptr;
    Recorder*               m_recorder = nullptr;
    // by the folder of the project
    QHash<QString, RecordRequest> m_lastRecording;
    void                    initRecords();
    RecordDocument*         newRecordDocument();
    // the tab of a record or of the records
    void                    updateRecordActions();
    RecordsDocument*        findRecords(const QString& projectFile) const;
    // the stores of the project read again
    void                    readRecords(RecordsDocument* doc);
    void                    followRecorder(RecordsDocument* doc);
    void                    exportPlot(RecordsDocument* doc);
    // the data description of the project, its file and its stores
    DataModel               projectData(QString* file, RecordList::Stores* stores) const;
    // the files of the project that differ from the commit of the record
    QStringList             recordChanges(const Record& record, const QString& root) const;
    // the bar of the files that changed since the record
    void                    updateRecordChanges(RecordDocument* doc);
    bool                    compareRecordFile(RecordDocument* doc, const QString& file, QString* error);
    // the session action of the platform's plugin that records so
    RecordAction            recordAction(const QString& platform, const QString& kind, EditorDocument* doc) const;
    // the id of the element that runs the program
    QString                 boardOf(const QString& architecture, const QString& program) const;
    bool                    importRecord(const RecordingSetup& setup, const RecordRequest& request,
                                         const RepositoryService* service, QString* error);
    void                    connectRecorder(Recorder* recorder);
    void                    recorderEnded();
    // Commit... of the dialog: the files saved, staged and the commit dialog
    void                    commitRecorded(const QStringList& files);
    void                    slotRecordMeasurements();
    // the place of a finding in the table of the file; false when its text is to show it
    bool                    showInTable(DataDocument* table, int line, int column);
    // the active tab, and its diagram (null for a text tab)
    EditorDocument*         active = nullptr;
    CyberiadaSMEditorDocument* current = nullptr;
    // the toolbars hidden for the tab's kind, not by the user: shown again with their kind
    QSet<QToolBar*>         modeHiddenBars;
    // the Markdown group of the text toolbar, after a separator
    QList<QAction*>         markdownToolActions;
    QList<QAction*>         fillToolActions;
    QTreeWidget*            m_changeList = nullptr;
    MarkdownOutlineView*    m_outlineView = nullptr;
    QString                 m_outlineMessage;
    // a row's place is being shown: the cursor it moves is not followed back
    bool                    m_outlineShowing = false;
    FindBar*                m_findBar = nullptr;
    // the disk check: the bar of the active tab, the watcher of the files of the tabs
    // (none in the batch mode, which checks by its verbs), the changes joined
    DiskBar*                m_diskBar = nullptr;
    QFileSystemWatcher*     m_diskWatcher = nullptr;
    QTimer*                 m_diskTimer = nullptr;
    QSet<QString>           m_diskPending;
    void                    checkDiskTab(EditorDocument* doc, bool follow);
    bool                    reloadTab(EditorDocument* doc, QString* error);
    void                    updateDiskBar();
    void                    updateDiskWatch();
    void                    slotDiskChanged(const QString& path);
    void                    slotDiskPending();
    // the Interface dock (smeditor_window_interface.cpp): its list is made again after an edit, a
    // change of the selection or of the tab, while it is in front
    InterfaceView*          m_interfaceView = nullptr;
    QString                 m_interfaceMessage;
    bool                    m_interfaceShown = false;
    // of the tree and the Interface tabbed, the one in front before a tab switch hid them
    bool                    m_interfaceFront = false;
    bool                    m_interfacePending = false;
    // the row of the selected transition or block is made current
    bool                    m_interfaceFollows = false;
    void                    createInterfaceDock();
    void                    scheduleInterface(bool selection = false);
    void                    updateInterface();
    void                    slotInterfaceRequest(InterfaceView::Request request, const InterfaceRow& row);
    void                    insertInterfaceName(const InterfaceRow& row);
    // the find bar with the names
    void                    showUses(const QStringList& names);
    // in the program of an architecture that uses the name, asked for of several
    void                    showProgramUses(const InterfaceRow& row);
    // kind: AliasDialog::Kind
    bool                    askAlias(int kind, const InterfaceRow& row, const PlatformDescription& platform,
                                     const Cyberiada::ID& machine);
    void                    showInterfaceNote(const QString& text);
    // the first one of the canvas, null for none
    Cyberiada::Element*     selectedElement() const;
    // the Project dock and menu (smeditor_window_project.cpp)
    ProjectService*         m_projectService = nullptr;
    ProjectView*            m_projectView = nullptr;
    QMenu*                  m_projectMenu = nullptr;
    QMenu*                  m_programsMenu = nullptr;
    QAction*                actionOverview = nullptr;
    QAction*                actionProjectArchitecture = nullptr;
    QAction*                actionProjectData = nullptr;
    QAction*                actionCheckProject = nullptr;
    QAction*                actionCreateArchitecture = nullptr;
    QAction*                actionOpenCircuit = nullptr;
    QAction*                actionExpandToShow = nullptr;
    QAction*                actionOpenBlockDiagram = nullptr;
    QAction*                actionSyncSchemes = nullptr;
    QAction*                actionCreateCircuit = nullptr;
    QAction*                actionCreateBlockDiagram = nullptr;
    QAction*                actionUpdateData = nullptr;
    QAction*                actionSyncConfiguration = nullptr;
    QAction*                actionRecords = nullptr;
    QSharedPointer<Calibration> m_calibration;
    QAction*                actionRecordMeasurements = nullptr;
    // the implicit view of a program (smeditor_window_implicit.cpp)
    struct ActiveProgram;
    ImplicitBar*            m_implicitBar = nullptr;
    ActiveProgram           activeProgram() const;
    // the architecture of the project that runs the program; empty for none
    QString                 architectureOf(const QString& program) const;
    bool                    showImplicit(const ActiveProgram& program, QString* error);
    // the link before the entry of the file of the role, after it when told (an entry of a pair)
    bool                    linkArchitecture(const QString& file, const QString& name, const QString& program,
                                             QString* error, ProjectRole role = ProjectRole::program,
                                             bool after = false);
    void                    updateArchitectureActions();
    void                    updateImplicitBar();
    void                    slotProjectArchitecture();
    void                    slotCreateArchitecture();
    void                    createProjectDock();
    void                    initProjectMenu();
    void                    projectChanged();
    bool                    m_projectFitted = false;
    void                    updateProjectMarks();
    void                    updateProjectActions();
    void                    openOverview();
    void                    openFirstEntry(ProjectRole role);
    void                    slotCheckProject();
    // the marks out of sync of the dock (smeditor_window_sync.cpp)
    QTimer*                 m_syncTimer = nullptr;
    void                    scheduleSyncMarks();
    void                    updateSyncMarks();
    void                    slotSyncConfiguration();
    void                    slotUpdateData();
    // an edit: the findings of the last check are of the document before it
    void                    findingsEdited(EditorDocument* doc);
    ProjectFiles            projectFiles() const;
    // the quantities of the project framed in the active Markdown tab (EDIT-DATA-2)
    void                    updateQuantities();
    // the table of the data description at the quantity
    void                    openQuantity(const QString& file, const QString& id);
    // one the description has not leaves the place
    void                    showQuantity(DataDocument* table, const QString& id);
    void                    showFindings(const QList<PluginDiagnostic>& findings, EditorDocument* doc,
                                         const QString& folder);
    void                    slotNewProject();
    void                    slotOpenProject();
    // the Repository dock: the status read at most once a second, only while it is shown
    RepositoryView*         m_repositoryView = nullptr;
    QPointer<RepositoryService> m_repository;
    QTimer*                 m_repositoryTimer = nullptr;
    QElapsedTimer           m_repositoryRead;
    bool                    m_repositoryStale = false;
    void                    createRepositoryDock();
    void                    fitChangeColumn();
    void                    scheduleRepositoryRead();
    void                    repositoryStatusChanged();
    void                    updateRepositoryMarks();
    void                    updateRepositoryTitle();
    void                    openRepositoryFile(const QString& path);
    // the Assistant dock (EDIT-LLM-4, docs/ASSISTANT.md); its dialog starts when it is first shown
    QScopedPointer<AssistantSource> m_assistantSource;
    // the documents chosen for the next runs, null for the one of the action
    QScopedPointer<PluginContextChoice> m_pluginChoice;
    // the runs of the assistant and what is told their end
    QMap<PluginRunner*, std::function<void(bool ok, const QString& text)>> m_assistantRuns;
    // the runs of the cards, by the numbers of the loop (EDIT-LLM-38)
    QMap<PluginRunner*, int> m_assistantCards;
    bool                    m_pluginTools = false;
    bool                    m_toolRun = false;       // while one is started
    AssistantLoop*          m_assistant = nullptr;
    AssistantView*          m_assistantView = nullptr;
    QMenu*                  m_newDialogMenu = nullptr;
    bool                    m_assistantStarted = false;
    // as it was written last
    QJsonObject             m_assistantKept;
    bool                    m_assistantSized = false;
    void                    createAssistantDock();
    void                    initAssistantMenu();
    void                    newAssistantDialog(const QList<AssistantItem>& items);
    // what is given to the model of a tab, of the selection in it; false with the reason
    bool                    assistantItem(EditorDocument* doc, AssistantItem* item, QString* error) const;
    bool                    assistantSelection(QList<AssistantItem>* items, QString* error) const;
    bool                    assistantFiles(const QStringList& files, QList<AssistantItem>* items, QString* error) const;
    QStringList             chooseAssistantFiles();
    // a tab without a file is gone with its close
    void                    dropAssistantTab(EditorDocument* doc);
    // the edited tab of the item before the inspected one, nullptr without one
    // the folder of CYBERIADA.md the dialog may be extended to, empty for none
    QString                 assistantProject() const;
    QList<AssistantItem>    projectItems(const QString& folder) const;
    void                    sendToAssistant(const QString& message, bool again);
    bool                    confirmAssistant();
    void                    showAssistantRequest();
    // the HTTP requests of an answer, 0: of the dialog (EDIT-LLM-26)
    void                    showServerLog(int log);
    void                    showAssistantText(const QString& title, const QString& text);
    void                    showAssistantHistory();
    void                    keepAssistantDialog();
    void                    explainFinding();
    // the History dock: the query, its rows read only while it is shown
    HistoryView*            m_historyView = nullptr;
    QString                 m_historyPath;
    bool                    m_historyRepository = false;
    QMenu*                  m_gitMenu = nullptr;
    QMenu*                  m_branchMenu = nullptr;
    void                    fillBranchMenu();
    // the save question of a switch: false when the user cancelled or a save failed
    bool                    askSaveForSwitch(RepositoryService* service, const QString& branch);
    QStringList             unsavedTabs(RepositoryService* service) const;
    bool                    saveRepositoryTabs(RepositoryService* service, QString* error);
    // the save question of a command that rewrites the files of the work tree
    bool                    askSaveTabs(RepositoryService* service, const QString& title,
                                        const QString& question, const QString& button);
    void                    switchBranch(const QString& branch);
    void                    newBranch();
    void                    deleteBranch();
    // the command in the background (EDIT-GIT-24): its work tree, its line in the dock
    QPointer<RepositoryService> m_gitRunning;
    QString                 m_gitBefore;
    QMetaObject::Connection m_gitProgress;
    QMetaObject::Connection m_gitFinished;
    // false with the reason while a command runs in the background
    bool                    gitIdle(QString* error) const;
    bool                    runRemote(RepositoryService* service, const QStringList& args, QString* error);
    void                    remoteFinished(const QStringList& args, const GitResult& result);
    // the end of a merge of Merge and Pull (EDIT-GIT-29), HEAD before it: a conflicted diagram
    // gets ours, the staged diagrams are read; the words for the user, failed when git refused
    QString                 mergeEnded(RepositoryService* service, const QString& before,
                                       const GitResult& result, bool* failed);
    void                    fetchRemotes();
    void                    pullUpstream();
    void                    pushBranch();
    // the merge in the GUI: the dialog, the button of the dock, the conflict entries
    QPointer<MergeDialog>   m_mergeDialog;
    QAction*                m_dockMerge = nullptr;
    void                    mergeBranch();
    void                    abortMerge();
    void                    takeFiles(const QStringList& paths, bool theirs);
    bool                    gitMergeIn(RepositoryService* service, const QString& revision, QString* error,
                                       QString* summary);
    ComparisonDocument*     compareSides(RepositoryService* service, const QString& path, const QString& base,
                                         const QString& target, QString* error);
    // a side of a compare as DiffOrigin takes it: its revision and its label; other is the
    // revision of the other side, for merge-base
    bool                    gitSide(RepositoryService* service, const QString& path, const QString& side,
                                    const QString& other, QString* revision, QString* label, QString* error) const;
    // a diff tab of the file's tab, opened first, against the base; a diff tab of two sides
    ComparisonDocument*     compareWithTab(const QString& file, const DiffOrigin& base, QString* error);
    ComparisonDocument*     compareOrigins(const DiffOrigin& base, const DiffOrigin& target, QString* error);
    // the dock toolbar acts on the selected rows, the menu on the active tab's file
    QAction*                m_dockStage = nullptr;
    QAction*                m_dockUnstage = nullptr;
    QAction*                m_dockRename = nullptr;
    QAction*                m_dockDelete = nullptr;
    void                    initGitMenu();
    void                    updateGitActions();
    void                    updateHistory(bool more = false);
    void                    showRepositoryMenu(const QPoint& pos);
    RepositoryService*      gitService(QString* error);
    void                    slotGitCommand(const QStringList& args, const GitResult& result);
    void                    afterGitCommand(RepositoryService* service);
    void                    gitOutput(const QString& text, bool isError);
    // the GUI forms of the commands: the files of the menu or the dock, the questions asked
    void                    stageFiles(const QStringList& paths);
    void                    unstageFiles(const QStringList& paths);
    void                    discardFiles(const QStringList& paths);
    void                    renameFile(const QString& path);
    void                    deleteFiles(const QStringList& paths);
    void                    compareFile(const QString& path, const QString& revision);
    void                    compareFileWithRevision(const QString& path);
    void                    commitIndex();
    void                    reportGitFailure(const QString& title, const QString& error);
    ShortcutMap*            m_shortcuts = nullptr;
    void                    initShortcuts();
    void                    commitPendingEdit();
    // the keyboard to the page of the active tab
    void                    focusPage();
    void                    registerKeys(QAction* action, const QString& path);
    void                    registerMenuKeys(QMenu* menu, const QStringList& titles);
    // the running plugins and the documents they started from
    QMap<PluginRunner*, QPointer<EditorDocument> > pluginRuns;
    // the diff tabs a run refreshes (EDIT-MODE-12)
    QMap<PluginRunner*, QPointer<ComparisonDocument> > diffRefreshes;
    QUndoGroup*             undoGroup = nullptr;
    // the tab line over the central area, shown from the second document on
    QTabBar*                documentTabs = nullptr;
    QActionGroup *toolGroup;
    QActionGroup* modeGroup = nullptr;
    QList<QAction*> textModeActions;
    QMenu* menuNewText = nullptr;
    ToolType currentTool = ToolType::Select;

    QMenu* recentMenu = nullptr;

    MetaChoiceMenu* languageChoice = nullptr;
    PluginsMenu* pluginMenu = nullptr;
    PluginDock* pluginDockWidget = nullptr;
    QMenu* sessionMenu = nullptr;
    QAction* actionSessionStep = nullptr;
    QAction* actionSessionRun = nullptr;
    QAction* actionSessionPause = nullptr;
    QAction* actionSessionRestart = nullptr;
    QAction* actionSessionStop = nullptr;
    QAction* actionSessionPost = nullptr;
    QAction* actionSessionLoad = nullptr;
    QAction* actionSessionEdit = nullptr;
    QAction* actionSessionSave = nullptr;
    void initSessionMenu();
    // a session's marks, findings and menu follow it (EDIT-PLUG-40/46/49)
    void connectSession(PluginRunner* run, EditorDocument* doc);
    // the session tab of the active document's session, else nullptr
    PluginSessionTab* currentSessionTab() const;
    MetaChoiceMenu* markupChoice = nullptr;

    // a detached deep clone of the last copied/cut element (nullptr when empty),
    // and the id of its original parent collection (the paste target level)
    Cyberiada::Element* clipboardElement = nullptr;
public:
    // the batch paste verb guards on this
    bool hasClipboard() const { return clipboardElement != nullptr; }
private:
    Cyberiada::ID clipboardParentId;

    QMap<ToolType, QAction*> toolActMap;
    // the tooltips of the tools, back once a mode offers them again
    QMap<QAction*, QString> toolTips;
    // the contextual tool-options toolbars, shown only while their tool is active
    QMap<ToolType, QToolBar*> toolOptionBars;
    QToolBar* zoomOptionsToolBar = nullptr;
    QComboBox* zoomCombo = nullptr;

    // the tools of an architecture (smeditor_window_arch.cpp, EDIT-ARCH-3): instead of the
    // HSM ones in the mode arch
    void initArchTools();
    // the element tools follow the library on the search path of the active tab
    void rebuildArchElementTools();
    void updateArchTools(const QString& mode, bool readOnly);
    // the element type of an element tool, empty for another action
    QString archElementTypeOf(QAction* action) const { return archElementActions.value(action); }
    void slotArchRename(const QString& id);
    // a gray part of a board: a component, else a port on the pin, else a timer (EDIT-ARCH-32..34)
    void slotArchNewPart(const QString& board, const QString& component, const QString& pin);
    void archNewPort(const QString& board, const QString& pin);
    void slotNewArchitecture();
    // the element tools of the active architecture: the board and the driven types of its
    // platform, the types it has, all of them without a described platform (EDIT-ARCH-3)
    void showArchElementTools(bool arch);
    // the System tool: the file of the system, then its block at the point (EDIT-ARCH-19)
    void slotArchSystem(const QString& type, const QPointF& point, double grid);
    // the selected wires of stored bends (EDIT-ARCH-29)
    QStringList bentWires() const;
    void slotRouteAgain();
    void slotArchEditRefused(const QString& reason);
    // Document > Open the Circuit and Open the Block Diagram, greyed without the other file
    void updateSchemeActions();
    void slotSyncSchemes();
    void slotCreateScheme(ArchScheme scheme);
    // a line of a block diagram: the circuit with the parts the net of the ports passes selected,
    // with its wires when there are none
    void slotArchCircuit(const QString& element, const QStringList& ports, const QPointF& at);
    // the diagrams around a saved system: its ports by their new names there too, asked first;
    // the batch mode does it and says so (EDIT-ARCH-26)
    void renameOuterPorts(const QString& file, const QHash<QString, QString>& names);
    QAction* actionArchWire = nullptr;
    QAction* actionArchJunction = nullptr;
    QAction* actionArchLevel = nullptr;
    QAction* actionArchMore = nullptr;
    QAction* actionNewArchitecture = nullptr;
    QMenu* archMoreMenu = nullptr;
    QLineEdit* archMoreSearch = nullptr;
    QList<QAction*> archSeparators;
    QMap<QAction*, QString> archElementActions;
    QStringList archElementIds;
};

#endif
