/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The gestures of an architecture: the drags, the tools (docs/ARCH.md, Input)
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
#include <QGraphicsPathItem>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QLineF>
#include <QToolTip>
#include <cfloat>
#include <cmath>

#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_comment_item.h"
#include "dotsignal.h"
#include "execution_context.h"
#include "settings_manager.h"

// the band of a level drawn by the Level tool: a smaller drag places nothing
static const double LEVEL_BAND_MIN = 40;
// the side of a junction or a port in the preview
static const double PREVIEW_DOT = 6;
static const double PREVIEW_Z = 1e6;
// of the blocks the Devices view hides
static const QColor OUTLINE_COLOR(170, 170, 170);
// of its line in pixels, over the one of a wire
static const int PREVIEW_WIDTH = 2;
// of a line of the grid, in its steps
static const double LINE_EPSILON = 1e-6;
// two sizes of a block nearer than this are the same
static const double SIZE_EPSILON = 0.01;
// the zone of a dragged border, on both sides of it (as of a state)
static const double BORDER_HIT = 7;
// off the grid a dragged segment joins a line this near
static const double SEGMENT_JOIN = 3;
// the kinds the Level tool offers in turn (Gat's three, docs/ARCH.md) and their time scales
static const struct {
    const char* kind;
    const char* name;
    const char* time;
} LEVEL_DEFAULTS[] = {
    { "planning", "Planning", "1 s" },
    { "scenario", "Scenario", "10 ms" },
    { "reaction", "Reaction", "1 ms" },
};
static const char* const KIND_SYSTEM = "system";
static const char* const LEVEL_OTHER_KIND = "level";
static const char* const LEVEL_OTHER_NAME = "Level";
static const char* const LEVEL_OTHER_TIME = "10 ms";

