/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The table of a data description and its Properties: the cells edited in place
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

#include <QApplication>
#include <QCompleter>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QToolButton>
#include <QToolTip>
#include <QtMath>

#include "data_view.h"
#include "data_tree_model.h"
#include "math_renderer.h"

namespace {

const char* const PROGRAM_ICON = ":/Icons/images/sm-root.png";
// drawn over the icon of a program out of sync
const char* const OUT_OF_SYNC = "!";
const QColor OUT_OF_SYNC_COLOR(Qt::red);

// of the keys that type a character
const Qt::KeyboardModifiers PLAIN_MODIFIERS = Qt::KeypadModifier | Qt::ShiftModifier;

const int CELL_MARGIN = 3;
const int ICON_GAP = 4;
const int MIN_EDITOR_WIDTH = 120;

// the editor holds the text of its cell: a later change of the model does not overwrite it
const char* const FILLED = "filled";
const char* const CELL = "cell";
const char* const REFUSED_STYLE = "color: red";

// the programs of a cell by their files: one icon for each
QList<DataPrograms> byFile(const QModelIndex& index)
{
    QList<DataPrograms> groups;
    for (const DataProgram& p : index.data(DataTreeModel::ProgramsRole).value<DataPrograms>()) {
        int i = 0;
        while (i < groups.size() && groups.at(i).first().file != p.file) i++;
        if (i == groups.size()) groups << DataPrograms();
        groups[i] << p;
    }
    return groups;
}

bool outOfSync(const DataPrograms& programs)
{
    for (const DataProgram& p : programs) {
        if (p.outOfSync) return true;
    }
    return false;
}

int iconSize()
{
    return QApplication::style()->pixelMetric(QStyle::PM_SmallIconSize);
}

int markWidth()
{
    return QFontMetrics(QApplication::font()).horizontalAdvance(OUT_OF_SYNC);
}

// the place of the tick of a cell, 0 for a cell without one
int tickWidth(const QStyleOptionViewItem& item)
{
    if (!(item.features & QStyleOptionViewItem::HasCheckIndicator)) return 0;
    const QStyle* style = item.widget ? item.widget->style() : QApplication::style();
    return style->pixelMetric(QStyle::PM_IndicatorWidth, &item, item.widget) +
           2 * style->pixelMetric(QStyle::PM_CheckBoxLabelSpacing, &item, item.widget);
}

// the places of the icons of a cell
QList<QRect> iconRects(const QList<DataPrograms>& programs, const QRect& cell)
{
    QList<QRect> rects;
    const int size = iconSize();
    int x = cell.left() + CELL_MARGIN;
    for (const DataPrograms& p : programs) {
        const int width = size + (outOfSync(p) ? markWidth() : 0);
        rects << QRect(x, cell.top() + (cell.height() - size) / 2, width, size);
        x += width + ICON_GAP;
    }
    return rects;
}

QLineEdit* lineOf(QWidget* editor)
{
    if (DataFolderEdit* folder = qobject_cast<DataFolderEdit*>(editor)) return folder->line();
    return qobject_cast<QLineEdit*>(editor);
}

} // namespace

// ---------------------------------------------------------------------------- the editors

DataListEdit::DataListEdit(QWidget* parent): QComboBox(parent)
{
    connect(this, QOverload<int>::of(&QComboBox::activated), this, [this]() {
        if (m_popup) emit chosen();
    });
}

void DataListEdit::showPopup()
{
    m_popup = true;
    QComboBox::showPopup();
}

void DataListEdit::keyPressEvent(QKeyEvent* event)
{
    m_popup = false;
    QComboBox::keyPressEvent(event);
}

DataFolderEdit::DataFolderEdit(const QString& folder, QWidget* parent): QWidget(parent), m_folder(folder)
{
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_line = new QLineEdit(this);
    QToolButton* button = new QToolButton(this);
    button->setText("...");
    button->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_line);
    layout->addWidget(button);
    setFocusProxy(m_line);
    setAutoFillBackground(true);
    connect(button, &QToolButton::clicked, this, &DataFolderEdit::browse);
}

