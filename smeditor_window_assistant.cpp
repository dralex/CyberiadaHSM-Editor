/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Assistant dock and menu of the window (docs/ASSISTANT.md)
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
#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QToolButton>
#include <QUndoGroup>
#include <QUrl>

#include "smeditor_window.h"
#include "assistant_view.h"
#include "code_editor.h"
#include "code_highlighter.h"
#include "comparison_document.h"
#include "cyberiadasm_editor_scene.h"
#include "dialogs/assistant_answer_dialog.h"
#include "dialogs/assistant_history_dialog.h"
#include "diff_document.h"
#include "document_mode.h"
#include "execution_context.h"
#include "gesture_log.h"
#include "llm_usage.h"
#include "plugin_dock.h"
#include "plugin_registry.h"
#include "plugin_session.h"
#include "plugins_menu.h"
#include "program_interface.h"
#include "project_checks.h"
#include "project_files.h"
#include "project_model.h"
#include "project_root.h"
#include "settings_manager.h"
#include "text_diff_document.h"
#include "text_document.h"

#define DIALOGS_FOLDER    "assistant"
#define ALLOWED_KEY       "assistant/allowed"
// the longest name the servers take, the text of an answer in characters
#define TOOL_NAME_LENGTH  64
#define TOOL_TEXT_LIMIT   20000
#define HANDED_OVER_NOTE  " A call makes a card: the user starts the run, its outcome comes with a later message."
#define ALLOWED_SEPARATOR "\t"