static double segmentDistance(const QPointF& p, const QPointF& a, const QPointF& b)
{
    QPointF d = b - a;
    double length = d.x() * d.x() + d.y() * d.y();
    double t = length > 0 ? ((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / length : 0;
    t = qBound(0.0, t, 1.0);
    return QLineF(p, a + t * d).length();
}

// the next bend: horizontal or vertical by the longer axis of the move
static QPointF orthogonalFrom(const QPointF& from, const QPointF& to)
{
    QPointF d = to - from;
    return qAbs(d.x()) >= qAbs(d.y()) ? QPointF(to.x(), from.y()) : QPointF(from.x(), to.y());
}

static QRectF centredRect(const QPointF& center, const QSizeF& size)
{
    return QRectF(center.x() - size.width() / 2, center.y() - size.height() / 2, size.width(), size.height());
}

// the step a gesture snaps to, 0 for none (EDIT-ARCH-23)
static double gridStep(Qt::KeyboardModifiers mods)
{
    return snapActive(mods) ? SettingsManager::instance().getGridSpacing() : 0;
}

// the first line of the grid from the coordinate on; without a grid the coordinate
static double lineFrom(double at, double step)
{
    return step > 0 ? std::ceil(at / step - LINE_EPSILON) * step : at;
}

// the title of a level at the top left of its band: it drags the level
static QRectF titleRect(const ArchElementPlace& level)
{
    return QRectF(centredRect(level.scene, level.size).topLeft(), ArchLevelItem::titleSize(level));
}

static bool isHorizontal(const QPointF& a, const QPointF& b)
{
    return qAbs(a.y() - b.y()) < qAbs(a.x() - b.x());
}

static bool isArchTool(ToolType tool)
{
    return tool == ToolType::ArchWire || tool == ToolType::ArchJunction || tool == ToolType::ArchLevel ||
           tool == ToolType::ArchElement || tool == ToolType::NewComment;
}

QString CyberiadaSMEditorScene::archPortAt(const QPointF& point, QString* port, QPointF* anchor) const
{
    const ArchLayout* layout = layoutOfArch.data();
    if (!layout) return QString();
    QString found;
    double best = ARCH_PORT_HIT;
    for (const ArchElementPlace& place : layout->elements()) {
        if (place.element->get_type() != Cyberiada::elementArchElement) continue;
        QString id = QString::fromStdString(place.element->get_id());
        const ArchElementItem* item = dynamic_cast<const ArchElementItem*>(elementIdToItemMap.value(id.toStdString()));
        for (const ArchPortPlace& p : place.ports) {
            // the view or View > Compact pins hides it: not there to click
            if (p.hidden || (item && !item->portDrawn(p))) continue;
            QPointF at = place.scene + p.pos;
            double distance = QLineF(point, at).length();
            if (distance <= best) {
                best = distance;
                found = id;
                *port = p.name;
                *anchor = at;
            }
        }
    }
    return found;
}

QString CyberiadaSMEditorScene::archLinkAt(const QPointF& point) const
{
    for (QGraphicsItem* item : items(point)) {
        CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(item);
        if (!ci || !ci->getElement()) continue;
        // what is drawn over the block takes the click
        const ArchElementItem* element = dynamic_cast<const ArchElementItem*>(item);
        ArchLink link;
        return element && element->linkAt(element->mapFromScene(point), &link) ? link.file : QString();
    }
    return QString();
}

QString CyberiadaSMEditorScene::archPartOf(const QString& board) const
{
    QString owner, id;
    return BoardPart::split(archPart, &owner, &id) && owner == board ? id : QString();
}

QStringList CyberiadaSMEditorScene::archPartTypes() const
{
    QStringList types;
    if (!layoutOfArch || !layoutOfArch->platform().readable) return types;
    for (const PlatformComponent& driver : layoutOfArch->platform().drivers) {
        if (driver.software && !driver.pin()) types << driver.name;
    }
    return types;
}

bool CyberiadaSMEditorScene::archAddsParts() const
{
    return layoutOfArch && checkMarksOn && !readOnly() && currentTool == ToolType::Select &&
        layoutOfArch->platform().readable;
}

bool CyberiadaSMEditorScene::archAddsPorts() const
{
    if (!archAddsParts()) return false;
    const QList<PlatformComponent>& drivers = layoutOfArch->platform().drivers;
    return std::any_of(drivers.begin(), drivers.end(), [](const PlatformComponent& driver) { return driver.pin(); });
}

ArchElementItem* CyberiadaSMEditorScene::archBoardAt(const QPointF& point, ArchBoardBlock* block) const
{
    for (QGraphicsItem* item : items(point)) {
        CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(item);
        if (!ci || !ci->getElement()) continue;
        // a wired pin is an item of its own over its board
        ArchElementItem* board = dynamic_cast<ArchElementItem*>(
            dynamic_cast<ArchPortItem*>(item) ? item->parentItem() : item);
        if (!board) return nullptr;
        *block = board->blockAt(board->mapFromScene(point));
        return board;
    }
    return nullptr;
}

void CyberiadaSMEditorScene::setArchPart(const QString& path)
{
    if (path == archPart) return;
    archPart = path;
    update();
    emit archPartSelected();
}

int CyberiadaSMEditorScene::archResizeSides(const QString& id, const QPointF& point) const
{
    const ArchLayout* layout = layoutOfArch.data();
    if (!layout || readOnly() || currentTool != ToolType::Select) return 0;
    const ArchElementPlace* place = layout->element(id);
    if (place && place->symbolOnly()) return 0;
    const QRectF r = layout->sceneRect(id);
    if (r.isNull() || !r.adjusted(-BORDER_HIT, -BORDER_HIT, BORDER_HIT, BORDER_HIT).contains(point)) return 0;
    int sides = 0;
    if (qAbs(point.x() - r.right()) < BORDER_HIT) sides |= CyberiadaSMEditorAbstractItem::Right;
    if (qAbs(point.y() - r.bottom()) < BORDER_HIT) sides |= CyberiadaSMEditorAbstractItem::Bottom;
    if (!sides) return 0;
    QString port;
    QPointF anchor;
    if (!archPortAt(point, &port, &anchor).isEmpty()) return 0;
    if (place && place->element->get_type() == Cyberiada::elementLevel) {
        // the title of the next band drags that one
        for (const ArchElementPlace& other : layout->elements()) {
            if (&other != place && other.element->get_type() == Cyberiada::elementLevel &&
                titleRect(other).contains(point)) {
                return 0;
            }
        }
    }
    return sides;
}

QString CyberiadaSMEditorScene::archBorderAt(const QPointF& point, int* sides) const
{
    const QPointF reach(BORDER_HIT, BORDER_HIT);
    for (QGraphicsItem* item : items(QRectF(point - reach, point + reach))) {
        CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(item);
        if (!ci || !ci->getElement() || dynamic_cast<ArchPortItem*>(item)) continue;
        const QString id = QString::fromStdString(ci->getElement()->get_id());
        *sides = archResizeSides(id, point);
        if (*sides) return id;
        // what is drawn over the border takes the press; a band holds what lies on it
        if (!dynamic_cast<ArchLevelItem*>(item) && item->contains(item->mapFromScene(point))) return QString();
    }
    return QString();
}

QPointF CyberiadaSMEditorScene::archOnWire(const QPointF& point, Qt::KeyboardModifiers mods) const
{
    QPointF on;
    QString wire = ArchEditor::wireAt(*layoutOfArch, point, &on);
    const ArchWirePlace* place = wire.isEmpty() ? nullptr : layoutOfArch->wire(wire);
    if (!place || !snapActive(mods)) return point;
    const QPolygonF& route = place->route;
    int segment = 0;
    for (int i = 1; i + 1 < route.size(); i++) {
        if (segmentDistance(on, route[i], route[i + 1]) < segmentDistance(on, route[segment], route[segment + 1])) {
            segment = i;
        }
    }
    const QPointF& a = route[segment];
    const QPointF& b = route[segment + 1];
    bool found = isHorizontal(a, b)
        ? snapWithin(&on.rx(), qMin(a.x(), b.x()), qMax(a.x(), b.x()))
        : snapWithin(&on.ry(), qMin(a.y(), b.y()), qMax(a.y(), b.y()));
    // not onto an end of the wire, nor onto another wire crossing there
    if (!found || QLineF(on, route.first()).length() <= ARCH_PORT_HIT ||
        QLineF(on, route.last()).length() <= ARCH_PORT_HIT || ArchEditor::wireAt(*layoutOfArch, on) != wire) {
        return point;
    }
    return on;
}

QPointF CyberiadaSMEditorScene::archBend(const QPointF& point, Qt::KeyboardModifiers mods) const
{
    const QPointF& last = archWire.points.last();
    QPointF bend = orthogonalFrom(last, point);
    if (!snapActive(mods)) return bend;
    return isHorizontal(last, bend) ? QPointF(snapCoord(bend.x()), last.y()) : QPointF(last.x(), snapCoord(bend.y()));
}

QPointF CyberiadaSMEditorScene::archOnGrid(const QPointF& delta, Qt::KeyboardModifiers mods) const
{
    const ArchLayout* layout = layoutOfArch.data();
    // a segment joins its neighbours without the grid too, a rect stops at its least size
    const bool joins = archDrag.kind == ArchDrag::Segment && !(mods & Qt::AltModifier);
    if (!snapActive(mods) && !joins && archDrag.kind != ArchDrag::Resize) return delta;
    switch (archDrag.kind) {
    case ArchDrag::Element:
    case ArchDrag::Level: {
        const ArchElementPlace* place = layout->element(archDrag.id);
        return place ? ArchEditor::onGrid(*place, archDrag.origin + delta, gridStep(mods)) - archDrag.origin : delta;
    }
    case ArchDrag::Comment: {
        const ArchCommentPlace* place = layout->comment(archDrag.id);
        if (!place) return delta;
        QPointF corner = place->rect().topLeft() + place->scene - place->center;
        return snapToGrid(corner + delta, mods) - corner;
    }
    case ArchDrag::Junction:
        return snapToGrid(archDrag.origin + delta, mods) - archDrag.origin;
    case ArchDrag::Port: {
        const ArchElementPlace* place = layout->element(archDrag.id);
        if (!place) return delta;
        QString side;
        QPointF on = place->scene + ArchLayout::nearestBorder(archDrag.origin + delta - place->scene, place->size, &side);
        // clear of the corners: there the side is not known
        QRectF block = centredRect(place->scene, place->size);
        block.adjust(ARCH_PORT_HIT, ARCH_PORT_HIT, -ARCH_PORT_HIT, -ARCH_PORT_HIT);
        bool found = side == "left" || side == "right" ? snapWithin(&on.ry(), block.top(), block.bottom())
                                                       : snapWithin(&on.rx(), block.left(), block.right());
        return found ? on - archDrag.origin : delta;
    }
    case ArchDrag::Resize: {
        const double step = gridStep(mods);
        QRectF to = archDrag.rect;
        const QPointF corner = snapToGrid(to.bottomRight() + delta, mods);
        if (archDrag.sides & CyberiadaSMEditorAbstractItem::Right) to.setRight(corner.x());
        if (archDrag.sides & CyberiadaSMEditorAbstractItem::Bottom) to.setBottom(corner.y());
        // at the least size the next line past it; a wider block may take the names of its ports
        for (bool grown = true; grown;) {
            const QSizeF least = layout->fit(archDrag.id, to.size());
            const bool wider = least.width() > to.width() + SIZE_EPSILON;
            const bool higher = least.height() > to.height() + SIZE_EPSILON;
            if (wider) to.setRight(lineFrom(to.left() + least.width(), step));
            if (higher) to.setBottom(lineFrom(to.top() + least.height(), step));
            grown = wider || higher;
        }
        return to.bottomRight() - archDrag.rect.bottomRight();
    }
    case ArchDrag::Segment: {
        const ArchWirePlace* place = layout->wire(archDrag.id);
        if (!place) return delta;
        const QPolygonF& route = place->route;
        const int i = archDrag.segment;
        const bool horizontal = isHorizontal(route[i], route[i + 1]);
        const double own = horizontal ? route[i].y() : route[i].x();
        const double free = own + (horizontal ? delta.y() : delta.x());
        const bool snapped = snapActive(mods);
        double to = snapped ? snapCoord(free) : free;
        double nearest = snapped ? qAbs(to - free) : SEGMENT_JOIN;
        // the ports may be off the grid
        for (double l : layout->joinLines(archDrag.id, i)) {
            if (qAbs(l - free) >= nearest) continue;
            nearest = qAbs(l - free);
            to = l;
        }
        return horizontal ? QPointF(delta.x(), to - own) : QPointF(to - own, delta.y());
    }
    default:
        return delta;
    }
}

QString CyberiadaSMEditorScene::archHandleAt(const QPointF& point, bool* source) const
{
    const QList<QGraphicsItem*> selected = selectedItems();
    ArchWireItem* wire = selected.size() == 1 ? dynamic_cast<ArchWireItem*>(selected.first()) : nullptr;
    return wire && wire->handleAt(point, source) ? QString::fromStdString(wire->getElement()->get_id()) : QString();
}

void CyberiadaSMEditorScene::archRewirePreview(const QPointF& point, Qt::KeyboardModifiers mods)
{
    const ArchWirePlace* place = layoutOfArch->wire(archDrag.id);
    if (!place || place->route.isEmpty()) return;
    // from the end that stays to the one found under the cursor
    QPointF stays = archDrag.source ? place->route.last() : place->route.first();
    QPointF to = point;
    ArchWireEnd end;
    QPointF anchor;
    QPainterPath path;
    if (archEndAt(point, true, mods, &end, &anchor)) {
        to = anchor;
        path.addEllipse(to, PREVIEW_DOT, PREVIEW_DOT);
    }
    path.moveTo(stays);
    path.lineTo(orthogonalFrom(stays, to));
    path.lineTo(to);
    archShowPreview(path);
}

bool CyberiadaSMEditorScene::archEndAt(const QPointF& point, bool onWire, Qt::KeyboardModifiers mods,
                                       ArchWireEnd* end, QPointF* anchor) const
{
    *end = ArchWireEnd();
    QString port;
    QString element = archPortAt(point, &port, anchor);
    if (!element.isEmpty()) {
        end->element = element;
        end->port = port;
        return true;
    }
    for (QGraphicsItem* item : items(point)) {
        if (ArchJunctionItem* junction = dynamic_cast<ArchJunctionItem*>(item)) {
            end->junction = QString::fromStdString(junction->getElement()->get_id());
            *anchor = layoutOfArch->junction(end->junction);
            return true;
        }
    }
    if (onWire && !ArchEditor::wireAt(*layoutOfArch, point).isEmpty()) {
        end->atPoint = true;
        end->point = archOnWire(point, mods);
        ArchEditor::wireAt(*layoutOfArch, end->point, anchor);
        return true;
    }
    return false;
}

void CyberiadaSMEditorScene::archShowPreview(const QPainterPath& path)
{
    if (!archPreview) {
        archPreview = new QGraphicsPathItem();
        QPen pen(Qt::black, PREVIEW_WIDTH, Qt::DashLine);
        pen.setCosmetic(true);
        archPreview->setPen(pen);
        archPreview->setZValue(PREVIEW_Z);
        addItem(archPreview);
    }
    archPreview->setPath(path);
}

void CyberiadaSMEditorScene::setArchView(ArchView view)
{
    if (view == viewOfArch) return;
    viewOfArch = view;
    if (layoutOfArch) {
        archCancel();
        archRelayout();
        if (!hasTool(currentTool) || (currentTool == ToolType::ArchElement && !hasArchElement(archElementType))) {
            setCurrentTool(ToolType::Select);
            emit toolChanged(ToolType::Select);
        }
    }
    emit archViewChanged();
}

bool CyberiadaSMEditorScene::hasArchElement(const QString& type) const
{
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    return viewOfArch == ArchView::Circuit || !definition || !definition->circuit();
}

void CyberiadaSMEditorScene::archReveal(const QString& id)
{
    if (layoutOfArch && layoutOfArch->hidden(id)) setArchView(ArchView::Circuit);
}

void CyberiadaSMEditorScene::archUpdateOutlines()
{
    const bool placed = currentTool == ToolType::ArchElement || currentTool == ToolType::ArchLevel ||
        currentTool == ToolType::NewComment;
    const bool dragged = archDrag.moved &&
        (archDrag.kind == ArchDrag::Element || archDrag.kind == ArchDrag::Level || archDrag.kind == ArchDrag::Comment ||
         archDrag.kind == ArchDrag::Resize);
    QPainterPath path;
    if (layoutOfArch && checkMarksOn && (placed || dragged)) {
        for (const ArchElementPlace& place : layoutOfArch->elements()) {
            if (place.hidden) path.addRect(centredRect(place.scene, place.size));
        }
    }
    if (path.isEmpty()) {
        delete archOutlines;
        archOutlines = nullptr;
        return;
    }
    if (!archOutlines) {
        archOutlines = new QGraphicsPathItem();
        QPen pen(OUTLINE_COLOR, 1, Qt::DashLine);
        pen.setCosmetic(true);
        archOutlines->setPen(pen);
        archOutlines->setZValue(PREVIEW_Z);
        addItem(archOutlines);
    }
    archOutlines->setPath(path);
}

void CyberiadaSMEditorScene::archDropPreview()
{
    if (!archPreview) return;
    removeItem(archPreview);
    delete archPreview;
    archPreview = nullptr;
}

void CyberiadaSMEditorScene::archRefused(const QString& reason, const QPointF& at)
{
    if (!views().isEmpty()) {
        QGraphicsView* view = views().first();
        QToolTip::showText(view->viewport()->mapToGlobal(view->mapFromScene(at)), reason, view->viewport());
    }
    emit archEditRefused(reason);
}

void CyberiadaSMEditorScene::setCheckMarks(const QStringList& ids)
{
    QSet<QString> marks;
    QString element, port;
    auto mark = [&](const QString& id) {
        if (layoutOfArch->portOf(id, &element, &port)) marks.insert(element);
        else if (layoutOfArch->element(id)) marks.insert(id);
    };
    for (const QString& id : ids) {
        if (!layoutOfArch) break;
        if (const ArchWirePlace* wire = layoutOfArch->wire(id)) {
            mark(QString::fromStdString(wire->connection->source_element_id()));
            mark(QString::fromStdString(wire->connection->target_element_id()));
        } else {
            mark(id);
        }
    }
    if (marks == checkMarks) return;
    checkMarks = marks;
    update();
}

void CyberiadaSMEditorScene::setCheckMarksShown(bool on)
{
    if (on == checkMarksOn) return;
    checkMarksOn = on;
    archUpdateOutlines();
    update();
}

bool CyberiadaSMEditorScene::refreshArchReferences()
{
    if (!layoutOfArch || !layoutOfArch->referencesChanged()) return false;
    // the document stays, its items are made again with the selection brought back
    slotModelAboutToBeReset();
    slotModelReset();
    return true;
}

void CyberiadaSMEditorScene::archSelect(const QStringList& ids)
{
    clearSelection();
    QString board, part;
    for (const QString& id : ids) {
        QGraphicsItem* item = elementIdToItemMap.value(id.toStdString());
        // an id of an element may have a dot, a timer's path always has one
        if (!item && layoutOfArch && BoardPart::split(id, &board, &part)) {
            const ArchElementPlace* place = layoutOfArch->element(board);
            if (!place || !place->has(part)) continue;
            if ((item = elementIdToItemMap.value(board.toStdString()))) item->setSelected(true);
            if (ids.size() == 1) setArchPart(id);
            continue;
        }
        if (item) item->setSelected(true);
    }
}

bool CyberiadaSMEditorScene::archCancel()
{
    bool cancelled = archWire.active || archBanding || archDrag.kind != ArchDrag::None;
    archWire = ArchWireDraw();
    archBanding = false;
    archDrag = ArchDrag();
    archDropPreview();
    archUpdateOutlines();
    return cancelled;
}

void CyberiadaSMEditorScene::archDragPreview(const QPointF& delta)
{
    const ArchLayout* layout = layoutOfArch.data();
    QPainterPath path;
    switch (archDrag.kind) {
    case ArchDrag::Element:
    case ArchDrag::Level: {
        const ArchElementPlace* place = layout->element(archDrag.id);
        if (place) path.addRect(centredRect(archDrag.origin + delta, place->size));
        break;
    }
    case ArchDrag::Comment: {
        const ArchCommentPlace* place = layout->comment(archDrag.id);
        if (place) path.addRect(place->rect().translated(place->scene - place->center + delta));
        break;
    }
    case ArchDrag::Junction:
        path.addEllipse(archDrag.origin + delta, PREVIEW_DOT, PREVIEW_DOT);
        break;
    case ArchDrag::Port: {
        const ArchElementPlace* place = layout->element(archDrag.id);
        if (place) {
            QPointF on = place->scene + ArchLayout::nearestBorder(archDrag.origin + delta - place->scene, place->size);
            path.addEllipse(on, PREVIEW_DOT, PREVIEW_DOT);
        }
        break;
    }
    case ArchDrag::Segment:
        path.addPolygon(layout->movedSegment(archDrag.id, archDrag.segment, delta));
        break;
    case ArchDrag::Resize:
        path.addRect(archDrag.rect.adjusted(0, 0, delta.x(), delta.y()));
        break;
    default:
        break;
    }
    archShowPreview(path);
}

void CyberiadaSMEditorScene::archNoteEdited(const Cyberiada::Element* note)
{
    if (archRelayoutPosted) return;
    const QString id = QString::fromStdString(note->get_id());
    const ArchLayout fresh(model->rootDocument(), ArchElementItem::metrics());
    const ArchCommentPlace* before = layoutOfArch->comment(id);
    const ArchCommentPlace* now = fresh.comment(id);
    if (!before && !now) return;
    if (before && now && before->size == now->size && before->center == now->center) return;
    archRelayoutPosted = true;
    QMetaObject::invokeMethod(this, &CyberiadaSMEditorScene::archRelayout, Qt::QueuedConnection);
}

void CyberiadaSMEditorScene::archRelayout()
{
    archRelayoutPosted = false;
    if (!layoutOfArch || !model || !model->rootDocument()) return;
    QStringList selected;
    for (QGraphicsItem* item : selectedItems()) {
        CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(item);
        if (ci && ci->getElement()) selected << QString::fromStdString(ci->getElement()->get_id());
    }
    if (!archPart.isEmpty()) selected = QStringList() << archPart;
    loadScene(false);
    archSelect(selected);
}

bool CyberiadaSMEditorScene::archPress(QGraphicsSceneMouseEvent* event)
{
    if (!layoutOfArch) return false;
    QPointF p = event->scenePos();
    if (currentTool == ToolType::Select) {
        archDrag = ArchDrag();
        archDrag.press = p;
        // a handle of the selected wire is over the port: the selection stays (EDIT-ARCH-24)
        QString rewired = event->button() == Qt::LeftButton ? archHandleAt(p, &archDrag.source) : QString();
        if (!rewired.isEmpty()) {
            archDrag.kind = ArchDrag::WireEnd;
            archDrag.id = rewired;
            return true;
        }
        // the selection as usual; the drag is applied on release
        QGraphicsScene::mousePressEvent(event);
        // a part of the board alone selected, a port by its pin (EDIT-ARCH-33); a free pin that is
        // stored is an item of its own
        ArchBoardBlock block;
        ArchElementItem* board = archBoardAt(p, &block);
        const QString id = board ? QString::fromStdString(board->getElement()->get_id()) : QString();
        const QStringList selected = selectedIds();
        const Cyberiada::Element* pressed = selected.size() == 1 ? model->idToElement(selected.first()) : nullptr;
        const bool onPort = block.kind == ArchBoardBlock::Port && pressed &&
            pressed->get_type() == Cyberiada::elementPort && pressed->get_parent() == board->getElement();
        if (onPort) {
            archSelect(QStringList() << id);
            archDrag.part = BoardPart::path(id, block.id);
        }
        setArchPart(!block.id.isEmpty() && (onPort || selected == QStringList(id)) ? BoardPart::path(id, block.id) : QString());
        // a handle of a comment link drags itself, not what lies under it (EDIT-ARCH-25)
        if (dynamic_cast<DotSignal*>(mouseGrabberItem())) return true;
        const ArchLayout* layout = layoutOfArch.data();
        QString port;
        QPointF anchor;
        QString owner = archPortAt(p, &port, &anchor);
        if (owner.isEmpty() && event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier) {
            archDrag.link = archLinkAt(p);
        }
        if (readOnly()) return true;
        const ArchElementPlace* ownerPlace = owner.isEmpty() ? nullptr : layout->element(owner);
        if (ownerPlace && !ownerPlace->symbolOnly()) {
            archDrag.kind = ArchDrag::Port;
            archDrag.id = owner;
            archDrag.port = port;
            archDrag.origin = anchor;
            return true;
        }
        const QString resized = archDrag.link.isEmpty() ? archBorderAt(p, &archDrag.sides) : QString();
        if (!resized.isEmpty()) {
            archDrag.kind = ArchDrag::Resize;
            archDrag.id = resized;
            archDrag.rect = layout->sceneRect(resized);
            // the border is pressed from outside too
            if (selectedIds() != QStringList(resized)) archSelect(QStringList() << resized);
            return true;
        }
        for (QGraphicsItem* item : items(p)) {
            CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(item);
            if (!ci || !ci->getElement()) continue;
            QString id = QString::fromStdString(ci->getElement()->get_id());
            if (dynamic_cast<ArchJunctionItem*>(item)) {
                archDrag.kind = ArchDrag::Junction;
                archDrag.id = id;
                archDrag.origin = layout->junction(id);
            } else if (dynamic_cast<ArchElementItem*>(item)) {
                const ArchElementPlace* place = layout->element(id);
                if (!place) continue;
                archDrag.kind = ArchDrag::Element;
                archDrag.id = id;
                archDrag.origin = place->scene;
            } else if (dynamic_cast<CyberiadaSMEditorCommentItem*>(item)) {
                const ArchCommentPlace* place = layout->comment(id);
                if (!place) continue;
                archDrag.kind = ArchDrag::Comment;
                archDrag.id = id;
                archDrag.origin = place->scene;
            } else if (dynamic_cast<ArchWireItem*>(item)) {
                const ArchWirePlace* place = layout->wire(id);
                if (!place || place->route.size() < 2) continue;
                int nearest = 0;
                double best = DBL_MAX;
                for (int i = 0; i + 1 < place->route.size(); i++) {
                    double d = segmentDistance(p, place->route[i], place->route[i + 1]);
                    if (d < best) {
                        best = d;
                        nearest = i;
                    }
                }
                archDrag.kind = ArchDrag::Segment;
                archDrag.id = id;
                archDrag.segment = nearest;
                archDrag.origin = p;
            } else if (dynamic_cast<ArchLevelItem*>(item)) {
                // a level is dragged by its title
                const ArchElementPlace* place = layout->element(id);
                if (!place) continue;
                if (!titleRect(*place).contains(p)) continue;
                archDrag.kind = ArchDrag::Level;
                archDrag.id = id;
                archDrag.origin = place->scene;
            } else {
                continue;
            }
            break;
        }
        return true;
    }
    if (!isArchTool(currentTool)) return false;
    // the tools act on the release: a click
    if (currentTool == ToolType::ArchLevel && !readOnly()) {
        archBanding = true;
        archBandStart = p;
    }
    return true;
}

bool CyberiadaSMEditorScene::archMove(QGraphicsSceneMouseEvent* event)
{
    if (!layoutOfArch) return false;
    QPointF p = event->scenePos();
    if (archDrag.kind != ArchDrag::None && (event->buttons() & Qt::LeftButton)) {
        QGraphicsScene::mouseMoveEvent(event);
        if (!archDrag.moved && QLineF(p, archDrag.press).length() < QApplication::startDragDistance()) return true;
        if (!archDrag.moved) {
            archDrag.moved = true;
            archUpdateOutlines();
        }
        if (archDrag.kind == ArchDrag::WireEnd) archRewirePreview(p, event->modifiers());
        else archDragPreview(archOnGrid(p - archDrag.press, event->modifiers()));
        return true;
    }
    if (archBanding) {
        QRectF drawn;
        for (const ArchElementPlace& place : layoutOfArch->elements()) drawn |= centredRect(place.scene, place.size);
        double left = drawn.isNull() ? p.x() : drawn.left();
        double right = drawn.isNull() ? p.x() : drawn.right();
        double from = snapToGrid(archBandStart, event->modifiers()).y();
        double to = snapToGrid(p, event->modifiers()).y();
        QPainterPath path;
        path.addRect(QRectF(QPointF(qMin(left, p.x()), from), QPointF(qMax(right, p.x()), to)).normalized());
        archShowPreview(path);
        return true;
    }
    if (archWire.active) {
        QGraphicsScene::mouseMoveEvent(event);
        QPolygonF line = archWire.points;
        ArchWireEnd end;
        QPointF anchor;
        bool found = archEndAt(p, true, event->modifiers(), &end, &anchor);
        line.append(found ? orthogonalFrom(line.last(), anchor) : archBend(p, event->modifiers()));
        QPainterPath path;
        path.addPolygon(line);
        archShowPreview(path);
        return true;
    }
    return false;
}

bool CyberiadaSMEditorScene::archDoubleClick(QGraphicsSceneMouseEvent* event)
{
    if (!layoutOfArch || currentTool != ToolType::Select) return false;
    const QPointF p = event->scenePos();
    // what a link stands for, in the Circuit view (EDIT-ARCH-36)
    const QList<QGraphicsItem*> at = items(p);
    if (const ArchNetLinkItem* item = at.isEmpty() ? nullptr : dynamic_cast<ArchNetLinkItem*>(at.first())) {
        const ArchNetLink link = item->place();
        setArchView(ArchView::Circuit);
        archSelect(link.through.isEmpty() ? QStringList(link.wire) : link.through);
        return true;
    }
    if (readOnly()) return false;
    ArchBoardBlock block;
    ArchElementItem* board = archBoardAt(p, &block);
    if (block.adds || block.kind == ArchBoardBlock::Timer || block.kind == ArchBoardBlock::Port) {
        archPartGesture(QString::fromStdString(board->getElement()->get_id()), block);
        return true;
    }
    for (QGraphicsItem* item : items(p)) {
        ArchJunctionItem* junction = dynamic_cast<ArchJunctionItem*>(item);
        if (!junction) continue;
        // the items are made again: the junction is gone after the edit
        const QString id = QString::fromStdString(junction->getElement()->get_id());
        QString error, wire;
        if (ArchEditor(model, ArchElementItem::metrics()).joinWires(id, &error, &wire)) archSelect(QStringList() << wire);
        else archDrag.refused = error;
        return true;
    }
    return false;
}

// a gray block is added, a bold one renamed (EDIT-ARCH-33, EDIT-ARCH-34)
void CyberiadaSMEditorScene::archPartGesture(const QString& board, const ArchBoardBlock& block)
{
    if (!block.adds) {
        requestArchRename(BoardPart::path(board, block.id));
        return;
    }
    const bool hardware = block.kind == ArchBoardBlock::Hardware;
    const QString pin = block.kind == ArchBoardBlock::Pin ? block.id : QString();
    if (!qApp->property("batchMode").toBool()) {
        emit archPartRequested(board, hardware ? block.id : QString(), pin);
        return;
    }
    // a batch takes the first type and its proposed id
    ArchEditor editor(model, ArchElementItem::metrics());
    BoardPart part;
    if (hardware) {
        part.type = block.id;
    } else if (pin.isEmpty()) {
        part.type = archPartTypes().value(0);
        part.id = editor.proposedId(part.type);
    } else {
        for (const PlatformComponent& driver : layoutOfArch->platform().drivers) {
            if (!driver.pin() ||
                !ArchEditor::pinProblem(model->rootDocument(), layoutOfArch->platform(), board, driver, pin).isEmpty()) {
                continue;
            }
            part.type = driver.name;
            part.id = editor.proposedPortId(pin);
            part.values << qMakePair(QString(BoardPart::PIN), pin);
            break;
        }
    }
    QString error;
    if (editor.newPart(board, part, &error)) archSelect(QStringList() << BoardPart::path(board, hardware ? block.id : part.id));
    else archDrag.refused = error;
}

bool CyberiadaSMEditorScene::archRelease(QGraphicsSceneMouseEvent* event)
{
    if (!layoutOfArch) return false;
    QPointF p = event->scenePos();
    ArchEditor editor(model, ArchElementItem::metrics(), viewOfArch);
    QString error;
    const Qt::KeyboardModifiers mods = event->modifiers();
    if (currentTool == ToolType::Select) {
        QGraphicsScene::mouseReleaseEvent(event);
        ArchDrag drag = archDrag;
        QPointF delta = archOnGrid(p - drag.press, mods);
        archDrag = ArchDrag();
        archDropPreview();
        archUpdateOutlines();
        if (!drag.refused.isEmpty()) {
            archRefused(drag.refused, p);
            return true;
        }
        // a press and release in place only selects, on a link icon opens its file
        bool moved = drag.moved || QLineF(p, drag.press).length() >= QApplication::startDragDistance();
        if (!moved && !drag.part.isEmpty()) archSelect(QStringList() << drag.part);
        if (drag.kind == ArchDrag::WireEnd) {
            const ArchWirePlace* wire = layoutOfArch->wire(drag.id);
            if (!wire) return true;
            if (!moved) {
                // the handle was over a port or a junction
                archSelect(QStringList() << QString::fromStdString(drag.source ? wire->connection->source_element_id()
                                                                              : wire->connection->target_element_id()));
                return true;
            }
            ArchWireEnd end;
            QPointF anchor;
            // off any end and on the wire itself: nothing
            if (!archEndAt(p, true, mods, &end, &anchor) ||
                (end.atPoint && ArchEditor::wireAt(*layoutOfArch, end.point) == drag.id)) {
                return true;
            }
            if (editor.rewire(drag.id, drag.source, end, &error)) archSelect(QStringList() << drag.id);
            else archRefused(error, p);
            return true;
        }
        if (!moved && !drag.link.isEmpty()) {
            requestOpenFile(drag.link);
            return true;
        }
        if (drag.kind == ArchDrag::None || !moved) return true;
        bool ok = true;
        switch (drag.kind) {
        case ArchDrag::Port: {
            const ArchElementPlace* place = layoutOfArch->element(drag.id);
            ok = place && editor.movePort(drag.id, drag.port, drag.origin + delta - place->scene, &error);
            break;
        }
        case ArchDrag::Segment:
            ok = editor.moveSegment(drag.id, drag.segment, delta, &error);
            break;
        case ArchDrag::Resize: {
            const ArchElementPlace* place = layoutOfArch->element(drag.id);
            const ArchCommentPlace* note = layoutOfArch->comment(drag.id);
            const QPointF parent = place ? place->scene - place->center : note ? note->scene - note->center : QPointF();
            ok = editor.resize(drag.id, drag.rect.adjusted(0, 0, delta.x(), delta.y()).translated(-parent), &error);
            break;
        }
        default:
            ok = editor.drop(drag.id, drag.origin + delta, &error, gridStep(mods));
            break;
        }
        if (!ok) archRefused(error, p);
        return true;
    }
    if (!isArchTool(currentTool)) return false;
    if (readOnly()) return true;
    switch (currentTool) {
    case ToolType::ArchElement: {
        // a batch places the block, its file given by set-architecture
        const ElementDefinition* definition = ElementLibrary::instance().definition(archElementType);
        if (definition && definition->kind == KIND_SYSTEM && !qApp->property("batchMode").toBool()) {
            emit archSystemRequested(archElementType, p, gridStep(mods));
            break;
        }
        QString made;
        if (editor.newElement(archElementType, editor.proposedId(archElementType), &p, &error, &made, QString(),
                              gridStep(mods))) {
            archSelect(QStringList() << made);
        } else {
            archRefused(error, p);
        }
        break;
    }
    case ToolType::ArchJunction: {
        QString made;
        if (editor.newJunction(archOnWire(p, mods), &error, &made)) archSelect(QStringList() << made);
        else archRefused(error, p);
        break;
    }
    case ToolType::NewComment: {
        QString made;
        if (editor.newComment(p, tr("New comment"), &error, &made, gridStep(mods))) archSelect(QStringList() << made);
        else archRefused(error, p);
        break;
    }
    case ToolType::ArchLevel: {
        archBanding = false;
        archDropPreview();
        double from = snapToGrid(archBandStart, mods).y();
        double to = snapToGrid(p, mods).y();
        double top = qMin(from, to);
        double height = qAbs(to - from);
        if (height < LEVEL_BAND_MIN) break;
        // the first of the three kinds not taken, else a level of its own
        QSet<QString> taken;
        for (const ArchElementPlace& place : layoutOfArch->elements()) {
            if (place.element->get_type() == Cyberiada::elementLevel) {
                taken.insert(QString::fromStdString(static_cast<const Cyberiada::Level*>(place.element)->get_level_kind()));
            }
        }
        QString kind = LEVEL_OTHER_KIND, name = LEVEL_OTHER_NAME, time = LEVEL_OTHER_TIME;
        for (const auto& level : LEVEL_DEFAULTS) {
            if (taken.contains(level.kind)) continue;
            kind = level.kind;
            name = level.name;
            time = level.time;
            break;
        }
        QString made;
        if (editor.newLevel(kind, time, top, height, name, &error, &made)) archSelect(QStringList() << made);
        else archRefused(error, p);
        break;
    }
    case ToolType::ArchWire: {
        ArchWireEnd end;
        QPointF anchor;
        if (!archWire.active) {
            // it starts on a port or a junction
            if (!archEndAt(p, false, mods, &end, &anchor)) break;
            archWire.active = true;
            archWire.start = end;
            archWire.points = QPolygonF() << anchor;
            break;
        }
        if (archEndAt(p, true, mods, &end, &anchor)) {
            QSet<QString> before;
            for (const Cyberiada::Connection* c : model->rootDocument()->get_architecture()->get_connections()) {
                before.insert(QString::fromStdString(c->get_id()));
            }
            ArchWireDraw wire = archWire;
            if (editor.newWire(wire.start, end, wire.points.mid(1), &error)) {
                archCancel();
                QStringList made;
                for (const Cyberiada::Connection* c : model->rootDocument()->get_architecture()->get_connections()) {
                    QString id = QString::fromStdString(c->get_id());
                    if (!before.contains(id)) made << id;
                }
                archSelect(made);
            } else {
                // the end refused, the wire still drawn (EDIT-ARCH-8)
                archRefused(error, p);
            }
            break;
        }
        // on the block it starts from: the route would go through it (EDIT-ARCH-8)
        const ArchElementPlace* from = layoutOfArch->element(archWire.start.element);
        if (from && centredRect(from->scene, from->size).contains(p)) break;
        QPointF bend = archBend(p, mods);
        if (QLineF(bend, archWire.points.last()).length() > 0) archWire.points.append(bend);
        break;
    }
    default:
        break;
    }
    return true;
}

void CyberiadaSMEditorScene::keyPressEvent(QKeyEvent* event)
{
    // F2 renames the selected element or level (EDIT-ARCH-13)
    if (event->key() == Qt::Key_F2 && model && model->isArchitecture() && !focusItem() &&
        selectedItems().size() == 1) {
        ArchItem* item = dynamic_cast<ArchItem*>(selectedItems().first());
        if (item && (dynamic_cast<ArchElementItem*>(item) || dynamic_cast<ArchLevelItem*>(item))) {
            emit archRenameRequested(archPart.isEmpty() ? QString::fromStdString(item->getElement()->get_id())
                                                        : archPart);
            event->accept();
            return;
        }
    }
    // Esc drops the gesture of an architecture, then its tool (EDIT-ARCH-8)
    if (event->key() == Qt::Key_Escape && model && model->isArchitecture() && !focusItem()) {
        if (!archCancel() && isArchTool(currentTool)) {
            setCurrentTool(ToolType::Select);
            emit toolChanged(ToolType::Select);
        }
        event->accept();
        return;
    }
    QGraphicsScene::keyPressEvent(event);
}