void DataFolderEdit::browse()
{
    const QPointer<DataFolderEdit> alive(this);
    m_browsing = true;
    const QDir folder(m_folder);
    const QString path = QFileDialog::getExistingDirectory(this, tr("Folder of the Store"), folder.absoluteFilePath(m_line->text()));
    if (!alive) return;
    m_browsing = false;
    if (!path.isEmpty()) m_line->setText(folder.relativeFilePath(path));
    m_line->setFocus();
}

// ---------------------------------------------------------------------------- the delegate

DataCellDelegate::DataCellDelegate(QObject* parent): QStyledItemDelegate(parent)
{
}

void DataCellDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem item = option;
    initStyleOption(&item, index);
    const QStyle* style = item.widget ? item.widget->style() : QApplication::style();
    const QString text = item.text;
    const bool formula = index.data(DataTreeModel::FormulaRole).toBool() && !text.isEmpty();
    const int tick = tickWidth(item);
    if (formula) item.text.clear();
    style->drawControl(QStyle::CE_ItemViewItem, &item, painter, item.widget);

    const QPalette::ColorGroup group = item.state & QStyle::State_Enabled ? QPalette::Normal : QPalette::Disabled;
    const bool selected = item.state & QStyle::State_Selected;
    const QColor color = item.palette.color(group, selected ? QPalette::HighlightedText : QPalette::Text);
    painter->save();
    painter->setClipRect(item.rect);
    if (formula) {
        const MathBox& box = MathRenderer::instance().render(text, false, item.font, color);
        const qreal top = item.rect.top() + (item.rect.height() - box.ascent - box.descent) / 2;
        painter->drawPicture(QPointF(item.rect.left() + tick + CELL_MARGIN, top + box.ascent), box.picture);
    }
    const QList<DataPrograms> programs = byFile(index);
    const QList<QRect> rects = iconRects(programs, item.rect);
    const int size = iconSize();
    for (int i = 0; i < programs.size(); i++) {
        QIcon(PROGRAM_ICON).paint(painter, QRect(rects.at(i).topLeft(), QSize(size, size)));
        if (!outOfSync(programs.at(i))) continue;
        painter->setPen(selected ? color : OUT_OF_SYNC_COLOR);
        painter->drawText(rects.at(i), Qt::AlignRight | Qt::AlignVCenter, OUT_OF_SYNC);
    }
    // the rows are selected, one cell is edited
    const DataView* view = qobject_cast<const DataView*>(item.widget);
    if (view && view->hasFocus() && view->currentIndex() == index) {
        painter->setPen(color);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(item.rect.adjusted(0, 0, -1, -1));
    }
    painter->restore();
}

QSize DataCellDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.rheight() += 2 * CELL_MARGIN;
    if (index.data(DataTreeModel::FormulaRole).toBool()) {
        const MathBox& box = MathRenderer::instance().render(index.data().toString(), false, option.font,
                                                             option.palette.color(QPalette::Text));
        QStyleOptionViewItem item = option;
        initStyleOption(&item, index);
        size = QSize(tickWidth(item) + qCeil(box.width) + 2 * CELL_MARGIN, qMax(size.height(), qCeil(box.ascent + box.descent) + 2 * CELL_MARGIN));
    }
    const QList<QRect> rects = iconRects(byFile(index), QRect());
    if (!rects.isEmpty()) size.setWidth(rects.last().right() + CELL_MARGIN);
    return size;
}

DataPrograms DataCellDelegate::programAt(const QModelIndex& index, const QRect& cell, const QPoint& position)
{
    const QList<DataPrograms> programs = byFile(index);
    const QList<QRect> rects = iconRects(programs, cell);
    for (int i = 0; i < rects.size(); i++) {
        if (rects.at(i).contains(position)) return programs.at(i);
    }
    return DataPrograms();
}

bool DataCellDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                                 const QModelIndex& index)
{
    if (event->type() == QEvent::ToolTip) {
        QStringList lines;
        for (const DataProgram& p : programAt(index, option.rect, event->pos())) lines << p.text();
        if (!lines.isEmpty()) {
            QToolTip::showText(event->globalPos(), lines.join('\n'), view);
            return true;
        }
    }
    return QStyledItemDelegate::helpEvent(event, view, option, index);
}

