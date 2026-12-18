/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The contents of the Project dock (docs/PROJECT.md)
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
#include <QHBoxLayout>
#include <QHeaderView>
#include <QStyle>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "cyberiada_constants.h"
#include "elided_label.h"
#include "project_view.h"
#include "repository_icons.h"

// the role of a group row, the index of an entry row, the title of a row without its mark
static const int ROLE_ROLE = Qt::UserRole;
static const int ENTRY_ROLE = Qt::UserRole + 1;
static const int TITLE_ROLE = Qt::UserRole + 2;

static const char* const UNSAVED_MARK = "*";

// the files of a role as a group of the dock
static QString roleTitle(ProjectRole role)
{
    switch (role) {
    case ProjectRole::ontology:     return ProjectView::tr("Ontology");
    case ProjectRole::architecture: return ProjectView::tr("Architecture");
    case ProjectRole::program:      return ProjectView::tr("Programs");
    case ProjectRole::data:         return ProjectView::tr("Data");
    }
    return QString();
}

static QIcon roleIcon(ProjectRole role)
{
    switch (role) {
    case ProjectRole::architecture: return QIcon(":/Icons/images/arch-root.png");
    case ProjectRole::program:      return QIcon(":/Icons/images/sm-root.png");
    case ProjectRole::ontology:     return markedIcon(FileKind::markdown, StatusMarker(), false);
    case ProjectRole::data:         return markedIcon(FileKind::code, StatusMarker(), false);
    }
    return QIcon();
}

ProjectView::ProjectView(QWidget* parent): QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    QHBoxLayout* row = new QHBoxLayout();
    m_title = new ElidedLabel("projectTitle", this);
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    row->addWidget(m_title, 1);
    m_overview = new QToolButton(this);
    m_overview->setObjectName("projectOverview");
    m_overview->setText(PROJECT_FILE);
    m_overview->setAutoRaise(true);
    int icon = style()->pixelMetric(QStyle::PM_SmallIconSize);
    m_overview->setIconSize(QSize(icon, icon));
    row->addWidget(m_overview);
    layout->addLayout(row);
    connect(m_overview, &QToolButton::clicked, this, &ProjectView::overviewRequested);

    m_toolBar = new QToolBar(this);
    m_toolBar->setObjectName("projectToolBar");
    m_toolBar->setIconSize(QSize(icon, icon));
    layout->addWidget(m_toolBar);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("projectTree");
    m_tree->setColumnCount(columnCount);
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);
    // the markers stay in view: the titles take the rest, elided
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(columnTitle, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(columnMarker, QHeaderView::ResizeToContents);
    layout->addWidget(m_tree);
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) {
        QVariant entry = item->data(columnTitle, ENTRY_ROLE);
        if (entry.isValid()) emit entryRequested(entry.toInt());
    });
    connect(m_tree, &QTreeWidget::itemCollapsed, this,
            [this](QTreeWidgetItem* item) { m_closed.insert(item->data(columnTitle, ROLE_ROLE).toInt()); });
    connect(m_tree, &QTreeWidget::itemExpanded, this,
            [this](QTreeWidgetItem* item) {
                m_closed.remove(item->data(columnTitle, ROLE_ROLE).toInt());
                markOpenFiles();
            });
}

QString ProjectView::heading() const
{
    return m_title->fullText();
}

int ProjectView::fullHeight() const
{
    int rows = m_tree->topLevelItemCount();
    for (int g = 0; g < m_tree->topLevelItemCount(); g++) {
        if (m_tree->topLevelItem(g)->isExpanded()) rows += m_tree->topLevelItem(g)->childCount();
    }
    int row = rows > 0 ? m_tree->visualItemRect(m_tree->topLevelItem(0)).height() : 0;
    return height() - m_tree->viewport()->height() + rows * row;
}

void ProjectView::setProject(const ProjectModel& project)
{
    if (project.folder() != m_project.folder()) {
        m_closed.clear();
        m_outOfSync.clear();
        m_ontologyChanged.clear();
    }
    m_project = project;
    m_findings.clear();
    fill();
}

void ProjectView::setFindings(const QHash<QString, QStringList>& findings)
{
    if (findings == m_findings) return;
    m_findings = findings;
    fill();
}

void ProjectView::setOutOfSync(const QHash<QString, QStringList>& programs)
{
    if (programs == m_outOfSync) return;
    m_outOfSync = programs;
    fill();
}

