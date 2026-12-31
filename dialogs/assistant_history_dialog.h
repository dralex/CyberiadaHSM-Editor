/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The dialogs with the language models kept earlier (docs/ASSISTANT.md)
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

#ifndef ASSISTANT_HISTORY_DIALOG_H
#define ASSISTANT_HISTORY_DIALOG_H

#include <QDialog>

#include "assistant_dialog.h"

class QPushButton;
class QTreeWidget;

// the list of the dialogs (EDIT-LLM-4): one is opened, given to the current dialog, written as
// Markdown or deleted
class AssistantHistoryDialog : public QDialog
{
    Q_OBJECT

public:
    enum Choice { choiceNone, choiceOpen, choiceAdd };

    explicit AssistantHistoryDialog(const AssistantStore& store, QWidget* parent = nullptr);

    Choice       choice() const { return m_choice; }
    QString      currentId() const;
    QTreeWidget* list() const { return m_list; }

private:
    void         fill();
    void         choose(Choice choice);
    void         saveMarkdown();
    void         removeCurrent();

    AssistantStore m_store;
    QTreeWidget*   m_list;
    QPushButton*   m_open;
    QPushButton*   m_add;
    QPushButton*   m_save;
    QPushButton*   m_delete;
    Choice         m_choice = choiceNone;
};

#endif
