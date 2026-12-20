/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The contents of the Interface dock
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

#include <QAction>
#include <QContextMenuEvent>
#include <QHeaderView>
#include <QIcon>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include "interface_view.h"

namespace {

// the place of an item in the list, the canvas item of a group
const int PATH_ROLE = Qt::UserRole;
const int ITEM_ROLE = Qt::UserRole + 1;
const char PATH_SEPARATOR = '/';

QString sectionTitle(InterfaceGroup::Kind kind)
{
    switch (kind) {
    case InterfaceGroup::Aliases:   return InterfaceView::tr("Aliases");
    case InterfaceGroup::Parts:     return InterfaceView::tr("Parts");
    case InterfaceGroup::Platform:  return InterfaceView::tr("Platform");
    case InterfaceGroup::Typed:     return InterfaceView::tr("Typed in");
    case InterfaceGroup::Unknown:   return InterfaceView::tr("Unknown");
    case InterfaceGroup::Used:      return InterfaceView::tr("Used");
    case InterfaceGroup::Component: break;
    }
    return QString();
}

QIcon rowIcon(InterfaceRow::Kind kind, const QStyle* style)
{
    switch (kind) {
    case InterfaceRow::Alias:   return QIcon(":/Icons/images/interface-alias.png");
    case InterfaceRow::Event:   return QIcon(":/Icons/images/interface-event.png");
    case InterfaceRow::Method:  return QIcon(":/Icons/images/interface-method.png");
    case InterfaceRow::Unknown: return style->standardIcon(QStyle::SP_MessageBoxWarning);
    }
    return QIcon();
}

} // namespace

InterfaceView::InterfaceView(QWidget* parent): QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_filter = new QLineEdit(this);
    m_filter->setObjectName("interfaceFilter");
    m_filter->setPlaceholderText(tr("Filter"));
    m_filter->setClearButtonEnabled(true);
    layout->addWidget(m_filter);
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("interfaceTree");
    m_tree->setColumnCount(columnCount);
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);
    // the names whole, the uses after them; a narrow dock scrolls
    m_tree->header()->setStretchLastSection(true);
    m_tree->header()->setSectionResizeMode(columnName, QHeaderView::ResizeToContents);
    layout->addWidget(m_tree);
    setFocusProxy(m_tree);

    addAction(requestUses, tr("Show Uses"));
    addAction(requestAlias, tr("Add Alias..."));
    addAction(requestReplace, QString());
    addAction(requestRename, tr("Rename..."), Qt::Key_F2);
    addAction(requestEvent, tr("Change Event..."));
    addAction(requestDelete, tr("Delete"), Qt::Key_Delete);
    updateActions();

    connect(m_filter, &QLineEdit::textChanged, this, &InterfaceView::fill);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &InterfaceView::updateActions);
    // not itemActivated: a style may activate by one click
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this]() { request(requestInsert); });
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
        const QString place = item->data(columnName, ITEM_ROLE).toString();
        if (!place.isEmpty()) emit itemRequested(place);
    });
    connect(m_tree, &QTreeWidget::itemCollapsed, this,
            [this](QTreeWidgetItem* item) { m_closed.insert(item->data(columnName, PATH_ROLE).toString()); });
    connect(m_tree, &QTreeWidget::itemExpanded, this,
            [this](QTreeWidgetItem* item) { m_closed.remove(item->data(columnName, PATH_ROLE).toString()); });
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint& point) {
        if (!currentRow()) return;
        QMenu menu;
        for (QAction* a : m_actions) {
            if (a->isVisible()) menu.addAction(a);
        }
        menu.exec(m_tree->viewport()->mapToGlobal(point));
    });
    m_tree->installEventFilter(this);
}

void InterfaceView::addAction(Request kind, const QString& text, int key)
{
    QAction* a = new QAction(text, this);
    a->setData(int(kind));
    // shown in the menu; the key is taken by the list itself, an action of the window has it too
    if (key) a->setShortcut(QKeySequence(key));
    a->setShortcutContext(Qt::WidgetShortcut);
    connect(a, &QAction::triggered, this, [this, kind]() { request(kind); });
    m_actions << a;
}

