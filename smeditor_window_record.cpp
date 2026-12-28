/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The main window: the records of the project and their recording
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
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMessageBox>
#include <QTableView>

#include "smeditor_window.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_document.h"
#include "data_document.h"
#include "data_properties_view.h"
#include "data_stores_model.h"
#include "dialogs/file_dialog.h"
#include "dialogs/record_dialog.h"
#include "implicit_architecture.h"
#include "plugin_registry.h"
#include "plugin_runner.h"
#include "project_files.h"
#include "project_root.h"
#include "record_document.h"
#include "record_plot.h"
#include "record_properties_view.h"
#include "record_request.h"
#include "record_store.h"
#include "recorder.h"
#include "records_document.h"
#include "repository_service.h"
#include "settings_manager.h"

void CyberiadaSMEditorWindow::initRecords()
{
    m_recordProperties = new RecordPropertiesView(this);
    m_recordProperties->setObjectName("recordProperties");
    m_recordProperties->hide();
    propertiesDockLayout->addWidget(m_recordProperties);
}

RecordDocument* CyberiadaSMEditorWindow::currentRecord() const
{
    return qobject_cast<RecordDocument*>(active);
}

RecordDocument* CyberiadaSMEditorWindow::newRecordDocument()
{
    RecordDocument* doc = new RecordDocument(this);
    connect(doc, &RecordDocument::countChanged, this, [this, doc]() {
        updateTabTitle(doc);
        if (doc == active) updateTitle();
    });
    connect(doc, &RecordDocument::headerChanged, this, [this, doc]() {
        if (doc == active) m_recordProperties->setRecord(&doc->record());
    });
    connect(doc, &RecordDocument::selectionChanged, this, [this, doc]() { if (doc == active) updateRecordActions(); });
    connect(doc, &RecordDocument::stopRequested, this, &CyberiadaSMEditorWindow::stopRecording);
    // after the click: the diff tab takes the place of the bar
    connect(doc, &RecordDocument::compareRequested, this, [this, doc](const QString& file) {
        QString error;
        if (documents.contains(doc) && !compareRecordFile(doc, file, &error)) {
            QMessageBox::warning(this, tr("Compare"), error);
        }
    }, Qt::QueuedConnection);
    return doc;
}

bool CyberiadaSMEditorWindow::openRecord(const QString& path, QString* error)
{
    const QString file = QFileInfo(path).absoluteFilePath();
    for (EditorDocument* doc : documents) {
        if (!qobject_cast<RecordDocument*>(doc) || doc->filePath() != file) continue;
        setCurrentDocument(doc);
        return true;
    }
    RecordDocument* doc = newRecordDocument();
    if (!doc->load(file, error)) {
        delete doc;
        return false;
    }
    EditorDocument* untitled = untitledTab();
    addTab(doc);
    setCurrentDocument(doc);
    if (untitled) closeDocument(untitled, true);
    SettingsManager::instance().addRecentFile(file);
    return true;
}

// the files of the project the record names
static QStringList recordedFiles(const Record& record)
{
    QStringList files;
    for (const char* key : { RECORD_DATA, RECORD_PROGRAM, RECORD_ARCHITECTURE }) {
        if (!record.value(key).isEmpty()) files << record.value(key);
    }
    return files;
}

QStringList CyberiadaSMEditorWindow::recordChanges(const Record& record, const QString& root) const
{
    QStringList changed;
    const QString commit = record.value(RECORD_PROJECT);
    RepositoryService* service = root.isEmpty() ? nullptr : RepositoryService::forRoot(RepositoryService::rootOf(root));
    if (service && !commit.isEmpty()) {
        const QDir top(service->root());
        QHash<QString, QString> names;
        for (const QString& file : recordedFiles(record)) {
            names.insert(top.relativeFilePath(QDir(root).absoluteFilePath(file)), file);
        }
        QStringList paths;
        QString error;
        // a commit of another clone tells nothing
        if (service->changedSince(commit, names.keys(), &paths, &error)) {
            for (const QString& file : recordedFiles(record)) {
                if (paths.contains(names.key(file)) && QFileInfo(QDir(root).filePath(file)).isFile()) changed << file;
            }
        }
    }
    return changed;
}

void CyberiadaSMEditorWindow::updateRecordChanges(RecordDocument* doc)
{
    doc->setChanges(recordChanges(doc->record(), projectRoot(doc->filePath())));
}

bool CyberiadaSMEditorWindow::compareRecordFile(RecordDocument* doc, const QString& file, QString* error)
{
    const QString root = projectRoot(doc->filePath());
    RepositoryService* service = gitService(error);
    if (!service) return false;
    return gitCompare(QDir(service->root()).relativeFilePath(QDir(root).absoluteFilePath(file)),
                      doc->record().value(RECORD_PROJECT), error);
}

