/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The dialog of the data updated from the ontology (docs/DATA.md)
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
#include <QDialogButtonBox>
#include <QDir>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "data_update_dialog.h"
#include "data_edit.h"
#include "data_tree_model.h"
#include "data_view.h"
#include "si_units.h"

// no value
static const QString NO_VALUE = QString(QChar(0x2013));
// the rows of a table shown without a scroll bar
static const int ROWS_SHOWN = 10;
// the width of a text in characters, the rest is in the tooltip
static const int TEXT_CHARACTERS = 32;
// the least width of an edited cell
static const int CELL_CHARACTERS = 12;

DataUpdateDialog::DataUpdateDialog(const QList<OntologyRow>& rows, const ProjectFiles& files, const QString& notice,
                                   QWidget* parent):
    QDialog(parent), m_notice(notice)
{
    for (const OntologyRow& r : rows) (r.change == OntologyRow::added ? m_added : m_rows) << r;
    setObjectName("dataUpdateDialog");
    setWindowTitle(tr("Update Data from the Ontology"));
    QVBoxLayout* layout = new QVBoxLayout(this);

    QLabel* title = new QLabel(tr("Changes"), this);
    layout->addWidget(title);
    m_changes = makeTable("dataChanges", QStringList() << tr("Quantity") << tr("Change") << tr("Now") << tr("New")
                                                       << tr("Section") << tr("Data Description"));
    m_changes->setColumnHidden(changeFile, files.dataFiles().size() < 2);
    layout->addWidget(m_changes);
    m_changes->setItemDelegate(new DataCellDelegate(this));
    title->setVisible(!m_rows.isEmpty());
    m_changes->setVisible(!m_rows.isEmpty());

    QHBoxLayout* line = new QHBoxLayout();
    QLabel* heading = new QLabel(tr("New quantities"), this);
    QLabel* to = new QLabel(tr("Add to"), this);
    m_target = new QComboBox(this);
    m_target->setObjectName("dataTarget");
    to->setBuddy(m_target);
    line->addWidget(heading);
    line->addStretch();
    line->addWidget(to);
    line->addWidget(m_target);
    layout->addLayout(line);
    for (const ProjectDataFile& d : files.dataFiles()) {
        m_target->addItem(d.label, d.file);
        m_texts.insert(d.file, files.text(d.file));
    }
    m_new = makeTable("dataQuantities", QStringList() << tr("Symbol") << tr("Id") << tr("Title") << tr("Kind")
                                                      << tr("Value") << tr("Unit") << tr("Section"));
    // a cell is edited, not a row
    m_new->setAllColumnsShowFocus(false);
    m_new->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_new->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked |
                           QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    m_delegate = new DataCellDelegate(this);
    m_new->setItemDelegate(m_delegate);
    layout->addWidget(m_new);
    const bool added = !m_added.isEmpty();
    heading->setVisible(added);
    m_new->setVisible(added);
    to->setVisible(added && m_target->count() > 1);
    m_target->setVisible(added && m_target->count() > 1);

    m_status = new QLabel(this);
    m_status->setObjectName("dataUpdateStatus");
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_apply = buttons->addButton(tr("Apply"), QDialogButtonBox::AcceptRole);
    m_apply->setObjectName("dataUpdateApply");
    layout->addWidget(buttons);

    fillChanges();
    fillQuantities();
    fit(m_changes, m_rows.size());
    fit(m_new, m_added.size());
    int width = 0;
    for (QTreeWidget* table : { m_changes, m_new }) {
        if (!table->isHidden()) width = qMax(width, table->header()->length() + 2 * table->frameWidth() +
                                                    table->verticalScrollBar()->sizeHint().width());
    }
    const QMargins margins = layout->contentsMargins();
    resize(width + margins.left() + margins.right(), sizeHint().height());

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_changes, &QTreeWidget::itemChanged, this, &DataUpdateDialog::changeEdited);
    connect(m_new, &QTreeWidget::itemChanged, this, &DataUpdateDialog::quantityEdited);
    connect(m_new, &QTreeWidget::currentItemChanged, this, &DataUpdateDialog::updateState);
    connect(m_new, &QTreeWidget::doubleClicked, this, &DataUpdateDialog::openCell);
    connect(m_new, &QTreeWidget::activated, this, &DataUpdateDialog::openCell);
    connect(m_delegate, &DataCellDelegate::accepted, this, &DataUpdateDialog::finish);
    connect(m_target, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DataUpdateDialog::updateState);
    updateState();
}

void DataUpdateDialog::keyPressEvent(QKeyEvent* event)
{
    // Return in a table edits its cell, it does not apply the rows
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) event->accept();
    else QDialog::keyPressEvent(event);
}

QString DataUpdateDialog::kindText(const QString& kind)
{
    return DataQuantity::isComputed(kind) ? tr("Variable: %1").arg(kind) : tr("Constant: %1").arg(kind);
}