QWidget* DataCellDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex& index) const
{
    DataCellDelegate* self = const_cast<DataCellDelegate*>(this);
    const QStringList choices = index.data(DataTreeModel::ChoicesRole).toStringList();
    QWidget* editor = nullptr;
    switch (index.data(DataTreeModel::EditorRole).toInt()) {
    case DataCell::list: {
        DataListEdit* list = new DataListEdit(parent);
        list->addItems(choices);
        connect(list, &DataListEdit::chosen, self, [self, list]() { self->accept(list, 0); });
        editor = list;
        break;
    }
    case DataCell::folder: {
        DataFolderEdit* folder = new DataFolderEdit(m_folder, parent);
        // the keys and the focus are those of its line
        folder->line()->installEventFilter(self);
        editor = folder;
        break;
    }
    case DataCell::line: {
        QLineEdit* line = new QLineEdit(parent);
        if (!choices.isEmpty()) {
            QCompleter* completer = new QCompleter(choices, line);
            completer->setFilterMode(Qt::MatchContains);
            line->setCompleter(completer);
        }
        editor = line;
        break;
    }
    default:
        return nullptr;
    }
    editor->setProperty(CELL, QPersistentModelIndex(index));
    // the reason of a refusal goes with the next character
    if (QLineEdit* line = lineOf(editor)) {
        connect(line, &QLineEdit::textEdited, editor, [line, editor]() {
            if (editor->toolTip().isEmpty()) return;
            editor->setToolTip(QString());
            line->setStyleSheet(QString());
            QToolTip::hideText();
        });
    }
    return editor;
}

void DataCellDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    if (editor->property(FILLED).toBool()) return;
    editor->setProperty(FILLED, true);
    const QString text = index.data(Qt::EditRole).toString();
    if (QLineEdit* line = lineOf(editor)) {
        line->setText(text);
        line->selectAll();
    } else if (DataListEdit* list = qobject_cast<DataListEdit*>(editor)) {
        // -1 for a value that is none of the list
        list->setCurrentIndex(list->findText(text));
    }
}

QString DataCellDelegate::editorText(QWidget* editor)
{
    if (QLineEdit* line = lineOf(editor)) return line->text();
    DataListEdit* list = qobject_cast<DataListEdit*>(editor);
    return list ? list->currentText() : QString();
}

void DataCellDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    const DataListEdit* list = qobject_cast<const DataListEdit*>(editor);
    if (list && list->currentIndex() < 0) return;
    model->setData(index, editorText(editor));
}

void DataCellDelegate::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    QRect rect = option.rect;
    rect.setWidth(qMax(rect.width(), MIN_EDITOR_WIDTH));
    editor->setGeometry(rect);
}

QModelIndex DataCellDelegate::cellOf(const QWidget* editor)
{
    return editor->property(CELL).toPersistentModelIndex();
}

bool DataCellDelegate::canTake(QWidget* editor, QString* error)
{
    const DataListEdit* list = qobject_cast<const DataListEdit*>(editor);
    if (list && list->currentIndex() < 0) return true;
    const QModelIndex cell = cellOf(editor);
    const DataTreeModel* model = qobject_cast<const DataTreeModel*>(cell.model());
    return !model || model->canSet(cell, editorText(editor), error);
}

void DataCellDelegate::accept(QWidget* editor, int step)
{
    QString error;
    if (canTake(editor, &error)) {
        emit accepted(editor, step);
        return;
    }
    editor->setToolTip(error);
    if (QLineEdit* line = lineOf(editor)) line->setStyleSheet(REFUSED_STYLE);
    QToolTip::showText(editor->mapToGlobal(QPoint(0, editor->height())), error, editor);
}

