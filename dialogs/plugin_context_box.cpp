/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The context row of a plugin dialog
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

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "plugin_context_box.h"

// the rows seen of the list
#define CONTEXT_ROWS 4

PluginContextBox::PluginContextBox(const PluginContextChoice& choice, const QString& project, const QString& projectName,
                                   bool edits, QWidget* parent):
    QWidget(parent), m_items(choice.items), m_folder(project)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("The plugin gets"), this));
    m_list = new QListWidget(this);
    m_list->setObjectName("contextList");
    m_list->setFixedHeight(m_list->fontMetrics().lineSpacing() * (CONTEXT_ROWS + 1));
    layout->addWidget(m_list);
    QHBoxLayout* row = new QHBoxLayout();
    QPushButton* add = new QPushButton(tr("Add Files..."), this);
    m_assistant = new QPushButton(tr("From the Assistant"), this);
    m_assistant->setToolTip(tr("The documents of the dialog and the dialog itself"));
    m_remove = new QPushButton(tr("Take Out"), this);
    row->addWidget(add);
    row->addWidget(m_assistant);
    row->addWidget(m_remove);
    row->addStretch();
    layout->addLayout(row);
    for (QPushButton* b: findChildren<QPushButton*>()) b->setAutoDefault(false);
    if (!project.isEmpty()) {
        m_project = new QCheckBox(tr("The files of the project %1").arg(projectName), this);
        m_project->setChecked(!choice.project.isEmpty());
        layout->addWidget(m_project);
    }
    if (edits) {
        QHBoxLayout* mode = new QHBoxLayout();
        m_mode = new QComboBox(this);
        // the order of AssistantDialog::Mode
        m_mode->addItems(QStringList() << tr("are not allowed") << tr("wait until you apply them") << tr("are made at once"));
        m_mode->setCurrentIndex(choice.mode);
        mode->addWidget(new QLabel(tr("Its changes"), this));
        mode->addWidget(m_mode);
        mode->addStretch();
        layout->addLayout(mode);
    }
    connect(add, &QPushButton::clicked, this, &PluginContextBox::filesRequested);
    connect(m_assistant, &QPushButton::clicked, this, &PluginContextBox::assistantRequested);
    connect(m_remove, &QPushButton::clicked, this, [this]() {
        const int at = m_list->currentRow();
        if (at < 0) return;
        m_items.removeAt(at);
        fill();
    });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int at) { m_remove->setEnabled(at >= 0); });
    fill();
}

void PluginContextBox::fill()
{
    m_list->clear();
    for (const AssistantItem& i: m_items) {
        m_list->addItem(i.title);
        m_list->item(m_list->count() - 1)->setToolTip(i.path);
    }
    m_remove->setEnabled(false);
}

void PluginContextBox::addItems(const QList<AssistantItem>& items)
{
    for (const AssistantItem& i: items) {
        bool known = false;
        for (const AssistantItem& own: m_items) {
            known = known || (own.kind == i.kind && own.path == i.path && own.tab == i.tab && own.elements == i.elements &&
                              own.text == i.text);
        }
        if (!known) m_items << i;
    }
    fill();
}

PluginContextChoice PluginContextBox::choice() const
{
    PluginContextChoice c;
    c.items = m_items;
    if (m_project && m_project->isChecked()) c.project = m_folder;
    if (m_mode) c.mode = AssistantDialog::Mode(m_mode->currentIndex());
    return c;
}
