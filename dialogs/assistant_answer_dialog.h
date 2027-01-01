/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Answer to a Question of a Plugin Dialog
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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

#ifndef ASSISTANT_ANSWER_DIALOG_H
#define ASSISTANT_ANSWER_DIALOG_H

#include <QDialog>

class AssistantLoop;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

// the question of a session on its card (EDIT-LLM-41): the choices or a field, filled in by the
// model when asked to, sent by the user
class AssistantAnswerDialog: public QDialog {
Q_OBJECT
public:
    AssistantAnswerDialog(AssistantLoop* loop, const QString& plugin, const QString& question,
                          const QStringList& choices, QWidget* parent = nullptr);
    ~AssistantAnswerDialog();

    QString         answer() const;

private:
    void            propose();
    void            setProposal(const QString& text, const QString& error);
    void            updateButtons();

    AssistantLoop*  m_loop;
    QString         m_question;
    QStringList     m_choices;
    QPlainTextEdit* m_edit = nullptr;
    QComboBox*      m_choice = nullptr;
    QLabel*         m_note;
    QPushButton*    m_propose;
    QPushButton*    m_send;
    bool            m_asked = false;
};

#endif