bool DataCellDelegate::eventFilter(QObject* object, QEvent* event)
{
    QWidget* widget = qobject_cast<QWidget*>(object);
    if (!widget) return false;
    // the events of a folder cell are those of its line
    DataFolderEdit* folder = qobject_cast<DataFolderEdit*>(widget->parentWidget());
    QWidget* editor = folder ? folder : widget;
    if (event->type() == QEvent::KeyPress) {
        switch (static_cast<QKeyEvent*>(event)->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            accept(editor, 0);
            return true;
        case Qt::Key_Tab:
            accept(editor, 1);
            return true;
        case Qt::Key_Backtab:
            accept(editor, -1);
            return true;
        case Qt::Key_Escape:
            emit closeEditor(editor, RevertModelCache);
            return true;
        default:
            return false;
        }
    }
    if (event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(event)->matches(QKeySequence::Cancel)) {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::FocusOut) {
        const Qt::FocusReason reason = static_cast<QFocusEvent*>(event)->reason();
        if (reason == Qt::ActiveWindowFocusReason || reason == Qt::PopupFocusReason) return false;
        if (folder && folder->isBrowsing()) return false;
        for (QWidget* w = QApplication::focusWidget(); w; w = w->parentWidget()) {
            if (w == editor) return false;
        }
        // another place was clicked: a value that cannot be taken is left
        QString error;
        const bool taken = canTake(editor, &error);
        if (taken) emit commitData(editor);
        emit closeEditor(editor, taken ? NoHint : RevertModelCache);
        return false;
    }
    return false;
}

// ---------------------------------------------------------------------------- the view

DataView::DataView(DataTreeModel* model, QWidget* parent): QTreeView(parent), m_cells(model)
{
    // its signal comes to the window after the click
    qRegisterMetaType<DataProgram>();
    m_delegate = new DataCellDelegate(this);
    setModel(model);
    setItemDelegate(m_delegate);
    // F2 is of the other commands (EDIT-DATA-11)
    setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::AnyKeyPressed);
    setExpandsOnDoubleClick(false);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setTabKeyNavigation(true);
    setAlternatingRowColors(true);
    setMouseTracking(true);
    connect(m_delegate, &DataCellDelegate::accepted, this, &DataView::finish);
    connect(model, &DataTreeModel::edited, this, [this](const QModelIndex& cell) { m_edited = cell; });
}

QWidget* DataView::openEditor() const
{
    for (QWidget* w : viewport()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (!w->isHidden() && DataCellDelegate::cellOf(w).isValid()) return w;
    }
    return nullptr;
}

void DataView::commitEdit()
{
    if (QWidget* editor = openEditor()) m_delegate->accept(editor, 0);
}

void DataView::finish(QWidget* widget, int step)
{
    const QPointer<QWidget> editor(widget);
    m_edited = DataCellDelegate::cellOf(widget);
    commitData(editor);
    if (editor) closeEditor(editor, QAbstractItemDelegate::NoHint);
    QModelIndex cell = m_edited;
    if (!cell.isValid()) return;
    const QModelIndex next = step ? nextCell(cell, step) : QModelIndex();
    showCell(next.isValid() ? next : cell);
    if (next.isValid()) edit(next);
}

QModelIndex DataView::nextCell(const QModelIndex& from, int step) const
{
    QModelIndex row = from;
    int column = from.column() + step;
    while (row.isValid()) {
        for (; column >= 0 && column < m_cells->columnCount(); column += step) {
            const QModelIndex cell = row.sibling(row.row(), column);
            if (cell.flags() & Qt::ItemIsEditable) return cell;
        }
        row = step > 0 ? indexBelow(row.sibling(row.row(), 0)) : indexAbove(row.sibling(row.row(), 0));
        column = step > 0 ? 0 : m_cells->columnCount() - 1;
    }
    return QModelIndex();
}

void DataView::showCell(const QModelIndex& index)
{
    if (!index.isValid()) return;
    for (QModelIndex above = index.parent(); above.isValid(); above = above.parent()) expand(above);
    setCurrentIndex(index);
    scrollTo(index);
}

QString DataView::copyText() const
{
    const QModelIndexList rows = selectionModel()->selectedRows();
    if (rows.size() < 2) return currentIndex().data().toString();
    QStringList lines;
    for (QModelIndex row = m_cells->index(0, 0); row.isValid(); row = indexBelow(row)) {
        if (!rows.contains(row)) continue;
        QStringList texts;
        for (int c = 0; c < m_cells->columnCount(); c++) texts << row.sibling(row.row(), c).data().toString();
        lines << texts.join('\t');
    }
    return lines.join('\n');
}