QTreeWidget* DataUpdateDialog::makeTable(const QString& name, const QStringList& titles)
{
    QTreeWidget* table = new QTreeWidget(this);
    table->setObjectName(name);
    table->setRootIsDecorated(false);
    table->setAllColumnsShowFocus(true);
    table->setHeaderLabels(titles);
    return table;
}

void DataUpdateDialog::fillChanges()
{
    for (const OntologyRow& r : m_rows) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_changes);
        item->setText(changeQuantity, r.id);
        item->setText(changeName, r.changeText());
        item->setText(changeNow, r.now.isEmpty() ? NO_VALUE : r.now);
        item->setText(changeNew, r.next.isEmpty() ? NO_VALUE : r.next);
        if (r.change == OntologyRow::symbol || r.change == OntologyRow::gone) {
            item->setData(changeNow, DataTreeModel::FormulaRole, true);
            item->setData(changeNew, DataTreeModel::FormulaRole, r.change == OntologyRow::symbol);
        }
        item->setText(changeSection, r.problem.isEmpty() ? r.sectionText() : r.problem);
        item->setText(changeFile, r.label);
        if (r.problem.isEmpty()) {
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(changeQuantity, r.ticked() ? Qt::Checked : Qt::Unchecked);
        } else {
            item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
            item->setIcon(changeQuantity, style()->standardIcon(QStyle::SP_MessageBoxWarning));
        }
        QStringList tip(r.message());
        if (r.place.isValid()) tip << QString("%1:%2").arg(QDir::toNativeSeparators(r.place.file)).arg(r.place.line);
        if (!r.problem.isEmpty()) tip << r.problem;
        for (int c = 0; c < changeColumns; c++) item->setToolTip(c, tip.join('\n'));
    }
}

void DataUpdateDialog::fillQuantities()
{
    QStringList kinds;
    for (const QString& kind : DataModel::kinds()) kinds << kindText(kind);
    auto edited = [](QTreeWidgetItem* item, int column, DataCell::Editor editor, const QStringList& choices) {
        item->setData(column, DataTreeModel::EditorRole, editor);
        item->setData(column, DataTreeModel::ChoicesRole, choices);
    };
    for (const OntologyRow& r : m_added) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_new);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);
        item->setCheckState(newSymbol, Qt::Unchecked);
        item->setText(newSymbol, r.tex);
        item->setData(newSymbol, DataTreeModel::FormulaRole, true);
        item->setText(newId, r.id);
        edited(item, newId, DataCell::line, QStringList());
        item->setText(newTitle, r.title);
        edited(item, newTitle, DataCell::line, QStringList());
        item->setText(newKind, r.kind.isEmpty() ? QString() : kindText(r.kind));
        edited(item, newKind, DataCell::list, kinds);
        item->setText(newValue, r.number);
        item->setText(newUnit, r.unit);
        edited(item, newUnit, DataCell::line, SiUnit::names());
        item->setText(newSection, r.sectionText());
        const QString place = QString("%1:%2").arg(QDir::toNativeSeparators(r.place.file)).arg(r.place.line);
        item->setToolTip(newSymbol, r.tex);
        item->setToolTip(newSection, place);
        showKind(item);
    }
}

void DataUpdateDialog::showKind(QTreeWidgetItem* item)
{
    const bool variable = DataQuantity::isComputed(quantity(m_new->indexOfTopLevelItem(item)).kind);
    if (variable) item->setText(newValue, QString());
    item->setData(newValue, DataTreeModel::EditorRole, variable ? DataCell::none : DataCell::line);
    item->setBackground(newValue, variable ? palette().brush(QPalette::Disabled, QPalette::Window) : QBrush());
    item->setToolTip(newValue, variable ? tr("A variable has no value: it is observed or computed") : QString());
}

void DataUpdateDialog::fit(QTreeWidget* table, int rows)
{
    const int character = table->fontMetrics().averageCharWidth();
    for (int c = 0; c < table->columnCount(); c++) {
        if (table->isColumnHidden(c)) continue;
        table->resizeColumnToContents(c);
        int width = qMin(table->columnWidth(c) + character, character * TEXT_CHARACTERS);
        if (table == m_new && c == newTitle) width = character * TEXT_CHARACTERS;
        else if (table == m_new && c == newKind) width = qMax(width, table->fontMetrics().horizontalAdvance(kindText(DataModel::kinds().first())) +
                                                                     character * CELL_CHARACTERS / 2);
        else if (table == m_new && c != newSymbol && c != newSection) width = qMax(width, character * CELL_CHARACTERS);
        table->setColumnWidth(c, width);
    }
    int height = table->header()->sizeHint().height() + 2 * table->frameWidth();
    for (int i = 0; i < qMin(rows, ROWS_SHOWN); i++) height += table->visualItemRect(table->topLevelItem(i)).height();
    table->setMinimumHeight(height);
}

