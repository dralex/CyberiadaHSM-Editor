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

#include <QDockWidget>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QToolTip>
#include <QTreeWidget>

#include "smeditor_window.h"
#include "cyberiada_constants.h"
#include "code_highlighter.h"
#include "cyberiadasm_editor_arch_items.h"
#include "dialogs/alias_dialog.h"
#include "document_mode.h"
#include "editable_text_item.h"
#include "find_bar.h"
#include "program_code.h"
#include "program_edit.h"
#include "program_events.h"
#include "project_files.h"

void CyberiadaSMEditorWindow::createInterfaceDock()
{
    m_interfaceView = new InterfaceView();
    m_interfaceView->setObjectName("interfaceView");
    connect(m_interfaceView, &InterfaceView::requested, this, &CyberiadaSMEditorWindow::slotInterfaceRequest);
    connect(m_interfaceView, &InterfaceView::itemRequested, this, [this](const QString& item) {
        if (current && model()->isArchitecture()) scene()->archSelect(QStringList(item));
    });
    interfaceDock = new QDockWidget(tr("Interface"), this);
    interfaceDock->setObjectName("interfaceDock");
    interfaceDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    interfaceDock->setWidget(m_interfaceView);
    addDockWidget(Qt::RightDockWidgetArea, interfaceDock);
    tabifyDockWidget(treeDock, interfaceDock);
    // the tree in front at first: Qt shows the second of two tabified docks
    treeDock->raise();
    actionInterface = interfaceDock->toggleViewAction();
    actionInterface->setObjectName("actionInterfacePane");
    // the dock behind the tree is not hidden: it is read when its tab comes to the front
    connect(interfaceDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        m_interfaceShown = visible;
        if (visible) scheduleInterface();
    });
}

void CyberiadaSMEditorWindow::scheduleInterface(bool selection)
{
    if (!m_interfaceShown) return;
    m_interfaceFollows = m_interfaceFollows || selection;
    if (m_interfacePending) return;
    m_interfacePending = true;
    // once for all the signals of an edit, after the event of the list that made it
    QMetaObject::invokeMethod(this, [this]() {
        m_interfacePending = false;
        updateInterface();
    }, Qt::QueuedConnection);
}

Cyberiada::Element* CyberiadaSMEditorWindow::selectedElement() const
{
    const QStringList selected = scene()->selectedIds();
    return selected.isEmpty() ? nullptr : model()->idToElement(selected.first());
}