QAction* InterfaceView::action(Request request) const
{
    for (QAction* a : m_actions) {
        if (a->data().toInt() == int(request)) return a;
    }
    return nullptr;
}

const InterfaceRow* InterfaceView::currentRow() const
{
    return m_rows.value(m_tree->currentItem(), nullptr);
}

QTreeWidgetItem* InterfaceView::itemOf(const QString& name) const
{
    for (QTreeWidgetItemIterator i(m_tree); *i; ++i) {
        const InterfaceRow* row = m_rows.value(*i, nullptr);
        if (row && row->name == name) return *i;
    }
    return nullptr;
}

void InterfaceView::setInterface(const ProgramInterface& interface, Mode mode)
{
    m_interface = interface;
    m_mode = mode;
    fill();
}

void InterfaceView::follow(const QString& name)
{
    if (QTreeWidgetItem* item = itemOf(name)) makeCurrent(item);
}

void InterfaceView::followItem(const QString& item)
{
    for (QTreeWidgetItemIterator i(m_tree); *i; ++i) {
        if ((*i)->data(columnName, ITEM_ROLE).toString() != item) continue;
        makeCurrent(*i);
        return;
    }
}

void InterfaceView::makeCurrent(QTreeWidgetItem* item)
{
    m_tree->setCurrentItem(item);
    m_tree->scrollToItem(item);
}

void InterfaceView::setTextEdited(bool on)
{
    m_tree->setFocusPolicy(on ? Qt::NoFocus : Qt::StrongFocus);
}

void InterfaceView::updateActions()
{
    const InterfaceRow* row = currentRow();
    const bool edited = row && m_mode == modeEditing;
    const bool alias = edited && row->kind == InterfaceRow::Alias;
    const bool unknown = edited && row->kind == InterfaceRow::Unknown;
    const bool event = edited && row->kind == InterfaceRow::Event;
    action(requestUses)->setEnabled(row && (row->used() || !row->aliases().isEmpty()));
    action(requestAlias)->setVisible(event || unknown);
    action(requestReplace)->setVisible(unknown && !row->event.isEmpty());
    if (unknown) action(requestReplace)->setText(tr("Change to %1").arg(row->event));
    for (Request request : { requestRename, requestEvent, requestDelete }) action(request)->setVisible(alias);
}

void InterfaceView::request(Request request)
{
    const InterfaceRow* row = currentRow();
    const QAction* a = action(request);
    if (!row || (a && (!a->isVisible() || !a->isEnabled()))) return;
    // the rows may be made again by the answer
    const InterfaceRow copy = *row;
    emit requested(request, copy);
}

bool InterfaceView::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_tree && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        const QKeyEvent* key = static_cast<QKeyEvent*>(event);
        const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
        const bool rename = key->key() == Qt::Key_F2, remove = key->key() == Qt::Key_Delete;
        if ((enter || rename || remove) && !(key->modifiers() & ~Qt::KeypadModifier)) {
            // with the focus here they are the list's: Delete never reaches the canvas
            if (event->type() == QEvent::KeyPress) request(enter ? requestInsert : rename ? requestRename : requestDelete);
            event->accept();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void InterfaceView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    // the gray of the unused rows
    if (event->type() == QEvent::PaletteChange) fill();
}

bool InterfaceView::passes(const QString& text) const
{
    return text.contains(m_filter->text().trimmed(), Qt::CaseInsensitive);
}

bool InterfaceView::passes(const InterfaceRow& row) const
{
    return passes(row.text) || passes(row.description) || passes(row.event) || passes(row.aliases().join(' '));
}

QString InterfaceView::usesText(const InterfaceRow& row) const
{
    auto counted = [](int uses) { return uses == 1 ? tr("1 use") : tr("%n uses", nullptr, uses); };
    QStringList parts;
    if (row.kind == InterfaceRow::Unknown && !row.event.isEmpty()) parts << row.event + "?";
    for (const InterfaceUse& use : row.uses) {
        if (use.program.isEmpty()) {
            if (!use.aliases.isEmpty()) parts << tr("as %1").arg(use.aliases.join(", "));
            if (!use.elements.isEmpty() && row.kind != InterfaceRow::Unknown) parts << counted(use.elements.size());
        } else {
            QStringList names = use.aliases;
            if (!use.elements.isEmpty()) names << QString::number(use.elements.size());
            parts << tr("%1 in %2", "START in instrument").arg(names.join(", "), use.program);
        }
    }
    return parts.join(", ");
}

