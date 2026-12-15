/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The files of a new project (docs/PROJECT.md, New Project)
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

#ifndef CYBERIADA_PROJECT_MAKER
#define CYBERIADA_PROJECT_MAKER

#include <QCoreApplication>
#include <QString>
#include <QStringList>

// what New Project makes (EDIT-PROJ-4, docs/PROJECT.md)
struct NewProject {
    QString folder;                // the folder of the project's folder
    QString name;                  // of the project's folder and of its files
    QString title;                 // the heading of CYBERIADA.md, empty: the name
    QString platform;
    QString board;                 // an element type of the library, empty for none
    // the parts of CYBERIADA.md and of git
    bool    architecture = true;
    bool    program = true;
    bool    data = true;
    bool    ontology = true;
    bool    git = true;
    bool    gitignore = true;

    // the folder of the project, absolute; empty without a folder or a name
    QString path() const;
    // git init is right in the folder: there is a git, and no work tree holds it
    static bool gitByDefault(const QString& folder);
    // a part by its word (architecture, program, data, ontology, git, gitignore) left out;
    // false for another word
    bool    leaveOut(const QString& part);
};

// Makes the files of a new project, without a GUI (docs/ARCH.md, ProjectMaker): all of them, or
// nothing is left
class ProjectMaker {
    Q_DECLARE_TR_FUNCTIONS(ProjectMaker)
public:
    explicit ProjectMaker(const NewProject& project): m_new(project) {}

    // why it cannot be made, for the line of the dialog; empty when it can
    QString        problem() const;
    bool           make(QString* error);

    // the files made; the architecture's is empty when it was left out
    QString        overview() const;
    const QString& architecture() const { return m_architecture; }
    // git init failed: the project has no repository
    const QString& notice() const { return m_notice; }

private:
    bool           makeFiles(QString* error);
    bool           writeText(const QString& file, const QString& text, QString* error);
    bool           writeProgram(const QString& file, QString* error);
    bool           writeArchitecture(const QString& file, const QString& program, QString* error);
    bool           makeFolder(const QString& folder, QString* error);
    void           removeMade();

    NewProject     m_new;
    QString        m_architecture;
    QString        m_notice;
    // what was made, in the order it was
    QStringList    m_files;
    QStringList    m_folders;
};

#endif
