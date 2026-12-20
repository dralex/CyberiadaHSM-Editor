/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The new port dialog: the id and the use of a pin of a board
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

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

#include "new_port_dialog.h"

NewPortDialog::NewPortDialog(const QString& pin, const QString& id, const QList<PortUse>& uses,
                             const QString& note, const Create& create, QWidget* parent):
    QDialog(parent), m_create(create)
{
    setObjectName("newPortDialog");
    setWindowTitle(tr("New Port"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    QFormLayout* form = new QFormLayout();
    form->addRow(tr("Pin:"), new QLabel(pin, this));
    m_id = new QLineEdit(id, this);
    m_id->setObjectName("portId");
    m_id->selectAll();
    form->addRow(tr("Id:"), m_id);
    QVBoxLayout* list = new QVBoxLayout();
    m_uses = new QButtonGroup(this);
    for (const PortUse& use : uses) {
        QRadioButton* button = new QRadioButton(use.title, this);
        button->setObjectName(use.type);
        button->setToolTip(use.problem.isEmpty() ? use.description : use.problem);
        button->setEnabled(use.problem.isEmpty());
        m_uses->addButton(button);
        list->addWidget(button);
        if (button->isEnabled() && !m_uses->checkedButton()) button->setChecked(true);
        if (use.problem.isEmpty()) continue;
        QLabel* reason = new QLabel(use.problem, this);
        reason->setWordWrap(true);
        reason->setEnabled(false);
        list->addWidget(reason);
    }
    form->addRow(tr("Use:"), list);
    layout->addLayout(form);
    if (!note.isEmpty()) {
        QLabel* shared = new QLabel(note, this);
        shared->setObjectName("portNote");
        shared->setWordWrap(true);
        layout->addWidget(shared);
    }
    m_error = new QLabel(this);
    m_error->setObjectName("portError");
    m_error->setWordWrap(true);
    m_error->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_error->hide();
    layout->addWidget(m_error);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_add = buttons->addButton(tr("Add"), QDialogButtonBox::AcceptRole);
    layout->addWidget(buttons);
    connect(m_id, &QLineEdit::textChanged, this, &NewPortDialog::updateButtons);
    connect(buttons, &QDialogButtonBox::accepted, this, &NewPortDialog::tryCreate);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateButtons();
}

QString NewPortDialog::id() const
{
    return m_id->text().trimmed();
}

QString NewPortDialog::use() const
{
    const QAbstractButton* checked = m_uses->checkedButton();
    return checked ? checked->objectName() : QString();
}

QString NewPortDialog::errorText() const
{
    return m_error->isHidden() ? QString() : m_error->text();
}

void NewPortDialog::updateButtons()
{
    m_add->setEnabled(!id().isEmpty() && !use().isEmpty());
}

void NewPortDialog::tryCreate()
{
    if (!m_add->isEnabled()) return;
    QString error;
    if (m_create && !m_create(id(), use(), &error)) {
        m_error->setText(error);
        m_error->show();
        return;
    }
    accept();
}
