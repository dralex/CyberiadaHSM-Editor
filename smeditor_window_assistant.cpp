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
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QToolButton>
#include <QUndoGroup>
#include <QUrl>

#include "smeditor_window.h"
#include "assistant_view.h"
#include "code_editor.h"
#include "comparison_document.h"
#include "dialogs/assistant_history_dialog.h"
#include "plugin_dock.h"
#include "plugin_registry.h"
#include "plugins_menu.h"
#include "project_files.h"
#include "project_root.h"
#include "settings_manager.h"
#include "text_document.h"

#define DIALOGS_FOLDER    "assistant"
#define ALLOWED_KEY       "assistant/allowed"
#define ALLOWED_SEPARATOR "\t"

namespace {

class WindowSource: public AssistantSource {
public:
    explicit WindowSource(const CyberiadaSMEditorWindow* window): m_window(window) {}
    bool read(AssistantItem* item, AssistantContent* content, QString* error) override
    {
        return m_window->readAssistantItem(item, content, error);
    }

private:
    const CyberiadaSMEditorWindow* m_window;
};

bool isBatch()
{
    return qApp->property("batchMode").toBool();
}

// the batch mode keeps no dialog of its own (EDIT-LLM-22)
AssistantStore store()
{
    return AssistantStore(isBatch() ? QString() : QDir(QStandardPaths::writableLocation(
                                          QStandardPaths::AppDataLocation)).filePath(DIALOGS_FOLDER));
}

QString absolutePath(const QString& path)
{
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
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
        if (!m_assistant->isRunning() && !m_assistant->dialog().isEmpty()) store().save(m_assistant->dialog());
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
        // the edited one before the inspected one
        tab = findDocument(item->path, false);
        if (!tab) tab = findDocument(item->path, true);
        if (!tab) tab = findTextTab(item->path);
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

void CyberiadaSMEditorWindow::showAssistantHistory()
{
    AssistantHistoryDialog list(store(), this);
    if (list.exec() != QDialog::Accepted) return;
    AssistantDialog dialog;
    if (!store().load(list.currentId(), &dialog)) {
        QMessageBox::warning(this, tr("Assistant"), tr("The dialog cannot be read"));
        return;
    }
    if (list.choice() == AssistantHistoryDialog::choiceOpen) {
        m_assistant->setDialog(dialog);
        updateAssistantProfile();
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
