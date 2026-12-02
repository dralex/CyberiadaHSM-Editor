/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The merge dialog: the revision merged into the branch and what it brings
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

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "merge_dialog.h"

// the preview waits for the typing to pause
static const int PREVIEW_DELAY_MS = 300;
static const QString BOTH_MARK = QString(QChar(0x26A0));
static const QString RENAME_ARROW = QString::fromUtf8(" → ");

MergeDialog::MergeDialog(const QString& branch, const QStringList& revisions, const QStringList& unsaved,
                         const Look& look, const Compare& compare, const Merge& merge, QWidget* parent):
    QDialog(parent), m_look(look), m_compare(compare), m_merge(merge)
{
    setObjectName("mergeDialog");
    setWindowTitle(tr("Merge into %1").arg(branch));
    QVBoxLayout* layout = new QVBoxLayout(this);
    QFormLayout* form = new QFormLayout();
    m_revision = new QComboBox(this);
    m_revision->setObjectName("mergeRevision");
    m_revision->setEditable(true);
    m_revision->setInsertPolicy(QComboBox::NoInsert);
    m_revision->addItems(revisions);
    form->addRow(tr("Revision:"), m_revision);
    layout->addLayout(form);
    m_count = new QLabel(this);
    m_count->setObjectName("mergeCount");
    layout->addWidget(m_count);
    m_files = new QListWidget(this);
    m_files->setObjectName("mergeFiles");
    layout->addWidget(m_files);
    if (!unsaved.isEmpty()) {
        QLabel* note = new QLabel(tr("Saved before the merge, with unsaved edits: %1").arg(unsaved.join(", ")), this);
        note->setObjectName("mergeUnsaved");
        note->setWordWrap(true);
        layout->addWidget(note);
    }
    m_error = new QLabel(this);
    m_error->setObjectName("mergeError");
    m_error->setWordWrap(true);
    m_error->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_error->hide();
    layout->addWidget(m_error);
    QHBoxLayout* compares = new QHBoxLayout();
    m_theirsButton = new QPushButton(tr("Their Changes"), this);
    m_theirsButton->setObjectName("mergeTheirChanges");
    m_theirsButton->setToolTip(tr("The file in the merge base against the file in the revision"));
    m_mineButton = new QPushButton(tr("Compare with Mine"), this);
    m_mineButton->setObjectName("mergeCompareMine");
    m_mineButton->setToolTip(tr("The tab of the file against the file in the revision"));
    compares->addWidget(m_theirsButton);
    compares->addWidget(m_mineButton);
    compares->addStretch(1);
    layout->addLayout(compares);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_mergeButton = buttons->addButton(tr("Merge"), QDialogButtonBox::AcceptRole);
    layout->addWidget(buttons);
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(PREVIEW_DELAY_MS);
    connect(m_timer, &QTimer::timeout, this, &MergeDialog::updatePreview);
    connect(m_revision, &QComboBox::editTextChanged, m_timer, static_cast<void (QTimer::*)()>(&QTimer::start));
    connect(m_files, &QListWidget::itemSelectionChanged, this, &MergeDialog::updateButtons);
    connect(m_files, &QListWidget::itemDoubleClicked, this, [this]() { compareSelected(false); });
    connect(m_theirsButton, &QPushButton::clicked, this, [this]() { compareSelected(false); });
    connect(m_mineButton, &QPushButton::clicked, this, [this]() { compareSelected(true); });
    connect(buttons, &QDialogButtonBox::accepted, this, &MergeDialog::tryMerge);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updatePreview();
}

QString MergeDialog::revision() const
{
    return m_revision->currentText().trimmed();
}

QString MergeDialog::countText() const
{
    return m_count->text();
}

QString MergeDialog::errorText() const
{
    return m_error->isHidden() ? QString() : m_error->text();
}

QStringList MergeDialog::fileRows() const
{
    QStringList rows;
    for (int i = 0; i < m_files->count(); i++) rows << m_files->item(i)->text();
    return rows;
}

void MergeDialog::updatePreview()
{
    m_timer->stop();
    QString rev = revision();
    m_shown = rev;
    m_files->clear();
    m_error->hide();
    m_mergeable = false;
    int commits = 0;
    QVector<ChangedFile> files;
    QString error;
    if (rev.isEmpty()) {
        m_count->setText(tr("No revision"));
    } else if (!m_look || !m_look(rev, &commits, &files, &error)) {
        m_count->setText(error);
    } else {
        m_mergeable = commits > 0;
        m_count->setText(commits == 0 ? tr("Already merged") :
                         commits == 1 ? tr("1 commit to merge") : tr("%1 commits to merge").arg(commits));
        // a file the branch changed too may conflict (EDIT-GIT-28)
        for (const ChangedFile& f : files) {
            QString path = f.oldPath.isEmpty() ? f.path : f.oldPath + RENAME_ARROW + f.path;
            QListWidgetItem* item = new QListWidgetItem(QString("%1 %2  %3").arg(f.both ? BOTH_MARK : QString(" "),
                                                                                QString(f.letter), path), m_files);
            item->setData(Qt::UserRole, f.path);
            if (f.both) item->setToolTip(tr("The branch changed it too: a conflict is possible"));
        }
    }
    updateButtons();
}

void MergeDialog::updateButtons()
{
    bool one = m_files->selectedItems().size() == 1;
    m_theirsButton->setEnabled(one);
    m_mineButton->setEnabled(one);
    m_mergeButton->setEnabled(m_mergeable && m_shown == revision());
}

void MergeDialog::compareSelected(bool mine)
{
    QList<QListWidgetItem*> items = m_files->selectedItems();
    if (items.size() != 1 || !m_compare) return;
    m_compare(m_shown, items.first()->data(Qt::UserRole).toString(), mine);
}

void MergeDialog::tryMerge()
{
    // the revision as typed last, its preview first
    if (m_shown != revision()) updatePreview();
    if (!m_mergeable) return;
    QString error;
    if (m_merge && !m_merge(m_shown, &error)) {
        m_error->setText(error);
        m_error->show();
        return;
    }
    accept();
}