void ProjectView::setOntologyChanged(const QHash<QString, QStringList>& descriptions)
{
    if (descriptions == m_ontologyChanged) return;
    m_ontologyChanged = descriptions;
    fill();
}

void ProjectView::setActions(const QList<QAction*>& actions)
{
    m_toolBar->addActions(actions);
}

void ProjectView::fill()
{
    m_title->setFullText(m_project.title());
    m_title->setToolTip(QDir::toNativeSeparators(m_project.folder()));
    // the links of an unknown role belong to no row
    QStringList unknown = m_project.messages(-1);
    m_overview->setIcon(unknown.isEmpty() ? QIcon() : style()->standardIcon(QStyle::SP_MessageBoxWarning));
    m_overview->setToolButtonStyle(unknown.isEmpty() ? Qt::ToolButtonTextOnly : Qt::ToolButtonTextBesideIcon);
    m_overview->setToolTip((QStringList() << tr("Open the overview of the project") << unknown).join('\n'));

    // the rows made here are no choice of the user
    const QSignalBlocker blocker(m_tree);
    m_tree->clear();
    const QList<ProjectEntry>& entries = m_project.entries();
    const QDir folder(m_project.folder());
    for (ProjectRole role : projectRoles()) {
        QTreeWidgetItem* group = nullptr;
        for (int i = 0; i < entries.size(); i++) {
            const ProjectEntry& e = entries.at(i);
            if (e.role != role) continue;
            if (!group) {
                group = new QTreeWidgetItem(m_tree, QStringList() << roleTitle(role));
                group->setData(columnTitle, ROLE_ROLE, int(role));
                group->setFirstColumnSpanned(true);
            }
            QTreeWidgetItem* item = new QTreeWidgetItem(group);
            QString target = e.file.isEmpty() ? e.target : folder.relativeFilePath(e.file);
            QString title = e.title.isEmpty() ? QFileInfo(target).fileName() : e.title;
            item->setText(columnTitle, title);
            item->setData(columnTitle, TITLE_ROLE, title);
            item->setData(columnTitle, ENTRY_ROLE, i);
            item->setIcon(columnTitle, roleIcon(role));
            QStringList tip;
            tip << title << target;
            if (!e.description.isEmpty()) tip << e.description;
            QStringList problems = m_project.messages(i) + m_findings.value(e.file);
            const bool findings = !problems.isEmpty();
            const bool data = e.role == ProjectRole::data;
            const QStringList changes = data ? m_ontologyChanged.value(e.file)
                                             : e.role == ProjectRole::program ? m_outOfSync.value(e.file) : QStringList();
            // the last check has told some of them
            for (const QString& change : changes) {
                if (!problems.contains(change)) problems << change;
            }
            if (!problems.isEmpty()) {
                item->setText(columnMarker, e.missing ? tr("missing") : findings ? tr("findings")
                                            : data ? tr("outdated") : tr("out of sync"));
                item->setIcon(columnMarker, style()->standardIcon(QStyle::SP_MessageBoxWarning));
                tip << problems;
            }
            for (int c = 0; c < columnCount; c++) item->setToolTip(c, tip.join('\n'));
        }
        if (group) group->setExpanded(!m_closed.contains(int(role)));
    }
    markOpenFiles();
}

void ProjectView::setOpenFiles(const QHash<QString, bool>& files, const QString& current)
{
    m_open = files;
    m_current = current;
    markOpenFiles();
}

void ProjectView::markOpenFiles()
{
    QTreeWidgetItem* shown = nullptr;
    for (int g = 0; g < m_tree->topLevelItemCount(); g++) {
        QTreeWidgetItem* group = m_tree->topLevelItem(g);
        for (int i = 0; i < group->childCount(); i++) {
            QTreeWidgetItem* item = group->child(i);
            const QString& file = m_project.entries().at(item->data(columnTitle, ENTRY_ROLE).toInt()).file;
            bool open = !file.isEmpty() && m_open.contains(file);
            QFont font = m_tree->font();
            font.setBold(open);
            item->setFont(columnTitle, font);
            QString title = item->data(columnTitle, TITLE_ROLE).toString();
            item->setText(columnTitle, open && m_open.value(file) ? title + ' ' + UNSAVED_MARK : title);
            // a current row opens its group: not one the user closed
            if (!shown && group->isExpanded() && !file.isEmpty() && file == m_current) shown = item;
        }
    }
    m_tree->setCurrentItem(shown);
}
