/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Records tab of a project: the list of the records and their plot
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

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QUndoStack>
#include <QVBoxLayout>

#include "records_document.h"
#include "cyberiada_constants.h"
#include "record_plot.h"

// the list and the plot share the page in halves, more than any window has
static const int HALF_SIZE = 10000;

void RecordListView::keyPressEvent(QKeyEvent* event)
{
    const QModelIndex index = currentIndex();
    if (index.isValid() && event->key() == Qt::Key_Space) emit tickRequested(index.row());
    else if (index.isValid() && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) emit openRequested(index.row());
    else QTableView::keyPressEvent(event);
}

RecordsDocument::RecordsDocument(const QString& projectFile, QObject* parent):
    EditorDocument(parent), m_projectFile(projectFile), m_list(new RecordList(this)), m_undo(new QUndoStack(this)),
    m_page(new QWidget)
{
    QSplitter* splitter = new QSplitter(Qt::Horizontal, m_page);
    m_view = new RecordListView(splitter);
    m_view->setObjectName("recordList");
    m_view->setModel(m_list);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setShowGrid(false);
    m_view->setAlternatingRowColors(true);
    m_view->verticalHeader()->hide();
    m_view->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_view->verticalHeader()->setDefaultSectionSize(m_view->verticalHeader()->minimumSectionSize());
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->horizontalHeader()->setHighlightSections(false);
    m_view->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    QWidget* right = new QWidget(splitter);
    m_plotView = new RecordPlot(right);
    m_plotView->setObjectName("recordPlot");
    m_x = new QComboBox(right);
    m_x->setObjectName("recordAxisX");
    m_y = new QComboBox(right);
    m_y->setObjectName("recordAxisY");
    m_draw = new QComboBox(right);
    m_draw->setObjectName("recordDraw");
    // in the order of PlotOptions::Draw
    m_draw->addItems(QStringList() << tr("lines") << tr("points") << tr("histogram"));
    m_fit = new QPushButton(tr("Fit"), right);
    m_fit->setToolTip(tr("Show everything (a double click of the plot)"));
    m_calibrate = new QPushButton(tr("Calibrate..."), right);
    m_calibrate->setObjectName("recordCalibrate");
    m_calibrate->setToolTip(tr("Find the quantities of a law of the ontology by a reference instrument"));
    for (QComboBox* box : { m_x, m_y }) box->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    QHBoxLayout* controls = new QHBoxLayout;
    controls->addWidget(new QLabel(tr("X"), right));
    controls->addWidget(m_x);
    controls->addWidget(new QLabel(tr("Y"), right));
    controls->addWidget(m_y);
    controls->addWidget(m_draw);
    controls->addWidget(m_fit);
    controls->addStretch();
    controls->addWidget(m_calibrate);
    QVBoxLayout* column = new QVBoxLayout(right);
    column->addWidget(m_plotView, 1);
    column->addLayout(controls);

    splitter->setSizes(QList<int>() << HALF_SIZE << HALF_SIZE);
    QVBoxLayout* layout = new QVBoxLayout(m_page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);
    m_page->setFocusProxy(m_view);
    m_timer.setSingleShot(true);
    m_timer.setInterval(PLOT_REFRESH_MS);
    connect(&m_timer, &QTimer::timeout, m_list, &RecordList::refresh);
    connect(m_list, &RecordList::drawnChanged, this, &RecordsDocument::updatePlot);
    connect(m_list, &RecordList::dataChanged, this, &RecordsDocument::currentChanged);
    connect(m_view->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &RecordsDocument::currentChanged);
    connect(m_view, &RecordListView::tickRequested, this, [this](int row) {
        m_list->setDrawn(row, !m_list->items().at(row).isDrawn());
    });
    connect(m_view, &RecordListView::openRequested, this, &RecordsDocument::open);
    // a double click of the tick is two clicks of it
    connect(m_view, &QTableView::doubleClicked, this, [this](const QModelIndex& index) {
        if (index.column() != RecordList::columnDraw) open(index.row());
    });
    for (QComboBox* box : { m_x, m_y, m_draw }) {
        connect(box, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, &RecordsDocument::axisChosen);
    }
    connect(m_fit, &QPushButton::clicked, m_plotView, &RecordPlot::fit);
    connect(m_calibrate, &QPushButton::clicked, this, [this]() {
        const QList<PlotSource> drawn = m_list->drawn();
        emit calibrateRequested(drawn.isEmpty() ? QString() : drawn.first().id);
    });
    updatePlot();
}

