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

#ifndef CYBERIADA_MERGE_DIALOG
#define CYBERIADA_MERGE_DIALOG

#include <functional>
#include <QDialog>
#include <QStringList>
#include <QVector>

#include "repository_status.h"

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTimer;

// Merge... (EDIT-GIT-28, docs/GIT.md, The merge): the revision to merge into the branch, the
// commits and the files it brings, a file compared before the merge; non-modal, the merge is
// the caller's and a refusal keeps the dialog open
class MergeDialog: public QDialog {
Q_OBJECT
public:
    // what a revision brings: false with the reason for one git does not know
    using Look = std::function<bool(const QString& revision, int* commits, QVector<ChangedFile>* files,
                                    QString* error)>;
    // a file of the revision compared: their changes, or the tab of the file against it (mine)
    using Compare = std::function<void(const QString& revision, const QString& path, bool mine)>;
    // runs git, false with git's message
    using Merge = std::function<bool(const QString& revision, QString* error)>;

    MergeDialog(const QString& branch, const QStringList& revisions, const QStringList& unsaved,
                const Look& look, const Compare& compare, const Merge& merge, QWidget* parent = nullptr);

    QString      revision() const;
    QComboBox*   revisionBox() const { return m_revision; }
    QString      countText() const;
    QListWidget* fileList() const { return m_files; }
    // the rows of the files: the both-changed mark, the letter, the path
    QStringList  fileRows() const;
    QPushButton* mergeButton() const { return m_mergeButton; }
    QPushButton* theirsButton() const { return m_theirsButton; }
    QPushButton* mineButton() const { return m_mineButton; }
    QString      errorText() const;
    // the preview of the revision shown now, as the typing pauses
    void         updatePreview();

private:
    void         compareSelected(bool mine);
    void         updateButtons();
    void         tryMerge();

    Look         m_look;
    Compare      m_compare;
    Merge        m_merge;
    QString      m_shown;
    bool         m_mergeable = false;
    QComboBox*   m_revision;
    QLabel*      m_count;
    QListWidget* m_files;
    QLabel*      m_error;
    QPushButton* m_theirsButton;
    QPushButton* m_mineButton;
    QPushButton* m_mergeButton;
    QTimer*      m_timer;
};

#endif
