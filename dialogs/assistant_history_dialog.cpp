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

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "assistant_history_dialog.h"

#define COLUMNS_WIDTH  70
#define ROWS_HEIGHT    20

AssistantHistoryDialog::AssistantHistoryDialog(const AssistantStore& store, QWidget* parent):
    QDialog(parent), m_store(store)
{
    setWindowTitle(tr("Earlier Dialogs"));
    QVBoxLayout* layout = new QVBoxLayout(this);
    m_list = new QTreeWidget(this);
    m_list->setObjectName("assistantHistoryList");
    m_list->setRootIsDecorated(false);
    m_list->setHeaderLabels(QStringList() << tr("Dialog") << tr("Time"));
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    layout->addWidget(m_list);
    QHBoxLayout* buttons = new QHBoxLayout();
    layout->addLayout(buttons);
    auto add = [&](const char* name, const QString& text) {
        QPushButton* button = new QPushButton(text, this);
        button->setObjectName(name);
        buttons->addWidget(button);
        return button;
    };
    m_open = add("assistantOpenButton", tr("Open"));
    m_open->setDefault(true);
    m_add = add("assistantAddDialogButton", tr("Add to the Current Dialog"));
    m_save = add("assistantSaveButton", tr("Save as Markdown..."));
    m_delete = add("assistantDeleteButton", tr("Delete"));
    for (QPushButton* button: { m_add, m_save, m_delete }) button->setAutoDefault(false);
    buttons->addStretch(1);
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->addWidget(box);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_open, &QPushButton::clicked, this, [this]() { choose(choiceOpen); });
    connect(m_add, &QPushButton::clicked, this, [this]() { choose(choiceAdd); });
    connect(m_save, &QPushButton::clicked, this, &AssistantHistoryDialog::saveMarkdown);
    connect(m_delete, &QPushButton::clicked, this, &AssistantHistoryDialog::removeCurrent);
    connect(m_list, &QTreeWidget::itemActivated, this, [this]() { choose(choiceOpen); });
    fill();
    resize(fontMetrics().averageCharWidth() * COLUMNS_WIDTH, fontMetrics().height() * ROWS_HEIGHT);
}

QString AssistantHistoryDialog::currentId() const
{
    return m_list->currentItem() ? m_list->currentItem()->data(0, Qt::UserRole).toString() : QString();
}

void AssistantHistoryDialog::fill()
{
    m_list->clear();
    const QList<AssistantStore::Entry> entries = m_store.list();
    for (const AssistantStore::Entry& e: entries) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_list);
        item->setText(0, e.title);
        item->setToolTip(0, e.title);
        item->setText(1, QLocale().toString(e.time, QLocale::ShortFormat));
        item->setData(0, Qt::UserRole, e.id);
    }
    m_list->setCurrentItem(m_list->topLevelItem(0));
    for (QPushButton* button: { m_open, m_add, m_save, m_delete }) button->setEnabled(!entries.isEmpty());
}

void AssistantHistoryDialog::choose(Choice choice)
{
    if (currentId().isEmpty()) return;
    m_choice = choice;
    accept();
}

void AssistantHistoryDialog::saveMarkdown()
{
    AssistantDialog dialog;
    if (!m_store.load(currentId(), &dialog)) {
        QMessageBox::warning(this, windowTitle(), tr("The dialog cannot be read"));
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, tr("Save as Markdown"), QString(), tr("Markdown (*.md)"));
    if (path.isEmpty()) return;
    if (!path.contains('.')) path += ".md";
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(dialog.toMarkdown().toUtf8()) < 0 || !file.commit()) {
        QMessageBox::warning(this, windowTitle(), tr("%1 cannot be written").arg(path));
    }
}

void AssistantHistoryDialog::removeCurrent()
{
    const QString id = currentId();
    if (QMessageBox::question(this, windowTitle(), tr("Delete the dialog \"%1\"?").arg(m_list->currentItem()->text(0))) !=
        QMessageBox::Yes) {
        return;
    }
    m_store.remove(id);
    fill();
}
