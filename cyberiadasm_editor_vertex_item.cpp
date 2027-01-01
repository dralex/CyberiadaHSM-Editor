/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The State Machine Editor Vertex Item
 *
 * Copyright (C) 2025 Anastasia Viktorova <viktorovaa.04@gmail.com>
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
#include <QPainter>
#include <QColor>
#include <QFontMetricsF>
#include <QTextCursor>
#include <QtMath>
#include <math.h>

#include "myassert.h"
#include "cyberiada_constants.h"
#include "fontmanager.h"
#include "cyberiadasm_editor_vertex_item.h"
#include "cyberiadasm_editor_state_item.h"
#include "cyberiadasm_editor_scene.h"
#include "settings_manager.h"
#include "edge_geometry.h"


/* -----------------------------------------------------------------------------
 * Vertex Item
 * ----------------------------------------------------------------------------- */

CyberiadaSMEditorVertexItem::CyberiadaSMEditorVertexItem(CyberiadaSMModel* model,
                                                         Cyberiada::Element* element,
                                                         QGraphicsItem* parent):
    CyberiadaSMEditorAbstractItem(model, element, parent)
{
    Cyberiada::Rect r = element->get_bound_rect(*(model->rootDocument()));
    setPos(r.x, r.y);

    setAcceptHoverEvents(true);
    setFlags(ItemIsSelectable | ItemSendsGeometryChanges);

    // the editable name, shown under the point when it is set
    title = new VertexTitle(QString(element->get_name().c_str()), this);
    title->setVisible(SettingsManager::instance().getShowText() && !element->get_name().empty());
    connect(title, &EditableTextItem::sizeChanged, this, [this]() { setTitlePosition(); });
    setTitlePosition();

    initializeDots();
    setDotsPosition();
    hideDots();
    // begin a transition from the four cardinal boxes (or a body drag)
    enableTransitionSourceDots(QList<int>() << GrabberTop << GrabberBottom
                               << GrabberLeft << GrabberRight);
}

void CyberiadaSMEditorVertexItem::setTitlePosition()
{
    if (!title) return;
    QRectF tb = title->boundingRect();
    // centred under the point circle
    title->setPos(-tb.width() / 2.0, VERTEX_POINT_RADIUS + 2);
}

EditableTextItem* CyberiadaSMEditorVertexItem::fieldText(const SubjectFragment::Field& field, int* start) const
{
    *start = 0;
    return field.kind == SubjectFragment::fieldName ? title : nullptr;
}

QList<QGraphicsItem*> CyberiadaSMEditorVertexItem::ownedChildren() const
{
    QList<QGraphicsItem*> owned = CyberiadaSMEditorAbstractItem::ownedChildren();
    if (title) owned.append(title);
    return owned;
}

void CyberiadaSMEditorVertexItem::syncFromModel()
{
    Cyberiada::Rect r = element->get_bound_rect(*(model->rootDocument()));
    setPos(r.x, r.y);
    if (title) {
        QString name = QString(element->get_name().c_str());
        if (title->toPlainText() != name) title->setPlainText(name);
        // keep it while editing even if empty, so the caret has somewhere to sit
        title->setVisible(SettingsManager::instance().getShowText() &&
                          (!name.isEmpty() || title->hasFocus()));
        setTitlePosition();
    }
    CyberiadaSMEditorAbstractItem::syncFromModel();
}

void CyberiadaSMEditorVertexItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !isEditable()) {
        QGraphicsItem::mouseDoubleClickEvent(event);
        return;
    }
    // a double click names the point (or edits the existing name), like a
    // transition label; the empty name is allowed and simply shows nothing
    event->accept();
    if (title) {
        title->setVisible(true);
        title->startEditing();
    }
}

QRectF CyberiadaSMEditorVertexItem::boundingRect() const
{
    return fullCircle();
}

