/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The project of a CYBERIADA.md: its entries by role and their findings (docs/ARCH.md)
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

#ifndef CYBERIADA_PROJECT_MODEL
#define CYBERIADA_PROJECT_MODEL

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

// the roles of CYBERIADA.md, in the order of the Project dock
enum class ProjectRole { ontology = 0, architecture, program, data };

// the word of the link title: "ontology", "architecture", "program", "data"
QString projectRoleName(ProjectRole role);
const QList<ProjectRole>& projectRoles();

// a link of CYBERIADA.md whose title is a role
struct ProjectEntry {
    ProjectRole role = ProjectRole::ontology;
    QString     title;         // the link text
    QString     description;   // the text after the link in its list item
    QString     target;        // as written, decoded
    QString     file;          // absolute; empty for a target outside the work tree
    QString     fragment;      // the heading named after #
    int         line = 0;      // of its [, from 1
    int         column = 0;
    bool        missing = false;

    bool operator==(const ProjectEntry& e) const;
};

// [text](file "role"), the file relative to the folder of CYBERIADA.md
QString projectLink(ProjectRole role, const QString& text, const QString& file);

// what is wrong with a link: the rules PROJ-1..4 of docs/PROJECT.md
struct ProjectFinding {
    QString     rule;
    QString     severity;      // "error", "warning"
    int         line = 0;
    int         column = 0;
    QString     message;
    int         entry = -1;    // the entry it is about, -1 for a link of no role

    bool operator==(const ProjectFinding& f) const;
};

// A Cyberiada project as its CYBERIADA.md describes it (EDIT-PROJ-1, docs/ARCH.md,
// ProjectModel): a value, read again as a whole
class ProjectModel {
    Q_DECLARE_TR_FUNCTIONS(ProjectModel)
public:
    // the CYBERIADA.md of the folder as saved; an invalid model when it cannot be read
    static ProjectModel          read(const QString& folder);
    // the text of a CYBERIADA.md being edited in the folder
    static ProjectModel          parse(const QString& text, const QString& folder);

    bool                         isValid() const { return !m_folder.isEmpty(); }
    const QString&               folder() const { return m_folder; }
    // the path of CYBERIADA.md
    QString                      file() const;
    // the first heading, else the name of the folder
    const QString&               title() const { return m_title; }
    const QList<ProjectEntry>&   entries() const { return m_entries; }
    const QList<ProjectFinding>& findings() const { return m_findings; }
    // the entries of a role, in the order of the text
    QList<ProjectEntry>          entries(ProjectRole role) const;
    // the messages about an entry, about the links of no role with -1
    QStringList                  messages(int entry) const;

    // a list item of the link for the text the model was read from: before the item of the entry,
    // after the one of the last entry for -1, a list at the end for no entry; what to insert, and
    // where
    QString                      linkItem(const QString& text, const QString& link, int entry, int* position) const;

    bool operator==(const ProjectModel& p) const;
    bool operator!=(const ProjectModel& p) const { return !(*this == p); }

private:
    void                         check(ProjectEntry* entry, const QString& top);
    void                         report(const char* rule, const char* severity, int line, int column,
                                        const QString& message, int entry);
    // why the file is not of the kind of the role; empty when it is
    static QString               kindProblem(ProjectRole role, const QString& file, const QString& target);

    QString                      m_folder;
    QString                      m_title;
    QList<ProjectEntry>          m_entries;
    QList<ProjectFinding>        m_findings;
};

#endif