RecordsDocument::~RecordsDocument()
{
    // the views before their model
    delete m_page;
}

void RecordsDocument::read(const QString& title, const DataModel& model, const RecordList::Stores& stores,
                           const RecordList::Changes& changes)
{
    const RecordItem* item = currentItem();
    const QString name = item ? item->name() : QString();
    m_model = model;
    m_list->read(stores, changes);
    if (!m_wasRead) {
        for (int i = 0; i < m_list->items().size(); i++) {
            if (!m_list->items().at(i).record.rows()) continue;
            m_list->setDrawn(i, true);
            break;
        }
        m_view->resizeColumnsToContents();
    }
    m_wasRead = true;
    const int row = name.isEmpty() ? 0 : qMax(0, m_list->find(name));
    if (row < m_list->items().size()) m_view->setCurrentIndex(m_list->index(row, RecordList::columnProgram));
    if (title != m_title) {
        m_title = title;
        emit titleChanged();
    }
}

void RecordsDocument::begin(const QString& store, const QString& id, const QString& file, const Record& record)
{
    m_list->begin(store, id, file, record);
}

void RecordsDocument::append(const RecordEntry& entry)
{
    m_list->append(entry);
    if (!m_timer.isActive()) m_timer.start();
}

void RecordsDocument::end()
{
    m_timer.stop();
    m_list->end();
}

const RecordItem* RecordsDocument::currentItem() const
{
    const int row = m_view->currentIndex().row();
    return row >= 0 && row < m_list->items().size() ? &m_list->items().at(row) : nullptr;
}

void RecordsDocument::open(int row)
{
    const QString file = m_list->items().at(row).file;
    if (!file.isEmpty()) emit openRequested(file);
}

void RecordsDocument::updatePlot()
{
    const QList<PlotSource> sources = m_list->drawn();
    const QList<PlotAxis> axes = Plot::axes(sources, m_model);
    m_axes.clear();
    for (const PlotAxis& axis : axes) m_axes << axis.key;
    if (!axes.isEmpty() && !m_axes.contains(m_options.y)) {
        // of the first with rows
        PlotOptions proposed;
        for (int i = 0; i < sources.size() && proposed.y.isEmpty(); i++) proposed = Plot::proposed(*sources.at(i).record);
        m_options.x = proposed.x;
        m_options.y = proposed.y;
    } else if (!axes.isEmpty() && !m_options.x.isEmpty() && !m_axes.contains(m_options.x)) {
        m_options.x.clear();
    }
    showAxes(axes);
    m_plot = Plot::make(sources, m_options, m_model);
    m_plotView->setPlot(m_plot);
    m_fit->setEnabled(!m_plot.isEmpty());
    emit plotChanged();
}

void RecordsDocument::showAxes(const QList<PlotAxis>& axes)
{
    for (QComboBox* box : { m_x, m_y }) {
        box->clear();
        if (box == m_x && !axes.isEmpty()) box->addItem(tr("the row"), QString());
        for (const PlotAxis& axis : axes) {
            box->addItem(axis.text(), axis.key);
            box->setItemData(box->count() - 1, axis.title, Qt::ToolTipRole);
        }
        box->setCurrentIndex(box->findData(box == m_x ? m_options.x : m_options.y));
        box->setEnabled(!axes.isEmpty());
    }
    // the values alone are counted
    if (m_options.draw == PlotOptions::histogram) m_x->setEnabled(false);
    m_draw->setCurrentIndex(m_options.draw);
}

void RecordsDocument::axisChosen()
{
    PlotOptions options;
    options.x = m_x->currentData().toString();
    options.y = m_y->currentData().toString();
    options.draw = PlotOptions::Draw(m_draw->currentIndex());
    QString error;
    setOptions(options, &error);
}

bool RecordsDocument::setOptions(const PlotOptions& options, QString* error)
{
    for (const QString& key : { options.x, options.y }) {
        // the axes stay for a record without rows
        if (key.isEmpty() || key == m_options.x || key == m_options.y || m_axes.contains(key)) continue;
        *error = m_axes.isEmpty() ? tr("no record with rows is drawn")
                                  : tr("the records have no %1, only %2").arg(key, m_axes.join(", "));
        return false;
    }
    m_options = options;
    updatePlot();
    return true;
}
