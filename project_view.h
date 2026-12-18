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

#ifndef CYBERIADA_PROJECT_VIEW
#define CYBERIADA_PROJECT_VIEW

#include <QHash>
#include <QSet>
#include <QWidget>

#include "project_model.h"

class ElidedLabel;
class QAction;
class QToolBar;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

// The contents of the Project dock (EDIT-PROJ-2, docs/PROJECT.md, The interface): the title with
// the button of CYBERIADA.md, the entries by role with their markers; the window gives it the
// project of the active tab and opens what it asks for
class ProjectView: public QWidget {
Q_OBJECT
public:
    enum Column { columnTitle = 0, columnMarker, columnCount };

    explicit ProjectView(QWidget* parent = nullptr);

    void                setProject(const ProjectModel& project);
    // the errors and the warnings of the last check by the file; they go with the next project
    // (EDIT-PROJ-6)
    void                setFindings(const QHash<QString, QStringList>& findings);
    // the programs the architecture or the data would change, with the changes (EDIT-PROJ-7)
    void                setOutOfSync(const QHash<QString, QStringList>& programs);
    // the data descriptions the ontology would change, with the changes (EDIT-DATA-15)
    void                setOntologyChanged(const QHash<QString, QStringList>& descriptions);
    // the buttons of the bar under the title
    void                setActions(const QList<QAction*>& actions);
    // the open files with their unsaved edits, bold, and the one of the active tab, current
    void                setOpenFiles(const QHash<QString, bool>& files, const QString& current);

    QTreeWidget*        tree() const { return m_tree; }
    QToolButton*        overviewButton() const { return m_overview; }
    QToolBar*           toolBar() const { return m_toolBar; }
    QString             heading() const;
    // the height that shows every row, the closed groups as they are
    int                 fullHeight() const;

signals:
    // the button of CYBERIADA.md
    void                overviewRequested();
    // an entry activated, its index in the project
    void                entryRequested(int entry);

private:
    void                fill();
    void                markOpenFiles();

    ProjectModel        m_project;
    QHash<QString, QStringList> m_findings;
    QHash<QString, QStringList> m_outOfSync;
    QHash<QString, QStringList> m_ontologyChanged;
    QHash<QString, bool> m_open;
    QString             m_current;
    // the roles the user closed
    QSet<int>           m_closed;
    ElidedLabel*        m_title;
    QToolButton*        m_overview;
    QToolBar*           m_toolBar;
    QTreeWidget*        m_tree;
};

#endif
