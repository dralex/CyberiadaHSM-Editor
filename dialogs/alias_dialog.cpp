/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The name an author gives an event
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
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "alias_dialog.h"

AliasDialog::AliasDialog(Kind kind, const QString& name, const QString& event, const QStringList& events,
                         const Problem& problem, const Triggers& triggers, QWidget* parent):
    QDialog(parent), m_problem(problem), m_triggers(triggers)
{
    setObjectName("aliasDialog");
    setWindowTitle(kind == addAlias ? tr("Add Alias") : kind == renameAlias ? tr("Rename Alias") : tr("Change Event"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    QFormLayout* form = new QFormLayout();
    m_name = new QLineEdit(name, this);
    m_name->setObjectName("aliasName");
    m_name->setEnabled(kind != changeEvent);
    m_name->selectAll();
    form->addRow(tr("Name:"), m_name);
    m_event = new QComboBox(this);
    m_event->setObjectName("aliasEvent");
    m_event->setEditable(true);
    m_event->addItems(events);
    m_event->setEditText(event);
    m_event->setEnabled(kind != renameAlias);
    m_event->completer()->setCompletionMode(QCompleter::PopupCompletion);
    m_event->completer()->setFilterMode(Qt::MatchContains);
    form->addRow(tr("Event:"), m_event);
    layout->addLayout(form);
    if (kind == addAlias) {
        m_use = new QCheckBox(this);
        m_use->setObjectName("aliasUse");
        m_use->setChecked(true);
        layout->addWidget(m_use);
    }
    m_reason = new QLabel(this);
    m_reason->setObjectName("aliasReason");
    m_reason->setWordWrap(true);
    layout->addWidget(m_reason);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_accept = buttons->addButton(kind == addAlias ? tr("Add") : kind == renameAlias ? tr("Rename") : tr("Change"),
                                  QDialogButtonBox::AcceptRole);
    layout->addWidget(buttons);
    connect(m_name, &QLineEdit::textChanged, this, &AliasDialog::update);
    connect(m_event, &QComboBox::editTextChanged, this, &AliasDialog::update);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (kind == changeEvent) m_event->setFocus();
    update();
}

QString AliasDialog::name() const
{
    return m_name->text().trimmed();
}

QString AliasDialog::event() const
{
    return m_event->currentText().trimmed();
}

bool AliasDialog::use() const
{
    return m_use && m_use->isChecked() && m_use->isEnabled();
}

QString AliasDialog::problemText() const
{
    return m_reason->text();
}

void AliasDialog::update()
{
    // a field not filled in yet is no mistake
    const bool filled = !name().isEmpty() && !event().isEmpty();
    const QString reason = filled && m_problem ? m_problem(name(), event()) : QString();
    m_reason->setText(reason);
    m_accept->setEnabled(filled && reason.isEmpty());
    if (!m_use) return;
    const int count = m_triggers ? m_triggers(event()) : 0;
    m_use->setEnabled(count > 0);
    m_use->setText(count == 0 ? tr("No trigger has the event")
                   : count == 1 ? tr("Use it in the trigger of the event")
                                : tr("Use it in the %n triggers of the event", nullptr, count));
}