void InterfaceView::addRow(QTreeWidgetItem* parent, const InterfaceRow& row, const QString& path)
{
    QTreeWidgetItem* item = new QTreeWidgetItem(parent);
    QString text = row.text;
    if (row.kind == InterfaceRow::Alias) text += QString::fromUtf8(" \u2192 ") + row.event;
    else if (!row.returns.isEmpty()) text += " -> " + row.returns;
    item->setText(columnName, text);
    item->setIcon(columnName, rowIcon(row.kind, style()));
    item->setText(columnUses, usesText(row));
    item->setData(columnName, PATH_ROLE, path + PATH_SEPARATOR + row.name);
    QStringList tip;
    if (!row.signature.isEmpty()) tip << row.signature + (row.returns.isEmpty() ? QString() : " -> " + row.returns);
    if (!row.description.isEmpty()) tip << row.description;
    // a narrow dock may hide the column
    if (!item->text(columnUses).isEmpty()) tip << item->text(columnUses);
    item->setToolTip(columnName, tip.join('\n'));
    item->setToolTip(columnUses, item->text(columnUses));
    if (row.used()) {
        QFont bold = item->font(columnName);
        bold.setBold(true);
        item->setFont(columnName, bold);
    } else {
        item->setForeground(columnName, palette().brush(QPalette::Disabled, QPalette::Text));
    }
    m_rows.insert(item, &row);
}

void InterfaceView::addGroup(QTreeWidgetItem* parent, const InterfaceGroup& group, const QString& path, const QString& board)
{
    const bool component = group.kind == InterfaceGroup::Component;
    const QString title = component ? group.id : sectionTitle(group.kind);
    const QString place = path + PATH_SEPARATOR + (component ? group.id : QString::number(int(group.kind)));
    QTreeWidgetItem* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_tree);
    item->setText(columnName, title);
    item->setData(columnName, PATH_ROLE, place);
    QString note = group.type;
    if (!group.programs.isEmpty()) note = tr("runs %1").arg(group.programs.join(", "));
    if (group.kind == InterfaceGroup::Typed) note += ", events/";
    item->setText(columnUses, note);
    item->setToolTip(columnName, (QStringList() << group.title << group.description).join('\n').trimmed());
    if (m_mode == modeArchitecture && component && !group.element.isEmpty()) {
        item->setData(columnName, ITEM_ROLE, board.isEmpty() ? group.id : board + "." + group.id);
    }
    // the filter that names the part takes all of it
    const bool whole = component && (passes(group.id) || passes(group.type));
    for (const InterfaceRow& row : group.rows) {
        if (whole || passes(row)) addRow(item, row, place);
    }
    const bool isBoard = m_mode == modeArchitecture && component;
    for (const InterfaceGroup& inner : group.groups) addGroup(item, inner, place, isBoard ? group.id : QString());
    if (!item->childCount() && !(whole && isBoard && board.isEmpty())) {
        delete item;
        return;
    }
    // a search shows what it finds
    item->setExpanded(!m_closed.contains(place) || !m_filter->text().trimmed().isEmpty());
}

void InterfaceView::fill()
{
    const QString current = m_tree->currentItem() ? m_tree->currentItem()->data(columnName, PATH_ROLE).toString() : QString();
    const int scroll = m_tree->verticalScrollBar()->value();
    {
        // the rows made here are no choice of the user
        const QSignalBlocker blocker(m_tree);
        m_rows.clear();
        m_tree->clear();
        for (const InterfaceGroup& group : m_interface.groups()) addGroup(nullptr, group, QString(), QString());
        for (QTreeWidgetItemIterator i(m_tree); *i; ++i) {
            if (!current.isEmpty() && (*i)->data(columnName, PATH_ROLE).toString() == current) m_tree->setCurrentItem(*i);
        }
    }
    m_tree->verticalScrollBar()->setValue(scroll);
    updateActions();
}