void DataView::openList()
{
    if (DataListEdit* list = qobject_cast<DataListEdit*>(openEditor())) list->showPopup();
}

bool DataView::isTyping(const QKeyEvent* event) const
{
    return !(event->modifiers() & ~PLAIN_MODIFIERS) && !event->text().isEmpty() && event->text().at(0).isPrint() &&
           (currentIndex().flags() & Qt::ItemIsEditable);
}

bool DataView::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        const QKeyEvent* key = static_cast<QKeyEvent*>(event);
        if ((key->key() == Qt::Key_Delete && !key->modifiers()) || isTyping(key)) {
            event->accept();
            return true;
        }
    }
    return QTreeView::event(event);
}

void DataView::keyPressEvent(QKeyEvent* event)
{
    const QModelIndex cell = currentIndex();
    if (state() != EditingState && !(event->modifiers() & ~PLAIN_MODIFIERS)) {
        switch (event->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (cell.flags() & Qt::ItemIsEditable) {
                edit(cell);
                openList();
            }
            event->accept();
            return;
        case Qt::Key_Delete:
            emit deleteRequested();
            return;
        default:
            break;
        }
        // + and - too, which would fold the row
        if (isTyping(event)) {
            edit(cell, AnyKeyPressed, event);
            return;
        }
    }
    QTreeView::keyPressEvent(event);
}

void DataView::mouseDoubleClickEvent(QMouseEvent* event)
{
    QTreeView::mouseDoubleClickEvent(event);
    openList();
}

void DataView::mouseReleaseEvent(QMouseEvent* event)
{
    QTreeView::mouseReleaseEvent(event);
    if (event->button() != Qt::LeftButton || event->modifiers()) return;
    const QModelIndex cell = indexAt(event->pos());
    const DataPrograms programs = DataCellDelegate::programAt(cell, visualRect(cell), event->pos());
    if (!programs.isEmpty()) emit programActivated(programs.first());
}

void DataView::mouseMoveEvent(QMouseEvent* event)
{
    QTreeView::mouseMoveEvent(event);
    const QModelIndex cell = indexAt(event->pos());
    if (DataCellDelegate::programAt(cell, visualRect(cell), event->pos()).isEmpty()) viewport()->unsetCursor();
    else viewport()->setCursor(Qt::PointingHandCursor);
}

QModelIndex DataView::moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers)
{
    const QModelIndex cell = currentIndex();
    if (cell.isValid()) {
        // the rows are selected, the arrows go over their cells and fold them in the first one
        const QModelIndex row = cell.sibling(cell.row(), 0);
        if (action == MoveNext || action == MovePrevious) return nextCell(cell, action == MoveNext ? 1 : -1);
        if (action == MoveLeft && cell.column() > 0) return cell.sibling(cell.row(), cell.column() - 1);
        if (action == MoveRight && (cell.column() > 0 || isExpanded(row) || !m_cells->rowCount(row))) {
            const QModelIndex right = cell.sibling(cell.row(), cell.column() + 1);
            return right.isValid() ? right : cell;
        }
    }
    return QTreeView::moveCursor(action, modifiers);
}

void DataView::selectionChanged(const QItemSelection& selected, const QItemSelection& deselected)
{
    QTreeView::selectionChanged(selected, deselected);
    emit stateChanged();
}

void DataView::currentChanged(const QModelIndex& current, const QModelIndex& previous)
{
    QTreeView::currentChanged(current, previous);
    emit stateChanged();
}

bool DataView::edit(const QModelIndex& index, EditTrigger trigger, QEvent* event)
{
    const bool opened = QTreeView::edit(index, trigger, event);
    if (opened) emit stateChanged();
    return opened;
}

void DataView::closeEditor(QWidget* editor, QAbstractItemDelegate::EndEditHint hint)
{
    QTreeView::closeEditor(editor, hint);
    emit stateChanged();
}