void CyberiadaSMEditorWindow::updateRecordActions()
{
    const QList<QAction*> off = QList<QAction*>()
        << actionCut << actionPaste << actionDeleteElement << actionCenterHorizontally << actionCenterVertically
        << actionReconstructGeometry << actionUpdateGeometry << actionDocumentProperties << actionCheck << actionExport
        << actionSave << actionSaveAs << actionCompare << actionGeometry << actionRefresh << actionNextChange
        << actionPreviousChange << actionIgnoreWhitespace;
    for (QAction* action : off) action->setEnabled(false);
    actionGeometry->setChecked(false);
    actionIgnoreWhitespace->setChecked(false);
    for (QAction* tool : toolActMap) tool->setEnabled(false);
    updateArchTools(QString(), true);
    enableCanvasSwitches(false);
    const RecordDocument* record = currentRecord();
    actionCopy->setEnabled(record && !record->copyText().isEmpty());
    // the plot is the picture of a Records tab
    const RecordsDocument* records = currentRecords();
    actionExport->setEnabled(records && RecordPlot::isAvailable() && !records->plot().isEmpty());
    updateModeActions();
    updateUndoActions();
    updatePluginActions();
}

RecordAction CyberiadaSMEditorWindow::recordAction(const QString& platform, const QString& kind, EditorDocument* doc) const
{
    RecordAction found;
    if (platform.isEmpty()) {
        found.reason = tr("the program names no platform");
        return found;
    }
    found.reason = tr("no plugin brings the platform %1").arg(platform);
    for (const PluginEntry& entry : PluginRegistry::instance().entries()) {
        if (entry.status == PluginEntry::statusShadowed || !PluginRegistry::bringsPlatform(entry, platform)) continue;
        for (const PluginAction& action : entry.descriptor.actions) {
            if (action.record != kind) continue;
            found.plugin = entry.descriptor.id;
            found.action = action.id;
            found.parameters = entry.descriptor.actionParameters(action);
            found.values = pluginValues(entry, found.parameters, doc);
            found.reason = doc ? pluginDisabledReason(entry, action, doc) : pluginUnusableReason(entry, action);
            return found;
        }
        found.reason = kind == RECORD_DEVICE ? tr("the plugin %1 records no device").arg(entry.descriptor.name)
                                             : tr("the plugin %1 has no simulator").arg(entry.descriptor.name);
    }
    return found;
}

static QString platformOf(const QString& program, const CyberiadaSMEditorDocument* tab)
{
    QSharedPointer<Cyberiada::LocalDocument> read;
    if (!tab) read = ProjectFiles::readDocument(program);
    const Cyberiada::Document* document = tab ? tab->model()->rootDocument() : read.data();
    return document ? QString::fromStdString(document->meta().get_string(METAINFORMATION_KEY_PLATFORM)) : QString();
}

DataModel CyberiadaSMEditorWindow::projectData(QString* file, RecordList::Stores* stores) const
{
    DataModel data;
    for (const ProjectEntry& e : project().entries(ProjectRole::data)) {
        if (e.missing || e.file.isEmpty()) continue;
        *file = e.file;
        data = DataModel::parse(projectFiles().text(e.file));
        break;
    }
    const QString folder = file->isEmpty() ? project().folder() : QFileInfo(*file).absolutePath();
    for (const DataStore& store : data.storesInUse()) {
        const QSharedPointer<RecordStore> made = RecordStore::make(store, folder);
        if (made) *stores << made;
    }
    return data;
}

