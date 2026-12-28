/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The table tab of a data description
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

#include <QEvent>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>
#include <QMenu>
#include <QTextBlock>
#include <QUndoStack>
#include <QVBoxLayout>

#include "data_document.h"
#include "code_editor.h"
#include "data_description.h"
#include "data_table_model.h"
#include "data_view.h"
#include "text_document.h"

// the widths of the columns a table opens with, in characters; the title takes the rest
static const int COLUMN_WIDTHS[DataTableModel::columnCount_] = { 21, 11, 0, 17, 8, 11, 11 };
// the title has it in a small window
static const int MIN_COLUMN_WIDTH = 7;

DataErrorBar::DataErrorBar(QWidget* parent): NoticeBar(parent)
{
    connect(addButton(tr("Show")), &QPushButton::clicked, this, &DataErrorBar::showRequested);
}

void DataErrorBar::setError(const QString& error)
{
    m_label->setText(error);
    setVisible(!error.isEmpty());
}

DataDocument::DataDocument(TextDocument* text, const ContextReader& reader, QObject* parent):
    EditorDocument(parent), m_text(text), m_data(text->data()), m_page(new QWidget), m_reader(reader)
{
    m_bar = new DataErrorBar(m_page);
    m_table = new DataTableModel(m_data, this);
    m_view = new DataView(m_table, m_page);
    QHeaderView* header = m_view->header();
    const int character = m_view->fontMetrics().averageCharWidth();
    header->setMinimumSectionSize(MIN_COLUMN_WIDTH * character);
    for (int c = 0; c < DataTableModel::columnCount_; c++) {
        if (COLUMN_WIDTHS[c]) header->resizeSection(c, COLUMN_WIDTHS[c] * character);
    }
    header->setStretchLastSection(false);
    header->setSectionResizeMode(DataTableModel::columnTitle, QHeaderView::Stretch);
    header->setSectionsMovable(false);
    QVBoxLayout* layout = new QVBoxLayout(m_page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_bar);
    layout->addWidget(m_view);
    m_page->setFocusProxy(m_view);
    m_view->installEventFilter(this);

    connect(m_text, &EditorDocument::titleChanged, this, &DataDocument::projectChanged);
    connect(m_text, &EditorDocument::titleChanged, this, &EditorDocument::titleChanged);
    connect(m_text, &EditorDocument::readOnlyChanged, this, &EditorDocument::readOnlyChanged);
    connect(m_text, &EditorDocument::diskStatusChanged, this, &EditorDocument::diskStatusChanged);
    connect(m_data, &DataDescription::changed, this, &DataDocument::descriptionChanged);
    connect(m_text->undoStack(), &QUndoStack::indexChanged, this, [this]() {
        setMarks(QList<DataMark>());
        // an undo shows at once, the typing in the other tab when it rests
        if (m_view->isVisible()) m_data->refresh();
    });
    connect(m_view, &DataView::stateChanged, this, &DataDocument::viewChanged);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_view, &QWidget::customContextMenuRequested, this, &DataDocument::showMenu);
    connect(m_view, &DataView::programActivated, this, &DataDocument::programActivated);
    connect(m_bar, &DataErrorBar::showRequested, this, &DataDocument::showErrorRequested);
    descriptionChanged();
}

DataDocument::~DataDocument()
{
    m_text->disconnect(this);
    m_text->undoStack()->disconnect(this);
    m_data->disconnect(this);
    // the view before its model
    delete m_page;
}

EditorDocument* DataDocument::source() const
{
    return m_text;
}

QString DataDocument::title() const
{
    return m_text->title();
}

QString DataDocument::filePath() const
{
    return m_text->filePath();
}

bool DataDocument::isClean() const
{
    return m_text->isClean();
}

bool DataDocument::isEditable() const
{
    return m_data->isEditable();
}

bool DataDocument::save(QString* error)
{
    m_view->commitEdit();
    return m_text->save(error);
}

bool DataDocument::reload(QString* error)
{
    const bool ok = m_text->reload(error);
    m_data->refresh();
    return ok;
}

bool DataDocument::followFile(const QString& path, QString* error)
{
    return m_text->followFile(path, error);
}

