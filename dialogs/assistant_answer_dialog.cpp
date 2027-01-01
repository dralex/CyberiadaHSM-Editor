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

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "assistant_answer_dialog.h"
#include "assistant_loop.h"

AssistantAnswerDialog::AssistantAnswerDialog(AssistantLoop* loop, const QString& plugin, const QString& question,
                                             const QStringList& choices, QWidget* parent):
    QDialog(parent), m_loop(loop), m_question(question), m_choices(choices)
{
    setWindowTitle(tr("%1 asks").arg(plugin));
    QVBoxLayout* layout = new QVBoxLayout(this);
    QLabel* text = new QLabel(question, this);
    // it comes from the plugin
    text->setTextFormat(Qt::PlainText);
    text->setWordWrap(true);
    layout->addWidget(text);
    if (choices.isEmpty()) {
        m_edit = new QPlainTextEdit(this);
        m_edit->setObjectName("answerEdit");
        m_edit->setTabChangesFocus(true);
        connect(m_edit, &QPlainTextEdit::textChanged, this, &AssistantAnswerDialog::updateButtons);
        layout->addWidget(m_edit);
    } else {
        m_choice = new QComboBox(this);
        m_choice->setObjectName("answerChoice");
        m_choice->addItems(choices);
        layout->addWidget(m_choice);
    }
    m_note = new QLabel(this);
    m_note->setObjectName("answerNote");
    m_note->setTextFormat(Qt::PlainText);
    m_note->setWordWrap(true);
    m_note->hide();
    layout->addWidget(m_note);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_propose = buttons->addButton(tr("Propose an Answer"), QDialogButtonBox::ActionRole);
    m_propose->setObjectName("answerPropose");
    m_send = buttons->addButton(tr("Send"), QDialogButtonBox::AcceptRole);
    m_send->setObjectName("answerSend");
    layout->addWidget(buttons);
    connect(m_propose, &QPushButton::clicked, this, &AssistantAnswerDialog::propose);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_loop, &AssistantLoop::answerCame, this, &AssistantAnswerDialog::setProposal);
    connect(m_loop, &AssistantLoop::changed, this, &AssistantAnswerDialog::updateButtons);
    updateButtons();
}

AssistantAnswerDialog::~AssistantAnswerDialog()
{
    m_loop->disconnect(this);
    if (m_asked) m_loop->stop();
}

QString AssistantAnswerDialog::answer() const
{
    return m_choice ? m_choice->currentText() : m_edit->toPlainText().trimmed();
}

void AssistantAnswerDialog::propose()
{
    QString question = m_question;
    if (!m_choices.isEmpty()) question += "\n\n- " + m_choices.join("\n- ");
    QString error;
    m_asked = m_loop->proposeAnswer(question, &error);
    m_note->setText(m_asked ? tr("The model is asked...") : error);
    m_note->show();
    updateButtons();
}

void AssistantAnswerDialog::setProposal(const QString& text, const QString& error)
{
    m_asked = false;
    QString note = error;
    if (error.isEmpty() && m_edit) m_edit->setPlainText(text);
    if (error.isEmpty() && m_choice) {
        const int index = m_choice->findText(text, Qt::MatchFixedString);
        if (index >= 0) m_choice->setCurrentIndex(index);
        else note = tr("The model proposed none of the choices: %1").arg(text);
    }
    m_note->setText(note);
    m_note->setVisible(!note.isEmpty());
    updateButtons();
}

void AssistantAnswerDialog::updateButtons()
{
    m_propose->setEnabled(!m_loop->isRunning() && !m_loop->profile().model.isEmpty());
    m_send->setEnabled(m_choice || !answer().isEmpty());
}
