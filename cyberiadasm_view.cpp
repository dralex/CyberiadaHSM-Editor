/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The State Machine View implementation
 *
 * Copyright (C) 2024 Alexey Fedoseev <aleksey@fedoseev.net>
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

#include <QDebug>
#include <QDrag>
#include <QCursor>
#include <QTreeView>

#include "cyberiadasm_model.h"
#include <QLineEdit>
#include <QMouseEvent>
#include <QStyledItemDelegate>
#include "cyberiadasm_view.h"
#include "autoreplace.h"
#include "myassert.h"

namespace {

// the line of a rename takes the typed replacements: it edits a name (EDIT-AUTO-2)
class NameDelegate: public QStyledItemDelegate {
public:
	explicit NameDelegate(QObject* parent): QStyledItemDelegate(parent) {}
	QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
	                      const QModelIndex& index) const override {
		QWidget* editor = QStyledItemDelegate::createEditor(parent, option, index);
		if (QLineEdit* line = qobject_cast<QLineEdit*>(editor)) new AutoreplaceFilter(line, autoreplaceProse);
		return editor;
	}
};

} // namespace

CyberiadaSMView::CyberiadaSMView(QWidget* parent):
	QTreeView(parent)
{
	setItemDelegate(new NameDelegate(this));
	setDragEnabled(true);
	setAcceptDrops(true);
	setDropIndicatorShown(true);
	setDragDropMode(QAbstractItemView::DragDrop);
	setDefaultDropAction(Qt::MoveAction);
    setEditTriggers(QAbstractItemView::SelectedClicked);
//	setSelectionMode(QAbstractItemView::MultiSelection);
}

void CyberiadaSMView::select(const QModelIndex& index)
{
    selectionModel()->select(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    if (index == currentIndex()) {
        emit currentIndexActivated(index);
        return;
    }
    // the current row goes with the selected one, for Delete and for a click on the row before;
    // the tree is not scrolled. currentChanged tells the others
    const bool scrolls = hasAutoScroll();
    setAutoScroll(false);
    selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
    setAutoScroll(scrolls);
}

void CyberiadaSMView::mousePressEvent(QMouseEvent* event)
{
	const QPersistentModelIndex before = currentIndex();
	QTreeView::mousePressEvent(event);
	// the row current already: the canvas may have lost its selection since
	if (before.isValid() && currentIndex() == before && indexAt(event->pos()) == before) {
		emit currentIndexActivated(before);
	}
}

void CyberiadaSMView::currentChanged(const QModelIndex &current, const QModelIndex &previous)
{
    QTreeView::currentChanged(current, previous);
    // qDebug() << "current changed" << current.row() << current.column() << (void*)current.internalPointer();
    emit currentIndexActivated(current);
}

void CyberiadaSMView::startDrag(Qt::DropActions)
{
	QDrag* drag = new QDrag(this);
	QModelIndexList indexes;
	QModelIndex current = currentIndex();
	indexes.append(current);
	CyberiadaSMModel* m = static_cast<CyberiadaSMModel*>(model());
	drag->setMimeData(m->mimeData(indexes));
	drag->setPixmap(m->getIndexIcon(current).pixmap(32, 32));
	drag->setDragCursor(QCursor(Qt::ClosedHandCursor).pixmap(), Qt::MoveAction);
	drag->exec(Qt::MoveAction);
}

void CyberiadaSMView::slotModelDataChanged(const QModelIndex& topLeft,
											const QModelIndex&)
{
	//qDebug() << "data changed";
	if (topLeft.isValid()) {
        // CyberiadaSMTreeProxyModel* proxyModel = static_cast<CyberiadaSMTreeProxyModel*>(model());
        // //qDebug() << "update" << topLeft.row() << topLeft.column() << (void*)topLeft.internalPointer();
        // update(proxyModel->mapFromSource(topLeft));
	}
}