RecordOptions CyberiadaSMEditorWindow::recordOptions(const QString& program)
{
    RecordOptions options;
    const QDir folder(project().folder());
    options.architecture = architectureOf(program);
    RecordList::Stores stores;
    projectData(&options.data, &stores);
    for (const QSharedPointer<RecordStore>& store : stores) {
        options.stores << store->name();
        options.storeTitles << store->title();
    }
    CyberiadaSMEditorDocument* tab = findDocument(program, false);
    const QString platform = platformOf(program, tab);
    options.device = recordAction(platform, RECORD_DEVICE, tab);
    options.simulator = recordAction(platform, RECORD_SIMULATOR, tab);

    const QStringList recorded = QStringList() << program << options.architecture << options.data;
    const QString root = RepositoryService::rootOf(folder.path());
    RepositoryService* service = root.isEmpty() ? nullptr : RepositoryService::forRoot(root);
    if (!service) {
        const QString reason = GitProcess::unavailableReason();
        options.problems << (reason.isEmpty() ? tr("the project is not in a git repository") : reason);
        return options;
    }
    service->refresh(true);
    options.commit = service->snapshot().oid;
    const QDir top(service->root());
    for (const QString& file : recorded) {
        if (file.isEmpty()) continue;
        const QString path = top.relativeFilePath(file), label = folder.relativeFilePath(file);
        EditorDocument* open = findDocument(file, false);
        if (!open) open = findTextTab(file);
        const StatusEntry* e = service->snapshot().entry(path);
        QString state;
        if (open && open->hasEdits()) state = tr("%1 is not saved").arg(label);
        else if (!e || e->untracked() || e->ignored() || e->index == QLatin1Char('A')) state = tr("%1 was never committed").arg(label);
        else if (!e->unchanged()) state = tr("%1 changed since the last commit").arg(label);
        if (state.isEmpty()) continue;
        options.problems << state;
        options.files << path;
    }
    options.builds = service->log(top.relativeFilePath(program), RECORD_BUILDS, 0, nullptr);
    return options;
}

void CyberiadaSMEditorWindow::commitRecorded(const QStringList& files)
{
    RepositoryService* service = RepositoryService::forRoot(RepositoryService::rootOf(project().folder()));
    if (!service) return;
    QString error;
    for (const QString& path : files) {
        const QString file = QDir(service->root()).filePath(path);
        EditorDocument* open = findDocument(file, false);
        if (!open) open = findTextTab(file);
        if (open && open->hasEdits() && !savePluginDocument(open, &error)) {
            QMessageBox::warning(this, tr("Commit"), error);
            return;
        }
    }
    stageFiles(files);
    commitIndex();
}

bool CyberiadaSMEditorWindow::startRecording(const RecordRequest& request, QString* error)
{
    if (m_recorder) {
        *error = tr("another recording goes on");
        return false;
    }
    if (!project().isValid()) {
        *error = tr("a recording needs a project");
        return false;
    }
    RecordOptions options = recordOptions(request.program);
    if (!options.problems.isEmpty()) {
        *error = options.problems.join('\n');
        return false;
    }
    const QDir folder(project().folder());
    RecordingSetup setup;
    setup.program = folder.relativeFilePath(request.program);
    if (!options.architecture.isEmpty()) setup.architecture = folder.relativeFilePath(options.architecture);
    QString data;
    RecordList::Stores stores;
    setup.model = projectData(&data, &stores);
    if (!data.isEmpty()) setup.data = folder.relativeFilePath(data);
    setup.project = options.commit;
    setup.note = request.note;
    for (const QSharedPointer<RecordStore>& store : stores) {
        if (!setup.store && (request.store.isEmpty() || request.store == store->name())) setup.store = store;
    }
    if (!setup.store) {
        *error = request.store.isEmpty() ? tr("the project has no store this editor can write")
                                         : tr("the project has no store %1 this editor can write").arg(request.store);
        return false;
    }
    RepositoryService* service = RepositoryService::forRoot(RepositoryService::rootOf(folder.path()));
    const QDir top(service->root());
    setup.fileAt = [service, top, folder](const QString& file, const QString& commit, QByteArray* bytes) {
        QString reason;
        return service->base(top.relativeFilePath(folder.absoluteFilePath(file)), commit, bytes, &reason) && !bytes->isEmpty();
    };
    const QString label = folder.relativeFilePath(request.file);
    const QString source = label.startsWith("..") ? QFileInfo(request.file).fileName() : label;
    if (request.source == RecordRequest::sourceImport) {
        setup.source = QString("import ") + source;
        return importRecord(setup, request, service, error);
    }

    const bool device = request.source == RecordRequest::sourceDevice;
    if (!device && !QFileInfo(request.file).isFile()) {
        *error = tr("no such file %1").arg(QDir::toNativeSeparators(request.file));
        return false;
    }
    // its tab is the one of the session
    if (!openFile(request.program, error) || !current) return false;
    const RecordAction action = recordAction(platformOf(request.program, current), device ? RECORD_DEVICE : RECORD_SIMULATOR, current);
    if (!action.reason.isEmpty()) {
        *error = action.reason;
        return false;
    }
    PluginValues values = action.values;
    for (auto i = request.values.constBegin(); i != request.values.constEnd(); ++i) values.insert(i.key(), i.value());
    const PluginEntry* entry = PluginRegistry::instance().find(action.plugin);
    storePluginValues(*entry, action.parameters, current, values);
    const QString board = options.architecture.isEmpty() ? QString() : boardOf(options.architecture, request.program);
    setup.source = device ? "device " + (board.isEmpty() ? platformOf(request.program, current) : board)
                          : "simulator " + source;
    PluginRunner* run = runPlugin(action.plugin, action.action, values, error, current);
    if (!run) return false;
    connectRecorder(new Recorder(setup, this));
    m_recorder->follow(run, device ? QString() : request.file);
    return true;
}

