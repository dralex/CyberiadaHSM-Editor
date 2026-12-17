/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Properties dock of a data description: the whole file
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

#include <QHeaderView>
#include <QMenu>
#include <QVBoxLayout>

#include "data_properties_view.h"
#include "data_description.h"
#include "data_stores_model.h"
#include "data_view.h"
#include "text_document.h"

DataPropertiesView::DataPropertiesView(QWidget* parent): QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
}

DataDescription* DataPropertiesView::description() const
{
    return m_description;
}

void DataPropertiesView::setDescription(DataDescription* description)
{
    if (m_description == description && !m_view == !description) return;
    delete m_view;
    m_view = nullptr;
    delete m_model;
    m_model = nullptr;
    m_description = description;
    if (!description) return;
    m_model = new DataStoresModel(description, this);
    m_view = new DataView(m_model, this);
    m_view->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    const TextDocument* text = description->document();
    m_view->setFolder(text->baseDir());
    connect(text, &EditorDocument::titleChanged, m_view, [this, text]() { m_view->setFolder(text->baseDir()); });
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->expandAll();
    connect(m_view, &QWidget::customContextMenuRequested, this, &DataPropertiesView::contextMenu);
    connect(m_view, &DataView::stateChanged, this, &DataPropertiesView::stateChanged);
    connect(m_view, &DataView::deleteRequested, this, &DataPropertiesView::removeStore);
    // a new store shows its fields
    connect(m_model, &QAbstractItemModel::rowsInserted, m_view, &QTreeView::expandAll);
    layout()->addWidget(m_view);
}

void DataPropertiesView::removeStore()
{
    const QString store = m_model->storeOf(m_view->currentIndex());
    QString error;
    if (m_model->canRemove(store)) m_model->remove(store, &error);
}

void DataPropertiesView::contextMenu(const QPoint& position)
{
    const QString store = m_model->storeOf(m_view->indexAt(position));
    if (store.isEmpty()) return;
    QMenu menu(this);
    QAction* makeDefault = menu.addAction(tr("Make Default"));
    makeDefault->setEnabled(m_model->canMakeDefault(store));
    QAction* remove = menu.addAction(tr("Remove"));
    remove->setEnabled(m_model->canRemove(store));
    const QAction* chosen = menu.exec(m_view->viewport()->mapToGlobal(position));
    QString error;
    if (chosen == makeDefault) m_model->makeDefault(store, &error);
    else if (chosen == remove) m_model->remove(store, &error);
}