void CyberiadaSMEditorWindow::updateInterface()
{
    const bool follows = m_interfaceFollows;
    m_interfaceFollows = false;
    if (!current || !model()->rootDocument() || !(modeTraits(current->mode()).docks & modeDockInterface)) {
        m_interfaceView->setInterface(ProgramInterface(), InterfaceView::modeReading);
        return;
    }
    const Cyberiada::LocalDocument* document = model()->rootDocument();
    const PlatformDescription platform = ExecutionContext::platformOf(document, current->baseFile());
    if (model()->isArchitecture()) {
        const bool drawn = scene()->archLayout() && scene()->archNets();
        m_interfaceView->setInterface(drawn ?
            ProgramInterface::ofArchitecture(platform, *scene()->archLayout(), *scene()->archNets(), runPrograms()) :
            ProgramInterface(), InterfaceView::modeArchitecture);
        const QStringList selected = scene()->selectedIds();
        const QString part = scene()->selectedArchPart();
        if (follows && selected.size() == 1) m_interfaceView->followItem(part.isEmpty() ? selected.first() : part);
        return;
    }
    const Cyberiada::Element* element = selectedElement();
    const Cyberiada::Element* machine =
        model()->idToElement(QString::fromStdString(ProgramEdit::machineOf(model(), element)));
    if (!machine) {
        m_interfaceView->setInterface(ProgramInterface(), InterfaceView::modeReading);
        return;
    }
    const CodeLanguage* language = CodeStyle::instance().find(
        QString::fromStdString(document->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
    m_interfaceView->setInterface(
        ProgramInterface::ofProgram(platform, static_cast<const Cyberiada::StateMachine*>(machine), language),
        current->isReadOnly() ? InterfaceView::modeReading : InterfaceView::modeEditing);
    if (!follows || !element || element->get_type() != Cyberiada::elementTransition) return;
    const Cyberiada::Transition* transition = static_cast<const Cyberiada::Transition*>(element);
    if (transition->has_action()) {
        m_interfaceView->follow(ProgramCode::eventName(QString::fromStdString(transition->get_action().get_trigger())));
    }
}

void CyberiadaSMEditorWindow::showInterfaceNote(const QString& text)
{
    m_interfaceMessage = text;
    showNoteAt(m_interfaceView->tree(), text);
}

void CyberiadaSMEditorWindow::insertInterfaceName(const InterfaceRow& row)
{
    const bool method = row.kind == InterfaceRow::Method;
    EditableTextItem* text = scene()->textEdited() ? dynamic_cast<EditableTextItem*>(scene()->focusItem()) : nullptr;
    if (text) {
        // the cursor between the parentheses when there is something to write there
        text->insertName(method ? row.name + "()" : row.name, method && !row.text.endsWith("()") ? 1 : 0);
        return;
    }
    if (method) {
        showInterfaceNote(tr("a method is inserted into a text that is being edited"));
        return;
    }
    const PlatformDescription platform = ExecutionContext::platformOf(model()->rootDocument(), current->baseFile());
    Cyberiada::Element* element = scene()->selectedIds().size() == 1 ? selectedElement() : nullptr;
    QString error;
    if (!ProgramEdit(model(), platform, ProgramEdit::machineOf(model(), element)).insertEvent(element, row.name, &error)) {
        showInterfaceNote(error);
    }
}

void CyberiadaSMEditorWindow::showUses(const QStringList& names)
{
    if (!active || !active->canFind()) return;
    FindQuery query;
    query.text = names.first();
    query.matchCase = query.wholeWords = true;
    query.regexp = names.size() > 1;
    if (query.regexp) {
        QStringList patterns;
        for (const QString& name : names) patterns << QRegularExpression::escape(name);
        query.text = patterns.join('|');
    }
    m_findBar->start(query);
}

void CyberiadaSMEditorWindow::showProgramUses(const InterfaceRow& row)
{
    QList<InterfaceUse> uses;
    for (const InterfaceUse& use : row.uses) {
        if (use.used()) uses << use;
    }
    if (uses.isEmpty()) {
        showInterfaceNote(tr("no program uses %1").arg(row.name));
        return;
    }
    InterfaceUse chosen = uses.first();
    if (uses.size() > 1) {
        QMenu menu;
        for (const InterfaceUse& use : uses) menu.addAction(use.program);
        const int index = menu.actions().indexOf(menu.exec(QCursor::pos()));
        if (index < 0) return;
        chosen = uses.at(index);
    }
    QString error;
    // the view of a program not saved has its tab alone
    if (chosen.file.isEmpty() && current->program()) {
        setCurrentDocument(current->program());
    } else if (!openFile(chosen.file, &error)) {
        QMessageBox::warning(this, tr("Open"), error);
        return;
    }
    QStringList names = chosen.aliases;
    if (!chosen.elements.isEmpty()) names.prepend(row.name);
    showUses(names);
}

bool CyberiadaSMEditorWindow::askAlias(int kind, const InterfaceRow& row, const PlatformDescription& platform,
                                       const Cyberiada::ID& machine)
{
    const Cyberiada::StateMachine* program =
        static_cast<const Cyberiada::StateMachine*>(model()->idToElement(QString::fromStdString(machine)));
    ProgramEdit edit(model(), platform, machine);
    const ProgramEvents events(platform, program);
    const ProgramCode code(program, nullptr);
    QStringList names = events.names();
    if (!platform.readable) {
        for (const QString& name : code.triggerNames()) {
            if (!ProgramEvents::isSpecial(name) && edit.eventProblem(name, QString()).isEmpty()) names << name;
        }
    }
    const bool unknown = row.kind == InterfaceRow::Unknown;
    const bool add = kind == AliasDialog::addAlias;
    auto problem = [&](const QString& name, const QString& event) {
        const QString reason = kind == AliasDialog::changeEvent ? QString()
                                                                : events.aliasProblem(name, add ? QString() : row.name);
        return reason.isEmpty() && kind != AliasDialog::renameAlias ? edit.eventProblem(event, name) : reason;
    };
    AliasDialog dialog(AliasDialog::Kind(kind), add && !unknown ? QString() : row.name,
                       add && !unknown ? row.name : row.event, names, problem,
                       [&code](const QString& event) { return code.triggerElements(event).size(); }, this);
    if (dialog.exec() != QDialog::Accepted) return true;
    QString error;
    const bool done = add ? edit.newAlias(dialog.name(), dialog.event(), dialog.use(), &error) :
        kind == AliasDialog::renameAlias ? edit.renameAlias(row.name, dialog.name(), &error) :
                                           edit.setAlias(row.name, dialog.event(), &error);
    if (!done) showInterfaceNote(error);
    return done;
}

void CyberiadaSMEditorWindow::slotInterfaceRequest(InterfaceView::Request request, const InterfaceRow& row)
{
    if (!current) return;
    m_interfaceMessage.clear();
    const bool architecture = model()->isArchitecture();
    if (request == InterfaceView::requestInsert && !architecture && !current->isReadOnly()) {
        insertInterfaceName(row);
        return;
    }
    commitPendingEdit();
    if (request == InterfaceView::requestInsert || request == InterfaceView::requestUses) {
        // a list that only reads shows where the name is
        if (architecture) showProgramUses(row);
        else if (row.used() || !row.aliases().isEmpty()) showUses(row.names());
        else showInterfaceNote(tr("%1 is not in use").arg(row.name));
        return;
    }
    const PlatformDescription platform = ExecutionContext::platformOf(model()->rootDocument(), current->baseFile());
    const Cyberiada::ID machine = ProgramEdit::machineOf(model(), selectedElement());
    ProgramEdit edit(model(), platform, machine);
    QString error;
    switch (request) {
    case InterfaceView::requestAlias:   askAlias(AliasDialog::addAlias, row, platform, machine); break;
    case InterfaceView::requestRename:  askAlias(AliasDialog::renameAlias, row, platform, machine); break;
    case InterfaceView::requestEvent:   askAlias(AliasDialog::changeEvent, row, platform, machine); break;
    case InterfaceView::requestReplace: edit.replaceEvent(row.name, row.event, &error); break;
    case InterfaceView::requestDelete:  edit.deleteAlias(row.name, &error); break;
    default: break;
    }
    if (!error.isEmpty()) showInterfaceNote(error);
}