QString CyberiadaSMEditorWindow::boardOf(const QString& architecture, const QString& program) const
{
    const CyberiadaSMEditorDocument* tab = findDocument(architecture, false);
    QSharedPointer<Cyberiada::LocalDocument> read;
    if (!tab) read = ProjectFiles::readDocument(architecture);
    const Cyberiada::Document* document = tab ? tab->model()->rootDocument() : read.data();
    return document ? ImplicitArchitecture::runner(document, architecture, program) : QString();
}

bool CyberiadaSMEditorWindow::importRecord(const RecordingSetup& setup, const RecordRequest& request,
                                           const RepositoryService* service, QString* error)
{
    QFile file(request.file);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = tr("cannot read %1: %2").arg(QDir::toNativeSeparators(request.file), file.errorString());
        return false;
    }
    const QString text = QString::fromUtf8(file.readAll());
    if (Record::isFormat(text)) {
        *error = tr("%1 is a record already").arg(QDir::toNativeSeparators(request.file));
        return false;
    }
    // told by the file itself, unless the user knows better
    RecordBuild build = Recorder::buildOf(text);
    if (!request.build.isEmpty() && request.build != RECORD_UNKNOWN) {
        build.revision = service->commitOf(request.build);
        build.changed = false;
        if (build.revision.isEmpty()) {
            *error = tr("git knows no revision %1").arg(request.build);
            return false;
        }
    } else if (!request.build.isEmpty()) {
        build.revision = RECORD_UNKNOWN;
    }
    if (build.program.isEmpty() && build.isCommit()) build.program = setup.program;
    connectRecorder(new Recorder(setup, this));
    m_recorder->import(text, build, QFileInfo(file).lastModified());
    return true;
}

void CyberiadaSMEditorWindow::connectRecorder(Recorder* recorder)
{
    m_recorder = recorder;
    connect(recorder, &Recorder::begun, this, [this, recorder]() {
        EditorDocument* untitled = untitledTab();
        if (RecordsDocument* records = findRecords(project().file())) followRecorder(records);
        RecordDocument* doc = newRecordDocument();
        doc->begin(recorder->file());
        connect(recorder, &Recorder::entryAdded, doc, &RecordDocument::append);
        connect(recorder, &Recorder::ended, doc, [this, doc]() {
            doc->end();
            updateDiskWatch();
            updateRecordChanges(doc);
        });
        addTab(doc);
        setCurrentDocument(doc);
        if (untitled) closeDocument(untitled, true);
    });
    connect(recorder, &Recorder::ended, this, &CyberiadaSMEditorWindow::recorderEnded);
    updateProjectActions();
}

RecordsDocument* CyberiadaSMEditorWindow::currentRecords() const
{
    return qobject_cast<RecordsDocument*>(active);
}

RecordsDocument* CyberiadaSMEditorWindow::findRecords(const QString& projectFile) const
{
    for (EditorDocument* doc : documents) {
        RecordsDocument* records = qobject_cast<RecordsDocument*>(doc);
        if (records && records->baseFile() == projectFile) return records;
    }
    return nullptr;
}

bool CyberiadaSMEditorWindow::openRecords(QString* error)
{
    if (!project().isValid()) {
        *error = tr("the records are of a project");
        return false;
    }
    if (RecordsDocument* open = findRecords(project().file())) {
        setCurrentDocument(open);
        return true;
    }
    EditorDocument* untitled = untitledTab();
    RecordsDocument* doc = new RecordsDocument(project().file(), this);
    readRecords(doc);
    if (m_recorder && m_recorder->hasBegun()) followRecorder(doc);
    connect(doc, &RecordsDocument::currentChanged, this, [this, doc]() { if (doc == active) updateDataProperties(); });
    connect(doc, &RecordsDocument::plotChanged, this, [this, doc]() { if (doc == active) updateRecordActions(); });
    // the table takes the place of the list
    connect(doc, &RecordsDocument::calibrateRequested, this,
            [this](const QString& record) { calibrate(QString(), record); }, Qt::QueuedConnection);
    // after the click: the tab of the record takes the place of the list
    connect(doc, &RecordsDocument::openRequested, this, [this](const QString& file) {
        QString error;
        if (!openRecord(file, &error)) QMessageBox::warning(this, tr("Records"), error);
    }, Qt::QueuedConnection);
    addTab(doc);
    setCurrentDocument(doc);
    if (untitled) closeDocument(untitled, true);
    return true;
}