namespace {

class WindowSource: public AssistantSource {
public:
    explicit WindowSource(CyberiadaSMEditorWindow* window): m_window(window) {}
    bool read(AssistantItem* item, AssistantContent* content, QString* error) override
    {
        return m_window->readAssistantItem(item, content, error);
    }
    bool document(const AssistantItem& item, AssistantDocument* document, QString* error) override
    {
        return m_window->assistantDocument(item, document, error);
    }
    bool open(const AssistantItem& item, QString* error) override { return m_window->openAssistantItem(item, error); }
    bool apply(const AssistantItem& item, const DocumentEdit& edit, const QString& step, QString* error) override
    {
        return m_window->applyAssistantEdit(item, edit, step, error);
    }
    bool create(const QString& path, const DocumentEdit& edit, const QString& step, QString* error) override
    {
        return m_window->createAssistantText(path, edit, step, error);
    }
    bool isOpen(const QString& path) override
    {
        AssistantItem item;
        item.path = path;
        return m_window->assistantTab(item) != nullptr;
    }
    QStringList check(const AssistantItem& item, const std::string* changed, QString* error) override
    {
        return m_window->checkAssistantItem(item, changed, error);
    }
    QJsonArray findings(const AssistantItem& item, QString* error) override { return m_window->assistantFindings(item, error); }
    bool hasInterface(const AssistantItem& item) override { return m_window->hasAssistantInterface(item); }
    QString programInterface(const AssistantItem& item, const std::string* changed, QString* error) override
    {
        return m_window->assistantInterface(item, changed, error);
    }
    QList<LlmTool> pluginTools() override { return m_window->assistantPluginTools(); }
    bool startPlugin(const QString& tool, const AssistantItem& item, const QJsonObject& values,
                     const std::function<void(bool ok, const QString& text)>& done, QString* error) override
    {
        return m_window->startAssistantPlugin(tool, item, values, done, error);
    }
    void stopPlugins() override { m_window->stopAssistantPlugins(); }
    bool checkPlugin(const QString& tool, const QJsonObject& values, QString* error) override
    {
        PluginValues checked;
        return m_window->assistantPluginValues(tool, values, &checked, nullptr, nullptr, error);
    }
    QList<AssistantFile> files(const QString& folder) override { return m_window->assistantProjectFiles(folder); }

private:
    CyberiadaSMEditorWindow* m_window;
};

bool isBatch()
{
    return qApp->property("batchMode").toBool();
}

// of the dialogs without a file
QString userDialogs()
{
    return QDir(SettingsManager::userDataFolder()).filePath(DIALOGS_FOLDER);
}

QString absolutePath(const QString& path)
{
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

// a value a model may give: no path and no reference to a secret
bool isToolParameter(const PluginEntry& entry, const PluginParameter& p)
{
    // nor the server, the model and the key of its own runs: they come from the profile of the user
    return !entry.descriptor.llm.values().contains(p.id) && p.type != PluginParameter::typeFile && p.type != PluginParameter::typeDir &&
        p.type != PluginParameter::typeSecret;
}

QString toolName(const PluginEntry& entry, const PluginAction& action)
{
    return QString(entry.descriptor.id + "-" + action.id).replace('.', '_').left(TOOL_NAME_LENGTH);
}

} // namespace

void CyberiadaSMEditorWindow::createAssistantDock()
{
    m_assistantSource.reset(new WindowSource(this));
    m_assistant = new AssistantLoop(m_assistantSource.data(), this);
    m_assistant->setDefaultLanguage(PluginRegistry::instance().language());
    m_assistantView = new AssistantView(m_assistant);
    m_assistantView->setObjectName("assistantView");
    assistantDock = new QDockWidget(tr("Assistant"), this);
    assistantDock->setObjectName("assistantDock");
    assistantDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    assistantDock->setWidget(m_assistantView);
    // a column of its own beside the other docks: a dialog needs the height
    addDockWidget(Qt::RightDockWidgetArea, assistantDock, Qt::Horizontal);
    assistantDock->hide();
    actionAssistant = assistantDock->toggleViewAction();
    actionAssistant->setObjectName("actionAssistantPane");
    connect(assistantDock, &QDockWidget::visibilityChanged, this, [this](bool shown) {
        if (!shown || isBatch()) return;
        // the first time only: later the width is the one the user gave
        if (!m_assistantSized) {
            m_assistantSized = true;
            // the page gives the room, not the column beside
            resizeDocks(QList<QDockWidget*>() << treeDock << assistantDock,
                        QList<int>() << treeDock->width() << m_assistantView->sizeHint().width(), Qt::Horizontal);
        }
        startAssistant();
    });
    // a dialog is kept as soon as it has a message
    connect(m_assistant, &AssistantLoop::changed, this, [this]() {
        keepAssistantDialog();
        const QString folder = assistantProject();
        m_assistantView->setProject(folder.isEmpty() ? QString() : ProjectModel::read(folder).title());
    });
    connect(m_assistant, &AssistantLoop::replyCame, this, [this](const LlmReply& reply) {
        LlmUsageRow row;
        row.day = QDate::currentDate();
        row.server = LlmUsage::serverOf(m_assistant->profile().url);
        row.model = m_assistant->profile().model;
        row.source = LLM_USAGE_ASSISTANT;
        row.spent.requests = reply.requests;
        row.spent.input = reply.inputTokens;
        row.spent.cached = reply.cachedTokens;
        row.spent.output = reply.outputTokens;
        row.spent.uncounted = reply.isUncounted() ? 1 : 0;
        if (!row.spent.isEmpty() && !LlmUsage::add(QList<LlmUsageRow>() << row)) {
            qWarning("the use of the model cannot be written to %s", qPrintable(LlmUsage::file()));
        }
    });
    connect(m_assistantView, &AssistantView::sendRequested, this,
            [this](const QString& text) { sendToAssistant(text, false); });
    connect(m_assistantView, &AssistantView::againRequested, this, [this]() { sendToAssistant(QString(), true); });
    connect(m_assistantView, &AssistantView::requestShown, this, &CyberiadaSMEditorWindow::showAssistantRequest);
    connect(m_assistantView, &AssistantView::logRequested, this, &CyberiadaSMEditorWindow::showServerLog);
    connect(m_assistantView, &AssistantView::historyRequested, this, &CyberiadaSMEditorWindow::showAssistantHistory);
    // after the click: the label of the link is written again
    connect(m_assistantView, &AssistantView::modelsRequested, this, &CyberiadaSMEditorWindow::slotModels,
            Qt::QueuedConnection);
    connect(m_assistantView, &AssistantView::profileChosen, this, [this](const QString& name) {
        const QList<LlmProfile> profiles = LlmProfiles::instance().list();
        for (const LlmProfile& p: profiles) {
            if (p.name == name) m_assistant->setProfile(p);
        }
        m_assistantView->scheduleNext();
    });
    connect(m_assistantView, &AssistantView::summaryRequested, this, [this]() {
        QString error;
        if (!confirmAssistant()) return;
        m_assistantView->setNote(m_assistant->summarize(&error) ? QString() : error);
    });
    connect(m_assistantView, &AssistantView::newWithContextRequested, this,
            [this]() { newAssistantDialog(m_assistant->dialog().context()); });
    connect(m_assistantView, &AssistantView::extendRequested, this, [this]() {
        QString error;
        extendAssistant(&error);
        m_assistantView->setNote(error);
    });
    connect(m_assistantView, &AssistantView::diffRequested, this, [this](int message, int call) {
        QString error;
        showAssistantDiff(message, call, &error);
        m_assistantView->setNote(error);
    });
    connect(m_assistantView, &AssistantView::applyRequested, this, [this](int message, int call) {
        QString error;
        // the text being typed on the canvas is an edit too
        commitPendingEdit();
        m_assistant->applyEdit(message, call, &error);
        m_assistantView->setNote(error);
    });
    connect(m_assistantView, &AssistantView::rejectRequested, m_assistant, &AssistantLoop::rejectEdit);
    connect(m_assistantView, &AssistantView::cardRequested, this, &CyberiadaSMEditorWindow::slotAssistantCard);
    connect(m_assistantView, &AssistantView::linkActivated, this, [this](const QUrl& url) {
        // the address comes from the model: seen in full before it is opened
        if (url.scheme() != "http" && url.scheme() != "https") return;
        if (QMessageBox::question(this, tr("Assistant"), tr("Open this address in the browser?\n%1").arg(url.toString())) ==
            QMessageBox::Yes) {
            QDesktopServices::openUrl(url);
        }
    });
}

void CyberiadaSMEditorWindow::initAssistantMenu()
{
    // Alt+A: no other menu has it
    QMenu* menu = new QMenu(tr("&Assistant"), this);
    menu->setObjectName("menuAssistant");
    QMainWindow::menuBar()->insertMenu(pluginMenu->menu()->menuAction(), menu);
    auto add = [](QMenu* owner, const char* name, const QString& text) {
        QAction* action = owner->addAction(text);
        action->setObjectName(name);
        return action;
    };
    auto report = [this](bool ok, const QString& error) {
        if (!ok) QMessageBox::warning(this, tr("Assistant"), error);
        return ok;
    };
    connect(add(menu, "actionShowAssistant", tr("Show Assistant")), &QAction::triggered, this,
            [this]() { showAssistant(); });
    m_newDialogMenu = menu->addMenu(tr("New Dialog"));
    m_newDialogMenu->setObjectName("menuNewDialog");
    connect(add(m_newDialogMenu, "actionDialogDocument", tr("About This Document")), &QAction::triggered, this,
            [this, report]() {
                QString error;
                if (report(newAssistant(QStringList(), false, &error), error)) showAssistant();
            });
    QAction* aboutSelection = add(m_newDialogMenu, "actionDialogSelection", tr("About the Selection"));
    connect(aboutSelection, &QAction::triggered, this, [this, report]() {
        QString error;
        if (report(newAssistant(QStringList(), true, &error), error)) showAssistant();
    });
    QAction* aboutProject = add(m_newDialogMenu, "actionDialogProject", tr("About the Project"));
    connect(aboutProject, &QAction::triggered, this, [this, report]() {
        QString error;
        if (report(newProjectAssistant(&error), error)) showAssistant();
    });
    connect(m_newDialogMenu, &QMenu::aboutToShow, this, [this, aboutProject]() { aboutProject->setEnabled(project().isValid()); });
    connect(add(m_newDialogMenu, "actionDialogFiles", tr("With Files...")), &QAction::triggered, this,
            [this, report]() {
                const QStringList files = chooseAssistantFiles();
                QString error;
                if (!files.isEmpty() && report(newAssistant(files, false, &error), error)) showAssistant();
            });
    m_assistantView->newButton()->setMenu(m_newDialogMenu);
    menu->addSeparator();
    auto addSelection = [this, report]() {
        QList<AssistantItem> items;
        QString error;
        if (!report(assistantSelection(&items, &error), error)) return false;
        startAssistant();
        for (const AssistantItem& i: items) m_assistant->addItem(i);
        return true;
    };
    QAction* askSelection = add(menu, "actionAskSelection", tr("Ask about the Selection"));
    connect(askSelection, &QAction::triggered, this, [this, addSelection]() { if (addSelection()) showAssistant(); });
    QAction* explain = add(menu, "actionExplainFinding", tr("Explain the Finding"));
    connect(explain, &QAction::triggered, this, &CyberiadaSMEditorWindow::explainFinding);
    menu->addSeparator();
    connect(add(menu, "actionServerLog", tr("Show Server Log")), &QAction::triggered, this,
            [this]() { showServerLog(0); });
    connect(add(menu, "actionModels", tr("Models...")), &QAction::triggered, this, &CyberiadaSMEditorWindow::slotModels);

    QMenu* more = new QMenu(m_assistantView);
    more->setObjectName("menuAssistantAdd");
    connect(add(more, "actionAddDocument", tr("This Document")), &QAction::triggered, this, [this, report]() {
        AssistantItem item;
        QString error;
        if (report(assistantItem(active, &item, &error), error)) m_assistant->addItem(item);
    });
    QAction* moreSelection = add(more, "actionAddSelection", tr("The Selection"));
    connect(moreSelection, &QAction::triggered, this, [addSelection]() { addSelection(); });
    connect(add(more, "actionAddFiles", tr("Files...")), &QAction::triggered, this, [this, report]() {
        QList<AssistantItem> items;
        QString error;
        if (!report(assistantFiles(chooseAssistantFiles(), &items, &error), error)) return;
        for (const AssistantItem& i: items) m_assistant->addItem(i);
    });
    m_assistantView->addButton()->setMenu(more);

    // gray in the open menu only: a shortcut tells the reason
    auto follow = [this](QMenu* owner, QAction* action) {
        connect(owner, &QMenu::aboutToShow, action, [this, action]() {
            QList<AssistantItem> items;
            QString error;
            action->setEnabled(!m_assistant->isRunning() && assistantSelection(&items, &error));
        });
        connect(owner, &QMenu::aboutToHide, action, [action]() {
            QMetaObject::invokeMethod(action, [action]() { action->setEnabled(true); }, Qt::QueuedConnection);
        });
    };
    follow(menu, askSelection);
    follow(m_newDialogMenu, aboutSelection);
    follow(more, moreSelection);
    connect(menu, &QMenu::aboutToShow, this, [this, explain]() {
        QString file;
        m_newDialogMenu->setEnabled(!m_assistant->isRunning());
        explain->setEnabled(!m_assistant->isRunning() && !pluginDockWidget->currentFinding(&file).isEmpty());
    });
    connect(undoGroup, &QUndoGroup::indexChanged, m_assistantView, &AssistantView::scheduleNext);
    connect(menu, &QMenu::aboutToHide, this, [this, explain]() {
        QMetaObject::invokeMethod(this, [this, explain]() {
            m_newDialogMenu->setEnabled(true);
            explain->setEnabled(true);
        }, Qt::QueuedConnection);
    });
}

bool CyberiadaSMEditorWindow::updateAssistantProfile()
{
    LlmProfiles& profiles = LlmProfiles::instance();
    profiles.makeFirst(PluginRegistry::instance().entries());
    const QList<LlmProfile> list = profiles.list();
    QStringList names;
    QString chosen = profiles.defaultName();
    for (const LlmProfile& p: list) {
        names << p.name;
        if (p.name == m_assistant->dialog().profile) chosen = p.name;
    }
    m_assistant->setProfile(names.isEmpty() ? LlmProfile() : list.at(names.indexOf(chosen)));
    m_assistantView->setProfiles(names, chosen);
    return !names.isEmpty();
}

void CyberiadaSMEditorWindow::startAssistant()
{
    if (m_assistantStarted) return;
    AssistantItem item;
    QString error;
    // an empty tab has nothing to tell
    const bool given = active != untitledTab() && assistantItem(active, &item, &error);
    newAssistantDialog(given ? QList<AssistantItem>() << item : QList<AssistantItem>());
}

void CyberiadaSMEditorWindow::showAssistant(const QString& message)
{
    startAssistant();
    SettingsManager::instance().setShowAssistant(true);
    assistantDock->show();
    assistantDock->raise();
    m_assistantView->setMessage(message);
}

void CyberiadaSMEditorWindow::newAssistantDialog(const QList<AssistantItem>& items)
{
    if (m_assistant->isRunning()) return;
    m_assistantStarted = true;
    AssistantDialog dialog;
    for (const AssistantItem& i: items) dialog.addItem(i);
    m_assistant->setDialog(dialog);
    updateAssistantProfile();
}

bool CyberiadaSMEditorWindow::assistantItem(EditorDocument* doc, AssistantItem* item, QString* error) const
{
    const bool diagram = qobject_cast<CyberiadaSMEditorDocument*>(doc);
    if (!doc || (!diagram && !qobject_cast<TextDocument*>(doc->source()))) {
        *error = tr("this tab is neither a diagram nor a text");
        return false;
    }
    item->title = doc->title();
    if (doc->hasFile()) item->path = absolutePath(doc->filePath());
    else item->tab = doc->source();
    return true;
}

bool CyberiadaSMEditorWindow::assistantSelection(QList<AssistantItem>* items, QString* error) const
{
    AssistantItem document;
    if (!assistantItem(active, &document, error)) return false;
    AssistantItem selection = document;
    selection.kind = AssistantItem::Selection;
    if (current) {
        selection.elements = scene()->selectedIds();
        if (selection.elements.isEmpty()) {
            *error = tr("nothing is selected in the diagram");
            return false;
        }
        selection.title = tr("selection in %1").arg(document.title);
    } else {
        const TextDocument* text = currentText();
        const QTextCursor cursor = text ? text->editor()->textCursor() : QTextCursor();
        if (!text || !cursor.hasSelection()) {
            *error = tr("nothing is selected in the text");
            return false;
        }
        const QTextDocument* page = text->editor()->document();
        selection.text = cursor.selection().toPlainText();
        selection.title = tr("lines %1-%2 of %3").arg(page->findBlock(cursor.selectionStart()).blockNumber() + 1)
            .arg(page->findBlock(cursor.selectionEnd()).blockNumber() + 1).arg(document.title);
    }
    *items << document << selection;
    return true;
}

bool CyberiadaSMEditorWindow::assistantFiles(const QStringList& files, QList<AssistantItem>* items,
                                             QString* error) const
{
    for (const QString& file: files) {
        AssistantItem item;
        AssistantContent content;
        item.path = absolutePath(file);
        item.title = QFileInfo(file).fileName();
        // a file that cannot be sent is refused now, not with the first message
        if (!readAssistantItem(&item, &content, error)) return false;
        items->append(item);
    }
    return true;
}

QStringList CyberiadaSMEditorWindow::chooseAssistantFiles()
{
    QString folder = active && active->hasFile() ? QFileInfo(active->filePath()).absolutePath() : QString();
    return QFileDialog::getOpenFileNames(this, tr("Add to the Dialog"), folder,
                                         tr("Diagrams, texts and pictures (%1)").arg("*.graphml " + textFilePatterns() + " " +
                                                                                    AssistantContext::pictureFilePatterns()) +
                                         ";;" + tr("All files (*)"));
}

bool CyberiadaSMEditorWindow::newAssistant(const QStringList& files, bool selection, QString* error)
{
    QList<AssistantItem> items;
    if (m_assistant->isRunning()) {
        *error = tr("the last message is not answered yet");
        return false;
    }
    if (selection) {
        if (!assistantSelection(&items, error)) return false;
    } else if (files.isEmpty()) {
        AssistantItem item;
        if (!assistantItem(active, &item, error)) return false;
        items << item;
    } else if (!assistantFiles(files, &items, error)) {
        return false;
    }
    newAssistantDialog(items);
    return true;
}

bool CyberiadaSMEditorWindow::addToAssistant(const QString& file, QString* error)
{
    QList<AssistantItem> items;
    if (!assistantFiles(QStringList() << file, &items, error)) return false;
    startAssistant();
    m_assistant->addItem(items.first());
    return true;
}

bool CyberiadaSMEditorWindow::removeFromAssistant(const QString& file, QString* error)
{
    const QList<AssistantItem> context = m_assistant->dialog().context();
    const QString path = absolutePath(file);
    for (const AssistantItem& i: context) {
        if (i.path != path && i.title != file) continue;
        m_assistant->removeItem(i.key);
        return true;
    }
    *error = tr("%1 is not in the dialog").arg(file);
    return false;
}

void CyberiadaSMEditorWindow::dropAssistantTab(EditorDocument* doc)
{
    const QList<AssistantItem> context = m_assistant->dialog().context();
    for (AssistantItem i: context) {
        if (!i.tab || i.tab != doc->source()) continue;
        if (!doc->hasFile()) {
            m_assistant->removeItem(i.key);
            continue;
        }
        // saved since it was added: its file goes on
        i.path = absolutePath(doc->filePath());
        i.tab.clear();
        m_assistant->replaceItem(i);
    }
}

bool CyberiadaSMEditorWindow::readAssistantItem(AssistantItem* item, AssistantContent* content, QString* error) const
{
    if (item->kind == AssistantItem::Project) {
        content->kind = "project";
        content->text = AssistantContext::fileList(assistantProjectFiles(QFileInfo(item->path).absolutePath()));
        return true;
    }
    if (item->kind == AssistantItem::Finding || item->kind == AssistantItem::Dialog) {
        content->kind = item->kind == AssistantItem::Finding ? "finding" : "dialog";
        content->text = item->text;
        return true;
    }
    EditorDocument* tab = qobject_cast<EditorDocument*>(item->tab.data());
    if (tab && tab->hasFile()) {
        item->path = absolutePath(tab->filePath());
        if (item->kind == AssistantItem::File) item->title = tab->title();
        item->tab.clear();
    } else if (tab) {
        if (item->kind == AssistantItem::File) item->title = tab->title();
    } else if (item->path.isEmpty()) {
        *error = tr("the tab of %1 is closed").arg(item->title);
        return false;
    } else {
        tab = assistantTab(*item);
    }
    const CyberiadaSMEditorDocument* diagram = qobject_cast<CyberiadaSMEditorDocument*>(tab);
    const Cyberiada::LocalDocument* document = diagram ? diagram->model()->rootDocument() : nullptr;
    if (item->kind == AssistantItem::Selection) {
        content->kind = "selection";
        content->text = item->text;
        if (item->elements.isEmpty()) return true;
        QSharedPointer<Cyberiada::LocalDocument> read;
        if (!document) read = ProjectFiles::readDocument(item->path);
        if (read) document = read.data();
        if (document) content->text = AssistantContext::references(*document, item->elements);
        return true;
    }
    if (document) return AssistantContext::encode(*document, content, error);
    if (const TextDocument* text = tab ? qobject_cast<TextDocument*>(tab->source()) : nullptr) {
        content->kind = "text";
        content->text = text->text();
        return true;
    }
    return AssistantContext::readFile(item->path, content, error);
}

EditorDocument* CyberiadaSMEditorWindow::assistantTab(const AssistantItem& item) const
{
    if (EditorDocument* tab = qobject_cast<EditorDocument*>(item.tab.data())) return tab;
    if (item.path.isEmpty()) return nullptr;
    if (EditorDocument* tab = findDocument(item.path, false)) return tab;
    if (EditorDocument* tab = findDocument(item.path, true)) return tab;
    return findTextTab(item.path);
}

bool CyberiadaSMEditorWindow::assistantDocument(const AssistantItem& item, AssistantDocument* document, QString* error) const
{
    AssistantItem read = item;
    read.kind = AssistantItem::File;
    if (!readAssistantItem(&read, &document->content, error)) return false;
    document->file = read.path;
    EditorDocument* tab = assistantTab(item);
    if (tab && tab->pluginRun() && !tab->pluginRun()->action().edits) document->locked = "a plugin runs on the document";
    else if (tab && !tab->isEditable()) document->locked = "the document is read-only";
    if (!document->content.isDocument()) document->locked = "only diagrams, architectures and texts are edited";
    if (const CyberiadaSMEditorDocument* diagram = qobject_cast<CyberiadaSMEditorDocument*>(tab)) {
        bool ok = true;
        document->buffer = diagram->model()->snapshot(&ok);
        if (!ok) *error = "the document cannot be written";
        return ok;
    }
    if (document->content.kind == "text") {
        const QByteArray bytes = document->content.text.toUtf8();
        document->buffer = std::string(bytes.constData(), size_t(bytes.size()));
        return true;
    }
    if (document->content.kind == "picture") return true;
    // read as a tab reads it, what the editor would not keep refused (EDIT-IO-10)
    CyberiadaSMModel closed(nullptr);
    if (!closed.loadDocument(read.path)) {
        document->locked = closed.loadError();
        return true;
    }
    document->buffer = closed.snapshot();
    return true;
}

bool CyberiadaSMEditorWindow::changedDocument(const AssistantItem& item, const std::string* changed,
                                              AssistantDocument* document, QString* error) const
{
    // a new one of a draft is no file yet
    if (changed && !assistantTab(item) && !QFileInfo(item.path).exists()) {
        document->file = item.path;
        document->content.kind = modeForFile(item.path) == MODE_HSM ? "diagram" : "text";
    } else if (!assistantDocument(item, document, error)) {
        return false;
    }
    if (changed) document->buffer = *changed;
    return true;
}

bool CyberiadaSMEditorWindow::openAssistantItem(const AssistantItem& item, QString* error)
{
    if (assistantTab(item)) return true;
    if (item.path.isEmpty()) {
        *error = "the document is closed";
        return false;
    }
    return openFile(item.path, error);
}

bool CyberiadaSMEditorWindow::applyAssistantEdit(const AssistantItem& item, const DocumentEdit& edit, const QString& step,
                                                 QString* error)
{
    EditorDocument* tab = assistantTab(item);
    CyberiadaSMEditorDocument* diagram = qobject_cast<CyberiadaSMEditorDocument*>(tab);
    TextDocument* text = tab ? qobject_cast<TextDocument*>(tab->source()) : nullptr;
    GestureLog::instance().logAction("# " + step);
    if (text && text->isEditable()) {
        text->replaceText(QString::fromUtf8(edit.buffer.data(), int(edit.buffer.size())), step);
        return true;
    }
    bool changed = false;
    if (!diagram || !diagram->model()->replaceDocument(edit.buffer, step, &changed)) {
        *error = "the document is read-only";
        return false;
    }
    if (changed && diagram == current && GestureLog::instance().isActive()) {
        // as of a plugin: no script verb, the log goes on from the new document
        GestureLog::instance().endSession();
        GestureLog::instance().startSession(diagram->model());
    }
    diagram->scene()->archSelect(edit.elements);
    return true;
}

QList<CheckFinding> CyberiadaSMEditorWindow::findAssistantItem(const AssistantItem& item, const std::string* changed,
                                                                QSharedPointer<Cyberiada::LocalDocument>* document,
                                                                QString* file, QString* error) const
{
    QList<CheckFinding> findings;
    AssistantDocument now;
    if (!changedDocument(item, changed, &now, error)) return findings;
    *file = now.file;
    ProjectModel project;
    const QString root = now.file.isEmpty() ? QString() : projectRoot(now.file);
    if (!root.isEmpty()) project = ProjectModel::read(root);
    ProjectChecks checks(projectFiles());
    if (now.content.kind == "text") {
        const QString text = QString::fromUtf8(now.buffer.data(), int(now.buffer.size()));
        if (QFileInfo(now.file).suffix().toLower() == "json" && DataModel::isDataDescription(text)) {
            findings = checks.checkData(text, now.file, project);
        }
        return findings;
    }
    *document = ProjectFiles::decodeDocument(QByteArray(now.buffer.data(), int(now.buffer.size())));
    if (!*document) {
        *error = "the document cannot be read";
        return findings;
    }
    if ((*document)->is_architecture()) return checks.checkArchitecture(document->data(), now.file);
    if ((*document)->is_fa() || ExecutionContext::described(document->data())) {
        findings = checks.checkProgram(document->data(), now.file, project);
    }
    if (!(*document)->is_fa()) {
        for (const Cyberiada::SMFinding& f: (*document)->check_sm()) {
            CheckFinding finding;
            finding.element = QString::fromStdString(f.element);
            finding.message = QString::fromStdString(f.message);
            findings << finding;
        }
    }
    return findings;
}

QStringList CyberiadaSMEditorWindow::checkAssistantItem(const AssistantItem& item, const std::string* changed,
                                                        QString* error) const
{
    QStringList list;
    QSharedPointer<Cyberiada::LocalDocument> document;
    QString file;
    const QList<CheckFinding> findings = findAssistantItem(item, changed, &document, &file, error);
    for (const CheckFinding& f: findings) {
        const bool own = f.file.isEmpty() || f.file == file;
        QString place;
        if (!own) place = QFileInfo(f.file).fileName();
        else if (document) place = AssistantContext::references(*document, QStringList() << f.element);
        else place = QString("line %1").arg(f.line);
        QStringList parts;
        if (!f.rule.isEmpty()) parts << f.severity + " " + f.rule;
        if (!place.isEmpty()) parts << place;
        list << (parts << f.message).join(": ");
    }
    return list;
}

QJsonArray CyberiadaSMEditorWindow::assistantFindings(const AssistantItem& item, QString* error) const
{
    QJsonArray list;
    QSharedPointer<Cyberiada::LocalDocument> document;
    QString file;
    const QList<CheckFinding> findings = findAssistantItem(item, nullptr, &document, &file, error);
    for (const CheckFinding& f: findings) {
        QJsonObject o;
        // a finding of the library names no rule: the machine cannot run so
        o.insert("severity", f.severity.isEmpty() ? QString("error") : f.severity);
        o.insert("message", f.message);
        if (!f.rule.isEmpty()) o.insert("rule", f.rule);
        if (!f.element.isEmpty()) o.insert("element", f.element);
        if (f.line > 0) o.insert("line", f.line);
        if (!f.file.isEmpty() && f.file != file) o.insert("path", f.file);
        list << o;
    }
    return list;
}

// a diagram with a platform, null for another document
static QSharedPointer<Cyberiada::LocalDocument> describedDocument(const AssistantDocument& document)
{
    if (document.content.kind != "diagram") return QSharedPointer<Cyberiada::LocalDocument>();
    const QSharedPointer<Cyberiada::LocalDocument> d =
        ProjectFiles::decodeDocument(QByteArray(document.buffer.data(), int(document.buffer.size())));
    return d && ExecutionContext::described(d.data()) ? d : QSharedPointer<Cyberiada::LocalDocument>();
}

bool CyberiadaSMEditorWindow::hasAssistantInterface(const AssistantItem& item) const
{
    AssistantDocument now;
    QString error;
    return changedDocument(item, nullptr, &now, &error) && describedDocument(now);
}

QString CyberiadaSMEditorWindow::assistantInterface(const AssistantItem& item, const std::string* changed, QString* error) const
{
    AssistantDocument now;
    if (!changedDocument(item, changed, &now, error)) return QString();
    const QSharedPointer<Cyberiada::LocalDocument> document = describedDocument(now);
    if (!document) {
        *error = "only a state machine diagram with a platform has an interface, this document has none";
        return QString();
    }
    const PlatformDescription platform = ExecutionContext::platformOf(document.data(), now.file);
    const CodeLanguage* language = CodeStyle::instance().find(
        QString::fromStdString(document->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
    QStringList parts;
    const Cyberiada::StateMachineList machines = document->get_state_machines();
    for (const Cyberiada::StateMachine* m: machines) {
        if (machines.size() > 1) parts << "sm " + QString::fromStdString(m->get_name());
        parts << AssistantTools::text(ProgramInterface::ofProgram(platform, m, language));
    }
    return parts.join('\n');
}

QList<AssistantFile> CyberiadaSMEditorWindow::assistantProjectFiles(const QString& folder) const
{
    QList<AssistantFile> list;
    const ProjectModel project = ProjectModel::read(folder);
    if (!project.isValid()) return list;
    // nothing outside of the work tree, by a link neither (EDIT-LLM-6)
    const QString tree = workTreeRoot(folder);
    const QString top = QDir(tree.isEmpty() ? folder : tree).canonicalPath() + "/";
    auto add = [&](const QString& path, const QString& role, const QString& description) {
        const QString file = path.isEmpty() ? QString() : absolutePath(path);
        if (file.isEmpty() || !QFileInfo(file).canonicalFilePath().startsWith(top)) return;
        for (const AssistantFile& f: list) {
            if (f.path == file) return;
        }
        AssistantFile f;
        f.path = file;
        f.name = QDir(folder).relativeFilePath(file);
        f.role = role;
        f.description = description;
        list << f;
    };
    add(project.file(), "project", project.title());
    for (ProjectRole role: projectRoles()) {
        for (const ProjectEntry& e: project.entries(role)) {
            add(e.file, projectRoleName(role), e.title + (e.description.isEmpty() ? QString() : ", " + e.description));
        }
    }
    // the programs the architectures run
    ProjectFiles files = projectFiles();
    files.read(project);
    for (const ProjectProgram& p: files.programs()) add(p.file, projectRoleName(ProjectRole::program), QString());
    return list;
}

QList<AssistantItem> CyberiadaSMEditorWindow::projectItems(const QString& folder) const
{
    AssistantItem file, list;
    file.path = absolutePath(ProjectModel::read(folder).file());
    file.title = QFileInfo(file.path).fileName();
    list.kind = AssistantItem::Project;
    list.path = file.path;
    list.title = "project";
    return QList<AssistantItem>() << file << list;
}

QString CyberiadaSMEditorWindow::assistantProject() const
{
    if (!m_assistant->dialog().project.isEmpty()) return QString();
    const QList<AssistantItem> context = m_assistant->dialog().context();
    for (const AssistantItem& i: context) {
        const QString root = i.path.isEmpty() ? QString() : projectRoot(i.path);
        if (!root.isEmpty()) return root;
    }
    return QString();
}

bool CyberiadaSMEditorWindow::newProjectAssistant(QString* error)
{
    const QString folder = project().isValid() ? project().folder() : QString();
    if (m_assistant->isRunning()) {
        *error = tr("the last message is not answered yet");
        return false;
    }
    if (folder.isEmpty()) {
        *error = tr("the active document is in no project");
        return false;
    }
    QList<AssistantItem> items = projectItems(folder);
    AssistantItem item;
    QString none;
    if (assistantItem(active, &item, &none)) items << item;
    newAssistantDialog(items);
    m_assistant->setProject(folder);
    return true;
}

bool CyberiadaSMEditorWindow::extendAssistant(QString* error)
{
    const QString folder = assistantProject();
    if (folder.isEmpty() || m_assistant->isRunning()) {
        *error = folder.isEmpty() ? tr("the documents of the dialog are in no project")
                                  : tr("the last message is not answered yet");
        return false;
    }
    // the file moves to the project (EDIT-LLM-29)
    const QString file = m_assistant->dialog().file;
    m_assistant->setFile(QString());
    m_assistant->setProject(folder);
    if (m_assistant->dialog().file.isEmpty()) m_assistant->setFile(file);
    else if (!file.isEmpty() && m_assistant->dialog().file != file) AssistantStore::remove(file);
    const QList<AssistantItem> items = projectItems(folder);
    for (const AssistantItem& i: items) m_assistant->addItem(i);
    return true;
}

bool CyberiadaSMEditorWindow::setPluginContext(const QStringList& files, const QString& edits, QString* error)
{
    PluginContextChoice choice;
    QStringList paths = files;
    const int mode = AssistantDialog::modeNames().indexOf(edits);
    if (mode < 0) {
        *error = QString("the mode %1 is not one of %2").arg(edits, AssistantDialog::modeNames().join(", "));
        return false;
    }
    choice.mode = AssistantDialog::Mode(mode);
    if (paths.removeAll("project") > 0) {
        if (!project().isValid()) {
            *error = tr("the active document is in no project");
            return false;
        }
        choice.project = project().folder();
    }
    if (!assistantFiles(paths, &choice.items, error)) return false;
    setPluginContext(&choice);
    return true;
}

bool CyberiadaSMEditorWindow::createAssistantText(const QString& path, const DocumentEdit& edit, const QString& step,
                                                  QString* error)
{
    AssistantItem item;
    item.path = path;
    if (modeForFile(path) == MODE_HSM) {
        CyberiadaSMEditorDocument* diagram = newDocument();
        diagram->followFile(path);
        setCurrentDocument(diagram);
        if (!applyAssistantEdit(item, edit, step, error)) return false;
        slotFitContent();
        return true;
    }
    TextDocument* text = newTextDocument(modeForFile(path));
    if (!text->followFile(path, error)) return false;
    setCurrentDocument(text);
    return applyAssistantEdit(item, edit, step, error);
}

bool CyberiadaSMEditorWindow::closeEdited(const QString& path, bool save, QString* error)
{
    AssistantItem item;
    item.path = path;
    EditorDocument* tab = assistantTab(item);
    if (!tab) {
        if (save) *error = "the document is closed";
        return !save;
    }
    const bool saved = !save || savePluginDocument(tab, error);
    closeDocument(tab, true);
    return saved;
}

bool CyberiadaSMEditorWindow::isAssistantTool(const PluginEntry& plugin, const PluginAction& action) const
{
    const bool allowed = isBatch() ? m_pluginTools : SettingsManager::instance().getPluginTools(plugin.descriptor.id);
    return allowed && !(action.tool.isEmpty() && action.handOver.isEmpty()) && pluginUnusableReason(plugin, action).isEmpty();
}

QList<LlmTool> CyberiadaSMEditorWindow::assistantPluginTools() const
{
    QList<LlmTool> tools;
    const QList<PluginEntry>& entries = PluginRegistry::instance().entries();
    for (const PluginEntry& e: entries) {
        for (const PluginAction& a: e.descriptor.actions) {
            if (!isAssistantTool(e, a)) continue;
            QJsonObject properties, document, schema;
            document.insert("type", "string");
            document.insert("description", "the name of the document, as in <item name>");
            properties.insert("document", document);
            const QList<const PluginParameter*> parameters = e.descriptor.actionParameters(a);
            for (const PluginParameter* p: parameters) {
                if (!isToolParameter(e, *p)) continue;
                QJsonObject field;
                field.insert("type", p->type == PluginParameter::typeInt ? "integer" :
                             p->type == PluginParameter::typeDouble ? "number" :
                             p->type == PluginParameter::typeBool ? "boolean" : "string");
                if (p->type == PluginParameter::typeEnum) field.insert("enum", QJsonArray::fromStringList(p->choices));
                field.insert("description", p->label + (p->description.isEmpty() ? QString() : ": " + p->description));
                properties.insert(p->id, field);
            }
            schema.insert("type", "object");
            schema.insert("properties", properties);
            schema.insert("required", QJsonArray() << "document");
            LlmTool tool;
            tool.name = toolName(e, a);
            tool.handedOver = a.tool.isEmpty();
            tool.description = tool.handedOver ? a.handOver + HANDED_OVER_NOTE : a.tool;
            tool.parameters = schema;
            tools << tool;
        }
    }
    return tools;
}

bool CyberiadaSMEditorWindow::assistantPluginValues(const QString& tool, const QJsonObject& given, PluginValues* values,
                                                    const PluginEntry** plugin, const PluginAction** chosen, QString* error) const
{
    const PluginEntry* entry = nullptr;
    const PluginAction* action = nullptr;
    const QList<PluginEntry>& entries = PluginRegistry::instance().entries();
    for (const PluginEntry& e: entries) {
        for (const PluginAction& a: e.descriptor.actions) {
            if (action || !isAssistantTool(e, a) || toolName(e, a) != tool) continue;
            entry = &e;
            action = &a;
        }
    }
    if (!action) {
        *error = "the plugin is not available any more";
        return false;
    }
    const QList<const PluginParameter*> parameters = entry->descriptor.actionParameters(*action);
    for (const QString& key: given.keys()) {
        const PluginParameter* p = nullptr;
        for (const PluginParameter* q: parameters) {
            if (q->id == key && isToolParameter(*entry, *q)) p = q;
        }
        if (!p) {
            *error = QString("no parameter \"%1\"").arg(key);
            return false;
        }
        const QString value = given.value(key).toVariant().toString();
        QString reason;
        if (!pluginCheckValue(*p, value, &reason)) {
            *error = QString("%1: %2").arg(key, reason);
            return false;
        }
        values->insert(key, value);
    }
    if (plugin) *plugin = entry;
    if (chosen) *chosen = action;
    return true;
}

bool CyberiadaSMEditorWindow::startAssistantPlugin(const QString& tool, const AssistantItem& item, const QJsonObject& given,
                                                   const std::function<void(bool ok, const QString& text)>& done,
                                                   QString* error)
{
    const PluginEntry* entry = nullptr;
    const PluginAction* action = nullptr;
    PluginValues told;
    if (!assistantPluginValues(tool, given, &told, &entry, &action, error)) return false;
    if (!openAssistantItem(item, error)) return false;
    EditorDocument* tab = assistantTab(item);
    PluginValues values = pluginValues(*entry, entry->descriptor.actionParameters(*action), tab);
    for (const QString& key: told.keys()) values.insert(key, told.value(key));
    const QString missing = pluginMissingValue(entry->descriptor, *action, values);
    if (!missing.isEmpty()) {
        *error = QString("the parameter \"%1\" has no value").arg(missing);
        return false;
    }
    m_toolRun = true;
    PluginRunner* run = runPlugin(entry->descriptor.id, action->id, values, error, tab);
    m_toolRun = false;
    if (!run) return false;
    // one that could not start has ended already
    if (run->isFinished()) {
        *error = run->result().error;
        return false;
    }
    m_assistantRuns.insert(run, done);
    return true;
}

bool CyberiadaSMEditorWindow::assistantOutcome(PluginRunner* run, QString* text) const
{
    const PluginResult& r = run->result();
    const bool card = m_assistantCards.contains(run);
    if (r.state != PluginResult::stateDone) {
        QStringList reason;
        reason << (r.state == PluginResult::stateCancelled ? QString("cancelled by the user") : r.error);
        *text = (reason + r.stderrTail).join('\n');
        return false;
    }
    QStringList lines;
    const bool findings = run->action().result == PluginAction::resultDiagnostics;
    for (const PluginDiagnostic& d: run->session() ? run->session()->diagnostics() : r.diagnostics) {
        QStringList parts;
        parts << QString(d.severity + " " + d.rule).trimmed();
        if (!d.element.isEmpty()) parts << d.element;
        if (d.line > 0) parts << QString("line %1").arg(d.line);
        lines << (parts << d.message).join(": ");
    }
    if (findings && lines.isEmpty()) lines << "no problems found";
    if (!findings) lines << r.stdoutText.trimmed();
    lines.removeAll(QString());
    *text = lines.join('\n');
    // the end of a long run has its result, the beginning of a listing its sense
    if (text->size() > TOOL_TEXT_LIMIT) {
        *text = card ? "(the beginning is left out)\n" + text->right(TOOL_TEXT_LIMIT)
                     : text->left(TOOL_TEXT_LIMIT) + "\n(the rest is left out)";
    }
    if (!card) return true;
    QStringList told;
    const QList<const PluginParameter*> parameters = run->plugin().descriptor.actionParameters(run->action());
    for (const PluginParameter* p: parameters) {
        // the user may have corrected them
        if (isToolParameter(run->plugin(), *p) && !run->values().value(p->id).isEmpty()) told << p->id + "=" + run->values().value(p->id);
    }
    QStringList head;
    if (!told.isEmpty()) head << "Values: " + told.join("; ");
    if (run->session() && run->session()->isStopped()) head << "Stopped by the user before its end.";
    if (r.exitCode > 0) head << QString("Exit code: %1").arg(r.exitCode);
    for (const PluginFileChange& f: r.files) head << "File: " + f.path;
    if (!text->isEmpty()) head << *text;
    *text = head.join('\n');
    return true;
}

void CyberiadaSMEditorWindow::endAssistantPlugin(PluginRunner* run)
{
    if (!m_assistantRuns.contains(run) && !m_assistantCards.contains(run)) return;
    QString text;
    const bool ok = assistantOutcome(run, &text);
    if (m_assistantCards.contains(run)) {
        m_assistant->endCard(m_assistantCards.take(run), ok, text);
        return;
    }
    m_assistantRuns.take(run)(ok, text);
}

// the user starts what the model prepared (EDIT-LLM-39)
bool CyberiadaSMEditorWindow::runAssistantCard(int message, int call, const PluginValues* batch, QString* error)
{
    const AssistantDialog& d = m_assistant->dialog();
    const AssistantCall card = d.messages.value(message).calls.value(call);
    if (!card.canStart() || m_assistant->isRunning()) {
        *error = tr("there is no run to start");
        return false;
    }
    for (const AssistantMessage& m: d.messages) {
        for (const AssistantCall& c: m.calls) {
            if (c.state != AssistantCall::Proposed || c.item != card.item || c.path != card.path) continue;
            *error = tr("the document has a proposed edit: apply or reject it first");
            return false;
        }
    }
    AssistantItem item;
    if (d.item(card.item)) item = *d.item(card.item);
    item.path = card.path;
    QJsonObject given = QJsonDocument::fromJson(card.arguments.toUtf8()).object();
    given.remove("document");
    const PluginEntry* entry = nullptr;
    const PluginAction* action = nullptr;
    PluginValues told;
    if (!assistantPluginValues(card.name, given, &told, &entry, &action, error) || !openAssistantItem(item, error)) return false;
    activateDocument(documents.indexOf(assistantTab(item)));
    if (batch) {
        for (const QString& key: batch->keys()) told.insert(key, batch->value(key));
    }
    PluginRunner* run = startPluginByUser(entry->descriptor.id, action->id, &told, !batch, error);
    if (!run) return false;
    const int number = m_assistant->startCard(message, call, error);
    m_assistantCards.insert(run, number);
    if (run->isFinished()) {
        endAssistantPlugin(run);
        return true;
    }
    if (PluginSession* session = run->session()) {
        connect(session, &PluginSession::questionsChanged, m_assistant, [this, session, number]() {
            const QList<PluginSession::Question>& open = session->questions();
            // an edit to decide on is shown by the dock
            m_assistant->setQuestion(number, open.isEmpty() || open.first().proposal ? QString() : open.first().text);
        });
    }
    return true;
}

void CyberiadaSMEditorWindow::slotAssistantCard(const QString& action, int message, int call)
{
    QString error;
    if (action == ASSISTANT_CARD_RUN) {
        commitPendingEdit();
        runAssistantCard(message, call, nullptr, &error);
        m_assistantView->setNote(error);
        return;
    }
    PluginRunner* run = assistantCardRun(m_assistant->dialog().messages.value(message).calls.value(call).run);
    if (!run) return;
    if (action == ASSISTANT_CARD_STOP) {
        // as in the dock: the agent may end its work
        if (run->session()) run->session()->stop();
        else run->cancel();
        return;
    }
    const QPointer<PluginSession> session = run->session();
    if (!session || session->questions().isEmpty() || session->questions().first().proposal) return;
    const PluginSession::Question question = session->questions().first();
    AssistantAnswerDialog dialog(m_assistant, run->plugin().descriptor.name, question.text, question.choices, this);
    // answered in the dock or ended meanwhile
    connect(session.data(), &PluginSession::questionsChanged, &dialog, &QDialog::reject);
    connect(session.data(), &QObject::destroyed, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted && session) session->answer(dialog.answer());
}

void CyberiadaSMEditorWindow::stopAssistantPlugins()
{
    const QList<PluginRunner*> runs = m_assistantRuns.keys();
    for (PluginRunner* run: runs) run->cancel();
}

ComparisonDocument* CyberiadaSMEditorWindow::showAssistantDiff(int message, int call, QString* error)
{
    AssistantDocument document;
    DocumentEdit edit;
    if (!m_assistant->previewEdit(message, call, &document, &edit, error)) return nullptr;
    return showProposal(document, edit);
}

ComparisonDocument* CyberiadaSMEditorWindow::showProposal(const AssistantDocument& document, const DocumentEdit& edit)
{
    ComparisonDocument* diff = nullptr;
    if (document.content.kind == "text") diff = new TextDiffDocument(modeForFile(document.file), this);
    else diff = new DiffDocument(this);
    // both sides as they are now: Refresh leaves the sides of no tab
    diff->base().label = QFileInfo(document.file).fileName();
    diff->target().label = tr("proposal");
    diff->setSides(document.buffer, edit.buffer);
    addComparison(diff);
    return diff;
}

// a project, the profile and its server: another server asks again
static QStringList permissions(const AssistantDialog& dialog, const LlmProfile& profile)
{
    QStringList list;
    QStringList roots;
    const QList<AssistantItem> context = dialog.context();
    for (const AssistantItem& i: context) roots << (i.path.isEmpty() ? QString() : projectRoot(i.path));
    if (roots.isEmpty()) roots << QString();
    roots.removeDuplicates();
    for (const QString& root: roots) list << (QStringList() << root << profile.name << profile.url).join(ALLOWED_SEPARATOR);
    return list;
}

bool CyberiadaSMEditorWindow::isAssistantAllowed() const
{
    const LlmProfile& profile = m_assistant->profile();
    // the profile of the batch mode is given for the run
    if (isBatch() || profile.protocol == LLM_PROTOCOL_REPLAY || LlmClient::isLocal(profile.url)) return true;
    const QStringList allowed = QSettings().value(ALLOWED_KEY).toStringList();
    for (const QString& permission: permissions(m_assistant->dialog(), profile)) {
        if (!allowed.contains(permission)) return false;
    }
    return true;
}

void CyberiadaSMEditorWindow::allowAssistant()
{
    QStringList allowed = QSettings().value(ALLOWED_KEY).toStringList();
    allowed << permissions(m_assistant->dialog(), m_assistant->profile());
    allowed.removeDuplicates();
    QSettings().setValue(ALLOWED_KEY, allowed);
}

bool CyberiadaSMEditorWindow::confirmAssistant()
{
    if (isAssistantAllowed()) return true;
    QStringList names;
    const QList<AssistantItem> context = m_assistant->dialog().context();
    for (const AssistantItem& i: context) names << i.title;
    QMessageBox box(QMessageBox::Question, tr("Assistant"),
                    tr("The dialog will be sent to %1, the model %2.")
                    .arg(QUrl(m_assistant->profile().url).host(), m_assistant->profile().model), QMessageBox::Cancel, this);
    box.setInformativeText((names.isEmpty() ? QString() : tr("With the documents: %1.").arg(names.join(", ")) + "\n\n") +
                           tr("You are asked once for this project and this model. Every request is seen in the dialog."));
    QPushButton* send = box.addButton(tr("Send"), QMessageBox::AcceptRole);
    box.setDefaultButton(send);
    box.exec();
    if (box.clickedButton() != send) return false;
    allowAssistant();
    return true;
}

void CyberiadaSMEditorWindow::sendToAssistant(const QString& message, bool again)
{
    commitPendingEdit();
    if (!confirmAssistant()) return;
    QString error;
    const bool sent = again ? m_assistant->askAgain(&error) : m_assistant->ask(message, &error);
    m_assistantView->setNote(sent ? QString() : error);
    if (sent && !again) m_assistantView->input()->clear();
}

void CyberiadaSMEditorWindow::showAssistantRequest()
{
    QString error;
    const LlmRequest request = m_assistant->nextRequest(m_assistantView->input()->toPlainText(), &error);
    m_assistantView->setNote(error);
    if (!error.isEmpty()) return;
    showAssistantText(tr("request"), AssistantContext::requestText(request));
}

void CyberiadaSMEditorWindow::showServerLog(int log)
{
    const QString text = m_assistant->serverLog(log);
    if (text.isEmpty()) {
        QMessageBox::information(this, tr("Assistant"),
                                 tr("Nothing was sent in this dialog since it was opened. The server log is not kept."));
        return;
    }
    showAssistantText(tr("server log"), text);
}

void CyberiadaSMEditorWindow::showAssistantText(const QString& title, const QString& text)
{
    TextDocument* doc = newTextDocument(MODE_TEXT);
    doc->setTitle(title);
    doc->setText(text);
    doc->setReadOnlyFlag(true);
    setCurrentDocument(doc);
}

// beside the project or the first document, else in the user data folder (EDIT-LLM-29); the batch mode keeps none
void CyberiadaSMEditorWindow::keepAssistantDialog()
{
    SettingsManager& settings = SettingsManager::instance();
    if (isBatch() || m_assistant->isRunning() || m_assistant->dialog().isEmpty() || !settings.getKeepDialogs()) return;
    AssistantDialog dialog = m_assistant->dialog();
    // one only opened is left as it is: it may be of another user
    const QJsonObject now = dialog.toJson();
    if (!dialog.file.isEmpty() && now == m_assistantKept) return;
    dialog.owner = settings.getDialogOwner();
    QString folder = dialog.project;
    for (const AssistantItem& i: dialog.items) {
        if (!folder.isEmpty()) break;
        if (i.path.isEmpty()) continue;
        folder = projectRoot(i.path);
        if (folder.isEmpty()) folder = QFileInfo(i.path).absolutePath();
    }
    const bool kept = (!dialog.file.isEmpty() || !folder.isEmpty()) &&
        AssistantStore::save(&dialog, AssistantStore::beside(folder));
    if (!kept) {
        // a folder that cannot be written
        dialog.file.clear();
        if (!AssistantStore::save(&dialog, userDialogs())) {
            m_assistantView->setNote(tr("The dialog is not kept: %1 cannot be written")
                                     .arg(QDir::toNativeSeparators(userDialogs())));
            return;
        }
    }
    const QString base = AssistantStore::baseOf(dialog.file);
    if (!base.isEmpty()) settings.addDialogFolder(base);
    m_assistant->setFile(dialog.file);
    m_assistantKept = now;
}

void CyberiadaSMEditorWindow::openAssistantDialog(AssistantDialog dialog)
{
    const QString base = AssistantStore::baseOf(dialog.file);
    QString note;
    m_assistantKept = dialog.toJson();
    if (!base.isEmpty() && dialog.owner != SettingsManager::instance().getDialogOwner()) {
        const QStringList out = dialog.limitTo(base);
        note = tr("This dialog was kept by another user.");
        if (!out.isEmpty()) note += " " + tr("Left out, as they are not in its folder: %1.").arg(out.join(", "));
    }
    m_assistant->setDialog(dialog);
    updateAssistantProfile();
    m_assistantView->setNote(note);
}

void CyberiadaSMEditorWindow::showAssistantHistory()
{
    QString here = active && active->hasFile() ? absolutePath(active->filePath()) : QString();
    if (!here.isEmpty() && !projectRoot(here).isEmpty()) here = projectRoot(here);
    QStringList folders = QStringList() << userDialogs();
    QStringList bases = SettingsManager::instance().getDialogFolders();
    // of a folder copied from elsewhere too
    if (!here.isEmpty()) bases.prepend(QFileInfo(here).isDir() ? here : QFileInfo(here).absolutePath());
    bases.removeDuplicates();
    for (const QString& base: bases) folders << AssistantStore::beside(base);
    AssistantHistoryDialog list(folders, here, this);
    if (list.exec() != QDialog::Accepted) return;
    AssistantDialog dialog;
    if (!AssistantStore::load(list.currentFile(), &dialog)) {
        QMessageBox::warning(this, tr("Assistant"), tr("The dialog cannot be read"));
        return;
    }
    if (list.choice() == AssistantHistoryDialog::choiceOpen) {
        openAssistantDialog(dialog);
        return;
    }
    AssistantItem item;
    item.kind = AssistantItem::Dialog;
    item.title = dialog.title();
    item.text = dialog.toText();
    m_assistant->addItem(item);
}

void CyberiadaSMEditorWindow::explainFinding()
{
    AssistantItem finding;
    QString file, error;
    finding.kind = AssistantItem::Finding;
    finding.text = pluginDockWidget->currentFinding(&file);
    if (finding.text.isEmpty()) {
        QMessageBox::information(this, tr("Assistant"), tr("Choose a finding in the Diagnostics first"));
        return;
    }
    startAssistant();
    if (m_assistant->isRunning()) return;
    QList<AssistantItem> items;
    AssistantItem document;
    // of a tab without a file the active one is meant
    if (!file.isEmpty()) assistantFiles(QStringList() << file, &items, &error);
    else if (assistantItem(active, &document, &error)) items << document;
    finding.title = tr("finding");
    items << finding;
    for (const AssistantItem& i: items) m_assistant->addItem(i);
    showAssistant(tr("Explain this finding and how to fix it."));
}