QUndoStack* DataDocument::undoStack() const
{
    return m_text->undoStack();
}

void DataDocument::descriptionChanged()
{
    const JsonCheck& check = m_data->error();
    m_bar->setError(m_data->isValid() ? QString() : tr("The text is not valid JSON, line %1: %2").arg(check.line).arg(check.message));
    m_view->setFolder(m_text->baseDir());
    projectChanged();
}

void DataDocument::projectChanged()
{
    m_contextOld = true;
    if (m_view->isVisible()) readContext();
}

void DataDocument::readContext()
{
    m_contextOld = false;
    m_table->setContext(m_reader(m_data->model(), filePath()));
}

bool DataDocument::showName(const QString& name)
{
    if (m_contextOld) readContext();
    for (int i = 0; i < m_table->rowCount(); i++) {
        const QModelIndex group = m_table->index(i, 0);
        if (m_table->row(group)->kind != DataTableModel::rowNames) continue;
        for (int j = 0; j < m_table->rowCount(group); j++) {
            const QModelIndex cell = m_table->index(j, DataTableModel::columnKind, group);
            if (m_table->row(cell)->key != name) continue;
            m_view->showCell(cell);
            return true;
        }
    }
    return false;
}

void DataDocument::refresh()
{
    m_data->refresh();
    readContext();
}

bool DataDocument::eventFilter(QObject* object, QEvent* event)
{
    if (object == m_view && event->type() == QEvent::Show) {
        m_data->refresh();
        if (m_contextOld) readContext();
    }
    return EditorDocument::eventFilter(object, event);
}

int DataDocument::positionOf(int line, int column) const
{
    const QTextBlock block = m_text->editor()->document()->findBlockByNumber(line - 1);
    return block.isValid() ? block.position() + qBound(0, column - 1, block.length() - 1) : -1;
}

bool DataDocument::showPlace(int line, int column)
{
    m_data->refresh();
    if (!m_data->isValid()) return false;
    const QModelIndex cell = m_table->indexAt(positionOf(line, column));
    m_view->showCell(cell);
    return cell.isValid();
}

bool DataDocument::currentPlace(int* line, int* column) const
{
    const QModelIndex cell = m_view->currentIndex();
    const DataRow* row = m_table->row(cell);
    if (!row || !m_data->isValid()) return false;
    int position = row->cells.at(cell.column()).place;
    for (QModelIndex entry = cell; position < 0 && entry.isValid(); entry = entry.parent()) position = m_table->row(entry)->begin;
    if (position < 0) return false;
    const QTextBlock block = m_text->editor()->document()->findBlock(position);
    *line = block.blockNumber() + 1;
    *column = position - block.position() + 1;
    return true;
}

void DataDocument::setMarks(const QList<DataMark>& marks)
{
    QHash<int, QString> places;
    for (const DataMark& m : marks) {
        QString& text = places[positionOf(m.line, m.column)];
        text += (text.isEmpty() ? QString() : QString("\n")) + m.message;
    }
    m_table->setMarks(places);
}

QString DataDocument::measuredAt(const QModelIndex& index) const
{
    QModelIndex at = index;
    while (at.parent().isValid()) at = at.parent();
    const DataRow* row = at.isValid() ? m_table->row(at) : nullptr;
    const DataQuantity* q = row && row->kind == DataTableModel::rowQuantity ? m_data->model().quantity(row->key) : nullptr;
    return q && q->kind == DATA_KIND_MEASURED ? q->id : QString();
}

void DataDocument::showMenu(const QPoint& position)
{
    const QString quantity = measuredAt(m_view->indexAt(position));
    if (quantity.isEmpty()) return;
    QMenu menu(m_view);
    QAction* calibrate = menu.addAction(tr("Calibrate..."));
    calibrate->setEnabled(isEditable());
    if (menu.exec(m_view->viewport()->mapToGlobal(position)) == calibrate) emit calibrateRequested(quantity);
}

bool DataDocument::canRemove() const
{
    return m_table->canRemove(m_view->selectionModel()->selectedRows());
}

bool DataDocument::removeSelected(QString* error)
{
    return m_table->remove(m_view->selectionModel()->selectedRows(), error);
}
