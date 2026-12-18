/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The New Project dialog (docs/PROJECT.md)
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

#ifndef CYBERIADA_NEW_PROJECT_DIALOG
#define CYBERIADA_NEW_PROJECT_DIALOG

#include <QDialog>

#include "project_maker.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

// Project > New Project... (EDIT-PROJ-4): the folder, the name, the platform and the parts; the
// line over the buttons tells the folder that will be made or why it cannot be
class NewProjectDialog: public QDialog {
Q_OBJECT
public:
    explicit NewProjectDialog(const QString& folder, QWidget* parent = nullptr);

    NewProject   project() const;
    // the boards to choose from, (none) first: the window adds those of the library
    QComboBox*   boards() const { return m_board; }
    // the described ones are added by the window, another one may be typed
    QComboBox*   platforms() const { return m_platform; }
    // the line under the platforms when none is described, made at the first call
    void         setPlatformNote(const QString& text);
    // the platform of such a list: the id of the entry shown, else the text typed
    static QString platform(const QComboBox* list);

private slots:
    void         check();
    void         browse();

private:
    QLineEdit*   m_folder;
    QLineEdit*   m_name;
    QLineEdit*   m_title;
    QComboBox*   m_platform;
    QLabel*      m_platformNote = nullptr;
    QComboBox*   m_board;
    QCheckBox*   m_architecture;
    QCheckBox*   m_program;
    QCheckBox*   m_data;
    QCheckBox*   m_ontology;
    QCheckBox*   m_git;
    QCheckBox*   m_gitignore;
    QLabel*      m_line;
    QPushButton* m_create;
    // the user decided on the repository, the folder does no more
    bool         m_gitChosen = false;
};

#endif