QPainterPath CyberiadaSMEditorVertexItem::shape() const {
    QPainterPath path;
    // Cyberiada::ElementType type = element->get_type();
    // if (type == Cyberiada::elementInitial) {
    //     path.addEllipse(fullCircle());
    // } else if (type == Cyberiada::elementFinal) {
    //     path.addEllipse(partialCircle());
    // } else {
    //     MY_ASSERT(type == Cyberiada::elementTerminate);
    //     path.addEllipse(fullCircle());
    // }
    path.addEllipse(fullCircle());
    return path;
}

QRectF CyberiadaSMEditorVertexItem::fullCircle() const
{
    MY_ASSERT(model);
    MY_ASSERT(model->rootDocument());
    return QRectF(- VERTEX_POINT_RADIUS,
                  - VERTEX_POINT_RADIUS,
                  VERTEX_POINT_RADIUS * 2,
                  VERTEX_POINT_RADIUS * 2);
}

QRectF CyberiadaSMEditorVertexItem::partialCircle() const
{
    MY_ASSERT(model);
    MY_ASSERT(model->rootDocument());
    // Cyberiada::Rect r = element->get_bound_rect(*(model->rootDocument()));
    return QRectF(- VERTEX_POINT_RADIUS * 2.0 / 3.0,
                  - VERTEX_POINT_RADIUS * 2.0 / 3.0,
                  VERTEX_POINT_RADIUS * 4.0 / 3.0,
                  VERTEX_POINT_RADIUS * 4.0 / 3.0);
}

void CyberiadaSMEditorVertexItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    QColor color(Qt::black);
    if (Cyberiada::element_has_color(element)) {
        color = QColor(QString::fromStdString(Cyberiada::element_get_color(element)));
    }
    if (runMarkColor().isValid()) color = runMarkColor();
    if (isSelected()) {
        SettingsManager& sm = SettingsManager::instance();
        color = sm.getSelectionColor();
    }
    painter->setPen(QPen(color, 1, Qt::SolidLine));
    Cyberiada::ElementType type = element->get_type();
    if (type == Cyberiada::elementInitial) {
        painter->setBrush(QBrush(color));
        painter->drawEllipse(fullCircle());
    } else if (type == Cyberiada::elementFinal) {
        painter->setBrush(painter->background());
        painter->drawEllipse(fullCircle());
        painter->setBrush(QBrush(color));
        painter->drawEllipse(partialCircle());
    } else if (type == Cyberiada::elementShallowHistory ||
               type == Cyberiada::elementDeepHistory) {
        // a circle marked with H (shallow) or H* (deep)
        QRectF r = fullCircle();
        painter->setBrush(painter->background());
        painter->drawEllipse(r);
        // the glyph is fitted to the square inscribed in the circle; both
        // marks are measured as H* so they share one size
        QFont font = FontManager::instance().baseFont();
        font.setBold(true);
        const qreal side = VERTEX_POINT_RADIUS * M_SQRT2;
        QRectF b = QFontMetricsF(font).boundingRect("H*");
        qreal scale = qMin(side / b.width(), side / b.height());
        font.setPixelSize(qMax(FONT_SIZE_MIN, int(font.pixelSize() * scale)));
        painter->setFont(font);
        QString glyph = (type == Cyberiada::elementDeepHistory) ? "H*" : "H";
        painter->drawText(r, Qt::AlignCenter, glyph);
    } else if (type == Cyberiada::elementEntryPoint ||
               type == Cyberiada::elementExitPoint) {
        // an empty circle (entry) or an empty circle with an inscribed cross
        // (exit), as the tool icons; the terminate below keeps its heavy cross
        // reaching the corners
        QRectF r = fullCircle();
        painter->setBrush(painter->background());
        painter->drawEllipse(r);
        if (type == Cyberiada::elementExitPoint) {
            QPointF c = r.center();
            qreal d = VERTEX_POINT_RADIUS * M_SQRT1_2;   // the cross ends on the circle
            painter->drawLine(QPointF(c.x() - d, c.y() - d), QPointF(c.x() + d, c.y() + d));
            painter->drawLine(QPointF(c.x() + d, c.y() - d), QPointF(c.x() - d, c.y() + d));
        }
    } else {
        MY_ASSERT(type == Cyberiada::elementTerminate);

        // a plain heavy cross, no circle
        painter->setPen(QPen(color, 2, Qt::SolidLine));
        QRectF r = fullCircle();
        painter->drawLine(r.left(), r.top(), r.right(), r.bottom());
        painter->drawLine(r.right(), r.top(), r.left(), r.bottom());
    }
}

void CyberiadaSMEditorVertexItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (creatingOfTrans) {
        creatingOfTrans = false;
        startTransition();
        return;
    }

    if (!isEditable()) {
        event->ignore();
        return;
    }

    if (isLeftMouseButtonPressed) {
        setFlag(ItemIsMovable);
    }

    QGraphicsItem::mouseMoveEvent(event);   // applies the move

    if (isLeftMouseButtonPressed) {
        // snap the moved point to the grid in scene space (no-op when snap is off)
        QPointF sp = snapToGrid(scenePos(), event->modifiers());
        // Ctrl locks the move to the dominant axis (strict horizontal/vertical)
        if (event->modifiers() & Qt::ControlModifier) {
            QPointF d = scenePos() - dragStartScenePos;
            if (qAbs(d.x()) >= qAbs(d.y())) sp.setY(dragStartScenePos.y());
            else                            sp.setX(dragStartScenePos.x());
        }
        // an entry/exit point stays on or inside its container's border, never
        // outside it (EDIT-NODE-14)
        if (CyberiadaSMModel::isConnectionPoint(element)) {
            CyberiadaSMEditorAbstractItem* container =
                dynamic_cast<CyberiadaSMEditorAbstractItem*>(parentItem());
            if (!container) {
                if (StateRegion* sr = dynamic_cast<StateRegion*>(parentItem()))
                    container = dynamic_cast<CyberiadaSMEditorAbstractItem*>(sr->parentItem());
            }
            if (container && CyberiadaSMModel::isCollapsed(container->getElement())) {
                // inside it would be hidden (EDIT-COLL-2)
                sp = EdgeGeometry::borderNearest(container, sp);
            } else if (container) {
                QRectF b = container->sceneBoundingRect();
                sp.setX(qBound(b.left(), sp.x(), b.right()));
                sp.setY(qBound(b.top(), sp.y(), b.bottom()));
            }
        }
        setPos(parentItem() ? parentItem()->mapFromScene(sp) : sp);
        model->updateGeometry(model->elementToIndex(element),
                              Cyberiada::Point(pos().x(), pos().y()));
    }

    // a non-connection-point pseudostate dropped into another state reparents
    // there (EDIT-TOOL-13, like a state item); a connection point stays pinned to
    // its container (EDIT-NODE-14) and never reparents
    if (isLeftMouseButtonPressed && !CyberiadaSMModel::isConnectionPoint(element)) {
        CyberiadaSMEditorAbstractItem* newParent = collectionUnderItem();
        if (prevItemUnderCursor != newParent) {
            if (prevItemUnderCursor) prevItemUnderCursor->setHighlighted(false);
            prevItemUnderCursor = newParent;
            if (newParent && parentItem() != newParent) newParent->setHighlighted(true);
        }
    }

    // a pseudostate dragged to the parent edge extends the parent, like a state
    if (parentItem()) {
        CyberiadaSMEditorAbstractItem* parent = dynamic_cast<CyberiadaSMEditorAbstractItem*>(parentItem());
        if (parent) {
            parent->updateSizeToFitChildren(this);
        }
        StateRegion* stateArea = dynamic_cast<StateRegion*>(parentItem());
        if (stateArea) {
            parent = dynamic_cast<CyberiadaSMEditorAbstractItem*>(stateArea->parentItem());
            if (parent) {
                parent->updateSizeToFitChildren(this);
            }
        }
    }

    emit geometryChanged();
}

void CyberiadaSMEditorVertexItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (creatingOfTrans) {
        // a press without a move leaves nothing behind
        creatingOfTrans = false;
        event->accept();
        return;
    }
    if (!isEditable()) {
        CyberiadaSMEditorAbstractItem::mouseReleaseEvent(event);
        return;
    }
    CyberiadaSMEditorAbstractItem::mouseReleaseEvent(event);
    // a non-connection-point pseudostate dropped onto another state reparents there
    // (EDIT-TOOL-13); a connection point stays pinned and never reparents
    if (!CyberiadaSMModel::isConnectionPoint(element)) {
        if (prevItemUnderCursor) prevItemUnderCursor->setHighlighted(false);
        updateParent(prevItemUnderCursor);
    }
}

void CyberiadaSMEditorVertexItem::updateParent(CyberiadaSMEditorAbstractItem *newParent)
{
    if (newParent == nullptr) {
        // dropped on empty space: keep it in its own state machine
        Cyberiada::StateMachine* sm = model->rootDocument()->get_parent_sm(element);
        if (sm) model->updateParent(model->elementToIndex(element), sm->get_id());
    } else {
        model->updateParent(model->elementToIndex(element), newParent->getId());
    }
}

void CyberiadaSMEditorVertexItem::hoverMoveEvent(QGraphicsSceneHoverEvent *event)
{
    if (!isSelected() || !isEditable()) {
        event->ignore();
        return;
    }

    setCursor(QCursor(Qt::SizeAllCursor));
    QGraphicsItem::hoverMoveEvent(event);
}

/* -----------------------------------------------------------------------------
 * Vertex Name
 * ----------------------------------------------------------------------------- */

VertexTitle::VertexTitle(const QString& text, CyberiadaSMEditorVertexItem* parent):
    EditableTextItem(text, parent)
{
    setFontRole(fontRoleTransition);   // a light label, like a transition label
    setTextAlignment(Qt::AlignCenter);
    setTextWidthEnabled(false);        // the label hugs its text
    setTextMargin(0);
}

void VertexTitle::paint(QPainter *painter, const QStyleOptionGraphicsItem *o, QWidget *w)
{
    // a translucent box behind the name, mirroring a transition label
    if (!toPlainText().isEmpty()) {
        QColor color = painter->background().color();
        color.setAlpha(230);
        painter->setBrush(color);
        painter->setPen(Qt::NoPen);
        painter->drawRect(boundingRect());
    }
    paintFindMarks(painter);
    QGraphicsTextItem::paint(painter, o, w);
}

void VertexTitle::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    // while editing, place the caret; otherwise the press belongs to the point,
    // so ignore it and let the vertex drag (the name is edited by a double click)
    if (hasFocus()) { QGraphicsTextItem::mousePressEvent(event); return; }
    event->ignore();
}

void VertexTitle::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (hasFocus()) { QGraphicsTextItem::mouseMoveEvent(event); return; }
    event->ignore();
}

void VertexTitle::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (hasFocus()) { QGraphicsTextItem::mouseReleaseEvent(event); return; }
    event->ignore();
}

void VertexTitle::focusOutEvent(QFocusEvent *event)
{
    setTextInteractionFlags(Qt::NoTextInteraction);
    isEdit = false;
    QTextCursor cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);

    CyberiadaSMEditorAbstractItem* owner = dynamic_cast<CyberiadaSMEditorAbstractItem*>(parentItem());
    QString newName = toPlainText().trimmed();
    QGraphicsTextItem::focusOutEvent(event);
    if (!owner || CyberiadaSMEditorScene::discardsEdits(this)) return;

    QString current = QString(owner->getElement()->get_name().c_str());
    if (newName != current) {
        // a vertex may be nameless, so the empty name is allowed (it clears it)
        owner->getModel()->updateTitle(owner->getIndex(), newName);
    }
}
