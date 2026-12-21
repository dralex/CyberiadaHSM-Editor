/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Create Architecture dialog (docs/ARCH.md, The implicit view)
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

#ifndef CYBERIADA_CREATE_ARCHITECTURE_DIALOG
#define CYBERIADA_CREATE_ARCHITECTURE_DIALOG

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

// Project > Create Architecture... (EDIT-ARCH-16): the file, beside the program by its name, and
// its link in the project
class CreateArchitectureDialog: public QDialog {
Q_OBJECT
public:
    // project: the folder of CYBERIADA.md, empty outside a project
    CreateArchitectureDialog(const QString& program, const QString& platform, const QString& project,
                             QWidget* parent = nullptr);
    // Create Circuit... and Create Block Diagram... (EDIT-ARCH-42): of the architecture source, its
    // label, the file proposed beside it
    CreateArchitectureDialog(const QString& title, const QString& label, const QString& source, const QString& file,
                             const QString& project, QWidget* parent = nullptr);

    // absolute
    QString      file() const;
    bool         link() const;

private slots:
    void         check();
    void         browse();

private:
    void         build(const QString& label, const QString& source, const QString& file);

    QString      m_program;
    QString      m_project;
    QLineEdit*   m_file;
    QCheckBox*   m_link;
    QLabel*      m_line;
    QPushButton* m_create;
};

#endif