// ---------------------------------------------------------------------------- the cells

void DataUpdateDialog::openCell(const QModelIndex& cell)
{
    if (cell.data(DataTreeModel::EditorRole).toInt() == DataCell::none) return;
    m_new->setCurrentIndex(cell);
    m_new->edit(cell);
    // after the click that opens the cell
    QMetaObject::invokeMethod(this, [this]() {
        if (DataListEdit* list = m_new->viewport()->findChild<DataListEdit*>()) list->showPopup();
    }, Qt::QueuedConnection);
}

QModelIndex DataUpdateDialog::nextCell(const QModelIndex& cell, int step) const
{
    const int cells = m_new->topLevelItemCount() * newColumns;
    for (int i = cell.row() * newColumns + cell.column() + step; i >= 0 && i < cells; i += step) {
        const QModelIndex next = m_new->model()->index(i / newColumns, i % newColumns);
        if (next.data(DataTreeModel::EditorRole).toInt() != DataCell::none) return next;
    }
    return QModelIndex();
}

void DataUpdateDialog::finish(QWidget* editor, int step)
{
    const QModelIndex cell = DataCellDelegate::cellOf(editor);
    emit m_delegate->commitData(editor);
    emit m_delegate->closeEditor(editor, QAbstractItemDelegate::NoHint);
    const QModelIndex next = step ? nextCell(cell, step) : QModelIndex();
    if (!next.isValid()) return;
    m_new->setCurrentIndex(next);
    m_new->edit(next);
}

OntologyRow DataUpdateDialog::quantity(int i) const
{
    OntologyRow row = m_added.at(i);
    const QTreeWidgetItem* item = m_new->topLevelItem(i);
    row.file = m_target->currentData().toString();
    row.label = m_target->currentText();
    row.id = item->text(newId).trimmed();
    row.title = item->text(newTitle).trimmed();
    row.kind.clear();
    for (const QString& kind : DataModel::kinds()) {
        if (item->text(newKind) == kindText(kind)) row.kind = kind;
    }
    row.number = item->text(newValue).trimmed();
    row.unit = item->text(newUnit).trimmed();
    return row;
}

QString DataUpdateDialog::problem(const OntologyRow& row) const
{
    const QString missing = OntologySymbols::missing(row);
    if (!missing.isEmpty()) return missing;
    DataEdit edit(m_texts.value(row.file));
    return OntologySymbols::apply(edit, QList<OntologyRow>() << row, row.file) ? QString() : edit.error();
}

void DataUpdateDialog::changeEdited(QTreeWidgetItem*, int)
{
    updateState();
}

void DataUpdateDialog::quantityEdited(QTreeWidgetItem* item, int column)
{
    if (m_filling) return;
    m_filling = true;
    const int i = m_new->indexOfTopLevelItem(item);
    if (column == newKind) showKind(item);
    const bool complete = problem(quantity(i)).isEmpty();
    if (column == newSymbol) {
        // the reason is told of the current row
        if (!complete && item->checkState(newSymbol) == Qt::Checked) {
            item->setCheckState(newSymbol, Qt::Unchecked);
            m_new->setCurrentItem(item, item->text(newKind).isEmpty() ? newKind : item->text(newUnit).isEmpty() ? newUnit : newId);
        }
    } else {
        // completed by hand: it is wanted
        item->setCheckState(newSymbol, complete ? Qt::Checked : Qt::Unchecked);
    }
    m_filling = false;
    updateState();
}

QList<OntologyRow> DataUpdateDialog::chosen() const
{
    QList<OntologyRow> rows;
    for (int i = 0; i < m_rows.size(); i++) {
        if (m_rows.at(i).problem.isEmpty() && m_changes->topLevelItem(i)->checkState(changeQuantity) == Qt::Checked) rows << m_rows.at(i);
    }
    for (int i = 0; i < m_added.size(); i++) {
        if (m_new->topLevelItem(i)->checkState(newSymbol) == Qt::Checked) rows << quantity(i);
    }
    return rows;
}

void DataUpdateDialog::updateState()
{
    if (m_filling) return;
    const QList<OntologyRow> rows = chosen();
    QString reason;
    // two rows may take one id
    for (auto it = m_texts.constBegin(); it != m_texts.constEnd() && reason.isEmpty(); ++it) {
        DataEdit edit(it.value());
        if (!OntologySymbols::apply(edit, rows, it.key())) reason = edit.error();
    }
    m_apply->setEnabled(!rows.isEmpty() && reason.isEmpty());
    if (reason.isEmpty() && m_new->currentItem()) reason = problem(quantity(m_new->indexOfTopLevelItem(m_new->currentItem())));
    m_status->setText(reason.isEmpty() ? m_notice : reason);
}