void CyberiadaSMEditorWindow::readRecords(RecordsDocument* doc)
{
    QString file;
    RecordList::Stores stores;
    const DataModel data = projectData(&file, &stores);
    // the records of one commit are asked for once
    QHash<QString, QStringList> known;
    const QString root = project().folder();
    doc->read(project().title(), data, stores, [this, &known, root](const Record& record) {
        const QString key = (QStringList() << record.value(RECORD_PROJECT) << recordedFiles(record)).join('\n');
        QHash<QString, QStringList>::const_iterator found = known.constFind(key);
        if (found == known.constEnd()) found = known.insert(key, recordChanges(record, root));
        return found.value();
    });
}

void CyberiadaSMEditorWindow::followRecorder(RecordsDocument* doc)
{
    doc->begin(m_recorder->setup().store->name(), m_recorder->id(), m_recorder->file(), m_recorder->record());
    connect(m_recorder, &Recorder::entryAdded, doc, &RecordsDocument::append);
    connect(m_recorder, &Recorder::ended, doc, &RecordsDocument::end);
}

void CyberiadaSMEditorWindow::exportPlot(RecordsDocument* doc)
{
    // format names only, never translated, as in the image export
    CyberiadaFileDialog dlg(this, tr("Export the plot"), QString("SVG (*.svg);;PNG (*.png)"));
    dlg.setFileMode(QFileDialog::AnyFile);
    dlg.setAcceptMode(QFileDialog::AcceptSave);
    dlg.setLabelText(QFileDialog::Accept, tr("Export"));
    dlg.setDefaultSuffix("svg");
    connect(&dlg, &QFileDialog::filterSelected, &dlg, [&dlg](const QString& filter) {
        dlg.setDefaultSuffix(filter.startsWith("PNG") ? "png" : "svg");
    });
    if (dlg.exec() != QDialog::Accepted) return;
    const QString file = dlg.selectedFile();
    QString error;
    if (!file.isEmpty() && !doc->plotView()->save(file, SettingsManager::instance().getExportDpi(), &error)) {
        QMessageBox::critical(this, tr("Error"), error);
    }
}

void CyberiadaSMEditorWindow::recorderEnded()
{
    Recorder* recorder = m_recorder;
    const QString error = recorder->error();
    m_recorder = nullptr;
    recorder->deleteLater();
    updateProjectActions();
    scheduleRepositoryRead();
    // the ids the cells of the sources complete
    for (EditorDocument* doc : documents) {
        if (DataDocument* table = qobject_cast<DataDocument*>(doc)) table->projectChanged();
    }
    if (m_dataProperties->stores()) m_dataProperties->stores()->readRecords();
    emit recordingEnded(error);
    if (error.isEmpty() || qApp->property("batchMode").toBool()) return;
    // not inside the signal of the session
    QMetaObject::invokeMethod(this, [this, error]() { QMessageBox::warning(this, tr("Record Measurements"), error); },
                              Qt::QueuedConnection);
}

void CyberiadaSMEditorWindow::stopRecording()
{
    if (m_recorder) m_recorder->stop();
}

void CyberiadaSMEditorWindow::slotRecordMeasurements()
{
    commitPendingEdit();
    if (!project().isValid() || m_recorder) return;
    const QString folder = project().folder();
    ProjectFiles files = projectFiles();
    files.read(project());
    QList<QPair<QString, QString>> programs;
    for (const ProjectProgram& p : files.programs()) programs << qMakePair(p.file, p.label);
    if (programs.isEmpty()) {
        QMessageBox::information(this, tr("Record Measurements"), tr("The project has no program."));
        return;
    }
    RecordRequest first = m_lastRecording.value(folder);
    // the program the user looks at
    if (current && current->hasFile() && files.program(ProjectFiles::clean(current->filePath()))) {
        first.program = ProjectFiles::clean(current->filePath());
    }
    RecordDialog dialog(programs, folder, [this](const QString& program) { return recordOptions(program); }, first, this);
    connect(&dialog, &RecordDialog::commitRequested, this, &CyberiadaSMEditorWindow::commitRecorded);
    if (dialog.exec() != QDialog::Accepted) return;
    const RecordRequest request = dialog.request();
    m_lastRecording.insert(folder, request);
    QString error;
    // the reason of a recording that ended is told as it ends
    if (!startRecording(request, &error) && !error.isEmpty()) QMessageBox::warning(this, tr("Record Measurements"), error);
}
