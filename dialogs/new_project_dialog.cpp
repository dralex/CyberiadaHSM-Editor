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

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>

#include "cyberiada_constants.h"
#include "git_process.h"
#include "new_project_dialog.h"
#include "project_root.h"

// a width for a path, in characters
static const int LINE_CHARACTERS = 50;

static QWidget* boxRow(const QList<QCheckBox*>& boxes, QWidget* parent)
{
    QWidget* row = new QWidget(parent);
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    for (QCheckBox* box : boxes) layout->addWidget(box);
    layout->addStretch();
    return row;
}

NewProjectDialog::NewProjectDialog(const QString& folder, QWidget* parent): QDialog(parent)
{
    setWindowTitle(tr("New Project"));
    QFormLayout* form = new QFormLayout(this);
    auto line = [this](const char* name) {
        QLineEdit* edit = new QLineEdit(this);
        edit->setObjectName(name);
        connect(edit, &QLineEdit::textChanged, this, &NewProjectDialog::check);
        return edit;
    };
    auto box = [this](const char* name, const QString& text) {
        QCheckBox* check = new QCheckBox(text, this);
        check->setObjectName(name);
        check->setChecked(true);
        return check;
    };
    QWidget* folderRow = new QWidget(this);
    QHBoxLayout* folderLayout = new QHBoxLayout(folderRow);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    m_folder = line("projectFolder");
    m_folder->setMinimumWidth(m_folder->fontMetrics().averageCharWidth() * LINE_CHARACTERS);
    folderLayout->addWidget(m_folder);
    QToolButton* browseButton = new QToolButton(folderRow);
    browseButton->setObjectName("projectBrowse");
    browseButton->setText("...");
    connect(browseButton, &QToolButton::clicked, this, &NewProjectDialog::browse);
    folderLayout->addWidget(browseButton);
    form->addRow(tr("Folder:"), folderRow);
    m_name = line("projectName");
    m_name->setToolTip(tr("The folder of the project and its diagrams are named by it"));
    form->addRow(tr("Name:"), m_name);
    m_title = line("projectTitle");
    m_title->setToolTip(tr("The heading of %1; the name when empty").arg(PROJECT_FILE));
    form->addRow(tr("Title:"), m_title);
    m_platform = new QComboBox(this);
    m_platform->setObjectName("projectPlatform");
    m_platform->setEditable(true);
    form->addRow(tr("Platform:"), m_platform);
    m_board = new QComboBox(this);
    m_board->setObjectName("projectBoard");
    m_board->addItem(tr("(none)"), QString());
    form->addRow(tr("Board:"), m_board);
    m_architecture = box("projectArchitecture", tr("Architecture"));
    m_program = box("projectProgram", tr("Program"));
    m_data = box("projectData", tr("Data description"));
    m_ontology = box("projectOntology", tr("Ontology"));
    form->addRow(tr("Files:"), boxRow(QList<QCheckBox*>() << m_architecture << m_program << m_data << m_ontology, this));
    m_git = box("projectGit", tr("Initialize a repository"));
    connect(m_git, &QCheckBox::clicked, this, [this]() { m_gitChosen = true; });
    m_gitignore = box("projectGitignore", ".gitignore");
    form->addRow(tr("Git:"), boxRow(QList<QCheckBox*>() << m_git << m_gitignore, this));
    connect(m_architecture, &QCheckBox::toggled, m_board, &QWidget::setEnabled);

    m_line = new QLabel(this);
    m_line->setObjectName("projectLine");
    m_line->setWordWrap(true);
    form->addRow(m_line);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_create = buttons->addButton(tr("Create"), QDialogButtonBox::AcceptRole);
    m_create->setObjectName("projectCreate");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_folder->setText(QDir::toNativeSeparators(folder));
    m_name->setFocus();
    check();
}

NewProject NewProjectDialog::project() const
{
    NewProject p;
    p.folder = QDir::fromNativeSeparators(m_folder->text().trimmed());
    p.name = m_name->text();
    p.title = m_title->text();
    p.platform = platform(m_platform);
    p.architecture = m_architecture->isChecked();
    p.board = p.architecture ? m_board->currentData().toString() : QString();
    p.program = m_program->isChecked();
    p.data = m_data->isChecked();
    p.ontology = m_ontology->isChecked();
    p.git = m_git->isEnabled() && m_git->isChecked();
    p.gitignore = m_gitignore->isChecked();
    return p;
}

void NewProjectDialog::check()
{
    NewProject p = project();
    m_title->setPlaceholderText(p.name);
    QString tree = p.folder.isEmpty() ? QString() : workTreeRoot(p.folder);
    bool git = !GitProcess::program().isEmpty();
    m_git->setEnabled(git);
    if (!m_gitChosen) m_git->setChecked(git && tree.isEmpty());
    m_git->setToolTip(!git ? GitProcess::unavailableReason()
                      : tree.isEmpty() ? QString()
                      : tr("The folder is in the work tree %1 already").arg(QDir::toNativeSeparators(tree)));
    QString problem = ProjectMaker(project()).problem();
    m_create->setEnabled(problem.isEmpty());
    // nothing is wrong with a name not typed yet
    m_line->setText(p.name.isEmpty() ? QString() : problem.isEmpty() ? QDir::toNativeSeparators(p.path()) : problem);
}

void NewProjectDialog::setPlatformNote(const QString& text)
{
    // a row made when needed: a hidden one would still take its spacing
    QFormLayout* form = qobject_cast<QFormLayout*>(layout());
    if (!m_platformNote && form) {
        m_platformNote = new QLabel(this);
        m_platformNote->setObjectName("projectNoPlatforms");
        m_platformNote->setWordWrap(true);
        int row = -1;
        QFormLayout::ItemRole role;
        form->getWidgetPosition(m_platform, &row, &role);
        form->insertRow(row + 1, m_platformNote);
    }
    if (m_platformNote) m_platformNote->setText(text);
}

QString NewProjectDialog::platform(const QComboBox* list)
{
    const int i = list->findText(list->currentText());
    const QString id = i >= 0 ? list->itemData(i).toString() : QString();
    return id.isEmpty() ? list->currentText().trimmed() : id;
}

void NewProjectDialog::browse()
{
    QString folder = QFileDialog::getExistingDirectory(this, tr("New Project"), m_folder->text());
    if (!folder.isEmpty()) m_folder->setText(QDir::toNativeSeparators(folder));
}
