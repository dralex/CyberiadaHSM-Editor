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


#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>

#include "create_architecture_dialog.h"
#include "cyberiada_constants.h"
#include "implicit_architecture.h"
#include "markdown_tools.h"
#include "project_model.h"

// a width for a path, in characters
static const int LINE_CHARACTERS = 50;

CreateArchitectureDialog::CreateArchitectureDialog(const QString& program, const QString& platform,
                                                   const QString& project, QWidget* parent):
    QDialog(parent), m_program(program), m_project(project)
{
    setWindowTitle(tr("Create Architecture"));
    build(tr("Program:"), QString("%1  (%2)").arg(QFileInfo(program).fileName(), platform),
          ImplicitArchitecture::defaultFile(program));
}

CreateArchitectureDialog::CreateArchitectureDialog(const QString& title, const QString& label, const QString& source,
                                                   const QString& file, const QString& project, QWidget* parent):
    QDialog(parent), m_program(source), m_project(project)
{
    setWindowTitle(title);
    build(label, QFileInfo(source).fileName(), file);
}

void CreateArchitectureDialog::build(const QString& label, const QString& source, const QString& file)
{
    QFormLayout* form = new QFormLayout(this);
    QLabel* name = new QLabel(source, this);
    name->setToolTip(QDir::toNativeSeparators(m_program));
    form->addRow(label, name);
    QWidget* row = new QWidget(this);
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    m_file = new QLineEdit(QFileInfo(file).fileName(), row);
    m_file->setObjectName("architectureFile");
    m_file->setMinimumWidth(m_file->fontMetrics().averageCharWidth() * LINE_CHARACTERS);
    layout->addWidget(m_file);
    QToolButton* browseButton = new QToolButton(row);
    browseButton->setObjectName("architectureBrowse");
    browseButton->setText("...");
    layout->addWidget(browseButton);
    form->addRow(tr("File:"), row);
    m_link = new QCheckBox(tr("Link it in %1 as \"%2\"").arg(PROJECT_FILE, projectRoleName(ProjectRole::architecture)), this);
    m_link->setObjectName("architectureLink");
    m_link->setChecked(true);
    form->addRow(m_link);
    m_line = new QLabel(this);
    m_line->setObjectName("architectureLine");
    m_line->setWordWrap(true);
    form->addRow(m_line);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_create = buttons->addButton(tr("Create"), QDialogButtonBox::AcceptRole);
    m_create->setObjectName("architectureCreate");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(browseButton, &QToolButton::clicked, this, &CreateArchitectureDialog::browse);
    connect(m_file, &QLineEdit::textChanged, this, &CreateArchitectureDialog::check);
    check();
}

QString CreateArchitectureDialog::file() const
{
    const QString name = QDir::fromNativeSeparators(m_file->text().trimmed());
    return name.isEmpty() ? QString() : QDir::cleanPath(QFileInfo(m_program).absoluteDir().absoluteFilePath(name));
}

bool CreateArchitectureDialog::link() const
{
    return m_link->isEnabled() && m_link->isChecked();
}

void CreateArchitectureDialog::check()
{
    const QString path = file();
    const QString problem = path.isEmpty() ? QString() : ImplicitArchitecture::fileProblem(path);
    m_create->setEnabled(!path.isEmpty() && problem.isEmpty());
    m_line->setText(problem);
    const bool inside = !m_project.isEmpty() && (path.isEmpty() || isInsideDirectory(path, m_project));
    m_link->setEnabled(inside);
    m_link->setToolTip(inside ? QString() : m_project.isEmpty() ? tr("The program is in no project")
                                                                : tr("The file is not in the folder of the project"));
}

void CreateArchitectureDialog::browse()
{
    const QString path = QFileDialog::getSaveFileName(this, windowTitle(), file(), tr("CyberiadaML graph (*.graphml)"),
                                                      nullptr, QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty()) return;
    const QDir folder = QFileInfo(m_program).absoluteDir();
    m_file->setText(QDir::toNativeSeparators(isInsideDirectory(path, folder.absolutePath()) ? folder.relativeFilePath(path)
                                                                                           : path));
}
