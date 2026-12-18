/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process scene structure test (see docs/TESTING.md, L4)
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

#include <QtTest>
#include <QPointer>
#include <QGraphicsView>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QFont>
#include <QTemporaryDir>
#include <cmath>
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_document.h"
#include "cyberiadasm_editor_transition_item.h"
#include "cyberiadasm_editor_state_item.h"
#include "cyberiadasm_editor_vertex_item.h"
#include "dotsignal.h"
#include "settings_manager.h"
#include "cyberiadasm_dump.h"
#include "editable_text_item.h"

class TestScene: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void cleanup();
	void test_load_scene();
	void test_item_hierarchy();
	void test_item_geometry();
	void test_loop_polyline();
	void test_inspector_region();
	void test_service_objects();
	void test_selection();
	void test_title_sync();
	void test_action_edit();
	void test_body_drag();
	void test_snap_corner();
	void test_export_font();
	void test_ctrl_axis_move();
	void test_new_sm_single_item();
	void test_double_click_action();
	void test_action_layout();
	void test_border_resize();
	void test_resize_snap();
	void test_comment_border_resize();
	void test_container_resize_clamp();
	void test_box_transition();
	void test_auto_attach();
	void test_new_element_place();
	void test_new_element_empty_canvas_at_press();
	void test_first_element_stays_in_view();
	void test_undo_gesture();
	void test_sm_border();
	void test_new_state();
	void test_new_transition();
	void test_new_comment();
	void test_comment_outside_border();
	void test_formal_comment_gains_item();
	void test_new_choice();
	void test_reparent();
	void test_delete();
	void test_multi_sm();
	void test_new_sm_place();
	void test_sm_contains();
	void test_sm_extends();
	void test_sm_title_size();
	void test_ctrl_snap_endpoint();
	void test_double_click_label();
	void test_empty_label_removes_action();
	void test_guard_newline_kept();
	void test_segment_drag_vertex();
	void test_remove_vertex();
	void test_retire_vertex_dots();
	void test_double_click_removes_vertex();
	void test_default_name_unique();
	void test_reparent_simple();
	void test_vertex_reparent_drag();
	void test_vertex_reparent_sem1();
	void test_retarget_id();
	void test_move_grows_parent();
	void test_batch_action_guard();
	void test_grow_skips_rectless_sm();
	void test_reset_discards_edit();
	void test_grow_cascades_to_ancestors();
	void test_grow_pushes_siblings();
	void test_drop_pushes_siblings();
	void test_reparent_into_descendant();
	void test_choice_edge_rule();
	void test_choice_tip_attach();
	void test_nested_state_grows_parent();
	void test_creation_tools();
	void test_comment_name();
	void test_transition_from_initial();
	void test_transition_boxes_tool();
	void test_label_move();
	void test_label_drag_tracks();
	void test_single_drag_retargets();
	void test_loop_default_polyline();
	void test_loop_bare_default();
	void test_loop_slots();
	void test_loop_materialise();
	void test_loop_resize_bends();
	void test_loop_label_outside();
	void test_loop_draw_side();
	void test_vertex_border_attach();
	void test_vertex_grows_parent();
	void test_command_sm_has_item();
	void test_frameless_border_persists();
	void test_promoted_composite_region_stable();
	void test_paste_state();
	void test_paste_transition();
	void test_sm_not_pasteable();
	void test_action_multiline();
	void test_internal_transition();
	void test_transition_edit();
	void test_action_bold();
	void test_transition_event_bold();
	void test_comment_snap();
	void test_choice_center_snap();
	void test_connection_point_clamp();
	void test_guard_bold_not_spread();
	void test_scene_rect_tracks_content();
	void test_name_only_state();
	void test_title_drag_through();
	void test_last_child_removed_centres_title();
	void test_vertex_name();
	void test_label_rect();
	void test_label_shrinks_on_edit();
	void test_meta_locked();
	void test_comment_relayout();
	void test_history();
	void test_submachine();
	void test_point_keeps_border();
	void test_promote_title();
	void test_empty_action_deletes();
	void test_component_comment_hidden();
	void test_select_over_composite();
	void test_resize_holds_children();
	void test_resize_holds_source_points();
	void test_model_resize_holds_endpoints();
	void test_clear_border_holds_content();
	void test_snap_border_rule();
	void test_snap_endpoint_drag();
	void test_snap_endpoint_corner();
	void test_snap_endpoint_exempt();
	void test_snap_endpoint_ctrl();
	void test_snap_endpoint_release();
	void test_snap_vertex_small_steps();
	void test_snap_vertex_insert();
	void test_snap_loop_seed();
	void test_snap_alt_suspends();
	void test_snap_label_free();
	void test_snap_roundtrip();
	void test_regions_computed();
	void test_regions_stored();
	void test_regions_save_reload();
	void test_bands_fit_text();
	void test_simple_state_fits_text();
	void test_resize_keeps_bands();
	void test_reparent_into_region();
	void test_font_change_moves_nothing();
	// runs last: it reloads and modifies the shared document
	void test_directional_grow();

private:
	int countItems(int type);
	static bool onBorder(const QRectF& box, const QPointF& p);
	void deleteTransition(const Cyberiada::ID& source, const Cyberiada::ID& target);
	void mouse(QEvent::Type type, const QPointF& scenePos, Qt::MouseButtons buttons,
			   Qt::KeyboardModifiers mods = Qt::NoModifier);
	CyberiadaSMEditorTransitionItem* loadPolyline();
	void dragDot(CyberiadaSMEditorTransitionItem* tr, int index, const QList<QPointF>& path,
				 Qt::KeyboardModifiers mods = Qt::NoModifier);
	CyberiadaSMEditorStateItem* stateItem(const Cyberiada::ID& id);
	QPointF sceneOffset(const Cyberiada::ID& id);
	CyberiadaSMModel* model;
	CyberiadaSMEditorScene* scene;
};

int TestScene::countItems(int type)
{
	int count = 0;
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin();
		 i != map.end(); i++) {
		if ((*i)->type() == type) count++;
	}
	return count;
}

// a left button gesture delivered through a given scene, as a view would
static void sceneMouse(CyberiadaSMEditorScene* sc, QEvent::Type type, const QPointF& scenePos,
					   Qt::MouseButtons buttons, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
	QGraphicsSceneMouseEvent event(type);
	event.setScenePos(scenePos);
	event.setScreenPos(scenePos.toPoint());
	event.setButton(Qt::LeftButton);
	event.setButtons(buttons);
	event.setModifiers(mods);
	QApplication::sendEvent(sc, &event);
}

// a left button gesture delivered through the shared scene
void TestScene::mouse(QEvent::Type type, const QPointF& scenePos, Qt::MouseButtons buttons,
					  Qt::KeyboardModifiers mods)
{
	sceneMouse(scene, type, scenePos, buttons, mods);
}

// on the boundary of a (rounded) box: inside it grown by a pixel, outside
// it shrunk by the corner radius
bool TestScene::onBorder(const QRectF& box, const QPointF& p)
{
	qreal r = ROUNDED_RECT_RADIUS + 1;
	return box.adjusted(-1, -1, 1, 1).contains(p) && !box.adjusted(r, r, -r, -r).contains(p);
}

// the drawn route of a transition in scene coordinates, point by point
static QList<QPointF> pathPoints(CyberiadaSMEditorTransitionItem* tr)
{
	QList<QPointF> points;
	QPainterPath path = tr->path();
	for (int i = 0; i < path.elementCount(); i++) points << QPointF(path.elementAt(i));
	return points;
}

// EDIT-EDGE-22: a loop route has bends, orthogonal segments, and none of its
// segments runs inside the box
static bool outsideRoute(const QList<QPointF>& points, const QRectF& box)
{
	const qreal EPS = 0.01;
	const int SAMPLES = 20;
	if (points.size() < 4) return false;
	QRectF inner = box.adjusted(1, 1, -1, -1);
	for (int i = 1; i < points.size(); i++) {
		QPointF a = points[i - 1], b = points[i];
		if (qAbs(a.x() - b.x()) > EPS && qAbs(a.y() - b.y()) > EPS) return false;
		for (int k = 0; k <= SAMPLES; k++) {
			if (inner.contains(a + (b - a) * k / SAMPLES)) return false;
		}
	}
	return true;
}

void TestScene::deleteTransition(const Cyberiada::ID& source, const Cyberiada::ID& target)
{
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin(); i != map.end(); i++) {
		if ((*i)->type() != CyberiadaSMEditorAbstractItem::TransitionItem) continue;
		Cyberiada::Element* e = dynamic_cast<CyberiadaSMEditorAbstractItem*>(*i)->getElement();
		const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(e);
		if (t->source_element_id() == source && t->target_element_id() == target) {
			QVERIFY(model->deleteElement(model->elementToIndex(e)));
			return;
		}
	}
	QFAIL("no such transition");
}

void TestScene::initTestCase()
{
	model = new CyberiadaSMModel(this);
	scene = new CyberiadaSMEditorScene(model, this);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
}

void TestScene::cleanup()
{
	// the model and scene are shared across tests: drop any mouse grab a gesture
	// left behind so it cannot reach into the next test's events
	if (scene) {
		if (QGraphicsItem* g = scene->mouseGrabberItem()) g->ungrabMouse();
	}
}

void TestScene::test_load_scene()
{
	// the item map mirrors the diagram structure
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	QCOMPARE(map.size(), 10);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::SMItem), 1);
	// the state item class covers the simple and the composite states
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::StateItem), 5);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::VertexItem), 1);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), 3);
}

void TestScene::test_item_hierarchy()
{
	// the items enter the scene through their parents, so a nested element
	// must sit in the region of its state and appear in the scene once
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	QGraphicsItem* sm = map.value("G");
	CyberiadaSMEditorStateItem* outer =
		dynamic_cast<CyberiadaSMEditorStateItem*>(map.value("node-0"));
	CyberiadaSMEditorStateItem* inner =
		dynamic_cast<CyberiadaSMEditorStateItem*>(map.value("node-0-0"));
	QVERIFY(sm && outer && inner);

	QVERIFY(!sm->parentItem());
	QCOMPARE(outer->parentItem(), sm);
	QCOMPARE(inner->parentItem(), static_cast<QGraphicsItem*>(outer->getRegion()));
	QCOMPARE(map.value("node-0-0-1")->parentItem(),
			 static_cast<QGraphicsItem*>(inner->getRegion()));
	// the transitions live at the top level
	QVERIFY(!map.value("edge-0")->parentItem());

	// every item belongs to this scene and is listed exactly once
	QList<QGraphicsItem*> items = scene->items();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin(); i != map.end(); i++) {
		QCOMPARE((*i)->scene(), static_cast<QGraphicsScene*>(scene));
		QCOMPARE(items.count(*i), 1);
	}
}

void TestScene::test_item_geometry()
{
	// a known state item sits at the model geometry (parent-local Qt coords)
	QGraphicsItem* item = scene->getMap().value("node-0-0-1");
	QVERIFY(item);
	QCOMPARE(item->pos(), QPointF(-100.0, 25.0));
}

void TestScene::test_loop_polyline()
{
	// the loop follows its polyline
	CyberiadaSMEditorTransitionItem* loop =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("edge-0"));
	QVERIFY(loop);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("edge-0"));
	QVERIFY(t->has_polyline());
	QRectF routed = loop->boundingRect();
	const Cyberiada::Polyline& pl = t->get_geometry_polyline();
	for (Cyberiada::Polyline::const_iterator i = pl.begin(); i != pl.end(); i++) {
		QVERIFY(routed.contains(loop->sourceCenter() + QPointF(i->x, i->y)));
	}
	// without the points it takes the default route between its stored ends,
	// outside the state, and stores nothing (EDIT-EDGE-22)
	QVERIFY(model->updateGeometry(model->elementToIndex(model->idToElement("edge-0")),
								  Cyberiada::Polyline()));
	QVERIFY(!t->has_polyline() || t->get_geometry_polyline().empty());
	QVERIFY(loop->isBareLoop());
	QRectF box = loop->source()->sceneBoundingRect();
	QList<QPointF> points = pathPoints(loop);
	QVERIFY(outsideRoute(points, box));
	QVERIFY(QLineF(points.first(), loop->sourceCenter() +
				   QPointF(t->get_source_point().x, t->get_source_point().y)).length() < 0.01);
	QVERIFY(QLineF(points.last(), loop->sourceCenter() +
				   QPointF(t->get_target_point().x, t->get_target_point().y)).length() < 0.01);
}

void TestScene::test_inspector_region()
{
	// the inspected region is the document's, the state rect without one
	// (EDIT-INSPECT-2); leaving the inspection gives a document without the
	// marker its regions computed from the texts, held as stored (EDIT-INSPECT-4)
	model->setInspected(true);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0"));
	QVERIFY(state);
	QVERIFY(state->getRegion());
	QVERIFY(!model->regionsStored());
	QCOMPARE(state->getRegion()->pos(), QPointF(0, 0));
	QCOMPARE(state->getRegion()->rect(), state->rect());

	// the model reset of the leaving reloads the scene: the items are new
	model->leaveInspection();
	state = dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0"));
	QVERIFY(state && state->getRegion());
	QVERIFY(model->regionsStored());
	QVERIFY(state->getRegion()->pos().y() > 0);   // below the title
	Cyberiada::Rect r;
	QVERIFY(CyberiadaSMModel::regionRect(model->idToElement("node-0"), r));
	QCOMPARE(state->getRegion()->pos(), QPointF(r.x, r.y));

	// the stored region is the inspected one now
	model->setInspected(true);
	QCOMPARE(state->getRegion()->pos(), QPointF(r.x, r.y));
	QCOMPARE(state->getRegion()->rect().size(), QSizeF(r.width, r.height));
	model->setInspected(false);
}

void TestScene::test_service_objects()
{
	// the service objects are a decoration: showing them must not move the
	// region, which is the graphics parent of every nested element
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0"));
	QVERIFY(state);
	QVERIFY(state->getRegion());

	// the setting is persisted, so the test states its own starting point
	SettingsManager::instance().setShowServiceObjects(false);
	QPointF pos = state->getRegion()->pos();
	QRectF rect = state->getRegion()->rect();

	SettingsManager::instance().setShowServiceObjects(true);
	QCOMPARE(state->getRegion()->pos(), pos);
	QCOMPARE(state->getRegion()->rect(), rect);

	SettingsManager::instance().setShowServiceObjects(false);
	QCOMPARE(state->getRegion()->pos(), pos);
	QCOMPARE(state->getRegion()->rect(), rect);

	// the inspection shows the stored region, whatever the decoration
	SettingsManager::instance().setShowServiceObjects(true);
	model->setInspected(true);
	QCOMPARE(state->getRegion()->pos(), pos);

	model->setInspected(false);
	SettingsManager::instance().setShowServiceObjects(false);
	QCOMPARE(state->getRegion()->pos(), pos);
}

void TestScene::test_selection()
{
	QGraphicsItem* first = scene->getMap().value("node-0-0-1");
	QGraphicsItem* second = scene->getMap().value("node-0-1");
	QVERIFY(first && second);
	scene->slotElementSelected(model->elementToIndex(model->idToElement("node-0-0-1")));
	QVERIFY(first->isSelected());
	scene->slotElementSelected(model->elementToIndex(model->idToElement("node-0-1")));
	QVERIFY(second->isSelected());
	QVERIFY(!first->isSelected());
}

void TestScene::test_title_sync()
{
	// the dataChanged path is the safe model->scene sync; the item survives
	// the update (reparent/delete through a connected scene stay untested -
	// the sync is re-entrant, see the batch driver)
	QVERIFY(model->updateTitle(model->elementToIndex(model->idToElement("node-0-0-1")),
							   "Synced"));
	QGraphicsItem* item = scene->getMap().value("node-0-0-1");
	QVERIFY(item);
	QVERIFY(scene->items().contains(item));
}

// the mutations below run through the connected scene: the row signals
// build and tear down the items

void TestScene::test_action_edit()
{
	// the commit of an action edit rebuilds the action items from the very
	// event handler of the edited one: the old item must outlive the call
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	QModelIndex index = model->elementToIndex(model->idToElement("node-0-1"));
	QVERIFY(model->newAction(index, Cyberiada::actionEntry, QString(), QString(), "first()"));
	StateAction* action = nullptr;
	for (QGraphicsItem* child : state->childItems()) {
		if ((action = dynamic_cast<StateAction*>(child))) break;
	}
	QVERIFY(action);
	// the prefix may sit on its own line when it doesn't fit (#6); the behaviour is stable
	QCOMPARE(action->getBehavior(), QString("first()"));

	// the in-scene edit path: focus, retype, commit on the focus out
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	action->setTextInteractionFlags(Qt::TextEditorInteraction);
	action->setFocus();
	QVERIFY(action->hasFocus());
	action->setPlainText("entry / second()");
	QPointer<StateAction> old(action);
	action->clearFocus();
	// the commit rebuilt the actions, but the emitting item must still be
	// alive here - it is destroyed only after its handlers left the stack
	QVERIFY(!old.isNull());
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QVERIFY(old.isNull());
	const Cyberiada::State* st =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-1"));
	QCOMPARE(int(st->get_actions().size()), 1);
	QCOMPARE(QString(st->get_actions()[0].get_behavior().c_str()), QString("second()"));

	// a multiline behaviour is shown under the keyword, as in the document
	action = nullptr;
	for (QGraphicsItem* child : state->childItems()) {
		if ((action = dynamic_cast<StateAction*>(child))) break;
	}
	QVERIFY(action);
	action->setTextInteractionFlags(Qt::TextEditorInteraction);
	action->setFocus();
	action->setPlainText("entry / a();\nb();");
	action->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QCOMPARE(QString(st->get_actions()[0].get_behavior().c_str()), QString("a();\nb();"));
	action = nullptr;
	for (QGraphicsItem* child : state->childItems()) {
		if ((action = dynamic_cast<StateAction*>(child))) break;
	}
	QVERIFY(action);
	QCOMPARE(action->toPlainText(), QString("entry/\na();\nb();"));
}

void TestScene::test_body_drag()
{
	// the select tool moves a state by its body; only the transition tool
	// draws a transition from it
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	const Cyberiada::State* element =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-1"));
	Cyberiada::Rect before = element->get_geometry_rect();
	int transitions = countItems(CyberiadaSMEditorAbstractItem::TransitionItem);
	// the free body area: the title and the actions sit at the top and the left
	QPointF centre = state->sceneBoundingRect().bottomRight() - QPointF(20, 20);

	scene->clearSelection();
	mouse(QEvent::GraphicsSceneMousePress, centre, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, centre + QPointF(30, 20), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, centre + QPointF(30, 20), Qt::NoButton);
	Cyberiada::Rect moved = element->get_geometry_rect();
	QCOMPARE(moved.x, before.x + 30);
	QCOMPARE(moved.y, before.y + 20);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions);

	scene->setCurrentTool(ToolType::Transition);
	centre = state->sceneBoundingRect().bottomRight() - QPointF(20, 20);
	mouse(QEvent::GraphicsSceneMousePress, centre, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, centre + QPointF(30, 20), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, centre + QPointF(30, 20), Qt::NoButton);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions + 1);
	QCOMPARE(element->get_geometry_rect().x, moved.x);
	scene->setCurrentTool(ToolType::Select);

	// the gesture left nothing armed: the next body drag moves again
	mouse(QEvent::GraphicsSceneMousePress, centre, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, centre + QPointF(-30, -20), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, centre + QPointF(-30, -20), Qt::NoButton);
	QCOMPARE(element->get_geometry_rect().x, before.x);
	QCOMPARE(element->get_geometry_rect().y, before.y);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions + 1);

	// the drawn loop goes away, the later tests count the diagram's own
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin(); i != map.end(); i++) {
		if ((*i)->type() != CyberiadaSMEditorAbstractItem::TransitionItem) continue;
		Cyberiada::Element* e = dynamic_cast<CyberiadaSMEditorAbstractItem*>(*i)->getElement();
		const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(e);
		if (t->source_element_id() == "node-0-1" && t->target_element_id() == "node-0-1") {
			QVERIFY(model->deleteElement(model->elementToIndex(e)));
			break;
		}
	}
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions);
}

void TestScene::test_double_click_action()
{
	// a double click on the free space adds the entry, then the exit
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-2"));
	QVERIFY(state);
	QModelIndex index = model->elementToIndex(model->idToElement("node-0-0-2"));
	QCOMPARE(state->missingActionType(), int(Cyberiada::actionEntry));
	QVERIFY(model->newAction(index, Cyberiada::actionEntry, QString(), QString(), "in()"));
	QCOMPARE(state->missingActionType(), int(Cyberiada::actionExit));
	QVERIFY(model->newAction(index, Cyberiada::actionExit, QString(), QString(), "out()"));
	QCOMPARE(state->missingActionType(), -1);
	QVERIFY(model->deleteAction(index, 1));
	QVERIFY(model->deleteAction(index, 0));
	QCOMPARE(state->missingActionType(), int(Cyberiada::actionEntry));
}

void TestScene::test_snap_corner()
{
	// grid snapping aligns a rectangle's top-left CORNER to the crossings; a
	// centre-origin item whose half-size is not a grid multiple would miss (#3).
	// spacing 20 exposes it on the native 150x150 state (75 is not a multiple)
	SettingsManager& sm = SettingsManager::instance();
	bool snapWas = sm.getSnapMode();
	double gridWas = sm.getGridSpacing();
	sm.setGridSpacing(20);
	sm.setSnapMode(true);

	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->setCurrentTool(ToolType::Select);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	scene->clearSelection();
	// a small body drag that keeps the state well inside its parent (no re-base)
	QPointF grab = state->sceneBoundingRect().bottomRight() - QPointF(20, 20);
	mouse(QEvent::GraphicsSceneMousePress, grab, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, grab + QPointF(-7, -6), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, grab + QPointF(-7, -6), Qt::NoButton);

	QPointF tl = state->sceneBoundingRect().topLeft();
	int rx = ((qRound(tl.x()) % 20) + 20) % 20;
	int ry = ((qRound(tl.y()) % 20) + 20) % 20;

	// restore before asserting: a failed QCOMPARE must not leak the snap setting
	sm.setSnapMode(snapWas);
	sm.setGridSpacing(gridWas);

	QCOMPARE(rx, 0);
	QCOMPARE(ry, 0);
}

void TestScene::test_comment_outside_border()
{
	// a comment may sit outside the SM border: a drag toward/past the edge does
	// not grow the border, matching the model-side extent and the libraries
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	// give the machine an explicit border, so containment applies
	QVERIFY(model->updateGeometry(model->firstSMIndex(), Cyberiada::Rect(0, 0, 1000, 450)));
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm && sm->has_geometry());
	Cyberiada::Rect before = sm->get_geometry_rect();

	// a comment placed far outside the border to the right
	Cyberiada::Comment* c = model->newComment(sm, "outside",
											  Cyberiada::Rect(before.width, 0, 120, 60));
	QVERIFY(c);
	CyberiadaSMEditorAbstractItem* cItem =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(c->get_id()));
	CyberiadaSMEditorAbstractItem* smItem =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(sm->get_id()));
	QVERIFY(cItem && smItem);
	smItem->updateSizeToFitChildren(cItem);   // a comment does not grow the border

	Cyberiada::Rect after = sm->get_geometry_rect();
	QCOMPARE(after.width, before.width);
	QCOMPARE(after.height, before.height);
}

void TestScene::test_export_font()
{
	// the font override (which the image export uses for a chosen font) re-applies
	// to the text items, so the render draws in that family (#4)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QModelIndex idx = model->elementToIndex(model->idToElement("node-0-1"));
	QVERIFY(model->newAction(idx, Cyberiada::actionEntry, QString(), QString(), "x()"));
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	StateAction* a = nullptr;
	for (QGraphicsItem* c : state->childItems())
		if (StateAction* s = dynamic_cast<StateAction*>(c)) { a = s; break; }
	QVERIFY(a);

	SettingsManager& sm = SettingsManager::instance();
	QString was = sm.getFontFamily();
	sm.overrideFontFamily("Cyberiada Test Mono");
	QCOMPARE(a->font().family(), QString("Cyberiada Test Mono"));
	sm.overrideFontFamily(was);          // restore (the on-screen font is untouched)
	QVERIFY(a->font().family() != QString("Cyberiada Test Mono"));
}

void TestScene::test_action_layout()
{
	// the entry sits under the title at the left, the exit at the bottom left
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-2"));
	QVERIFY(state);
	QModelIndex index = model->elementToIndex(model->idToElement("node-0-0-2"));
	QVERIFY(model->newAction(index, Cyberiada::actionEntry, QString(), QString(), "in()"));
	QVERIFY(model->newAction(index, Cyberiada::actionExit, QString(), QString(), "out()"));
	StateTitle* title = nullptr;
	StateAction* entry = nullptr;
	StateAction* exit = nullptr;
	for (QGraphicsItem* child : state->childItems()) {
		if (StateTitle* t = dynamic_cast<StateTitle*>(child)) title = t;
		if (StateAction* a = dynamic_cast<StateAction*>(child)) {
			if (a->toPlainText().startsWith("entry")) entry = a;
			if (a->toPlainText().startsWith("exit")) exit = a;
		}
	}
	QVERIFY(title && entry && exit);
	QRectF rect = state->rect();
	QCOMPARE(entry->pos(), QPointF(rect.x() + 15, rect.y() + title->boundingRect().height()));
	QCOMPARE(exit->pos(), QPointF(rect.x() + 15, rect.bottom() - exit->boundingRect().height()));
	QVERIFY(model->deleteAction(index, 1));
	QVERIFY(model->deleteAction(index, 0));
}

void TestScene::test_border_resize()
{
	// the bottom border resizes even where the exit block covers it, and a
	// press decides the zone without a prior hover
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-2"));
	QVERIFY(state);
	QModelIndex index = model->elementToIndex(model->idToElement("node-0-0-2"));
	QVERIFY(model->newAction(index, Cyberiada::actionExit, QString(), QString(), "out()"));
	const Cyberiada::State* element =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-0-2"));
	Cyberiada::Rect before = element->get_geometry_rect();
	QRectF box = state->sceneBoundingRect();
	QPointF onExit(box.center().x() - 20, box.bottom() - 3);
	QVERIFY(dynamic_cast<StateAction*>(scene->itemAt(onExit, QTransform())));

	scene->clearSelection();
	mouse(QEvent::GraphicsSceneMousePress, onExit, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, onExit + QPointF(0, 40), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, onExit + QPointF(0, 40), Qt::NoButton);
	// the border follows the pointer, which started 3 px inside
	Cyberiada::Rect after = element->get_geometry_rect();
	QCOMPARE(after.height, before.height + 37);
	QCOMPARE(after.width, before.width);

	// the right border still resizes the width
	box = state->sceneBoundingRect();
	QPointF onRight(box.right() - 3, box.center().y());
	mouse(QEvent::GraphicsSceneMousePress, onRight, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, onRight + QPointF(30, 0), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, onRight + QPointF(30, 0), Qt::NoButton);
	QCOMPARE(element->get_geometry_rect().width, before.width + 27);
	QCOMPARE(element->get_geometry_rect().height, after.height);
	QVERIFY(model->deleteAction(index, 0));
}

void TestScene::test_resize_holds_source_points()
{
	// resizing a state holds an outgoing transition's source point in place while
	// it is still on the (new) border, instead of sliding it along
	SettingsManager::instance().setSnapMode(false);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	CyberiadaSMEditorStateItem* src =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(src);
	const Cyberiada::Transition* e2 =
		static_cast<const Cyberiada::Transition*>(model->idToElement("edge-2"));
	QVERIFY(e2);
	QModelIndex e2idx = model->elementToIndex(model->idToElement("edge-2"));

	// a point on the TOP border of the source, at the horizontal centre
	QRectF box0 = src->sceneBoundingRect();
	qreal halfH = box0.height() / 2.0;
	Cyberiada::Point tgt = e2->has_geometry_target_point() ? e2->get_target_point() : Cyberiada::Point();
	QVERIFY(model->updateGeometry(e2idx, Cyberiada::Point(0, -halfH), tgt));
	QPointF oldAbs = box0.center() + QPointF(0, -halfH);
	QVERIFY(onBorder(box0, oldAbs));

	// widen the source by dragging its right border (its centre moves right)
	scene->clearSelection();
	QPointF onRight(box0.right() - 3, box0.center().y());
	mouse(QEvent::GraphicsSceneMousePress, onRight, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, onRight + QPointF(40, 0), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, onRight + QPointF(40, 0), Qt::NoButton);

	// the top-border point (a perpendicular border, unmoved) keeps its absolute
	// position and stays on the new border
	QRectF box1 = src->sceneBoundingRect();
	QVERIFY(box1.width() > box0.width());
	QPointF newAbs = box1.center() + QPointF(e2->get_source_point().x, e2->get_source_point().y);
	QVERIFY(QLineF(oldAbs, newAbs).length() < 2.0);
	QVERIFY(onBorder(box1, newAbs));

	// a point on the RIGHT border stays attached to the new border after the drag
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QApplication::sendEvent(scene, &activate);
	src = dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(src);
	e2 = static_cast<const Cyberiada::Transition*>(model->idToElement("edge-2"));
	e2idx = model->elementToIndex(model->idToElement("edge-2"));
	box0 = src->sceneBoundingRect();
	qreal halfW = box0.width() / 2.0;
	tgt = e2->has_geometry_target_point() ? e2->get_target_point() : Cyberiada::Point();
	QVERIFY(model->updateGeometry(e2idx, Cyberiada::Point(halfW, 0), tgt));

	scene->clearSelection();
	onRight = QPointF(box0.right() - 3, box0.center().y());
	mouse(QEvent::GraphicsSceneMousePress, onRight, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, onRight + QPointF(40, 0), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, onRight + QPointF(40, 0), Qt::NoButton);

	box1 = src->sceneBoundingRect();
	newAbs = box1.center() + QPointF(e2->get_source_point().x, e2->get_source_point().y);
	QVERIFY(onBorder(box1, newAbs));   // still attached to the resized border
}

void TestScene::test_model_resize_holds_endpoints()
{
	// a state resized THROUGH THE MODEL (the batch `move id x y w h` path, not an
	// interactive drag) re-clamps its incident transition endpoints onto the new
	// border, so a transition never hangs off it (EDIT-EDGE-1)
	SettingsManager::instance().setSnapMode(false);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();

	CyberiadaSMEditorStateItem* src =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(src);
	const Cyberiada::Transition* e2 =
		static_cast<const Cyberiada::Transition*>(model->idToElement("edge-2"));
	QVERIFY(e2);
	QModelIndex e2idx = model->elementToIndex(model->idToElement("edge-2"));
	QModelIndex nidx = model->elementToIndex(model->idToElement("node-0-0-1"));

	// put the source endpoint on the right border
	QRectF box0 = src->sceneBoundingRect();
	Cyberiada::Point tgt = e2->has_geometry_target_point() ? e2->get_target_point() : Cyberiada::Point();
	QVERIFY(model->updateGeometry(e2idx, Cyberiada::Point(box0.width() / 2.0, 0), tgt));
	QVERIFY(e2->has_geometry_source_point());

	// shrink the state through the model (centre-based rect, same centre)
	Cyberiada::Rect r = static_cast<const Cyberiada::ElementCollection*>(
		model->idToElement("node-0-0-1"))->get_geometry_rect();
	QVERIFY(model->updateGeometry(nidx, Cyberiada::Rect(r.x, r.y, r.width - 80, r.height - 40)));

	// the stored endpoint now sits on the new (narrower) border, not off it
	QRectF box1 = src->sceneBoundingRect();
	QVERIFY(box1.width() < box0.width());
	QPointF abs = box1.center() + QPointF(e2->get_source_point().x, e2->get_source_point().y);
	QVERIFY(onBorder(box1, abs));
}

void TestScene::test_resize_snap()
{
	// dragging a border snaps the moved edge to the grid, like a move does
	SettingsManager& sm = SettingsManager::instance();
	sm.setGridSpacing(25);
	sm.setSnapMode(true);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-2"));
	QVERIFY(state);
	scene->clearSelection();

	// the right border lands on a grid line
	QRectF box = state->sceneBoundingRect();
	QPointF onRight(box.right() - 3, box.center().y());
	mouse(QEvent::GraphicsSceneMousePress, onRight, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(onRight.x() + 33, onRight.y()), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(onRight.x() + 33, onRight.y()), Qt::NoButton);
	QVERIFY(qAbs(std::fmod(state->sceneBoundingRect().right(), 25.0)) < 0.01);

	// the bottom border lands on a grid line
	box = state->sceneBoundingRect();
	QPointF onBottom(box.center().x(), box.bottom() - 3);
	mouse(QEvent::GraphicsSceneMousePress, onBottom, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(onBottom.x(), onBottom.y() + 33), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(onBottom.x(), onBottom.y() + 33), Qt::NoButton);
	QVERIFY(qAbs(std::fmod(state->sceneBoundingRect().bottom(), 25.0)) < 0.01);

	sm.setSnapMode(false);
}

void TestScene::test_comment_border_resize()
{
	// a comment follows the directional model: the right/bottom borders resize it
	// (opposite edge held), the top/left borders move the whole element
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	// a comment in clear space, so a border press reaches it
	Cyberiada::Comment* c = model->newComment(sm, "note", Cyberiada::Rect(700, 600, 120, 60));
	QVERIFY(c);
	CyberiadaSMEditorAbstractItem* item =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(c->get_id()));
	QVERIFY(item);
	scene->clearSelection();

	// the bottom border resizes: it follows the pointer (started 3 px inside), top held
	Cyberiada::Rect before = c->get_geometry_rect();
	QRectF box = item->sceneBoundingRect();
	QPointF at(box.center().x(), box.bottom() - 3);
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(0, 40), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(0, 40), Qt::NoButton);
	QCOMPARE(c->get_geometry_rect().height, before.height + 37);
	QCOMPARE(c->get_geometry_rect().width, before.width);
	QCOMPARE(c->get_geometry_rect().y, before.y + 37.0 / 2);   // top held
	QCOMPARE(c->get_geometry_rect().x, before.x);

	// the right border resizes: the left held
	before = c->get_geometry_rect();
	box = item->sceneBoundingRect();
	at = QPointF(box.right() - 3, box.center().y());
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(30, 0), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(30, 0), Qt::NoButton);
	QCOMPARE(c->get_geometry_rect().width, before.width + 27);
	QCOMPARE(c->get_geometry_rect().height, before.height);
	QCOMPARE(c->get_geometry_rect().x, before.x + 27.0 / 2);   // left held

	// the top border moves the whole comment, no resize
	before = c->get_geometry_rect();
	box = item->sceneBoundingRect();
	at = QPointF(box.center().x(), box.top() + 3);
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(0, -40), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(0, -40), Qt::NoButton);
	QCOMPARE(c->get_geometry_rect().y, before.y - 40);         // moved up
	QCOMPARE(c->get_geometry_rect().x, before.x);
	QCOMPARE(c->get_geometry_rect().width, before.width);
	QCOMPARE(c->get_geometry_rect().height, before.height);

	// the left border moves the whole comment, no resize
	before = c->get_geometry_rect();
	box = item->sceneBoundingRect();
	at = QPointF(box.left() + 3, box.center().y());
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(-40, 0), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(-40, 0), Qt::NoButton);
	QCOMPARE(c->get_geometry_rect().x, before.x - 40);         // moved left
	QCOMPARE(c->get_geometry_rect().y, before.y);
	QCOMPARE(c->get_geometry_rect().width, before.width);
	QCOMPARE(c->get_geometry_rect().height, before.height);

	QVERIFY(model->deleteElement(model->elementToIndex(c)));
}

void TestScene::test_container_resize_clamp()
{
	// the property-editor path (resizeToRect) must not shrink a composite below
	// its content, and its nested states keep their absolute positions
	CyberiadaSMEditorStateItem* comp =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0"));
	QVERIFY(comp);
	const Cyberiada::State* el =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-0"));
	QVERIFY(el->is_composite_state());

	QGraphicsItem* child = scene->getMap().value("node-0-0-1");
	QVERIFY(child);
	QPointF childBefore = child->scenePos();

	// ask for an absurdly small rect at the current centre
	Cyberiada::Rect before = el->get_geometry_rect();
	comp->resizeToRect(Cyberiada::Rect(before.x, before.y, 10, 10));
	Cyberiada::Rect after = el->get_geometry_rect();

	// clamped directionally to contain the content, not the requested 10x10
	QVERIFY(after.width  > 10);
	QVERIFY(after.height > 10);
	// the nested states hold their absolute positions across the clamp
	QCOMPARE(child->scenePos(), childBefore);
	// the child fits inside the clamped border
	QVERIFY(child->sceneBoundingRect().left()   >= comp->sceneBoundingRect().left()   - 0.5);
	QVERIFY(child->sceneBoundingRect().right()  <= comp->sceneBoundingRect().right()  + 0.5);
	QVERIFY(child->sceneBoundingRect().top()    >= comp->sceneBoundingRect().top()    - 0.5);
	QVERIFY(child->sceneBoundingRect().bottom() <= comp->sceneBoundingRect().bottom() + 0.5);
}

// find the state's own title text item (not an action block)
static StateTitle* stateTitle(CyberiadaSMEditorStateItem* s)
{
	for (QGraphicsItem* c : s->childItems()) {
		if (StateTitle* t = dynamic_cast<StateTitle*>(c)) return t;
	}
	return nullptr;
}

void TestScene::test_name_only_state()
{
	// a bare state (only a name) centres the name in the box; adding an action
	// moves it back to the top header
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();

	CyberiadaSMEditorStateItem* st =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(st);
	QVERIFY(st->isNameOnly());

	StateTitle* title = stateTitle(st);
	QVERIFY(title);
	QRectF box = st->rect();
	// the title is vertically centred (its middle near the box middle), not at the top
	qreal titleMidY = title->pos().y() + title->boundingRect().height() / 2.0;
	QVERIFY(std::fabs(titleMidY - box.center().y()) < 2.0);
	QVERIFY(title->pos().y() > box.top() + 2.0);

	// add an entry action -> no longer name-only, the title returns to the top
	QVERIFY(model->newAction(model->elementToIndex(model->idToElement("node-0-0-1")),
							 Cyberiada::actionEntry, QString(), QString(), "foo();"));
	st = dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(st);
	QVERIFY(!st->isNameOnly());
	title = stateTitle(st);
	QVERIFY(title);
	box = st->rect();
	QVERIFY(std::fabs(title->pos().y() - box.top()) < 2.0);
}

void TestScene::test_last_child_removed_centres_title()
{
	// a composite losing its last child is a bare state again: its name is centred
	// at once, as a reload lays it out (the reverse of the first child's reflow)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* parent =
		static_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-0-1"));
	Cyberiada::Element* child = model->newState(parent, "Inner", Cyberiada::Action(),
												Cyberiada::Rect(0, 10, 40, 20));
	QVERIFY(child);
	CyberiadaSMEditorStateItem* st =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(st && !st->isNameOnly());
	QVERIFY(model->deleteElement(model->elementToIndex(child)));
	st = dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(st && st->isNameOnly());
	StateTitle* title = stateTitle(st);
	QVERIFY(title);
	qreal titleMidY = title->pos().y() + title->boundingRect().height() / 2.0;
	QVERIFY(std::fabs(titleMidY - st->rect().center().y()) < 2.0);
}

void TestScene::test_title_drag_through()
{
	// a bare state's name is centred over the box; a press on it must not be a drag
	// dead zone - it falls through to the state, which drags and grows its parent -
	// while a double click on it still edits the name. Driven through a real view so
	// the grab/hover pipeline matches the GUI.
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();

	// node-0-0-1 is a name-only simple state (centred title) inside composite node-0-0
	CyberiadaSMEditorStateItem* child =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QGraphicsItem* parent = scene->getMap().value("node-0-0");
	QVERIFY(child && parent && child->isNameOnly());

	QGraphicsView view(scene);
	view.resize(1200, 800);
	view.show();
	QVERIFY(QTest::qWaitForWindowExposed(&view));
	view.setTransform(QTransform());
	view.centerOn(child);

	QPointF nameCenter = child->sceneBoundingRect().center();   // the centred name
	QWidget* vp = view.viewport();
	auto post = [&](QEvent::Type t, QPoint p, Qt::MouseButton b, Qt::MouseButtons bs) {
		QMouseEvent me(t, p, vp->mapToGlobal(p), b, bs, Qt::NoModifier);
		QApplication::sendEvent(vp, &me);
	};

	// press on the name -> the STATE grabs the drag (the title fell through)
	post(QEvent::MouseButtonPress, view.mapFromScene(nameCenter), Qt::LeftButton, Qt::LeftButton);
	QCOMPARE(dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->mouseGrabberItem()),
	         static_cast<CyberiadaSMEditorAbstractItem*>(child));
	for (int i = 1; i <= 6; i++)
		post(QEvent::MouseMove, view.mapFromScene(nameCenter + QPointF(120.0 * i / 6.0, 0)),
		     Qt::NoButton, Qt::LeftButton);
	post(QEvent::MouseButtonRelease, view.mapFromScene(nameCenter + QPointF(120, 0)),
	     Qt::LeftButton, Qt::NoButton);
	// the drag moved the state (the name did not swallow the gesture); the parent
	// grow itself is covered by test_directional_grow / test_move_grows_parent
	QVERIFY(child->sceneBoundingRect().center().x() > nameCenter.x() + 1.0);
	(void)parent;

	// a double click on the name starts editing (focus goes to the title text item)
	QPoint dc = view.mapFromScene(child->sceneBoundingRect().center());
	post(QEvent::MouseButtonPress, dc, Qt::LeftButton, Qt::LeftButton);
	post(QEvent::MouseButtonRelease, dc, Qt::LeftButton, Qt::NoButton);
	QMouseEvent dce(QEvent::MouseButtonDblClick, dc, vp->mapToGlobal(dc),
	                Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(vp, &dce);
	QVERIFY(dynamic_cast<QGraphicsTextItem*>(scene->focusItem()) != nullptr);
}

void TestScene::test_vertex_name()
{
	// a point object (initial/final/terminate) shows its name centred under the
	// point when set, and a double click edits it
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();

	// node-0-0-0 is an initial pseudostate
	CyberiadaSMEditorVertexItem* v =
		dynamic_cast<CyberiadaSMEditorVertexItem*>(scene->getMap().value("node-0-0-0"));
	QVERIFY(v);

	auto vertexName = [](CyberiadaSMEditorVertexItem* it) -> QGraphicsTextItem* {
		for (QGraphicsItem* c : it->childItems())
			if (QGraphicsTextItem* t = dynamic_cast<QGraphicsTextItem*>(c)) return t;
		return nullptr;
	};

	// initially unnamed: the label carries no text
	QGraphicsTextItem* label = vertexName(v);
	QVERIFY(label);
	QVERIFY(label->toPlainText().isEmpty());

	// naming it through the model shows the name, centred below the point
	QVERIFY(model->updateTitle(model->elementToIndex(model->idToElement("node-0-0-0")), "Begin"));
	label = vertexName(v);
	QVERIFY(label && label->isVisible());
	QCOMPARE(label->toPlainText(), QString("Begin"));
	QVERIFY(label->pos().y() >= VERTEX_POINT_RADIUS);                 // under the point
	QVERIFY(std::fabs(label->pos().x() + label->boundingRect().width() / 2.0) < 1.0);  // centred

	// a double click on the point starts editing the name (through a real view);
	// use a fresh final with no transition on it, so the point is unoccluded
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::Element* fin = model->newFinal(sm, Cyberiada::Point(1000, 0));
	QVERIFY(fin);
	CyberiadaSMEditorVertexItem* fv =
		dynamic_cast<CyberiadaSMEditorVertexItem*>(scene->getMap().value(fin->get_id()));
	QVERIFY(fv);

	QGraphicsView view(scene);
	view.resize(800, 600);
	view.show();
	QVERIFY(QTest::qWaitForWindowExposed(&view));
	view.setTransform(QTransform());
	view.centerOn(fv);
	QPoint dc = view.mapFromScene(fv->scenePos());   // the point itself, not the label below
	QWidget* vp = view.viewport();
	auto post = [&](QEvent::Type t, QPoint p, Qt::MouseButton b, Qt::MouseButtons bs) {
		QMouseEvent me(t, p, vp->mapToGlobal(p), b, bs, Qt::NoModifier);
		QApplication::sendEvent(vp, &me);
	};
	post(QEvent::MouseButtonPress, dc, Qt::LeftButton, Qt::LeftButton);
	post(QEvent::MouseButtonRelease, dc, Qt::LeftButton, Qt::NoButton);
	QMouseEvent dce(QEvent::MouseButtonDblClick, dc, vp->mapToGlobal(dc),
	                Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(vp, &dce);
	QVERIFY(dynamic_cast<QGraphicsTextItem*>(scene->focusItem()) != nullptr);
}

void TestScene::test_label_rect()
{
	// an edge label is a box: it wraps to the stored width and grows downward; a
	// wider box re-wraps shorter; a point label migrates to a rect on demand
	QVERIFY(model->loadDocument("diagrams/label-geometry.graphml"));
	scene->loadScene();

	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("n0-n1"));
	QVERIFY(t && t->has_geometry_label_rect());
	QCOMPARE(t->get_label_rect().width, 60.0);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("n0-n1"));
	QVERIFY(tr);
	EditableTextItem* label = nullptr;
	for (QGraphicsItem* c : tr->childItems())
		if ((label = dynamic_cast<EditableTextItem*>(c))) break;
	QVERIFY(label);
	// wraps to the stored 60 px width and grows downward (several lines)
	QCOMPARE(label->textWidth(), 60.0);
	QVERIFY(label->boundingRect().height() > 40.0);

	// widen the box -> the text re-wraps to fewer lines
	Cyberiada::Rect lr = t->get_label_rect();
	QVERIFY(model->updateLabel(model->elementToIndex(model->idToElement("n0-n1")),
							   Cyberiada::Rect(lr.x, lr.y, 300, 27)));
	QCOMPARE(label->textWidth(), 300.0);
	QVERIFY(label->boundingRect().height() < 40.0);

	// a point label migrates to a rect on demand (edit mode); a rect stays a rect
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	const Cyberiada::Transition* e2 =
		static_cast<const Cyberiada::Transition*>(model->idToElement("edge-2"));
	QVERIFY(e2 && e2->has_geometry_label_point());
	scene->migrateLabelsToRect();
	QVERIFY(e2->has_geometry_label_rect());
	QVERIFY(!e2->has_geometry_label_point());
}

void TestScene::test_label_shrinks_on_edit()
{
	// editing a label re-fits its box to the new text: a shorter text shrinks the
	// stored width (it used to stick at the old width), a longer text grows it
	QVERIFY(model->loadDocument("diagrams/label-geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	QModelIndex idx = model->elementToIndex(model->idToElement("n0-n1"));
	// start from a deliberately wide box
	QVERIFY(model->updateLabel(idx, Cyberiada::Rect(0, 0, 300, 27)));
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("n0-n1"));
	QVERIFY(t->has_geometry_label_rect());
	QCOMPARE(t->get_label_rect().width, 300.0);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("n0-n1"));
	QVERIFY(tr);
	EditableTextItem* label = nullptr;
	for (QGraphicsItem* c : tr->childItems())
		if ((label = dynamic_cast<EditableTextItem*>(c))) break;
	QVERIFY(label);

	// a short text: the box shrinks to fit (well below the old 300 px)
	label->startEditing();
	label->setPlainText("A");
	label->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QVERIFY(t->has_geometry_label_rect());
	qreal widthShort = t->get_label_rect().width;
	QVERIFY(widthShort > 0.0);
	QVERIFY(widthShort < 300.0);

	// a longer text grows the box again (the width tracks the text)
	label->startEditing();
	label->setPlainText("LONGEVENT / doSomethingQuiteLong()");
	label->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QVERIFY(t->get_label_rect().width > widthShort);
}

void TestScene::test_comment_relayout()
{
	// changing a comment body re-lays-out its auto-sized box (P-26/P-27): the item
	// must not keep the stale size, or save/reopen disagree
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	// a comment created with no rect keeps an auto-managed box sized to its text
	Cyberiada::Element* c = model->newComment(sm, "short");
	QVERIFY(c && !c->has_geometry());
	QGraphicsItem* item = scene->getMap().value(c->get_id());
	QVERIFY(item);
	qreal h0 = item->boundingRect().height();

	// a taller (multi-line) body must grow the box
	QVERIFY(model->updateCommentBody(model->elementToIndex(c),
									 "line one\nline two\nline three\nline four"));
	QVERIFY(item->boundingRect().height() > h0 + 1.0);
}

void TestScene::test_meta_locked()
{
	// the CGML_META document-meta comment cannot be renamed or its body edited
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	const Cyberiada::Comment* meta = model->rootDocument()->get_meta_element();
	QVERIFY(meta);
	QModelIndex mi = model->elementToIndex(meta);
	QVERIFY(mi.isValid());
	QString name0 = QString(meta->get_name().c_str());
	QString body0 = QString(meta->get_body().c_str());

	QVERIFY(!model->updateTitle(mi, "Renamed"));
	QVERIFY(!model->updateCommentBody(mi, "hacked body"));
	QCOMPARE(QString(meta->get_name().c_str()), name0);
	QCOMPARE(QString(meta->get_body().c_str()), body0);
}

void TestScene::test_directional_grow()
{
	// moving a child past a parent's edge extends only that edge: the opposite edge
	// holds and the other children keep their absolute places (the parent centre
	// shifts and the siblings re-base). A clean inside layout is set up first, since
	// the fixture deliberately places some children outside their parents.
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();

	Cyberiada::ElementCollection* parent =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0"));
	Cyberiada::Element* child   = model->idToElement("node-0-0");
	Cyberiada::Element* sibling = model->idToElement("node-0-1");
	QVERIFY(parent && child && sibling);
	QCOMPARE(child->get_parent(), (Cyberiada::Element*)parent);
	QCOMPARE(sibling->get_parent(), (Cyberiada::Element*)parent);

	// node-0-0 is a composite; this test resizes it to a small box, which a composite
	// may not do while it holds content (a parent never shrinks below its children,
	// EDIT-NODE-2). Empty it first so the test exercises node-0's directional grow,
	// not node-0-0's own containment.
	Cyberiada::ElementCollection* cc = static_cast<Cyberiada::ElementCollection*>(child);
	while (!cc->get_children().empty()) {
		QVERIFY(model->deleteElement(model->elementToIndex(cc->get_children().front())));
	}

	// a clean layout: place both children first, then size the parent around them
	// (sizing the parent while a child is still outside would correctly grow it back
	// to contain the child, EDIT-NODE-2)
	QVERIFY(model->updateGeometry(model->elementToIndex(child),  Cyberiada::Rect(-100, 0, 100, 100)));
	QVERIFY(model->updateGeometry(model->elementToIndex(sibling), Cyberiada::Rect(100, 0, 100, 100)));
	QVERIFY(model->updateGeometry(model->elementToIndex(parent), Cyberiada::Rect(0, 0, 400, 400)));

	Cyberiada::Rect p0 = parent->get_geometry_rect();
	Cyberiada::Rect s0 = static_cast<const Cyberiada::ElementCollection*>(sibling)->get_geometry_rect();
	double leftBefore  = p0.x - p0.width / 2.0;              // parent edges, absolute (parent frame is G)
	double rightBefore = p0.x + p0.width / 2.0;
	double sibAbsX0    = p0.x + s0.x;                        // sibling centre, absolute

	// push the child out past the right edge, then grow directionally
	QVERIFY(model->updateGeometry(model->elementToIndex(child), Cyberiada::Rect(250, 0, 100, 100)));
	double childAbsX0 = p0.x + 250.0;                        // the child's absolute centre after the move
	model->growToFitChildren(child, true);

	Cyberiada::Rect p1 = parent->get_geometry_rect();
	Cyberiada::Rect s1 = static_cast<const Cyberiada::ElementCollection*>(sibling)->get_geometry_rect();
	Cyberiada::Rect c1 = static_cast<const Cyberiada::ElementCollection*>(child)->get_geometry_rect();

	// the left edge held, only the right edge extended
	QVERIFY(std::fabs((p1.x - p1.width / 2.0) - leftBefore) < 0.5);
	QVERIFY(p1.x + p1.width / 2.0 > rightBefore + 0.5);
	// the sibling and the moved child kept their absolute places
	QVERIFY(std::fabs((p1.x + s1.x) - sibAbsX0) < 0.5);
	QVERIFY(std::fabs((p1.x + c1.x) - childAbsX0) < 0.5);
	// the child is now contained on the right
	QVERIFY(c1.x + c1.width / 2.0 <= p1.width / 2.0 + 0.5);
	// the move did not reparent it
	QCOMPARE(child->get_parent(), (Cyberiada::Element*)parent);
}

void TestScene::test_box_transition()
{
	// a drag from a border box draws a transition under a transient
	// transition tool; the release brings the select tool back
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	int transitions = countItems(CyberiadaSMEditorAbstractItem::TransitionItem);
	scene->clearSelection();
	state->setSelected(true);
	DotSignal* box = nullptr;
	for (QGraphicsItem* child : state->childItems()) {
		DotSignal* dot = dynamic_cast<DotSignal*>(child);
		if (dot && dot->pos() == QPointF(0, state->rect().bottom())) box = dot;
	}
	QVERIFY(box);
	box->setVisible(true);
	QPointF on = box->scenePos();
	QVERIFY(scene->itemAt(on, QTransform()) == box);

	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions);
	mouse(QEvent::GraphicsSceneMouseMove, on + QPointF(0, 30), Qt::LeftButton);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions + 1);
	QVERIFY(scene->getCurrentTool() == ToolType::Transition);
	mouse(QEvent::GraphicsSceneMouseRelease, on + QPointF(0, 30), Qt::NoButton);
	QVERIFY(scene->getCurrentTool() == ToolType::Select);

	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin(); i != map.end(); i++) {
		if ((*i)->type() != CyberiadaSMEditorAbstractItem::TransitionItem) continue;
		Cyberiada::Element* e = dynamic_cast<CyberiadaSMEditorAbstractItem*>(*i)->getElement();
		const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(e);
		if (t->source_element_id() == "node-0-1" && t->target_element_id() == "node-0-1") {
			QVERIFY(model->deleteElement(model->elementToIndex(e)));
			break;
		}
	}
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions);
}

void TestScene::test_auto_attach()
{
	// an end without a stored point is attached to the node border: the
	// drawn transition keeps its source unstored yet runs border to border
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* from =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	CyberiadaSMEditorStateItem* to =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-2"));
	QVERIFY(from && to);
	int transitions = countItems(CyberiadaSMEditorAbstractItem::TransitionItem);
	scene->clearSelection();
	from->setSelected(true);
	DotSignal* box = nullptr;
	for (QGraphicsItem* child : from->childItems()) {
		DotSignal* dot = dynamic_cast<DotSignal*>(child);
		if (dot && dot->pos() == QPointF(0, from->rect().bottom())) box = dot;
	}
	QVERIFY(box);
	box->setVisible(true);
	QPointF on = box->scenePos();
	// off the centre: the drag's own intersection then differs from the
	// display attachment, so the target point really gets stored
	QPointF over = to->sceneBoundingRect().center() + QPointF(20, 10);
	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, on + QPointF(0, 30), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, over, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, over, Qt::NoButton);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions + 1);
	deleteTransition("node-0-1", "node-0-0-2");

	// the same gesture with the first move still inside the source state
	// (the loop phase of the drag) must not pin the source to the centre
	from->setSelected(true);
	box->setVisible(true);
	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, on - QPointF(0, 20), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, over, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, over, Qt::NoButton);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions + 1);

	CyberiadaSMEditorTransitionItem* drawn = nullptr;
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin(); i != map.end(); i++) {
		CyberiadaSMEditorTransitionItem* t = dynamic_cast<CyberiadaSMEditorTransitionItem*>(*i);
		if (t && t->sourceId() == "node-0-1" && t->targetId() == "node-0-0-2") drawn = t;
	}
	QVERIFY(drawn);
	const Cyberiada::Transition* element =
		static_cast<const Cyberiada::Transition*>(drawn->getElement());
	QVERIFY(!element->has_geometry_source_point());
	QVERIFY(element->has_geometry_target_point());
	QPointF sp = drawn->sourcePoint() + drawn->sourceCenter();
	QVERIFY(onBorder(from->sceneBoundingRect(), sp));
	QVERIFY(onBorder(to->sceneBoundingRect(), drawn->targetPoint() + drawn->targetCenter()));
	// on the border facing the target, not the one behind
	QVERIFY(QLineF(sp, to->sceneBoundingRect().center()).length() <
			QLineF(from->sceneBoundingRect().center(), to->sceneBoundingRect().center()).length());
	deleteTransition("node-0-1", "node-0-0-2");

	// a transition without any stored point attaches at both borders that
	// face each other
	CyberiadaSMEditorTransitionItem* plain = scene->addTransition(from, to);
	QVERIFY(plain);
	sp = plain->sourcePoint() + plain->sourceCenter();
	QPointF tp = plain->targetPoint() + plain->targetCenter();
	QVERIFY(onBorder(from->sceneBoundingRect(), sp));
	QVERIFY(onBorder(to->sceneBoundingRect(), tp));
	qreal centres = QLineF(from->sceneBoundingRect().center(), to->sceneBoundingRect().center()).length();
	QVERIFY(QLineF(sp, to->sceneBoundingRect().center()).length() < centres);
	QVERIFY(QLineF(tp, from->sceneBoundingRect().center()).length() < centres);
	deleteTransition("node-0-1", "node-0-0-2");
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), transitions);
}

void TestScene::test_new_element_place()
{
	// two states added in a row do not land on each other
	QGraphicsItem* sm = scene->getMap().value("G");
	QVERIFY(sm);
	QList<Cyberiada::ID> before = scene->getMap().keys();
	scene->clearSelection();
	sm->setSelected(true);
	scene->addSMItem(Cyberiada::elementSimpleState);
	scene->clearSelection();
	sm->setSelected(true);
	scene->addSMItem(Cyberiada::elementSimpleState);
	QList<QGraphicsItem*> fresh;
	for (const Cyberiada::ID& id : scene->getMap().keys()) {
		if (!before.contains(id)) fresh.append(scene->getMap().value(id));
	}
	QCOMPARE(fresh.size(), 2);
	QVERIFY(!fresh[0]->sceneBoundingRect().intersects(fresh[1]->sceneBoundingRect()));
	for (QGraphicsItem* item : fresh) {
		Cyberiada::Element* e = dynamic_cast<CyberiadaSMEditorAbstractItem*>(item)->getElement();
		QVERIFY(model->deleteElement(model->elementToIndex(e)));
	}
}

void TestScene::test_new_element_empty_canvas_at_press()
{
	// the first element on an empty canvas lands under the press point, like any
	// later element - not at the viewport centre, which left a small pseudostate
	// stranded at the scene origin / view corner (EDIT-TOOL-1)
	struct Case { const char* name; Cyberiada::ElementType type; ToolType tool; };
	const Case cases[] = {
		{"state", Cyberiada::elementSimpleState, ToolType::NewState},
		{"comment", Cyberiada::elementComment, ToolType::NewComment},
		{"choice", Cyberiada::elementChoice, ToolType::NewChoice},
		{"initial", Cyberiada::elementInitial, ToolType::NewInitial},
		{"final", Cyberiada::elementFinal, ToolType::NewFinal},
	};
	const QPointF press(-402, -309);
	for (const Case& c : cases) {
		CyberiadaSMModel m(this);
		CyberiadaSMEditorScene sc(&m, this);   // empty document: no state machine yet
		QList<Cyberiada::ID> before = sc.getMap().keys();
		sc.setCurrentTool(c.tool);
		sceneMouse(&sc, QEvent::GraphicsSceneMousePress, press, Qt::LeftButton);
		sceneMouse(&sc, QEvent::GraphicsSceneMouseRelease, press, Qt::NoButton);
		QGraphicsItem* fresh = nullptr;
		for (const Cyberiada::ID& id : sc.getMap().keys()) {
			if (before.contains(id)) continue;
			QGraphicsItem* it = sc.getMap().value(id);
			CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(it);
			if (ci && ci->getElement() && ci->getElement()->get_type() == Cyberiada::elementSM) continue;
			fresh = it; break;
		}
		QVERIFY2(fresh, c.name);
		QVERIFY2(QLineF(fresh->sceneBoundingRect().center(), press).length() < 1.0, c.name);
	}
}

void TestScene::test_first_element_stays_in_view()
{
	// the first element expands the scene rect from the tiny default, which scrolls
	// the view; a click far from the origin (easy in a maximized window) must not
	// leave the new element outside the viewport (EDIT-TOOL-1)
	const QPointF clicks[] = { QPointF(300, 200), QPointF(1100, 600), QPointF(1200, -650) };
	for (const QPointF& click : clicks) {
		CyberiadaSMEditorDocument doc(this);
		CyberiadaSMEditorScene* sc = doc.scene();
		QGraphicsView* view = doc.view();
		view->resize(2560, 1400);   // a maximized window, larger than the default scene
		view->show();
		QTest::qWait(20);
		// the click is inside the current (empty) viewport
		QVERIFY(view->mapToScene(view->viewport()->rect()).boundingRect().contains(click));
		QList<Cyberiada::ID> before = sc->getMap().keys();
		sc->setCurrentTool(ToolType::NewInitial);
		sceneMouse(sc, QEvent::GraphicsSceneMousePress, click, Qt::LeftButton);
		sceneMouse(sc, QEvent::GraphicsSceneMouseRelease, click, Qt::NoButton);
		QTest::qWait(30);
		QGraphicsItem* fresh = nullptr;
		for (const Cyberiada::ID& id : sc->getMap().keys()) {
			if (before.contains(id)) continue;
			QGraphicsItem* it = sc->getMap().value(id);
			CyberiadaSMEditorAbstractItem* ci = dynamic_cast<CyberiadaSMEditorAbstractItem*>(it);
			if (ci && ci->getElement() && ci->getElement()->get_type() == Cyberiada::elementSM) continue;
			fresh = it; break;
		}
		QVERIFY(fresh);
		QPointF p = fresh->sceneBoundingRect().center();
		QVERIFY2(QLineF(p, click).length() < 1.0, "the element lands at the click");
		QRectF visAfter = view->mapToScene(view->viewport()->rect()).boundingRect();
		QVERIFY2(visAfter.contains(p), "the new element is kept in the viewport");
	}
}

void TestScene::test_undo_gesture()
{
	// a whole drag is one undo step; the undo rebuilds the scene from the
	// restored document and keeps the moved state selected
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	// the rebuild frees the item, and the new one may get its address: the
	// guarded pointer tells a destroyed item from a reused address
	QPointer<CyberiadaSMEditorStateItem> old(state);
	QUndoStack* stack = model->undoStack();
	int steps = stack->count();
	Cyberiada::Rect before = static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-1"))->get_geometry_rect();
	QPointF at = state->sceneBoundingRect().bottomRight() - QPointF(20, 20);
	scene->clearSelection();
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(10, 5), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(20, 10), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(30, 20), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(30, 20), Qt::NoButton);
	QCOMPARE(stack->count(), steps + 1);
	QCOMPARE(static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-1"))->get_geometry_rect().x, before.x + 30);

	stack->undo();
	QCOMPARE(static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-1"))->get_geometry_rect().x, before.x);
	QGraphicsItem* rebuilt = scene->getMap().value("node-0-1");
	QVERIFY(rebuilt);
	QVERIFY(old.isNull());
	QVERIFY(rebuilt->isSelected());
	QVERIFY(scene->items().contains(rebuilt));
	stack->redo();
	QCOMPARE(static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-1"))->get_geometry_rect().x, before.x + 30);
	stack->undo();
}

void TestScene::test_sm_border()
{
	// a rect-less state machine gains a drawn border and loses it again;
	// setting the border on an SM that already has content must not crash
	// (the resize handles are created lazily) nor move the content
	QModelIndex sm = model->firstSMIndex();
	QVERIFY(sm.isValid());
	Cyberiada::Element* smElem = model->indexToElement(sm);
	if (smElem->has_geometry()) QVERIFY(model->updateGeometry(sm, Cyberiada::Rect()));
	QVERIFY(!smElem->has_geometry());

	Cyberiada::Rect content = smElem->get_bound_rect(*model->rootDocument());
	QVERIFY(content.valid);
	QVERIFY(model->updateGeometry(sm, content));
	QVERIFY(smElem->has_geometry());
	QGraphicsItem* item = scene->getMap().value(smElem->get_id());
	QVERIFY(item);
	QVERIFY(item->type() == CyberiadaSMEditorAbstractItem::SMItem);
	QVERIFY(!item->boundingRect().isEmpty());
	QVERIFY(scene->items().contains(item));

	// the border has an editable title and no transition handles
	StateTitle* smTitle = nullptr;
	DotSignal* smDot = nullptr;
	for (QGraphicsItem* child : item->childItems()) {
		if (StateTitle* t = dynamic_cast<StateTitle*>(child)) smTitle = t;
		if (DotSignal* d = dynamic_cast<DotSignal*>(child)) smDot = d;
	}
	QVERIFY(smTitle);
	QVERIFY(smDot == nullptr);

	// editing the title commits the state machine name
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	smTitle->setTextInteractionFlags(Qt::TextEditorInteraction);
	smTitle->setFocus();
	smTitle->setPlainText("Renamed SM");
	smTitle->clearFocus();
	QCoreApplication::processEvents();
	QCOMPARE(QString(smElem->get_name().c_str()), QString("Renamed SM"));

	// clearing the border removes it, back to frameless
	QVERIFY(model->updateGeometry(sm, Cyberiada::Rect()));
	QVERIFY(!smElem->has_geometry());
}

void TestScene::test_new_state()
{
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("node-0"));
	Cyberiada::State* s = model->newState(parent, "Fresh");
	QVERIFY(s);
	QGraphicsItem* item = scene->getMap().value(s->get_id());
	QVERIFY(item);
	// the children of a composite state live in its region
	QVERIFY(item->parentItem());
	QCOMPARE(item->parentItem()->parentItem(), scene->getMap().value("node-0"));
}

void TestScene::test_new_transition()
{
	Cyberiada::StateMachine* sm = static_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	Cyberiada::Transition* t = model->newTransition(sm, Cyberiada::transitionExternal,
													model->idToElement("node-0-0-2"),
													model->idToElement("node-0-1"),
													Cyberiada::Action());
	QVERIFY(t);
	QVERIFY(scene->getMap().value(t->get_id()));
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::TransitionItem), 4);
}

void TestScene::test_new_comment()
{
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("node-0"));
	// an informal comment without geometry gets a default sized item
	Cyberiada::Comment* bare = model->newComment(parent, "Bare");
	QVERIFY(bare);
	QGraphicsItem* bare_item = scene->getMap().value(bare->get_id());
	QVERIFY(bare_item);
	QCOMPARE(bare_item->type(), int(CyberiadaSMEditorAbstractItem::CommentItem));
	// the size of a geometry-less comment follows its text mode
	QVERIFY(!bare_item->boundingRect().isEmpty());
	Cyberiada::Comment* placed = model->newComment(parent, "Placed",
												   Cyberiada::Rect(10.0, 10.0, 80.0, 30.0));
	QVERIFY(placed);
	QVERIFY(scene->getMap().value(placed->get_id()));
	// the geometry-less document meta stays out of the scene
	QVERIFY(!scene->getMap().contains(model->idToElement("nMeta")->get_id()));
}

void TestScene::test_new_choice()
{
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("node-0"));
	Cyberiada::ChoicePseudostate* choice =
		model->newChoice(parent, Cyberiada::Rect(30.0, 40.0, 60.0, 50.0));
	QVERIFY(choice);
	QGraphicsItem* item = scene->getMap().value(choice->get_id());
	QVERIFY(item);
	QCOMPARE(item->type(), int(CyberiadaSMEditorAbstractItem::ChoiceItem));
	QCOMPARE(item->pos(), QPointF(30.0, 40.0));
	QCOMPARE(item->boundingRect(), QRectF(-30.0, -25.0, 60.0, 50.0));

	// the item follows the rect update
	QVERIFY(model->updateGeometry(model->elementToIndex(choice),
								  Cyberiada::Rect(70.0, 80.0, 60.0, 50.0)));
	QCOMPARE(item->pos(), QPointF(70.0, 80.0));

	// a choice without geometry gets a default sized diamond
	Cyberiada::ChoicePseudostate* bare = model->newChoice(parent);
	QVERIFY(bare);
	QGraphicsItem* bare_item = scene->getMap().value(bare->get_id());
	QVERIFY(bare_item);
	QCOMPARE(bare_item->boundingRect(), QRectF(-20.0, -20.0, 40.0, 40.0));
}

void TestScene::test_reparent()
{
	QVERIFY(scene->getMap().value("node-0-1"));
	Cyberiada::Rect before = static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-1"))->get_geometry_rect();
	QVERIFY(model->updateParent(model->elementToIndex(model->idToElement("node-0-1")), "node-0-0"));
	QGraphicsItem* item = scene->getMap().value("node-0-1");
	QVERIFY(item);
	// the item was rebuilt for the copied element
	QCOMPARE(dynamic_cast<CyberiadaSMEditorAbstractItem*>(item)->getElement(),
			 model->idToElement("node-0-1"));
	QVERIFY(item->parentItem());
	QCOMPARE(item->parentItem()->parentItem(), scene->getMap().value("node-0-0"));
	// the child keeps its size and the new parent grew to contain it: its box,
	// relative to the new parent's centre, lies within the parent's rect
	Cyberiada::Rect after = static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-1"))->get_geometry_rect();
	Cyberiada::Rect parent = static_cast<const Cyberiada::State*>(
		model->idToElement("node-0-0"))->get_geometry_rect();
	QCOMPARE(after.width, before.width);
	QVERIFY(after.x - after.width / 2.0 >= -parent.width / 2.0 - 2.0);
	QVERIFY(after.x + after.width / 2.0 <= parent.width / 2.0 + 2.0);
	QVERIFY(after.y - after.height / 2.0 >= -parent.height / 2.0 - 2.0);
	QVERIFY(after.y + after.height / 2.0 <= parent.height / 2.0 + 2.0);
}

void TestScene::test_delete()
{
	int transitions = countItems(CyberiadaSMEditorAbstractItem::TransitionItem);
	QVERIFY(scene->getMap().value("edge-0"));
	QVERIFY(model->deleteElement(model->elementToIndex(model->idToElement("node-0-0-1"))));
	QVERIFY(!scene->getMap().contains("node-0-0-1"));
	// the attached transitions went with the state
	QVERIFY(!scene->getMap().contains("edge-0"));
	QVERIFY(!scene->getMap().contains("edge-1"));
	QVERIFY(countItems(CyberiadaSMEditorAbstractItem::TransitionItem) < transitions);
	QVERIFY(!scene->items().isEmpty());
}

void TestScene::test_multi_sm()
{
	// every state machine of the document is drawn, not only the first
	QVERIFY(model->loadDocument("diagrams/two-sms.graphml"));
	scene->loadScene();
	QVERIFY(scene->getMap().value("G0"));
	QVERIFY(scene->getMap().value("G1"));
}

void TestScene::test_new_sm_place()
{
	// each added state machine gets a border that overlaps no other machine
	scene->addSMItem(Cyberiada::elementSM);
	scene->addSMItem(Cyberiada::elementSM);
	QList<QRectF> borders;
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	for (QMap<Cyberiada::ID, QGraphicsItem*>::const_iterator i = map.begin(); i != map.end(); i++) {
		if ((*i)->type() == CyberiadaSMEditorAbstractItem::SMItem && !(*i)->sceneBoundingRect().isEmpty()) {
			borders.append((*i)->sceneBoundingRect());
		}
	}
	QVERIFY(borders.size() >= 2);
	for (int a = 0; a < borders.size(); a++)
		for (int b = a + 1; b < borders.size(); b++)
			QVERIFY(!borders[a].intersects(borders[b]));
}

void TestScene::test_sm_contains()
{
	// a top-level element dragged toward the edge grows the machine to make
	// room; the element stays inside the (grown) border
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	QModelIndex smi = model->firstSMIndex();
	Cyberiada::ElementCollection* smc =
		static_cast<Cyberiada::ElementCollection*>(model->indexToElement(smi));
	QVERIFY(model->updateGeometry(smi, Cyberiada::Rect(0, 0, 1600, 1200)));
	double borderW0 = smc->get_geometry_rect().width;

	Cyberiada::State* freeState = model->newState(smc, "Free", Cyberiada::Action(),
												  Cyberiada::Rect(600, 450, 100, 60));
	QVERIFY(freeState);
	QGraphicsItem* fi = scene->getMap().value(freeState->get_id());
	QVERIFY(fi);

	QPointF c = fi->sceneBoundingRect().center();
	scene->clearSelection();
	fi->setSelected(true);
	mouse(QEvent::GraphicsSceneMousePress, c, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, c + QPointF(2000, 1500), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, c + QPointF(2000, 1500), Qt::NoButton);

	// the border grew, and the element sits inside the grown border
	double borderW1 = smc->get_geometry_rect().width;
	QVERIFY(borderW1 > borderW0);
	QGraphicsItem* smItem = scene->getMap().value(smc->get_id());
	QRectF border = smItem->sceneBoundingRect();
	QRectF moved = fi->sceneBoundingRect();
	QVERIFY(moved.left() >= border.left() - 1.0 && moved.right() <= border.right() + 1.0);
	QVERIFY(moved.top() >= border.top() - 1.0 && moved.bottom() <= border.bottom() + 1.0);
}

void TestScene::test_sm_extends()
{
	// a new object added into a bordered machine goes inside it, and the
	// border extends to contain it
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	scene->addSMItem(Cyberiada::elementSM);           // a fresh empty bordered machine
	Cyberiada::StateMachine* sm = model->rootDocument()->get_state_machines().back();
	QVERIFY(sm && sm->has_geometry());
	Cyberiada::Rect before = sm->get_geometry_rect();

	for (int k = 0; k < 3; k++) {
		scene->clearSelection();
		QGraphicsItem* smItem = scene->getMap().value(sm->get_id());
		QVERIFY(smItem);
		smItem->setSelected(true);
		scene->addSMItem(Cyberiada::elementSimpleState);
	}

	Cyberiada::Rect after = sm->get_geometry_rect();
	QVERIFY(after.width >= before.width);
	QVERIFY(after.height >= before.height);

	// every child element sits within the (grown) border
	QGraphicsItem* smItem = scene->getMap().value(sm->get_id());
	QRectF border = smItem->sceneBoundingRect();
	const Cyberiada::ElementList& kids = sm->get_children();
	int states = 0;
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if ((*i)->get_type() != Cyberiada::elementSimpleState) continue;
		states++;
		QGraphicsItem* ci = scene->getMap().value((*i)->get_id());
		QVERIFY(ci);
		QRectF r = ci->sceneBoundingRect();
		QVERIFY(r.left() >= border.left() - 1.0 && r.right() <= border.right() + 1.0);
		QVERIFY(r.top() >= border.top() - 1.0 && r.bottom() <= border.bottom() + 1.0);
	}
	QCOMPARE(states, 3);
	// the extension was actually needed (three 200-wide states spread wider
	// than the default border)
	QVERIFY(after.width > before.width);
}

void TestScene::test_sm_title_size()
{
	// a title longer than the border widens the machine to fit its header
	QVERIFY(model->loadDocument("diagrams/two-sms.graphml"));
	scene->loadScene();
	QModelIndex g0 = model->elementToIndex(model->idToElement("G0"));
	QVERIFY(model->updateGeometry(g0, Cyberiada::Rect(0, 0, 100, 40)));
	double before = static_cast<const Cyberiada::ElementCollection*>(
		model->idToElement("G0"))->get_geometry_rect().width;
	QVERIFY(model->updateTitle(g0, "AVeryLongStateMachineTitleHere"));
	double after = static_cast<const Cyberiada::ElementCollection*>(
		model->idToElement("G0"))->get_geometry_rect().width;
	QVERIFY(after > before);
}

void TestScene::test_ctrl_snap_endpoint()
{
	// with Ctrl held, a dragged endpoint locks to the adjacent point on one
	// axis, so its segment stays strictly horizontal or vertical
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	QVERIFY(t->has_polyline());
	int lastDot = int(t->get_geometry_polyline().size()) + 1;
	const Cyberiada::Point& back = t->get_geometry_polyline().back();
	QPointF adjacent = QPointF(back.x, back.y) + tr->sourceCenter();

	scene->clearSelection();
	tr->setSelected(true);
	DotSignal* dot = tr->getDot(lastDot);
	QVERIFY(dot);
	dot->setVisible(true);
	QPointF on = dot->scenePos();
	QVERIFY(scene->itemAt(on, QTransform()) == dot);

	// (700, 450) is free space below both states; the y delta to the adjacent
	// point (150) is the smaller, so Ctrl snaps y and the last segment is level
	QPointF freeTarget(700, 450);
	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, freeTarget, Qt::LeftButton, Qt::ControlModifier);
	QPainterPath pp = tr->path();
	QPointF end = pp.elementAt(pp.elementCount() - 1);
	QVERIFY(qAbs(end.y() - adjacent.y()) < 0.5);
	QCOMPARE(end.x(), freeTarget.x());
	mouse(QEvent::GraphicsSceneMouseRelease, freeTarget, Qt::NoButton);

	// the endpoint tracked, nothing was stored: a fresh scene has it back
	scene->loadScene();
	tr = dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	scene->clearSelection();
	tr->setSelected(true);

	// without Ctrl the same drag does not snap
	dot = tr->getDot(lastDot);
	QVERIFY(dot);
	dot->setVisible(true);
	on = dot->scenePos();
	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, freeTarget, Qt::LeftButton);
	pp = tr->path();
	end = pp.elementAt(pp.elementCount() - 1);
	QVERIFY(qAbs(end.y() - adjacent.y()) > 0.5);
	mouse(QEvent::GraphicsSceneMouseRelease, freeTarget, Qt::NoButton);
}

void TestScene::test_empty_label_removes_action()
{
	// deleting all the label text removes the action and its stored box, so an
	// initial/completion edge with only a behaviour loses its label when emptied
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	QModelIndex idx = model->elementToIndex(model->idToElement("t0"));
	QVERIFY(model->updateAction(idx, 0, "", "", "doStuff()"));
	QVERIFY(model->updateLabel(idx, Cyberiada::Rect(0, 60, 80, 30)));
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	QVERIFY(t->has_action());
	QVERIFY(t->has_geometry_label_rect());

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	EditableTextItem* label = nullptr;
	for (QGraphicsItem* child : tr->childItems())
		if ((label = dynamic_cast<EditableTextItem*>(child))) break;
	QVERIFY(label);

	// the user selects all and deletes, then clicks away
	label->startEditing();
	label->setPlainText("");
	label->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

	QVERIFY(!t->has_action());
	QVERIFY(!t->has_geometry_label_rect());
	QVERIFY(label->toPlainText().isEmpty());
}

void TestScene::test_guard_newline_kept()
{
	// a newline inside the guard (a hand-wrapped long guard) must survive the edit:
	// the guard keeps a single interior newline, and a blank line collapses to one
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	EditableTextItem* label = nullptr;
	for (QGraphicsItem* child : tr->childItems())
		if ((label = dynamic_cast<EditableTextItem*>(child))) break;
	QVERIFY(label);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));

	// edit the label so the guard carries an interior newline, then commit
	label->startEditing();
	label->setPlainText("EVENT [light_sensor->\nnight()] / act()");
	label->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

	QVERIFY(t->has_action());
	QCOMPARE(QString(t->get_action().get_trigger().c_str()), QString("EVENT"));
	QCOMPARE(QString(t->get_action().get_guard().c_str()), QString("light_sensor->\nnight()"));
	QCOMPARE(QString(t->get_action().get_behavior().c_str()), QString("act()"));

	// a blank line inside the guard collapses to a single newline (stays one block)
	label->startEditing();
	label->setPlainText("EVENT [a &&\n\n\nb] / act()");
	label->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QCOMPARE(QString(t->get_action().get_guard().c_str()), QString("a &&\nb"));
}

void TestScene::test_double_click_label()
{
	// a double click on the body edits the label, it does not add a vertex
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	size_t points = t->get_geometry_polyline().size();

	// the middle segment of t0 runs level at (100..500, 300) in scene space
	mouse(QEvent::GraphicsSceneMouseDoubleClick, QPointF(300, 300), Qt::LeftButton);

	EditableTextItem* label = nullptr;
	for (QGraphicsItem* child : tr->childItems()) {
		if ((label = dynamic_cast<EditableTextItem*>(child))) break;
	}
	QVERIFY(label);
	QVERIFY(label->hasFocus());
	QVERIFY(label->textInteractionFlags() & Qt::TextEditorInteraction);
	QCOMPARE(t->get_geometry_polyline().size(), points);

	// typing a trigger and committing on the focus out persists the label
	label->setPlainText("EV / act()");
	label->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QVERIFY(t->has_action());
	QCOMPARE(QString(t->get_action().get_trigger().c_str()), QString("EV"));
	QCOMPARE(QString(t->get_action().get_behavior().c_str()), QString("act()"));
}

void TestScene::test_segment_drag_vertex()
{
	// dragging a segment inserts a polyline vertex and drags it further
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	size_t before = t->get_geometry_polyline().size();

	// press the level middle segment, then drag off it: one vertex is added
	scene->clearSelection();
	tr->setSelected(true);
	mouse(QEvent::GraphicsSceneMousePress, QPointF(300, 300), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(300, 360), Qt::LeftButton);
	QCOMPARE(t->get_geometry_polyline().size(), before + 1);

	// the new dot took the drag: a further move repositions that vertex
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(300, 400), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(300, 400), Qt::NoButton);
	QCOMPARE(t->get_geometry_polyline().size(), before + 1);
	const Cyberiada::Point& inserted = t->get_geometry_polyline().at(1);
	QPointF scenePt = QPointF(inserted.x, inserted.y) + tr->sourceCenter();
	QVERIFY(qAbs(scenePt.y() - 400.0) < 1.0);
}

void TestScene::test_remove_vertex()
{
	// deleting an interior dot removes its polyline vertex; endpoints are kept
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	size_t before = t->get_geometry_polyline().size();
	QVERIFY(before >= 1);

	DotSignal* vertex = tr->getDot(1);
	QVERIFY(vertex);
	vertex->deleteDot();
	QCOMPARE(t->get_geometry_polyline().size(), before - 1);

	// an endpoint dot has no vertex to remove
	size_t mid = t->get_geometry_polyline().size();
	tr->getDot(0)->deleteDot();
	QCOMPARE(t->get_geometry_polyline().size(), mid);
}

void TestScene::test_retire_vertex_dots()
{
	// when the drawn point count shrinks, the retired handles must leave the scene at
	// once: a handle left in the draw tree pending deleteLater is painted by an async
	// repaint after it is freed (intermittent crash in QGraphicsScene::drawSubtreeRecursive)
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	scene->setCurrentTool(ToolType::Select);
	tr->setSelected(true);                       // the handles are shown
	DotSignal* vertex = tr->getDot(1);           // an interior polyline handle
	QVERIFY(vertex && vertex->scene() == scene);
	QPointer<DotSignal> retired = vertex;
	vertex->deleteDot();                         // removes the vertex -> updateDots retires the handle
	// the handle is out of the scene immediately, even though its deletion is deferred
	QVERIFY(retired.isNull() || retired->scene() == nullptr);
	for (QGraphicsItem* gi : scene->items()) {
		QVERIFY(gi != static_cast<QGraphicsItem*>(retired.data()));
	}
}

void TestScene::test_double_click_removes_vertex()
{
	// a double click on an interior point dot removes it; endpoints are kept
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	size_t before = t->get_geometry_polyline().size();
	QVERIFY(before >= 1);

	// select the transition and show its dots (a press on the line reveals them)
	scene->clearSelection();
	tr->setSelected(true);
	mouse(QEvent::GraphicsSceneMousePress, QPointF(300, 300), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(300, 300), Qt::NoButton);

	// a double click on the interior dot removes its polyline point (the press
	// that opens the gesture must land on the dot, as a real double click does)
	QPointF at = tr->getDot(1)->scenePos();
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseDoubleClick, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at, Qt::NoButton);
	QCOMPARE(t->get_geometry_polyline().size(), before - 1);

	// a double click on an endpoint dot removes nothing
	size_t mid = t->get_geometry_polyline().size();
	QPointF endp = tr->getDot(0)->scenePos();
	mouse(QEvent::GraphicsSceneMousePress, endp, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseDoubleClick, endp, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, endp, Qt::NoButton);
	QCOMPARE(t->get_geometry_polyline().size(), mid);
}

void TestScene::test_default_name_unique()
{
	// several states added at the top level get distinct names
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	CyberiadaSMEditorAbstractItem* smItem =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value("G0"));
	QVERIFY(smItem);
	const Cyberiada::ElementCollection* sm =
		static_cast<const Cyberiada::ElementCollection*>(smItem->getElement());

	int before = countItems(CyberiadaSMEditorAbstractItem::StateItem);
	scene->clearSelection();
	scene->addSMItem(Cyberiada::elementSimpleState);
	scene->clearSelection();
	scene->addSMItem(Cyberiada::elementSimpleState);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::StateItem), before + 2);

	// no two sibling states of the machine share a name
	QStringList names;
	Cyberiada::ConstElementList kids = sm->get_children();
	for (Cyberiada::ConstElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if ((*i)->get_type() != Cyberiada::elementSimpleState &&
			(*i)->get_type() != Cyberiada::elementCompositeState) continue;
		QString n = QString::fromStdString((*i)->get_name());
		QVERIFY2(!names.contains(n), qPrintable("duplicate state name: " + n));
		names.append(n);
	}
}

void TestScene::test_reparent_simple()
{
	// dragging a state into a simple state (making it composite) keeps the
	// dragged item visible, nested in the new region - not lost until reload
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QVERIFY(scene->getMap().value("n0"));
	QVERIFY(scene->getMap().value("n1"));
	QVERIFY(!static_cast<const Cyberiada::State*>(model->idToElement("n0"))->is_composite_state());

	QVERIFY(model->updateParent(model->elementToIndex(model->idToElement("n1")), "n0"));

	// the dragged item survived (it is deleted then re-added under the region)
	QGraphicsItem* child = scene->getMap().value("n1");
	QVERIFY(child);
	QVERIFY(child->isVisible());
	QVERIFY(child->parentItem());
	// the child lives in n0's region, whose parent item is the n0 state
	QCOMPARE(child->parentItem()->parentItem(), scene->getMap().value("n0"));
	QVERIFY(static_cast<const Cyberiada::State*>(model->idToElement("n0"))->is_composite_state());
}

void TestScene::test_vertex_reparent_drag()
{
	// dragging an initial pseudostate onto a sibling child state reparents it
	// into the child on the canvas (EDIT-TOOL-13); the canvas honored this for
	// states but not pseudostates, so the initial could not become the child's
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* comp = model->newState(sm, "Comp", Cyberiada::Action(),
											 Cyberiada::Rect(-500, -400, 400, 300));
	Cyberiada::State* child = model->newState(comp, "Child", Cyberiada::Action(),
											  Cyberiada::Rect(0, 0, 160, 120));
	Cyberiada::InitialPseudostate* init = model->newInitial(comp, Cyberiada::Point(-150, -120));
	QVERIFY(comp && child && init);
	scene->loadScene();

	Cyberiada::ID initId = init->get_id();
	Cyberiada::ID childId = child->get_id();
	// precondition: the initial is the composite's own child, not the child state's
	QCOMPARE(init->get_parent(), static_cast<Cyberiada::Element*>(comp));
	CyberiadaSMEditorAbstractItem* initItem =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(initId));
	CyberiadaSMEditorAbstractItem* childItem =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(childId));
	QVERIFY(initItem && childItem);

	QPointF from = initItem->sceneBoundingRect().center();
	QPointF to = childItem->sceneBoundingRect().center();
	scene->clearSelection();
	mouse(QEvent::GraphicsSceneMousePress, from, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);

	// the initial (recreated by the reparent) is now the child state's own initial
	Cyberiada::Element* initAfter = model->idToElement(initId.c_str());
	QVERIFY(initAfter);
	QCOMPARE(initAfter->get_parent(), model->idToElement(childId.c_str()));
}

void TestScene::test_vertex_reparent_sem1()
{
	// at most one initial per region (EDIT-SEM-1): reparenting an initial into a
	// child that already has one is refused; into an empty child it is allowed
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* comp = model->newState(sm, "Comp", Cyberiada::Action(),
											 Cyberiada::Rect(-500, -400, 400, 300));
	Cyberiada::State* child = model->newState(comp, "Child", Cyberiada::Action(),
											  Cyberiada::Rect(0, 0, 160, 120));
	Cyberiada::InitialPseudostate* childInit = model->newInitial(child, Cyberiada::Point(20, 20));
	Cyberiada::InitialPseudostate* init = model->newInitial(comp, Cyberiada::Point(-150, -120));
	QVERIFY(comp && child && childInit && init);

	// the child already has an initial: the reparent is refused (SEM-1)
	QVERIFY(!model->updateParent(model->elementToIndex(init), child->get_id()));
	QCOMPARE(init->get_parent(), static_cast<Cyberiada::Element*>(comp));

	// once the child's own initial is gone, the reparent is allowed
	QVERIFY(model->deleteElement(model->elementToIndex(childInit)));
	Cyberiada::ID initId = init->get_id();
	QVERIFY(model->updateParent(model->elementToIndex(init), child->get_id()));
	QCOMPARE(model->idToElement(initId.c_str())->get_parent(), static_cast<Cyberiada::Element*>(child));
}

void TestScene::test_retarget_id()
{
	// a transition drawn as a self-loop, then retargeted, is renamed to the
	// endpoint convention source-target (P-4)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	Cyberiada::Element* src = model->idToElement("node-0-0-1");
	Cyberiada::Element* tgt = model->idToElement("node-0-0-2");
	QVERIFY(sm && src && tgt);

	Cyberiada::Element* t = model->newTransition(sm, Cyberiada::transitionExternal, src, src,
												 Cyberiada::Action(Cyberiada::actionTransition));
	QVERIFY(t);
	QCOMPARE(QString::fromStdString(t->get_id()), QString("node-0-0-1-node-0-0-1"));

	QVERIFY(model->updateGeometry(model->elementToIndex(t),
								  Cyberiada::ID("node-0-0-1"), Cyberiada::ID("node-0-0-2")));
	QCOMPARE(QString::fromStdString(t->get_id()), QString("node-0-0-1-node-0-0-2"));
	QCOMPARE(model->idToElement("node-0-0-1-node-0-0-2"), t);
	QVERIFY(model->idToElement("node-0-0-1-node-0-0-1") == NULL);
}

void TestScene::test_move_grows_parent()
{
	// a programmatic move that puts a child past its parent grows the parent
	// so the child stays inside, as a drag does (P-7)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* child = model->idToElement("node-0-0-1");
	QVERIFY(child);
	Cyberiada::ElementCollection* parent =
		dynamic_cast<Cyberiada::ElementCollection*>(child->get_parent());
	QVERIFY(parent);

	// move the child well below the parent's lower edge, then grow
	QVERIFY(model->updateGeometry(model->elementToIndex(child),
								  Cyberiada::Rect(100, 150, 320, 180)));
	model->growToFitChildren(child);

	Cyberiada::Rect pr = parent->get_geometry_rect();
	Cyberiada::Rect cr = static_cast<const Cyberiada::ElementCollection*>(child)->get_geometry_rect();
	// the child (centre-relative) is contained in the grown parent
	QVERIFY(std::fabs(cr.x) + cr.width / 2.0 <= pr.width / 2.0 + 0.01);
	QVERIFY(std::fabs(cr.y) + cr.height / 2.0 <= pr.height / 2.0 + 0.01);
}

void TestScene::test_batch_action_guard()
{
	// in batch mode a double click must not open the modal action dialog
	// (it would hang with no user); it adds no action (P-5)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-2"));
	QVERIFY(state);
	QCOMPARE(state->missingActionType(), int(Cyberiada::actionEntry));

	qApp->setProperty("batchMode", true);
	scene->clearSelection();
	state->setSelected(true);
	QPointF centre = state->sceneBoundingRect().center();
	// the guarded double click returns at once; without the guard exec() hangs
	mouse(QEvent::GraphicsSceneMouseDoubleClick, centre, Qt::LeftButton);
	qApp->setProperty("batchMode", QVariant());

	QCOMPARE(state->missingActionType(), int(Cyberiada::actionEntry));
}

void TestScene::test_grow_skips_rectless_sm()
{
	// a rect-less state machine must not be given a stored rect: growing it
	// would read its uninitialised geometry and persist garbage (P-9, P-14)
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	Cyberiada::Element* sm = model->idToElement("G0");
	Cyberiada::Element* n0 = model->idToElement("n0");   // a top-level state, child of G0
	QVERIFY(sm && n0);
	QVERIFY(!sm->has_geometry());                        // the SM starts rect-less

	QVERIFY(model->updateGeometry(model->elementToIndex(n0), Cyberiada::Rect(0, 0, 900, 700)));
	model->growToFitChildren(n0);

	// the SM was skipped: still rect-less, no garbage rect written
	QVERIFY(!sm->has_geometry());
}

void TestScene::test_reset_discards_edit()
{
	// a model reset (here the snapshot restore of an undo) frees the document under
	// a title being edited: the edit is discarded before that, not committed through
	// the freed element (EDIT-TEXT-13; a bad_alloc on Windows, a crash on Linux)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* st =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-0-1"));
	QVERIFY(st);
	StateTitle* title = stateTitle(st);
	QVERIFY(title);
	const QString name = st->name();

	title->setTextInteractionFlags(Qt::TextEditorInteraction);
	title->setFocus();
	title->setPlainText("Unfinished");
	QVERIFY(scene->focusItem() == title);
	const int steps = model->undoStack()->count();

	model->restoreSnapshot(model->snapshot());
	QVERIFY(scene->focusItem() == nullptr);
	QCOMPARE(QString(model->idToElement("node-0-0-1")->get_name().c_str()), name);
	QCOMPARE(model->undoStack()->count(), steps);
}

void TestScene::test_grow_cascades_to_ancestors()
{
	// growing a nested child grows its parent AND the grandparent, so a
	// composite cannot be left outside its own parent (P-12)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* child = model->idToElement("node-0-0-1");
	QVERIFY(child);
	Cyberiada::ElementCollection* parent =
		dynamic_cast<Cyberiada::ElementCollection*>(child->get_parent());          // node-0-0
	Cyberiada::ElementCollection* grand =
		parent ? dynamic_cast<Cyberiada::ElementCollection*>(parent->get_parent()) : NULL;  // node-0
	QVERIFY(parent && grand);
	double gw0 = grand->get_geometry_rect().width;

	QVERIFY(model->updateGeometry(model->elementToIndex(child),
								  Cyberiada::Rect(-230, -40, 260, 130)));
	model->growToFitChildren(child);

	// the parent contains the child, and the grandparent grew to contain the parent
	Cyberiada::Rect pr = parent->get_geometry_rect();
	Cyberiada::Rect cr = static_cast<const Cyberiada::ElementCollection*>(child)->get_geometry_rect();
	QVERIFY(std::fabs(cr.x) + cr.width / 2.0 <= pr.width / 2.0 + 0.01);
	Cyberiada::Rect gr = grand->get_geometry_rect();
	QVERIFY(std::fabs(pr.x) + pr.width / 2.0 <= gr.width / 2.0 + 0.01);
	QVERIFY(gr.width > gw0);                              // the grandparent actually grew
	QVERIFY(!model->idToElement("G")->has_geometry());   // the rect-less SM stays rect-less
}

void TestScene::test_grow_pushes_siblings()
{
	// a container that grows to fit its content must push its siblings aside
	// instead of overlapping them (NODE-6)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	// node-0-0 and node-0-1 are siblings inside node-0
	Cyberiada::ElementCollection* outer =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-0"));
	Cyberiada::ElementCollection* sibling =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-1"));
	Cyberiada::ElementCollection* grand =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0"));
	QVERIFY(outer && sibling && grand);
	double siblingX0 = sibling->get_geometry_rect().x;
	// push a child of the outer far to the right so the outer must grow rightward,
	// past its right sibling
	Cyberiada::Element* child = model->idToElement("node-0-0-2");
	QVERIFY(child);
	QVERIFY(model->updateGeometry(model->elementToIndex(child),
								  Cyberiada::Rect(500, 25, 150, 150)));
	model->growToFitChildren(child);

	Cyberiada::Rect outerR = outer->get_geometry_rect();
	Cyberiada::Rect sibR = sibling->get_geometry_rect();
	// the sibling was pushed to the right and no longer overlaps the grown outer
	QVERIFY(sibR.x > siblingX0);
	QVERIFY(outerR.x + outerR.width / 2.0 <= sibR.x - sibR.width / 2.0 + 0.5);
	// the grandparent grew to still contain the pushed sibling
	Cyberiada::Rect gr = grand->get_geometry_rect();
	QVERIFY(std::fabs(sibR.x) + sibR.width / 2.0 <= gr.width / 2.0 + 0.5);
}

void TestScene::test_drop_pushes_siblings()
{
	// a state dropped within its parent onto a sibling stays where it is dropped
	// and the sibling moves out the shorter way, to the placement gap (NODE-6)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* left =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-0"));
	Cyberiada::Element* dropped = model->idToElement("node-0-1");
	QVERIFY(left && dropped);
	Cyberiada::Rect leftR0 = left->get_geometry_rect();
	// the release of a body drag: the rect, then the drop onto the same parent
	Cyberiada::Rect drop(200, 5, 150, 150);
	QModelIndex index = model->elementToIndex(dropped);
	QVERIFY(model->updateGeometry(index, drop));
	QVERIFY(model->updateParent(index, "node-0"));

	Cyberiada::Rect dropR, leftR = left->get_geometry_rect();
	QVERIFY(CyberiadaSMModel::elementRect(dropped, dropR));
	QCOMPARE(dropR.x, drop.x);
	QCOMPARE(dropR.y, drop.y);
	// out to the left, not up: the overlap is narrower than it is tall
	QCOMPARE(leftR.y, leftR0.y);
	QCOMPARE(leftR.x + leftR.width / 2.0, dropR.x - dropR.width / 2.0 - PLACEMENT_GAP);
}

void TestScene::test_reparent_into_descendant()
{
	// reparenting an element into its own descendant would free the target
	// subtree mid-move (use-after-free): it must be refused (P1)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* outer = model->idToElement("node-0");
	Cyberiada::Element* inner = model->idToElement("node-0-0-1");   // a descendant of node-0
	QVERIFY(outer && inner);
	const Cyberiada::Element* oldParent = outer->get_parent();
	QVERIFY(!model->updateParent(model->elementToIndex(outer), "node-0-0-1"));
	QCOMPARE(outer->get_parent(), oldParent);                       // unchanged, no crash
	// a normal reparent (into an unrelated composite) still works
	QVERIFY(model->updateParent(model->elementToIndex(model->idToElement("node-0-1")), "node-0-0"));
}

void TestScene::test_choice_edge_rule()
{
	// a choice's outgoing transition carries only a guard or a single 'else' (P2)
	QVERIFY(model->loadDocument("diagrams/choice.graphml"));
	scene->loadScene();
	Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G0"));
	Cyberiada::Element* choice = model->idToElement("n0");
	QVERIFY(sm && choice && choice->get_type() == Cyberiada::elementChoice);
	Cyberiada::State* a = model->newState(sm, std::string("A"), Cyberiada::Action(), Cyberiada::Rect(-100, 200, 100, 60));
	Cyberiada::State* b = model->newState(sm, std::string("B"), Cyberiada::Action(), Cyberiada::Rect(100, 200, 100, 60));
	QVERIFY(a && b);
	Cyberiada::Element* t1 = model->newTransition(sm, Cyberiada::transitionExternal, choice, a,
												  Cyberiada::Action(Cyberiada::actionTransition));
	Cyberiada::Element* t2 = model->newTransition(sm, Cyberiada::transitionExternal, choice, b,
												  Cyberiada::Action(Cyberiada::actionTransition));
	QVERIFY(t1 && t2);
	QModelIndex i1 = model->elementToIndex(t1);
	QModelIndex i2 = model->elementToIndex(t2);
	// a trigger or a behaviour on a choice edge is rejected
	QVERIFY(!model->updateAction(i1, 0, "EV", "", ""));
	QVERIFY(!model->updateAction(i1, 0, "", "", "act()"));
	// a guard is accepted
	QVERIFY(model->updateAction(i1, 0, "", "x > 0", ""));
	QCOMPARE(QString(static_cast<const Cyberiada::Transition*>(t1)->get_action().get_guard().c_str()),
			 QString("x > 0"));
	// one 'else' is accepted, a second is rejected
	QVERIFY(model->updateAction(i2, 0, "", "else", ""));
	QVERIFY(!model->updateAction(i1, 0, "", "else", ""));
}

void TestScene::test_choice_tip_attach()
{
	// incoming/outgoing transitions bind to the rhombus tips (the rect-edge
	// midpoints), whatever the choice rect proportions are
	QVERIFY(model->loadDocument("diagrams/choice.graphml"));
	scene->loadScene();
	Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G0"));
	Cyberiada::Element* choice = model->idToElement("n0");
	QVERIFY(sm && choice && choice->get_type() == Cyberiada::elementChoice);

	// a definite square rect: the tips are (0,-20),(20,0),(0,20),(-20,0)
	QVERIFY(model->updateGeometry(model->elementToIndex(choice), Cyberiada::Rect(0, 0, 40, 40)));
	Cyberiada::State* right = model->newState(sm, std::string("R"), Cyberiada::Action(), Cyberiada::Rect(300, 0, 120, 80));
	Cyberiada::State* top = model->newState(sm, std::string("T"), Cyberiada::Action(), Cyberiada::Rect(0, -300, 120, 80));
	QVERIFY(right && top);
	Cyberiada::Element* out = model->newTransition(sm, Cyberiada::transitionExternal, choice, right,
												   Cyberiada::Action(Cyberiada::actionTransition));
	Cyberiada::Element* in = model->newTransition(sm, Cyberiada::transitionExternal, top, choice,
												  Cyberiada::Action(Cyberiada::actionTransition));
	QVERIFY(out && in);

	CyberiadaSMEditorTransitionItem* outItem =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(out->get_id()));
	CyberiadaSMEditorTransitionItem* inItem =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(in->get_id()));
	QVERIFY(outItem && inItem);

	// the choice-side endpoint (offset from the choice centre) is the facing tip
	QPointF sp = outItem->sourcePoint();          // choice is the source, neighbour to the right
	QVERIFY(qAbs(sp.x() - 20.0) < 0.5 && qAbs(sp.y()) < 0.5);
	QPointF tp = inItem->targetPoint();           // choice is the target, neighbour above
	QVERIFY(qAbs(tp.x()) < 0.5 && qAbs(tp.y() + 20.0) < 0.5);

	// a non-square choice binds to its own edge midpoints, not the default size
	QVERIFY(model->updateGeometry(model->elementToIndex(choice), Cyberiada::Rect(0, 0, 60, 20)));
	sp = outItem->sourcePoint();
	QVERIFY(qAbs(sp.x() - 30.0) < 0.5 && qAbs(sp.y()) < 0.5);   // right tip at half-width
	tp = inItem->targetPoint();
	QVERIFY(qAbs(tp.x()) < 0.5 && qAbs(tp.y() + 10.0) < 0.5);   // top tip at half-height
}

void TestScene::test_nested_state_grows_parent()
{
	// adding a state inside a composite grows the composite to contain it (#7)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* comp =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-0"));
	QVERIFY(comp && comp->has_geometry());
	QGraphicsItem* compItem = scene->getMap().value("node-0-0");
	QVERIFY(compItem);
	scene->clearSelection();
	compItem->setSelected(true);

	scene->addSMItem(Cyberiada::elementSimpleState);

	// the parent contains every rect child, the newly added one included
	Cyberiada::Rect pr = comp->get_geometry_rect();
	bool foundNew = false;
	const Cyberiada::ElementList& kids = comp->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(*i);
		if (!c || !c->has_geometry()) continue;
		Cyberiada::Rect cr = c->get_geometry_rect();
		QVERIFY(std::fabs(cr.x) + cr.width / 2.0 <= pr.width / 2.0 + 0.01);
		QVERIFY(std::fabs(cr.y) + cr.height / 2.0 <= pr.height / 2.0 + 0.01);
		if (QString(c->get_name().c_str()) == "New state") foundNew = true;
	}
	QVERIFY(foundNew);
}

// count the state children of a collection
static int countStates(const Cyberiada::ElementCollection* c)
{
	int n = 0;
	Cyberiada::ConstElementList kids = c->get_children();
	for (Cyberiada::ConstElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if ((*i)->get_type() == Cyberiada::elementSimpleState ||
			(*i)->get_type() == Cyberiada::elementCompositeState) n++;
		if (const Cyberiada::ElementCollection* ec =
				dynamic_cast<const Cyberiada::ElementCollection*>(*i)) n += countStates(ec);
	}
	return n;
}

void TestScene::test_creation_tools()
{
	// the creation tools draw/place elements and revert to Select afterwards
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm && !sm->has_geometry());

	// the SM tool over a border-less machine adopts it (gives it a border)
	QGraphicsItem* smItem = scene->getMap().value(sm->get_id());
	QVERIFY(smItem);
	QPointF centre = smItem->sceneBoundingRect().center();
	int smsBefore = int(model->rootDocument()->get_state_machines().size());
	// adopting the border must keep the content in place, inside the new border
	Cyberiada::Element* child = nullptr;
	const Cyberiada::ElementList& kids = sm->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if (scene->getMap().value((*i)->get_id())) { child = *i; break; }
	}
	QVERIFY(child);
	QRectF childBefore = scene->getMap().value(child->get_id())->sceneBoundingRect();
	scene->setCurrentTool(ToolType::NewSM);
	mouse(QEvent::GraphicsSceneMousePress,   centre + QPointF(-60, -60), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove,    centre + QPointF(260, 200), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, centre + QPointF(260, 200), Qt::NoButton);
	QVERIFY(sm->has_geometry());
	QCOMPARE(int(model->rootDocument()->get_state_machines().size()), smsBefore);
	QCOMPARE(int(scene->getCurrentTool()), int(ToolType::Select));   // one-shot
	QRectF childAfter = scene->getMap().value(child->get_id())->sceneBoundingRect();
	QVERIFY(qAbs(childAfter.center().x() - childBefore.center().x()) < 1.0);
	QVERIFY(qAbs(childAfter.center().y() - childBefore.center().y()) < 1.0);
	QVERIFY(scene->getMap().value(sm->get_id())->sceneBoundingRect().contains(childAfter.center()));

	// the state tool draws a state inside the machine (counted anywhere in the tree;
	// the machine's content fills it, so a drawn state nests). Draw low so it lands
	// in empty space, clear of the existing nested states and initial.
	int statesBefore = countStates(sm);
	QRectF smRect = scene->getMap().value(sm->get_id())->sceneBoundingRect();
	QPointF low = QPointF(smRect.center().x(), smRect.bottom() - smRect.height() * 0.1);
	scene->setCurrentTool(ToolType::NewState);
	mouse(QEvent::GraphicsSceneMousePress,   low + QPointF(-60, -25), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove,    low + QPointF(60, 25), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, low + QPointF(60, 25), Qt::NoButton);
	QCOMPARE(countStates(sm), statesBefore + 1);
	QCOMPARE(int(scene->getCurrentTool()), int(ToolType::Select));

	// a click-placement tool drops an element; drop it low-right, in empty space that
	// holds no initial, so a valid single initial is added (not a second one)
	int initialsBefore = int(sm->find_elements_by_type(Cyberiada::elementInitial).size());
	scene->setCurrentTool(ToolType::NewInitial);
	QPointF p(smRect.right() - smRect.width() * 0.12, smRect.bottom() - smRect.height() * 0.1);
	mouse(QEvent::GraphicsSceneMousePress,   p, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, p, Qt::NoButton);
	QCOMPARE(int(sm->find_elements_by_type(Cyberiada::elementInitial).size()), initialsBefore + 1);
	QCOMPARE(int(scene->getCurrentTool()), int(ToolType::Select));
}

void TestScene::test_comment_name()
{
	// a comment name is shown as a bold title at the top; empty means no title
	QVERIFY(model->loadDocument("diagrams/comment-transition.graphml"));
	scene->loadScene();
	Cyberiada::Element* c = model->idToElement("n2");
	QVERIFY(c && c->get_type() == Cyberiada::elementComment);
	QGraphicsItem* item = scene->getMap().value(c->get_id());
	QVERIFY(item);

	QVERIFY(model->updateTitle(model->elementToIndex(c), "Note"));
	bool found = false;
	std::vector<EditableTextItem*> texts = textItemsOf(item);
	for (size_t i = 0; i < texts.size(); i++) {
		if (texts[i]->getFontRole() == fontRoleStateTitle) {
			QCOMPARE(texts[i]->toPlainText(), QString("Note"));
			QVERIFY(texts[i]->isVisible());
			QVERIFY(texts[i]->font().bold());
			found = true;
		}
	}
	QVERIFY(found);

	// clearing the name hides the title again
	QVERIFY(model->updateTitle(model->elementToIndex(c), ""));
	texts = textItemsOf(item);
	for (size_t i = 0; i < texts.size(); i++) {
		if (texts[i]->getFontRole() == fontRoleStateTitle) QVERIFY(!texts[i]->isVisible());
	}
}

static const Cyberiada::Transition* findTransition(CyberiadaSMModel* model,
												   const Cyberiada::ID& src, const Cyberiada::ID& tgt)
{
	std::vector<Cyberiada::StateMachine*> sms = model->rootDocument()->get_state_machines();
	for (size_t i = 0; i < sms.size(); i++) {
		std::vector<Cyberiada::Transition*> trs = sms[i]->get_transitions();
		for (size_t j = 0; j < trs.size(); j++) {
			if (trs[j]->source_element_id() == src && trs[j]->target_element_id() == tgt)
				return trs[j];
		}
	}
	return nullptr;
}

static int transitionsFrom(CyberiadaSMModel* model, const Cyberiada::ID& src)
{
	int n = 0;
	std::vector<Cyberiada::StateMachine*> sms = model->rootDocument()->get_state_machines();
	for (size_t i = 0; i < sms.size(); i++) {
		std::vector<Cyberiada::Transition*> trs = sms[i]->get_transitions();
		for (size_t j = 0; j < trs.size(); j++) {
			if (trs[j]->source_element_id() == src) n++;
		}
	}
	return n;
}

void TestScene::test_transition_from_initial()
{
	// the transition tool can begin a transition from an initial pseudostate by a
	// body drag (previously only states could begin one); an initial is the source
	// of at most one transition (EDIT-SEM-2), so a drawn second is refused
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* initItem = scene->getMap().value("node-0-0-0");   // an initial vertex
	QGraphicsItem* stateItem = scene->getMap().value("node-0-0-1");  // a sibling state
	QVERIFY(initItem && stateItem);
	QPointF from = initItem->sceneBoundingRect().center();
	QPointF to = stateItem->sceneBoundingRect().center();

	QEvent activate(QEvent::WindowActivate);
	// the initial already carries its single default transition; a drawn second is refused
	QCOMPARE(transitionsFrom(model, "node-0-0-0"), 1);
	scene->setCurrentTool(ToolType::Transition);
	QApplication::sendEvent(scene, &activate);
	mouse(QEvent::GraphicsSceneMousePress, from, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, (from + to) / 2, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);
	QCOMPARE(transitionsFrom(model, "node-0-0-0"), 1);   // unchanged: the second is refused
	QCOMPARE(int(scene->getCurrentTool()), int(ToolType::Select));

	// free the initial of its default transition, then the tool draws one from it
	deleteTransition("node-0-0-0", "node-0-0-1");
	scene->loadScene();
	initItem = scene->getMap().value("node-0-0-0");
	stateItem = scene->getMap().value("node-0-0-1");
	QVERIFY(initItem && stateItem);
	from = initItem->sceneBoundingRect().center();
	to = stateItem->sceneBoundingRect().center();
	QCOMPARE(transitionsFrom(model, "node-0-0-0"), 0);
	scene->setCurrentTool(ToolType::Transition);
	QApplication::sendEvent(scene, &activate);
	mouse(QEvent::GraphicsSceneMousePress, from, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, (from + to) / 2, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);
	QCOMPARE(transitionsFrom(model, "node-0-0-0"), 1);   // now the tool begins one
	QCOMPARE(int(scene->getCurrentTool()), int(ToolType::Select));
}

void TestScene::test_transition_boxes_tool()
{
	// the source boxes show on a selected source item only under the transition
	// tool; a count of visible DotSignal children reflects it
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* stateItem = scene->getMap().value("node-0-0-1");
	QVERIFY(stateItem);
	scene->clearSelection();
	stateItem->setSelected(true);

	scene->setCurrentTool(ToolType::Select);
	int underSelect = 0;
	for (QGraphicsItem* c : stateItem->childItems())
		if (dynamic_cast<DotSignal*>(c) && c->isVisible()) underSelect++;
	QCOMPARE(underSelect, 0);   // no source boxes under the select tool

	scene->setCurrentTool(ToolType::Transition);
	int underTransition = 0;
	for (QGraphicsItem* c : stateItem->childItems())
		if (dynamic_cast<DotSignal*>(c) && c->isVisible()) underTransition++;
	QCOMPARE(underTransition, 8);   // a state shows all 8 source boxes
}

void TestScene::test_label_move()
{
	// a transition label position persists and resets (P3)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("edge-0"));
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("edge-0"));
	QVERIFY(tr && t);
	QModelIndex idx = model->elementToIndex(model->idToElement("edge-0"));

	QVERIFY(model->updateLabel(idx, Cyberiada::Point(37, -21)));
	QVERIFY(t->has_geometry_label_point());
	QCOMPARE(t->get_label_point().x, 37.0f);
	QCOMPARE(t->get_label_point().y, -21.0f);
	tr->updateActionPosition();                     // honours the stored point, no crash

	// an invalid point clears the stored label (auto-placement resumes)
	QVERIFY(model->updateLabel(idx, Cyberiada::Point()));
	QVERIFY(!t->has_geometry_label_point());
}

void TestScene::test_label_drag_tracks()
{
	// a label dragged by the mouse tracks the cursor from where it is shown; a
	// reflow triggered mid-drag must not snap it back to the auto midpoint (#5).
	// A private scene keeps the shared scene's grab/edit state out of the gesture.
	CyberiadaSMModel m(nullptr);
	CyberiadaSMEditorScene s(&m, nullptr);
	QVERIFY(m.loadDocument("diagrams/geometry.graphml"));
	s.loadScene();
	// let the queued font signal settle so the label has its real metrics (an
	// unlaid-out label has a degenerate hit area and unstable event routing)
	QCoreApplication::processEvents();
	// edge-2 carries an action, so its label has a real (stable) hit area
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(s.getMap().value("edge-2"));
	QVERIFY(tr);
	TransitionAction* label = nullptr;
	for (QGraphicsItem* c : tr->childItems())
		if ((label = dynamic_cast<TransitionAction*>(c))) break;
	QVERIFY(label);
	label->setVisible(true);
	QVERIFY(!label->toPlainText().isEmpty());

	// grab the label so the gesture routes to it regardless of the (lazily laid
	// out, font-dependent) hit area; measure pos(), which text layout can't shift
	s.setCurrentTool(ToolType::Select);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(&s, &activate);
	label->grabMouse();
	QPointF anchor = label->scenePos();
	QPointF delta(25, 18);
	// press then a warm-up move: the move anchors dragLast (a late-activating
	// grab can miss the press), so what follows tracks the cursor exactly
	sceneMouse(&s, QEvent::GraphicsSceneMousePress, anchor, Qt::LeftButton);
	sceneMouse(&s, QEvent::GraphicsSceneMouseMove, anchor, Qt::LeftButton);
	QVERIFY2(label->isDragging(), "the label did not receive the drag");
	QPointF startPos = label->pos();
	tr->updateActionPosition();   // a mid-drag reflow must not snap the label back
	sceneMouse(&s, QEvent::GraphicsSceneMouseMove, anchor + delta, Qt::LeftButton);
	sceneMouse(&s, QEvent::GraphicsSceneMouseRelease, anchor + delta, Qt::NoButton);

	QPointF moved = label->pos() - startPos;
	QVERIFY2(QLineF(moved, delta).length() < 3.0, "label did not track the cursor");
}

void TestScene::test_single_drag_retargets()
{
	// a transition drawn with a single drag from a state to another state binds
	// to that state on release, not left as the seeded self-loop (P-22..P-25)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* fromItem = scene->getMap().value("node-0-1");
	QGraphicsItem* toItem = scene->getMap().value("node-0-0-2");
	QVERIFY(fromItem && toItem);
	QPointF from = fromItem->sceneBoundingRect().center();
	QPointF to = toItem->sceneBoundingRect().center();

	scene->setCurrentTool(ToolType::Transition);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	mouse(QEvent::GraphicsSceneMousePress, from, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);   // one effective drag
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);

	const Cyberiada::Transition* ext = findTransition(model, "node-0-1", "node-0-0-2");
	QVERIFY2(ext, "single drag did not bind the target on release");
	QCOMPARE(int(ext->get_transition_type()), int(Cyberiada::transitionExternal));
	QVERIFY2(!findTransition(model, "node-0-1", "node-0-1"), "a stray self-loop was left");
}

void TestScene::test_loop_default_polyline()
{
	// a self-loop placed on its own state gets a border-to-border orthogonal
	// polyline (not the centre arc); the source side follows the drag direction
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* fromItem = scene->getMap().value("node-0-1");
	QVERIFY(fromItem);
	QRectF stateRect = fromItem->sceneBoundingRect();
	QPointF centre = stateRect.center();

	scene->setCurrentTool(ToolType::Transition);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	// press on the state, drag upward, release on the SAME state: a self-loop
	mouse(QEvent::GraphicsSceneMousePress, centre, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, centre + QPointF(0, -30), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, centre + QPointF(0, -50), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, centre + QPointF(0, -50), Qt::NoButton);

	const Cyberiada::Transition* loop = findTransition(model, "node-0-1", "node-0-1");
	QVERIFY2(loop, "the self-loop was not created");
	QVERIFY2(loop->has_polyline(), "a placed loop must carry a default polyline, not the arc");

	CyberiadaSMEditorTransitionItem* item =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(loop->get_id()));
	QVERIFY(item);
	// both ends sit on the border, not collapsed to the centre
	QVERIFY(!item->sourcePoint().isNull());
	QVERIFY(!item->targetPoint().isNull());
	// the route bulges past the state (a border-to-border loop, not a dot)
	QVERIFY(!stateRect.contains(item->boundingRect()));
	// an upward drag puts the source end on the top border
	QVERIFY(item->sourcePoint().y() < 0);
}

// a loop on node-0-1 of the geometry diagram, no geometry stored
static Cyberiada::Element* newLoop(CyberiadaSMModel* model, const Cyberiada::ID& state)
{
	Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	Cyberiada::Element* st = model->idToElement(QString::fromStdString(state));
	if (!sm || !st) return nullptr;
	return model->newTransition(sm, Cyberiada::transitionExternal, st, st,
								Cyberiada::Action(Cyberiada::actionTransition));
}

void TestScene::test_loop_bare_default()
{
	// EDIT-EDGE-22: a loop with no geometry takes the default route at display time,
	// a clockwise bump on the right side; nothing is stored
	SettingsManager::instance().setSnapMode(false);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* e = newLoop(model, "node-0-1");
	QVERIFY(e);
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(e);
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(e->get_id()));
	QVERIFY(tr && tr->isBareLoop());
	QRectF box = tr->source()->sceneBoundingRect();
	QList<QPointF> points = pathPoints(tr);
	QCOMPARE(points.size(), 4);
	QVERIFY(outsideRoute(points, box));
	QVERIFY(onBorder(box, points.first()) && onBorder(box, points.last()));
	QVERIFY(qAbs(points.first().x() - box.right()) < 0.01);
	QVERIFY(qAbs(points.at(1).x() - box.right() - LOOP_DEPTH) < 0.01);
	QVERIFY(points.first().y() < points.last().y());
	QVERIFY(tr->boundingRect().contains(points.at(1)));
	QVERIFY(!t->has_polyline() && !t->has_geometry_source_point() && !t->has_geometry_target_point());
}

void TestScene::test_loop_slots()
{
	// EDIT-EDGE-22: the bare loops of a state take the right, bottom and left sides
	// in document order; a deleted loop frees its side for the next one, a stored
	// loop keeps its side from the others
	SettingsManager::instance().setSnapMode(false);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QList<Cyberiada::Element*> loops;
	for (int i = 0; i < 3; i++) {
		Cyberiada::Element* e = newLoop(model, "node-0-1");
		QVERIFY(e);
		loops << e;
	}
	QRectF box = scene->getMap().value("node-0-1")->sceneBoundingRect();
	auto item = [&](Cyberiada::Element* e) {
		return dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(e->get_id()));
	};
	for (Cyberiada::Element* e : loops) {
		QVERIFY(item(e));
		QVERIFY(outsideRoute(pathPoints(item(e)), box));
	}
	QVERIFY(pathPoints(item(loops[0])).at(1).x() > box.right());
	QVERIFY(pathPoints(item(loops[1])).at(1).y() > box.bottom());
	QVERIFY(pathPoints(item(loops[2])).at(1).x() < box.left());

	// a stored loop on the right keeps that side taken
	CyberiadaSMEditorTransitionItem* first = item(loops[0]);
	QList<QPointF> shown = pathPoints(first);
	Cyberiada::Polyline pl;
	pl.push_back(Cyberiada::Point(shown[1].x() - first->sourceCenter().x(), shown[1].y() - first->sourceCenter().y()));
	pl.push_back(Cyberiada::Point(shown[2].x() - first->sourceCenter().x(), shown[2].y() - first->sourceCenter().y()));
	QVERIFY(model->updateGeometry(model->elementToIndex(loops[0]), pl));
	QVERIFY(pathPoints(item(loops[1])).at(1).y() > box.bottom());
	QVERIFY(pathPoints(item(loops[2])).at(1).x() < box.left());

	// deleted, it frees the right side
	QVERIFY(model->deleteElement(model->elementToIndex(loops[0])));
	QVERIFY(pathPoints(item(loops[1])).at(1).x() > box.right());
	QVERIFY(pathPoints(item(loops[2])).at(1).y() > box.bottom());
}

void TestScene::test_loop_materialise()
{
	// EDIT-EDGE-22: dragging a bend of a bare loop stores the shown route with that
	// bend moved; one undo returns the bare loop
	SettingsManager::instance().setSnapMode(false);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->setCurrentTool(ToolType::Select);
	Cyberiada::Element* e = newLoop(model, "node-0-1");
	QVERIFY(e);
	Cyberiada::ID id = e->get_id();
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(id));
	QVERIFY(tr);
	QUndoStack* stack = model->undoStack();
	int steps = stack->count();

	QList<QPointF> before = pathPoints(tr);
	QPointF bend = before.at(1);
	dragDot(tr, 1, {bend + QPointF(10, 0), bend + QPointF(20, 0)});
	if (QTest::currentTestFailed()) return;
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement(QString::fromStdString(id)));
	QVERIFY(t->has_polyline());
	QCOMPARE(int(t->get_geometry_polyline().size()), 2);
	QVERIFY(t->has_geometry_source_point() && t->has_geometry_target_point());
	QList<QPointF> after = pathPoints(tr);
	QCOMPARE(after.size(), before.size());
	QVERIFY(QLineF(after.at(1), bend + QPointF(20, 0)).length() < 0.01);
	QVERIFY(QLineF(after.at(2), before.at(2)).length() < 0.01);
	QVERIFY(QLineF(after.first(), before.first()).length() < 0.01);
	QVERIFY(QLineF(after.last(), before.last()).length() < 0.01);
	QCOMPARE(stack->count(), steps + 1);

	stack->undo();
	t = static_cast<const Cyberiada::Transition*>(model->idToElement(QString::fromStdString(id)));
	QVERIFY(t);
	QVERIFY(!t->has_polyline() && !t->has_geometry_source_point() && !t->has_geometry_target_point());
}

void TestScene::test_loop_resize_bends()
{
	// EDIT-EDGE-22: a resize moves the bends of a stored loop with the border they lie
	// beyond, through the model and by a border drag, so the loop stays outside
	SettingsManager::instance().setSnapMode(false);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->setCurrentTool(ToolType::Select);
	CyberiadaSMEditorTransitionItem* loop =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("edge-0"));
	QGraphicsItem* st = scene->getMap().value("node-0-0-1");
	QVERIFY(loop && st);
	QVERIFY(!loop->isBareLoop());
	QVERIFY(outsideRoute(pathPoints(loop), st->sceneBoundingRect()));

	// the bends lie 25 px past the left and the bottom borders: grow past them
	QModelIndex nidx = model->elementToIndex(model->idToElement("node-0-0-1"));
	Cyberiada::Rect r = static_cast<const Cyberiada::ElementCollection*>(
		model->idToElement("node-0-0-1"))->get_geometry_rect();
	QVERIFY(model->updateGeometry(nidx, Cyberiada::Rect(r.x - 50, r.y + 30, r.width + 100, r.height + 60)));
	QVERIFY(outsideRoute(pathPoints(loop), st->sceneBoundingRect()));

	// and by dragging the bottom border down, off the loop's end
	QRectF box = st->sceneBoundingRect();
	scene->clearSelection();
	QPointF onBottom(box.center().x() + 40, box.bottom() - 3);
	mouse(QEvent::GraphicsSceneMousePress, onBottom, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, onBottom + QPointF(0, 30), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, onBottom + QPointF(0, 60), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, onBottom + QPointF(0, 60), Qt::NoButton);
	QVERIFY(st->sceneBoundingRect().height() > box.height() + 50);
	QVERIFY(outsideRoute(pathPoints(loop), st->sceneBoundingRect()));
}

void TestScene::test_loop_label_outside()
{
	// EDIT-EDGE-22: the label of a loop with no stored label box lies outside the
	// state, past the outer segment of the route
	SettingsManager::instance().setShowTransitionText(true);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* e = newLoop(model, "node-0-1");
	QVERIFY(e);
	QVERIFY(model->updateAction(model->elementToIndex(e), 0, "TICK", "", "count += 1"));
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(e->get_id()));
	QVERIFY(tr);
	QRectF box = tr->source()->sceneBoundingRect();
	QRectF label = tr->labelSceneRect();
	QVERIFY(!label.isNull());
	QVERIFY(!label.intersects(box));
	QVERIFY(label.left() > pathPoints(tr).at(1).x());
}

void TestScene::test_loop_draw_side()
{
	// EDIT-EDGE-22: a drawn loop starts on the side nearest the press, at the press
	// projected onto it, whatever the first move direction; a box press likewise
	SettingsManager::instance().setSnapMode(false);
	QEvent activate(QEvent::WindowActivate);
	struct Case { QPointF press; QPointF move; QPointF sp; };
	// node-0-1 is 150 x 150: the offsets from its centre and the expected source end
	const Case cases[] = {
		{ QPointF( 40,  60), QPointF( 20,   0), QPointF( 40,  75) },   // bottom, moved right
		{ QPointF(-60, -20), QPointF(  0,  20), QPointF(-75, -20) },   // left, moved down
		{ QPointF( 65, -10), QPointF(-20,   0), QPointF( 75, -10) },   // right, moved left
		{ QPointF( 10, -62), QPointF(  0,  20), QPointF( 10, -75) },   // top, moved down
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
		scene->loadScene();
		QApplication::sendEvent(scene, &activate);
		QPointF c = scene->getMap().value("node-0-1")->sceneBoundingRect().center();
		scene->setCurrentTool(ToolType::Transition);
		QPointF p = c + cases[i].press;
		mouse(QEvent::GraphicsSceneMousePress, p, Qt::LeftButton);
		mouse(QEvent::GraphicsSceneMouseMove, p + cases[i].move / 2, Qt::LeftButton);
		mouse(QEvent::GraphicsSceneMouseMove, p + cases[i].move, Qt::LeftButton);
		mouse(QEvent::GraphicsSceneMouseRelease, p + cases[i].move, Qt::NoButton);
		const Cyberiada::Transition* loop = findTransition(model, "node-0-1", "node-0-1");
		QVERIFY2(loop && loop->has_polyline(), qPrintable(QString("case %1").arg(i)));
		QPointF sp(loop->get_source_point().x, loop->get_source_point().y);
		QVERIFY2(QLineF(sp, cases[i].sp).length() < 0.01, qPrintable(QString("case %1").arg(i)));
		CyberiadaSMEditorTransitionItem* tr =
			dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(loop->get_id()));
		QVERIFY(tr);
		QVERIFY(outsideRoute(pathPoints(tr), tr->source()->sceneBoundingRect()));
	}

	// a drag from the right box starts on the right side
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QApplication::sendEvent(scene, &activate);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	scene->setCurrentTool(ToolType::Select);
	scene->clearSelection();
	state->setSelected(true);
	DotSignal* box = nullptr;
	for (QGraphicsItem* child : state->childItems()) {
		DotSignal* dot = dynamic_cast<DotSignal*>(child);
		if (dot && dot->pos() == QPointF(state->rect().right(), 0)) box = dot;
	}
	QVERIFY(box);
	box->setVisible(true);
	QPointF on = box->scenePos();
	QVERIFY(scene->itemAt(on, QTransform()) == box);
	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, on + QPointF(-10, -20), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, on + QPointF(-20, -40), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, on + QPointF(-20, -40), Qt::NoButton);
	const Cyberiada::Transition* loop = findTransition(model, "node-0-1", "node-0-1");
	QVERIFY(loop && loop->has_polyline());
	QVERIFY(qAbs(loop->get_source_point().x - state->rect().right()) < 0.01);
	QVERIFY(qAbs(loop->get_source_point().y) < 0.01);
}

void TestScene::test_vertex_border_attach()
{
	// a transition endpoint on a pseudostate attaches on the circle border, at
	// the vertex radius from its centre, not at the centre (#2)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* fromItem = scene->getMap().value("node-0-0-2");
	QGraphicsItem* initItem = scene->getMap().value("node-0-0-0");   // an initial vertex
	QVERIFY(fromItem && initItem);
	QPointF from = fromItem->sceneBoundingRect().center();
	QPointF to = initItem->sceneBoundingRect().center();

	scene->setCurrentTool(ToolType::Transition);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	mouse(QEvent::GraphicsSceneMousePress, from, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);

	const Cyberiada::Transition* t = findTransition(model, "node-0-0-2", "node-0-0-0");
	QVERIFY2(t, "the transition did not bind to the initial");
	// the endpoint attaches on the circle border at display time (whether or not
	// the point is written back), so measure the item's shown target point
	CyberiadaSMEditorTransitionItem* item =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(t->get_id()));
	QVERIFY(item);
	QPointF tp = item->targetPoint();
	qreal r = std::hypot(tp.x(), tp.y());
	QVERIFY2(qAbs(r - VERTEX_POINT_RADIUS) < 0.5,
			 qPrintable(QString("target attaches at %1, expected %2").arg(r).arg(VERTEX_POINT_RADIUS)));
}

void TestScene::test_vertex_grows_parent()
{
	// dragging an initial pseudostate to the parent edge extends the parent to
	// keep containing it, as a state child does (#3)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* comp =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-0"));
	const Cyberiada::Vertex* init =
		dynamic_cast<const Cyberiada::Vertex*>(model->idToElement("node-0-0-0"));
	QGraphicsItem* initItem = scene->getMap().value("node-0-0-0");
	QVERIFY(comp && init && initItem);

	scene->setCurrentTool(ToolType::Select);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->clearSelection();
	initItem->setSelected(true);

	QPointF start = initItem->sceneBoundingRect().center();
	QPointF far = start + QPointF(-400, -300);   // out past the parent's edge
	mouse(QEvent::GraphicsSceneMousePress, start, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, far, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, far, Qt::NoButton);

	Cyberiada::Point vp = init->get_geometry_point();
	Cyberiada::Rect pr = comp->get_geometry_rect();
	QVERIFY2(std::fabs(double(vp.x)) + VERTEX_POINT_RADIUS <= pr.width / 2.0 + 0.5,
			 "parent did not grow to contain the moved vertex (x)");
	QVERIFY2(std::fabs(double(vp.y)) + VERTEX_POINT_RADIUS <= pr.height / 2.0 + 0.5,
			 "parent did not grow to contain the moved vertex (y)");
}

void TestScene::test_command_sm_has_item()
{
	// a state machine added to the document (as the new-sm command does) gets a
	// scene item, not only on the next reopen (P-15/P-16)
	CyberiadaSMModel m(nullptr);
	CyberiadaSMEditorScene s(&m, nullptr);
	QVERIFY(m.loadDocument("diagrams/geometry.graphml"));
	s.loadScene();
	auto countSM = [&]() {
		int n = 0;
		for (auto i = s.getMap().begin(); i != s.getMap().end(); i++)
			if ((*i)->type() == CyberiadaSMEditorAbstractItem::SMItem) n++;
		return n;
	};
	int before = countSM();
	Cyberiada::StateMachine* sm =
		m.newStateMachine("SM added by command", Cyberiada::Rect(178, 285, 300, 80));
	QVERIFY(sm);
	QVERIFY2(s.getMap().value(sm->get_id()) != nullptr,
			 "the added state machine got no scene item");
	QCOMPARE(countSM(), before + 1);
}

void TestScene::test_frameless_border_persists()
{
	// a border added to a geometry-less document (format none) upgrades it to a
	// format that serialises the geometry, so the border saves and undoes (P-21)
	CyberiadaSMModel m(nullptr);
	Cyberiada::StateMachine* sm = m.newStateMachine("SM", Cyberiada::Rect());  // frameless
	QVERIFY(sm);
	QVERIFY(!sm->has_geometry());
	QCOMPARE(int(m.rootDocument()->get_geometry_format()), int(Cyberiada::geometryFormatNone));

	QVERIFY(m.updateGeometry(m.elementToIndex(sm), Cyberiada::Rect(100, 100, 200, 100)));
	QVERIFY(sm->has_geometry());
	QVERIFY2(m.rootDocument()->get_geometry_format() != Cyberiada::geometryFormatNone,
			 "the document kept format none, so the border would not be saved");
}

void TestScene::test_promoted_composite_region_stable()
{
	// a simple state promoted to composite by gaining a child must place its
	// region below the title just as a reload does, so a child (and the
	// transitions attached to it) keep their scene position across a reload (P-18)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* simple =
		dynamic_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-1"));  // a simple state
	QVERIFY(simple && !simple->has_children());

	Cyberiada::State* child = model->newState(simple, "child", Cyberiada::Action(),
											  Cyberiada::Rect(0, 0, 40, 30));
	QVERIFY(child);
	QGraphicsItem* childItem = scene->getMap().value(child->get_id());
	QVERIFY(childItem);
	QPointF promoted = childItem->scenePos();

	scene->loadScene();   // rebuild from the model, as reopen/redo-all does
	childItem = scene->getMap().value(child->get_id());
	QVERIFY(childItem);
	QPointF reloaded = childItem->scenePos();

	QVERIFY2(QLineF(promoted, reloaded).length() < 0.5,
			 qPrintable(QString("child moved on reload: %1,%2 -> %3,%4")
						.arg(promoted.x()).arg(promoted.y()).arg(reloaded.x()).arg(reloaded.y())));
}

void TestScene::test_paste_state()
{
	// pasting a state produces a sibling with a fresh id and a unique name, in
	// one undo step (#9)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* src = model->idToElement("node-0-1");   // a simple state
	Cyberiada::ElementCollection* parent =
		dynamic_cast<Cyberiada::ElementCollection*>(src->get_parent());
	QVERIFY(src && parent);
	int before = model->undoStack()->count();

	Cyberiada::Element* pasted = model->pasteElement(parent, src);
	QVERIFY(pasted);
	QVERIFY(pasted->get_id() != src->get_id());                 // fresh id
	QVERIFY(pasted->get_name() != src->get_name());             // unique name
	QCOMPARE(pasted->get_parent(), src->get_parent());          // same hierarchy level
	QCOMPARE(model->undoStack()->count(), before + 1);          // one undo step
}

void TestScene::test_paste_transition()
{
	// a pasted transition keeps its source and target but gets a fresh id and
	// slightly shifted points (#9)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Transition* src =
		static_cast<Cyberiada::Transition*>(model->idToElement("edge-2"));  // has stored points
	QVERIFY(src && src->has_geometry_source_point());
	Cyberiada::ElementCollection* parent =
		dynamic_cast<Cyberiada::ElementCollection*>(src->get_parent());
	QVERIFY(parent);
	Cyberiada::ID s = src->source_element_id(), t = src->target_element_id();
	Cyberiada::Point sp = src->get_source_point();

	const Cyberiada::Transition* pasted =
		dynamic_cast<const Cyberiada::Transition*>(model->pasteElement(parent, src));
	QVERIFY(pasted);
	QVERIFY(pasted->get_id() != src->get_id());                 // fresh id
	QCOMPARE(pasted->source_element_id(), s);                   // same source
	QCOMPARE(pasted->target_element_id(), t);                   // same target
	QVERIFY(pasted->has_geometry_source_point());
	QVERIFY(pasted->get_source_point().x != sp.x || pasted->get_source_point().y != sp.y);  // shifted
}

void TestScene::test_sm_not_pasteable()
{
	// a State Machine can never be pasted (#9)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::Element* sm = model->indexToElement(model->firstSMIndex());
	QVERIFY(sm && sm->get_type() == Cyberiada::elementSM);
	Cyberiada::ElementCollection* root =
		dynamic_cast<Cyberiada::ElementCollection*>(sm->get_parent());
	QCOMPARE(model->pasteElement(root, sm), (Cyberiada::Element*)nullptr);
}

void TestScene::test_action_multiline()
{
	// a single-line behaviour follows the keyword inline; a multi-line one drops
	// to its own line under it (EDIT-TEXT-2)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	QModelIndex idx = model->elementToIndex(model->idToElement("node-0-1"));

	auto entryText = [&]() -> QString {
		for (QGraphicsItem* c : state->childItems())
			if (StateAction* a = dynamic_cast<StateAction*>(c))
				if (a->toPlainText().startsWith("entry")) return a->toPlainText();
		return QString();
	};

	// a single-line behaviour is inline after entry/ , however long (it soft-wraps)
	QVERIFY(model->newAction(idx, Cyberiada::actionEntry, QString(), QString(), "f()"));
	QCOMPARE(entryText(), QString("entry/ f()"));
	QVERIFY(model->deleteAction(idx, 0));

	// a multi-line behaviour starts on its own line under entry/
	QVERIFY(model->newAction(idx, Cyberiada::actionEntry, QString(), QString(), "a();\nb();"));
	QCOMPARE(entryText(), QString("entry/\na();\nb();"));
	QVERIFY(model->deleteAction(idx, 0));
}

void TestScene::test_internal_transition()
{
	// an internal transition reads as an edge label: EVENT [guard] / behaviour
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	QModelIndex idx = model->elementToIndex(model->idToElement("node-0-1"));

	auto actionText = [&]() -> QString {
		for (QGraphicsItem* c : state->childItems())
			if (StateAction* a = dynamic_cast<StateAction*>(c))
				if (a->toPlainText().startsWith("TICK")) return a->toPlainText();
		return QString();
	};

	QVERIFY(model->newAction(idx, Cyberiada::actionTransition, "TICK", "x > 0", "count()"));
	QCOMPARE(actionText(), QString("TICK [x > 0] / count()"));

	// the event alone renders without the separator; an empty trigger is refused
	QVERIFY(model->deleteAction(idx, 0));
	QVERIFY(model->newAction(idx, Cyberiada::actionTransition, "TICK", QString(), QString()));
	QCOMPARE(actionText(), QString("TICK"));
	QVERIFY(!model->newAction(idx, Cyberiada::actionTransition, QString(), QString(), "count()"));
}

void TestScene::test_transition_edit()
{
	// an internal transition is edited inline as the whole "EVENT [guard] / behaviour"
	// label (no protected keyword); the commit re-parses it back into the model
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	QModelIndex idx = model->elementToIndex(model->idToElement("node-0-1"));
	QVERIFY(model->newAction(idx, Cyberiada::actionTransition, "TICK", "x > 0", "count()"));

	auto firstAction = [&]() -> StateAction* {
		for (QGraphicsItem* c : state->childItems())
			if (StateAction* a = dynamic_cast<StateAction*>(c)) return a;
		return nullptr;
	};
	const Cyberiada::State* st =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-1"));

	StateAction* action = firstAction();
	QVERIFY(action && action->isTransition());
	QCOMPARE(action->toPlainText(), QString("TICK [x > 0] / count()"));

	// retype the whole label and commit on the focus out
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	action->setTextInteractionFlags(Qt::TextEditorInteraction);
	action->setFocus();
	action->setPlainText("RESET [y < 5] / clear()");
	action->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QCOMPARE(int(st->get_actions().size()), 1);
	QCOMPARE(QString(st->get_actions()[0].get_trigger().c_str()), QString("RESET"));
	QCOMPARE(QString(st->get_actions()[0].get_guard().c_str()), QString("y < 5"));
	QCOMPARE(QString(st->get_actions()[0].get_behavior().c_str()), QString("clear()"));

	// a behaviour split across two lines is kept whole, not dropped (the
	// EVENT [guard] / behaviour parse spans newlines)
	action = firstAction();
	QVERIFY(action);
	action->setTextInteractionFlags(Qt::TextEditorInteraction);
	action->setFocus();
	action->setPlainText("RESET [y < 5] / clear();\nreset()");
	action->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QCOMPARE(int(st->get_actions().size()), 1);
	QCOMPARE(QString(st->get_actions()[0].get_behavior().c_str()), QString("clear();\nreset()"));

	// clearing the event leaves no valid internal transition: it is dropped
	action = firstAction();
	QVERIFY(action);
	action->setTextInteractionFlags(Qt::TextEditorInteraction);
	action->setFocus();
	action->setPlainText("");
	action->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QCOMPARE(int(st->get_actions().size()), 0);
}

// the QFont weight of the character at index pos (the format left of pos+1)
static int weightAt(EditableTextItem* item, int pos)
{
	QTextCursor c(item->document());
	c.setPosition(pos + 1);
	return c.charFormat().fontWeight();
}

void TestScene::test_action_bold()
{
	// the entry/exit keyword is bold; an internal transition event name is bold
	// only when a guard or behaviour follows it; the preferences switch each off
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	QModelIndex idx = model->elementToIndex(model->idToElement("node-0-1"));
	SettingsManager& sm = SettingsManager::instance();

	auto action = [&](const QString& start) -> StateAction* {
		for (QGraphicsItem* c : state->childItems())
			if (StateAction* a = dynamic_cast<StateAction*>(c))
				if (a->toPlainText().startsWith(start)) return a;
		return nullptr;
	};

	// the entry keyword is bold, the behaviour tail is normal
	QVERIFY(model->newAction(idx, Cyberiada::actionEntry, QString(), QString(), "f()"));
	StateAction* entry = action("entry");
	QVERIFY(entry);
	QCOMPARE(weightAt(entry, 0), int(QFont::Bold));
	QVERIFY(weightAt(entry, entry->protectedLength()) != int(QFont::Bold));
	// the preference switches it off live, then back on
	sm.setBoldActionPrefix(false);
	QVERIFY(weightAt(entry, 0) != int(QFont::Bold));
	sm.setBoldActionPrefix(true);
	QCOMPARE(weightAt(entry, 0), int(QFont::Bold));
	QVERIFY(model->deleteAction(idx, 0));

	// an internal transition event name is bold when a guard/behaviour follows it
	QVERIFY(model->newAction(idx, Cyberiada::actionTransition, "TICK", "x > 0", "count()"));
	StateAction* itr = action("TICK");
	QVERIFY(itr);
	QCOMPARE(weightAt(itr, 0), int(QFont::Bold));       // the T of TICK
	QVERIFY(weightAt(itr, 5) != int(QFont::Bold));      // the guard bracket
	sm.setBoldEventName(false);
	QVERIFY(weightAt(itr, 0) != int(QFont::Bold));
	sm.setBoldEventName(true);
	QVERIFY(model->deleteAction(idx, 0));

	// a lonely event name (no guard, no behaviour) stays normal even when bold is on
	QVERIFY(model->newAction(idx, Cyberiada::actionTransition, "TICK", QString(), QString()));
	StateAction* lone = action("TICK");
	QVERIFY(lone);
	QVERIFY(weightAt(lone, 0) != int(QFont::Bold));
	QVERIFY(model->deleteAction(idx, 0));
}

void TestScene::test_transition_event_bold()
{
	// an edge transition event name is bold when a guard/behaviour follows it
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	QModelIndex idx = model->elementToIndex(model->idToElement("t0"));
	SettingsManager& sm = SettingsManager::instance();

	auto label = [&]() -> TransitionAction* {
		for (QGraphicsItem* c : tr->childItems())
			if (TransitionAction* a = dynamic_cast<TransitionAction*>(c)) return a;
		return nullptr;
	};

	// t0 is a lonely event "GO" (no behaviour): the event name stays normal
	TransitionAction* a = label();
	QVERIFY(a);
	QCOMPARE(a->toPlainText(), QString("GO"));
	QVERIFY(weightAt(a, 0) != int(QFont::Bold));

	// give it a behaviour: the event name becomes bold, and the preference switches it
	QVERIFY(model->updateAction(idx, 0, "GO", QString(), "go()"));
	a = label();
	QVERIFY(a && a->getTrigger() == QString("GO"));
	QCOMPARE(weightAt(a, 0), int(QFont::Bold));
	sm.setBoldTransitionEventName(false);
	QVERIFY(weightAt(a, 0) != int(QFont::Bold));
	sm.setBoldTransitionEventName(true);
	QCOMPARE(weightAt(a, 0), int(QFont::Bold));
}

void TestScene::test_comment_snap()
{
	// a comment lands on the grid on release when snap is on - it uses the base
	// move path, which the states/points bypass with their own snapping
	SettingsManager& sm = SettingsManager::instance();
	sm.setGridSpacing(25);
	sm.setSnapMode(true);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	Cyberiada::ElementCollection* smc =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(smc);
	Cyberiada::Comment* c = model->newComment(smc, "note", Cyberiada::Rect(707, 603, 120, 60));
	QVERIFY(c);
	CyberiadaSMEditorAbstractItem* item =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(c->get_id()));
	QVERIFY(item);
	scene->clearSelection();

	// drag the comment by its top border to an off-grid spot; release snaps it
	QRectF box = item->sceneBoundingRect();
	QPointF at(box.center().x(), box.top() + 3);
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(11, -9), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(11, -9), Qt::NoButton);

	// the top-left corner lands on grid multiples of 25
	QPointF corner = item->sceneBoundingRect().topLeft();
	QVERIFY(qAbs(std::fmod(corner.x(), 25.0)) < 0.01);
	QVERIFY(qAbs(std::fmod(corner.y(), 25.0)) < 0.01);

	sm.setSnapMode(false);
}

void TestScene::test_choice_center_snap()
{
	// a symmetric choice snaps by its centre, not its bounding-box corner, so the
	// diamond tip alignment stays on the grid
	SettingsManager& sm = SettingsManager::instance();
	sm.setGridSpacing(25);
	sm.setSnapMode(true);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);

	Cyberiada::ElementCollection* smc =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(smc);
	// a symmetric 40x40 diamond centred off-grid
	Cyberiada::ChoicePseudostate* ch = model->newChoice(smc, Cyberiada::Rect(706, 604, 40, 40));
	QVERIFY(ch);
	CyberiadaSMEditorAbstractItem* item =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(ch->get_id()));
	QVERIFY(item);
	scene->clearSelection();

	// drag it by its centre to another off-grid spot; release snaps the centre
	QPointF at = item->sceneBoundingRect().center();
	mouse(QEvent::GraphicsSceneMousePress, at, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, at + QPointF(13, -8), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, at + QPointF(13, -8), Qt::NoButton);

	QPointF centre = item->sceneBoundingRect().center();
	QVERIFY(qAbs(std::fmod(centre.x(), 25.0)) < 0.01);
	QVERIFY(qAbs(std::fmod(centre.y(), 25.0)) < 0.01);

	sm.setSnapMode(false);
}

void TestScene::test_guard_bold_not_spread()
{
	// inserting a guard right after the bold event name must not leave the guard
	// (or the behaviour) bold once the edit is committed - only the event is bold
	QVERIFY(model->loadDocument("diagrams/polyline.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	QModelIndex idx = model->elementToIndex(model->idToElement("t0"));
	QVERIFY(model->updateAction(idx, 0, "EVENT", "", "act()"));
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	TransitionAction* a = nullptr;
	for (QGraphicsItem* c : tr->childItems())
		if (TransitionAction* x = dynamic_cast<TransitionAction*>(c)) a = x;
	QVERIFY(a);

	QGraphicsView view(scene); view.resize(900, 700); view.show();
	QApplication::processEvents();
	tr->setSelected(true);
	QApplication::processEvents();

	a->startEditing();
	QApplication::processEvents();
	// insert " [g]" just after "EVENT" - it inherits the bold format while editing
	QTextCursor tc(a->document());
	tc.setPosition(5);
	a->setTextCursor(tc);
	QTest::keyClicks(view.viewport(), " [g]");
	QApplication::processEvents();
	a->clearFocus();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QApplication::processEvents();
	view.hide();

	QCOMPARE(a->toPlainText(), QString("EVENT [g] / act()"));
	// "EVENT" (0..4) bold, the guard and the behaviour (5..end) normal
	for (int i = 0; i < a->toPlainText().length(); i++) {
		int w = weightAt(a, i);
		if (i < 5) QCOMPARE(w, int(QFont::Bold));
		else       QVERIFY(w != int(QFont::Bold));
	}
}

void TestScene::test_connection_point_clamp()
{
	// an entry point stays within its state-machine border, never above it
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	QVERIFY(model->updateGeometry(model->firstSMIndex(), Cyberiada::Rect(0, 0, 600, 400)));
	Cyberiada::ElementCollection* smc =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(smc);
	CyberiadaSMEditorAbstractItem* smItem =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(smc->get_id()));
	QVERIFY(smItem);

	Cyberiada::ConnectionPoint* ep = model->newEntryPoint(smc, Cyberiada::Point(0, -100));
	QVERIFY(ep);
	CyberiadaSMEditorAbstractItem* item =
		dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(ep->get_id()));
	QVERIFY(item);
	scene->clearSelection();

	// drag the point far above the SM border: it is clamped onto/inside it
	QRectF border = smItem->sceneBoundingRect();
	QPointF start = item->scenePos();
	mouse(QEvent::GraphicsSceneMousePress, start, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(start.x(), border.top() - 500), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(start.x(), border.top() - 500), Qt::NoButton);

	QPointF sp = item->scenePos();
	QVERIFY(sp.y() >= border.top() - 0.5);
	QVERIFY(sp.y() <= border.bottom() + 0.5);
	QVERIFY(sp.x() >= border.left() - 0.5 && sp.x() <= border.right() + 0.5);
}

void TestScene::test_scene_rect_tracks_content()
{
	// an element placed far from the origin stays inside the scene rect, so the
	// view can scroll to and zoom onto it (the fit/zoom target must be reachable)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* smc =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(smc);

	// far outside the current scene rect and its pan margin
	Cyberiada::State* far = model->newState(smc, "Far", Cyberiada::Action(),
											Cyberiada::Rect(9000, 9000, 100, 60));
	QVERIFY(far);
	QGraphicsItem* item = scene->getMap().value(far->get_id());
	QVERIFY(item);
	// the insert re-synced the scene rect around the content
	QVERIFY(scene->sceneRect().contains(item->sceneBoundingRect()));
	QVERIFY(scene->sceneRect().contains(scene->visibleItemsBoundingRect()));
}

void TestScene::test_history()
{
	// a history pseudostate is a point vertex; creating one inside a simple state
	// promotes that state to a composite state (it gains a child)
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::State* st = model->newState(sm, "History host", Cyberiada::Action(),
										   Cyberiada::Rect(1200, 0, 200, 150));
	QVERIFY(st);
	QCOMPARE(st->get_type(), Cyberiada::elementSimpleState);

	Cyberiada::Element* sh = model->newShallowHistory(st, Cyberiada::Point(0, 0));
	QVERIFY(sh);
	QCOMPARE(sh->get_type(), Cyberiada::elementShallowHistory);
	// the host is now composite
	QCOMPARE(st->get_type(), Cyberiada::elementCompositeState);

	Cyberiada::Element* dh = model->newDeepHistory(st, Cyberiada::Point(40, 0));
	QVERIFY(dh);
	QCOMPARE(dh->get_type(), Cyberiada::elementDeepHistory);

	// both are drawn by the shared point-vertex item
	QVERIFY(dynamic_cast<CyberiadaSMEditorVertexItem*>(scene->getMap().value(sh->get_id())));
	QVERIFY(dynamic_cast<CyberiadaSMEditorVertexItem*>(scene->getMap().value(dh->get_id())));
}

void TestScene::test_submachine()
{
	// a submachine state references another machine and holds entry/exit points
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::SubmachineState* sub = model->newSubmachineState(sm, "OtherSM",
															   Cyberiada::Rect(1500, 0, 200, 120));
	QVERIFY(sub);
	QCOMPARE(sub->get_type(), Cyberiada::elementSubmachineState);
	QVERIFY(sub->is_submachine_state());
	QCOMPARE(QString::fromStdString(sub->get_submachine_reference()), QString("OtherSM"));

	Cyberiada::Element* en = model->newEntryPoint(sub, Cyberiada::Point(0, 0));
	Cyberiada::Element* ex = model->newExitPoint(sub, Cyberiada::Point(200, 0));
	QVERIFY(en && ex);
	QCOMPARE(en->get_type(), Cyberiada::elementEntryPoint);
	QCOMPARE(ex->get_type(), Cyberiada::elementExitPoint);
	// the submachine keeps its type after gaining children
	QCOMPARE(sub->get_type(), Cyberiada::elementSubmachineState);

	// the box is a state item; the points are point-vertex items
	QVERIFY(dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value(sub->get_id())));
	QVERIFY(dynamic_cast<CyberiadaSMEditorVertexItem*>(scene->getMap().value(en->get_id())));
	QVERIFY(dynamic_cast<CyberiadaSMEditorVertexItem*>(scene->getMap().value(ex->get_id())));

	// the reference is editable through the model
	QVERIFY(model->updateSubmachineReference(model->elementToIndex(sub), "Changed"));
	QCOMPARE(QString::fromStdString(sub->get_submachine_reference()), QString("Changed"));
}

void TestScene::test_point_keeps_border()
{
	// an entry/exit point may sit on its parent border (EDIT-NODE-14): creating
	// or dragging one there neither grows the submachine state nor the machine
	CyberiadaSMModel m(nullptr);
	CyberiadaSMEditorScene s(&m, nullptr);
	CyberiadaSMModel* model = &m;
	CyberiadaSMEditorScene* scene = &s;
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	scene->addSMItem(Cyberiada::elementSM);           // a fresh empty bordered machine
	Cyberiada::StateMachine* sm = model->rootDocument()->get_state_machines().back();
	QVERIFY(sm && sm->has_geometry());
	Cyberiada::SubmachineState* sub = model->newSubmachineState(sm, "OtherSM",
															   Cyberiada::Rect(0, 0, 200, 120));
	QVERIFY(sub);
	Cyberiada::Rect subRect = sub->get_geometry_rect();
	Cyberiada::Rect smRect = sm->get_geometry_rect();

	// the connectors on the left and the right border of the submachine
	Cyberiada::Element* en = model->newEntryPoint(sub, Cyberiada::Point(-subRect.width / 2, 0));
	Cyberiada::Element* ex = model->newExitPoint(sub, Cyberiada::Point(subRect.width / 2, 0));
	QVERIFY(en && ex);
	QCOMPARE(sub->get_geometry_rect().width, subRect.width);
	QCOMPARE(sub->get_geometry_rect().height, subRect.height);
	QCOMPARE(sm->get_geometry_rect().width, smRect.width);
	QCOMPARE(sm->get_geometry_rect().height, smRect.height);

	// a standalone point on the machine border
	Cyberiada::Element* top = model->newEntryPoint(sm, Cyberiada::Point(0, -smRect.height / 2));
	QVERIFY(top);
	QCOMPARE(sm->get_geometry_rect().width, smRect.width);
	QCOMPARE(sm->get_geometry_rect().height, smRect.height);

	// drag the exit connector out past the submachine's bottom edge
	QGraphicsItem* exItem = scene->getMap().value(ex->get_id());
	QVERIFY(exItem);
	scene->setCurrentTool(ToolType::Select);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->clearSelection();
	exItem->setSelected(true);
	QPointF start = exItem->sceneBoundingRect().center();
	QPointF far = start + QPointF(0, subRect.height);
	sceneMouse(scene, QEvent::GraphicsSceneMousePress, start, Qt::LeftButton);
	sceneMouse(scene, QEvent::GraphicsSceneMouseMove, far, Qt::LeftButton);
	sceneMouse(scene, QEvent::GraphicsSceneMouseRelease, far, Qt::NoButton);
	QCOMPARE(sub->get_geometry_rect().width, subRect.width);
	QCOMPARE(sub->get_geometry_rect().height, subRect.height);
	QCOMPARE(sm->get_geometry_rect().width, smRect.width);
	QCOMPARE(sm->get_geometry_rect().height, smRect.height);
	// the resize floor ignores the points as well
	CyberiadaSMEditorStateItem* subItem =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value(sub->get_id()));
	QVERIFY(subItem);
	QVERIFY(subItem->minimumHeight() < subRect.height);
}

void TestScene::test_new_sm_single_item()
{
	// creating a state machine must build exactly one SM graphics item; a stale
	// second item (counted over all scene items, not the id map) would keep the
	// old title after a rename
	int before = countItems(CyberiadaSMEditorAbstractItem::SMItem);
	scene->addSMItem(Cyberiada::elementSM);
	QCOMPARE(countItems(CyberiadaSMEditorAbstractItem::SMItem), before + 1);
}

void TestScene::test_ctrl_axis_move()
{
	// Ctrl locks a body move to the dominant axis (strict horizontal/vertical)
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->setCurrentTool(ToolType::Select);
	CyberiadaSMEditorStateItem* state =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value("node-0-1"));
	QVERIFY(state);
	const Cyberiada::State* element =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-1"));
	Cyberiada::Rect before = element->get_geometry_rect();
	QPointF centre = state->sceneBoundingRect().bottomRight() - QPointF(20, 20);

	scene->clearSelection();
	mouse(QEvent::GraphicsSceneMousePress, centre, Qt::LeftButton);
	// x delta dominates and Ctrl is held -> only x moves, y is locked
	mouse(QEvent::GraphicsSceneMouseMove, centre + QPointF(40, 15), Qt::LeftButton, Qt::ControlModifier);
	mouse(QEvent::GraphicsSceneMouseRelease, centre + QPointF(40, 15), Qt::NoButton, Qt::ControlModifier);
	QCOMPARE(element->get_geometry_rect().x, before.x + 40);
	QCOMPARE(element->get_geometry_rect().y, before.y);

	// restore
	QPointF c2 = state->sceneBoundingRect().bottomRight() - QPointF(20, 20);
	mouse(QEvent::GraphicsSceneMousePress, c2, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, c2 + QPointF(-40, 0), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, c2 + QPointF(-40, 0), Qt::NoButton);
	QCOMPARE(element->get_geometry_rect().x, before.x);
}

void TestScene::test_promote_title()
{
	// adding a child promotes a simple state to composite; its title must move
	// from the centre to the top header
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::State* st = model->newState(sm, "PromoteMe", Cyberiada::Action(),
										   Cyberiada::Rect(1900, 0, 200, 150));
	QVERIFY(st && st->get_type() == Cyberiada::elementSimpleState);
	CyberiadaSMEditorStateItem* item =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value(st->get_id()));
	QVERIFY(item);
	StateTitle* title = stateTitle(item);
	QVERIFY(title);
	double centeredY = title->pos().y();

	model->newInitial(st, Cyberiada::Point(0, 0));            // gains a child
	QCOMPARE(st->get_type(), Cyberiada::elementCompositeState);
	StateTitle* after = stateTitle(item);                    // the same item, re-laid-out
	QVERIFY(after);
	QVERIFY(after->pos().y() < centeredY - 1.0);             // moved up to the header
}

void TestScene::test_empty_action_deletes()
{
	// clearing an action's text removes the action instead of leaving a ghost
	Cyberiada::ElementCollection* sm =
		dynamic_cast<Cyberiada::ElementCollection*>(model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::State* fresh = model->newState(sm, "EmptyActionHost", Cyberiada::Action(),
											  Cyberiada::Rect(2200, 0, 160, 110));
	QVERIFY(fresh);
	QModelIndex index = model->elementToIndex(fresh);
	QVERIFY(model->newAction(index, Cyberiada::actionEntry, QString(), QString(), "gone()"));
	QCOMPARE(int(fresh->get_actions().size()), 1);

	CyberiadaSMEditorStateItem* item =
		dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value(fresh->get_id()));
	QVERIFY(item);
	StateAction* action = nullptr;
	for (QGraphicsItem* child : item->childItems())
		if ((action = dynamic_cast<StateAction*>(child))) break;
	QVERIFY(action);

	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	action->setTextInteractionFlags(Qt::TextEditorInteraction);
	action->setFocus();
	action->setPlainText("");            // clear the behaviour
	action->clearFocus();                // commit -> empty -> delete
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	QCOMPARE(int(fresh->get_actions().size()), 0);
}

// a CGML_COMPONENT formal comment is hidden on the scene unless the preference
// asks, while it stays in the model; the meta node is never drawn (EDIT-META-6)
void TestScene::test_component_comment_hidden()
{
	SettingsManager& sm = SettingsManager::instance();
	bool saved = sm.getShowComponentComments();
	sm.overrideShowComponentComments(false);

	QVERIFY(model->loadDocument("diagrams/components.graphml"));
	scene->loadScene();
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();

	// hidden by default: the component comment and the meta node have no item,
	// the plain comment and the state are drawn
	QVERIFY(!map.contains("nComp"));
	QVERIFY(!map.contains("nMeta"));
	QVERIFY(map.contains("nComment"));
	QVERIFY(map.contains("n0"));
	// the component comment is still in the document (the tree and the properties)
	QVERIFY(model->rootDocument()->find_element_by_id("nComp") != NULL);

	// turning the preference on adds the item without touching the rest
	sm.setShowComponentComments(true);
	QVERIFY(map.contains("nComp"));
	QVERIFY(map.contains("nComment"));
	// turning it off removes it again
	sm.setShowComponentComments(false);
	QVERIFY(!map.contains("nComp"));
	QVERIFY(map.contains("nComment"));

	sm.setShowComponentComments(saved);
}

// the smallest element under the cursor is selected: a leaf over a composite, and
// a smaller composite over a larger one (area-based stacking, EDIT-TOOL-12)
void TestScene::test_select_over_composite()
{
	QVERIFY(model->loadDocument("diagrams/overlap.graphml"));
	scene->loadScene();
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	QGraphicsItem* comment = map.value("nNote");
	QGraphicsItem* composite = map.value("nComp");
	QGraphicsItem* small = map.value("nSmall");
	QVERIFY(comment && composite && small);

	// the smaller comment stacks above the composite it overlaps
	QVERIFY(comment->zValue() > composite->zValue());
	QRectF overlap = comment->sceneBoundingRect() & composite->sceneBoundingRect();
	QVERIFY(!overlap.isEmpty());

	// clicking the overlap selects the comment, not the composite beneath it
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	QPointF p = overlap.center();
	sceneMouse(scene, QEvent::GraphicsSceneMousePress, p, Qt::LeftButton);
	sceneMouse(scene, QEvent::GraphicsSceneMouseRelease, p, Qt::NoButton);
	QVERIFY(comment->isSelected());
	QVERIFY(!composite->isSelected());

	// the composite-over-composite case: a smaller state machine-level composite
	// stacks above a larger one (same-level siblings, so the Z values compare)
	QVERIFY(small->zValue() > composite->zValue());
}

void TestScene::test_resize_holds_children()
{
	// resizing a container holds the absolute place of every child - a state, a
	// rect choice and a comment alike; only the dragged edge extends (EDIT-NODE-5).
	// Before the fix the choice and comment drifted by the centre delta.
	QVERIFY(model->loadDocument("diagrams/resize-hold.graphml"));
	scene->loadScene();
	const QMap<Cyberiada::ID, QGraphicsItem*>& map = scene->getMap();
	QGraphicsItem* outer = map.value("nOuter");
	QGraphicsItem* state = map.value("nState");
	QGraphicsItem* choice = map.value("nChoice");
	QGraphicsItem* note = map.value("nNote");
	QVERIFY(outer && state && choice && note);

	scene->setCurrentTool(ToolType::Select);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	outer->setSelected(true);

	QPointF stateC = state->sceneBoundingRect().center();
	QPointF choiceC = choice->sceneBoundingRect().center();
	QPointF noteC = note->sceneBoundingRect().center();
	QRectF before = outer->sceneBoundingRect();

	// grab the composite's bottom border (just inside, within the 7px zone) and
	// drag it down, growing the container downward
	QPointF grab(before.center().x(), before.bottom() - 3.0);
	QPointF end(before.center().x(), before.bottom() + 80.0);
	mouse(QEvent::GraphicsSceneMousePress, grab, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, grab, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, end, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, end, Qt::NoButton);

	QRectF after = outer->sceneBoundingRect();
	// the container grew downward: taller, top edge unchanged (directional resize)
	QVERIFY2(after.height() > before.height() + 10.0, "the container did not grow");
	QVERIFY2(qAbs(after.top() - before.top()) < 1.0, "the top edge moved");

	// every child stayed put in absolute scene coordinates
	QVERIFY2(QLineF(state->sceneBoundingRect().center(), stateC).length() < 1.5, "the state moved");
	QVERIFY2(QLineF(choice->sceneBoundingRect().center(), choiceC).length() < 1.5, "the choice moved");
	QVERIFY2(QLineF(note->sceneBoundingRect().center(), noteC).length() < 1.5, "the comment moved");
}

void TestScene::test_clear_border_holds_content()
{
	// clearing a state machine's border re-anchors the now frameless machine to the
	// origin and keeps its content's absolute position (EDIT-STRUCT-5), so the live
	// scene matches a reload. Before the fix the live SM item kept the old border
	// centre while a reload placed it at (0,0).
	QVERIFY(model->loadDocument("diagrams/two-sm-bordered.graphml"));
	scene->loadScene();
	QGraphicsItem* sm = scene->getMap().value("M");
	QGraphicsItem* child = scene->getMap().value("mS");
	QVERIFY(sm && child);
	QPointF childBefore = child->sceneBoundingRect().center();

	Cyberiada::Element* m = model->idToElement("M");
	QVERIFY(m && m->has_geometry());
	QVERIFY(model->clearStateMachineBorder(model->elementToIndex(m)));

	// the machine is frameless and its item sits at the origin
	QVERIFY(!m->has_geometry());
	QVERIFY2(QLineF(sm->pos(), QPointF(0, 0)).length() < 0.5, "the frameless machine is not at the origin");
	// the content held its absolute place (children re-based back to global)
	QVERIFY2(QLineF(child->sceneBoundingRect().center(), childBefore).length() < 1.5, "the content moved");
}

// the snap mode and the grid spacing for one test, restored afterwards even when
// an assertion returns early; a runtime override, never persisted
class SnapScope {
public:
	explicit SnapScope(int spacing, bool on = true):
		snap(SettingsManager::instance().getSnapMode()),
		grid(int(SettingsManager::instance().getGridSpacing()))
	{
		SettingsManager::instance().overrideGridSpacing(spacing);
		SettingsManager::instance().overrideSnapMode(on);
	}
	~SnapScope()
	{
		SettingsManager::instance().overrideSnapMode(snap);
		SettingsManager::instance().overrideGridSpacing(grid);
	}
private:
	bool snap;
	int grid;
};

// a coordinate on a grid line of the spacing
static bool onGridLine(qreal v, qreal spacing)
{
	qreal r = std::fmod(std::fabs(v), spacing);
	return r < 0.01 || spacing - r < 0.01;
}

static bool samePoint(const QPointF& a, const QPointF& b)
{
	return QLineF(a, b).length() < 0.01;
}

// the scene points of a transition: the source end, the polyline, the target end
static QList<QPointF> route(CyberiadaSMEditorTransitionItem* tr, const Cyberiada::Transition* t)
{
	QList<QPointF> points;
	points << tr->sourcePoint() + tr->sourceCenter();
	if (t->has_polyline()) {
		for (const Cyberiada::Point& p : t->get_geometry_polyline())
			points << QPointF(p.x, p.y) + tr->sourceCenter();
	}
	points << tr->targetPoint() + tr->targetCenter();
	return points;
}

// the polyline diagram in scene coordinates: n0 (0; 100)-(200; 200), n1 (400;
// 100)-(600; 200) and t0 (100; 200) -> (100; 300) -> (500; 300) -> (500; 200),
// its dots 0 (source) to 3 (target)
CyberiadaSMEditorTransitionItem* TestScene::loadPolyline()
{
	if (!model->loadDocument("diagrams/polyline.graphml")) return nullptr;
	scene->loadScene();
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	scene->setCurrentTool(ToolType::Select);
	return dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
}

// drag a dot of the selected transition through the points, the modifiers held
void TestScene::dragDot(CyberiadaSMEditorTransitionItem* tr, int index, const QList<QPointF>& path,
						Qt::KeyboardModifiers mods)
{
	scene->clearSelection();
	tr->setSelected(true);
	DotSignal* dot = tr->getDot(index);
	QVERIFY(dot);
	dot->setVisible(true);
	QPointF on = dot->scenePos();
	QVERIFY(scene->itemAt(on, QTransform()) == dot);
	mouse(QEvent::GraphicsSceneMousePress, on, Qt::LeftButton, mods);
	for (const QPointF& p : path) mouse(QEvent::GraphicsSceneMouseMove, p, Qt::LeftButton, mods);
	mouse(QEvent::GraphicsSceneMouseRelease, path.last(), Qt::NoButton, mods);
}

void TestScene::test_snap_border_rule()
{
	// EDIT-EDGE-15: a border point on a straight edge slides along it to the
	// nearest grid line within the edge; a rounded corner, an edge with no grid
	// line, a pseudostate, a choice and a Ctrl-locked coordinate keep the point
	typedef CyberiadaSMEditorTransitionItem Tr;
	Tr* tr = loadPolyline();
	QVERIFY(tr);
	CyberiadaSMEditorAbstractItem* n0 = dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value("n0"));
	CyberiadaSMEditorAbstractItem* n1 = dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value("n1"));
	QVERIFY(n0 && n1);
	QPointF bottom(533.3, 200);   // on the bottom of n1, its straight part 410-590
	{
		SnapScope snap(20);
		QVERIFY(samePoint(tr->snapAlongBorder(n1, bottom, Qt::NoModifier, Tr::LockNone), QPointF(540, 200)));
		QVERIFY(samePoint(tr->snapAlongBorder(n0, QPointF(200, 171.4), Qt::NoModifier, Tr::LockNone),
						  QPointF(200, 180)));
		// the straight right edge of n0 ends at y 190, the corner arc follows
		QPointF corner(199.96, 190.96);
		QCOMPARE(tr->snapAlongBorder(n0, corner, Qt::NoModifier, Tr::LockNone), corner);
		// the Ctrl-locked x keeps the neighbour's, a locked y lets x slide
		QCOMPARE(tr->snapAlongBorder(n1, bottom, Qt::NoModifier, Tr::LockX), bottom);
		QVERIFY(samePoint(tr->snapAlongBorder(n1, bottom, Qt::NoModifier, Tr::LockY), QPointF(540, 200)));
		QCOMPARE(tr->snapAlongBorder(n1, bottom, Qt::AltModifier, Tr::LockNone), bottom);

		// a narrow state: its straight bottom (702-712) holds no grid line
		Cyberiada::StateMachine* sm = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("G0"));
		QVERIFY(sm);
		Cyberiada::State* narrow = model->newState(sm, std::string("N"), Cyberiada::Action(),
												   Cyberiada::Rect(707, 150, 30, 100));
		QVERIFY(narrow);
		CyberiadaSMEditorAbstractItem* nItem =
			dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(narrow->get_id()));
		QVERIFY(nItem);
		QCOMPARE(nItem->sceneBoundingRect(), QRectF(692, 100, 30, 100));
		QCOMPARE(tr->snapAlongBorder(nItem, QPointF(705, 200), Qt::NoModifier, Tr::LockNone), QPointF(705, 200));

		// a pseudostate and a choice keep their attachment (EDIT-EDGE-2/4)
		Cyberiada::InitialPseudostate* init = model->newInitial(sm, Cyberiada::Point(300, 500));
		Cyberiada::ChoicePseudostate* choice = model->newChoice(sm, Cyberiada::Rect(300, 600, 40, 40));
		QVERIFY(init && choice);
		CyberiadaSMEditorAbstractItem* iItem =
			dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(init->get_id()));
		CyberiadaSMEditorAbstractItem* cItem =
			dynamic_cast<CyberiadaSMEditorAbstractItem*>(scene->getMap().value(choice->get_id()));
		QVERIFY(iItem && cItem);
		QPointF onCircle = iItem->sceneBoundingRect().center() + QPointF(0, VERTEX_POINT_RADIUS);
		QCOMPARE(tr->snapAlongBorder(iItem, onCircle, Qt::NoModifier, Tr::LockNone), onCircle);
		QPointF tip(cItem->sceneBoundingRect().center().x(), cItem->sceneBoundingRect().top());
		QCOMPARE(tr->snapAlongBorder(cItem, tip, Qt::NoModifier, Tr::LockNone), tip);
	}
	{
		// the nearest grid line past the straight part is clamped into it: on
		// spacing 30 the bottom of n1 holds 420..570, 588 rounds to 600
		SnapScope snap(30);
		QVERIFY(samePoint(tr->snapAlongBorder(n1, QPointF(588, 200), Qt::NoModifier, Tr::LockNone),
						  QPointF(570, 200)));
	}
	SnapScope off(20, false);
	QCOMPARE(tr->snapAlongBorder(n1, bottom, Qt::NoModifier, Tr::LockNone), bottom);
}

void TestScene::test_snap_endpoint_drag()
{
	// EDIT-EDGE-15: a dragged endpoint stays on the straight edge it projects to,
	// its coordinate along the edge on the grid
	SnapScope snap(20);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	// the cursor snaps to (540; 180), which projects toward (500; 300) onto the
	// bottom of n1 at x 533.3
	dragDot(tr, 3, {QPointF(533, 186)});
	if (QTest::currentTestFailed()) return;
	QVERIFY(samePoint(tr->targetPoint() + tr->targetCenter(), QPointF(540, 200)));
	// the cursor snaps to (240; 120), which projects toward (100; 300) onto the
	// right of n0 at y 171.4
	dragDot(tr, 0, {QPointF(236, 123)});
	if (QTest::currentTestFailed()) return;
	QVERIFY(samePoint(tr->sourcePoint() + tr->sourceCenter(), QPointF(200, 180)));
}

void TestScene::test_snap_endpoint_corner()
{
	// an endpoint projected onto a rounded corner keeps the plain projection:
	// the cursor snapped to (210; 180) on spacing 30 lands where that cursor
	// lands with snap off, on the bottom-right arc of n0
	QPointF plain;
	{
		SnapScope off(30, false);
		CyberiadaSMEditorTransitionItem* tr = loadPolyline();
		QVERIFY(tr);
		dragDot(tr, 0, {QPointF(210, 180)});
		if (QTest::currentTestFailed()) return;
		plain = tr->sourcePoint() + tr->sourceCenter();
	}
	QVERIFY2(plain.x() > 190 && plain.y() > 190, "the projection missed the corner arc");
	SnapScope snap(30);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	dragDot(tr, 0, {QPointF(213, 176)});
	if (QTest::currentTestFailed()) return;
	QVERIFY(samePoint(tr->sourcePoint() + tr->sourceCenter(), plain));
}

void TestScene::test_snap_endpoint_exempt()
{
	// a pseudostate endpoint stays on the circle border with snap on (EDIT-EDGE-2)
	SnapScope snap(20);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* fromItem = scene->getMap().value("node-0-0-2");
	QGraphicsItem* initItem = scene->getMap().value("node-0-0-0");
	QVERIFY(fromItem && initItem);
	scene->setCurrentTool(ToolType::Transition);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	QPointF to = initItem->sceneBoundingRect().center() + QPointF(3, 4);
	mouse(QEvent::GraphicsSceneMousePress, fromItem->sceneBoundingRect().center(), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);

	const Cyberiada::Transition* t = findTransition(model, "node-0-0-2", "node-0-0-0");
	QVERIFY(t);
	CyberiadaSMEditorTransitionItem* item =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(t->get_id()));
	QVERIFY(item);
	QPointF tp = item->targetPoint();
	QVERIFY(qAbs(std::hypot(tp.x(), tp.y()) - VERTEX_POINT_RADIUS) < 0.5);
}

void TestScene::test_snap_endpoint_ctrl()
{
	// Ctrl wins on the coordinate it locks (EDIT-TOOL-10): an off-grid neighbour
	// keeps the target segment vertical, the bottom edge does not slide it
	SnapScope snap(20);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	// Alt leaves the neighbour of the target off the grid
	dragDot(tr, 2, {QPointF(507, 300)}, Qt::AltModifier);
	if (QTest::currentTestFailed()) return;
	QVERIFY(samePoint(route(tr, t).at(2), QPointF(507, 300)));
	dragDot(tr, 3, {QPointF(533, 186)}, Qt::ControlModifier);
	if (QTest::currentTestFailed()) return;
	QVERIFY(samePoint(tr->targetPoint() + tr->targetCenter(), QPointF(507, 200)));
}

void TestScene::test_snap_endpoint_release()
{
	// a transition drawn by one drag binds its target on the release; the bound
	// endpoint snaps along the straight edge like a dragged one
	SnapScope snap(20);
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QGraphicsItem* fromItem = scene->getMap().value("node-0-1");
	QGraphicsItem* toItem = scene->getMap().value("node-0-0-2");
	QVERIFY(fromItem && toItem);
	QPointF to = toItem->sceneBoundingRect().center();
	scene->setCurrentTool(ToolType::Transition);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
	mouse(QEvent::GraphicsSceneMousePress, fromItem->sceneBoundingRect().center(), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, to, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, to, Qt::NoButton);

	const Cyberiada::Transition* t = findTransition(model, "node-0-1", "node-0-0-2");
	QVERIFY(t);
	QVERIFY2(t->has_geometry_target_point(), "the release bind stores the endpoint");
	CyberiadaSMEditorTransitionItem* item =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(t->get_id()));
	QVERIFY(item);
	QPointF end = item->targetPoint() + item->targetCenter();
	QRectF box = toItem->sceneBoundingRect();
	bool horizontal = qAbs(end.y() - box.top()) < 0.01 || qAbs(end.y() - box.bottom()) < 0.01;
	bool vertical = qAbs(end.x() - box.left()) < 0.01 || qAbs(end.x() - box.right()) < 0.01;
	QVERIFY2(horizontal || vertical, "the endpoint is not on a straight edge");
	QVERIFY(horizontal ? onGridLine(end.x(), 20) : onGridLine(end.y(), 20));
}

void TestScene::test_snap_vertex_small_steps()
{
	// EDIT-EDGE-16: a polyline point follows the cursor, so the steps shorter
	// than half the spacing add up instead of snapping back each time
	SnapScope snap(20);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	QList<QPointF> steps;
	const qreal STEP = 3.5;
	const int STEPS = 8;
	for (int i = 1; i <= STEPS; i++) steps << QPointF(100 + STEP * i, 300);
	dragDot(tr, 1, steps);
	if (QTest::currentTestFailed()) return;
	// the cursor ends at (128; 300), on the grid at (120; 300)
	QVERIFY(samePoint(route(tr, t).at(1), QPointF(120, 300)));
}

void TestScene::test_snap_vertex_insert()
{
	// EDIT-EDGE-16: a vertex inserted by a segment drag lands on the grid and
	// stays on it while the same gesture carries it
	SnapScope snap(20);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	scene->clearSelection();
	tr->setSelected(true);
	mouse(QEvent::GraphicsSceneMousePress, QPointF(300, 300), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(307, 333), Qt::LeftButton);
	QCOMPARE(int(t->get_geometry_polyline().size()), 3);
	QVERIFY(samePoint(route(tr, t).at(2), QPointF(300, 340)));
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(311, 352), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(311, 352), Qt::NoButton);
	QVERIFY(samePoint(route(tr, t).at(2), QPointF(320, 360)));
}

void TestScene::test_snap_loop_seed()
{
	// EDIT-EDGE-16: a self-loop placed with snap on has its endpoints slid
	// along the border, its vertices on grid crossings and orthogonal segments
	SnapScope snap(20);
	QVERIFY(loadPolyline());
	scene->setCurrentTool(ToolType::Transition);
	mouse(QEvent::GraphicsSceneMousePress, QPointF(100, 150), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(100, 130), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseMove, QPointF(100, 110), Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, QPointF(100, 110), Qt::NoButton);

	const Cyberiada::Transition* loop = findTransition(model, "n0", "n0");
	QVERIFY(loop && loop->has_polyline());
	CyberiadaSMEditorTransitionItem* item =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value(loop->get_id()));
	QVERIFY(item);
	QList<QPointF> points = route(item, loop);
	// an upward drag: a bump on the top of n0 (y 100)
	QVERIFY(qAbs(points.first().y() - 100) < 0.01 && onGridLine(points.first().x(), 20));
	QVERIFY(qAbs(points.last().y() - 100) < 0.01 && onGridLine(points.last().x(), 20));
	for (int i = 1; i < points.size() - 1; i++) {
		QVERIFY(onGridLine(points[i].x(), 20) && onGridLine(points[i].y(), 20));
	}
	for (int i = 1; i < points.size(); i++) {
		QPointF d = points[i] - points[i - 1];
		QVERIFY(qAbs(d.x()) < 0.01 || qAbs(d.y()) < 0.01);
	}
}

void TestScene::test_snap_alt_suspends()
{
	// EDIT-TOOL-9: the gesture's own Alt leaves the endpoints and the vertices
	// unrounded
	SnapScope snap(20);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	dragDot(tr, 3, {QPointF(533, 186)}, Qt::AltModifier);
	if (QTest::currentTestFailed()) return;
	QPointF end = tr->targetPoint() + tr->targetCenter();
	QVERIFY(qAbs(end.y() - 200) < 0.01 && !onGridLine(end.x(), 20));
	dragDot(tr, 1, {QPointF(107, 300)}, Qt::AltModifier);
	if (QTest::currentTestFailed()) return;
	QVERIFY(samePoint(route(tr, t).at(1), QPointF(107, 300)));
}

void TestScene::test_snap_label_free()
{
	// EDIT-EDGE-16: the label box is not snapped, its drag tracks the cursor
	SnapScope snap(20);
	CyberiadaSMModel m(nullptr);
	CyberiadaSMEditorScene s(&m, nullptr);
	QVERIFY(m.loadDocument("diagrams/geometry.graphml"));
	s.loadScene();
	QCoreApplication::processEvents();
	CyberiadaSMEditorTransitionItem* tr =
		dynamic_cast<CyberiadaSMEditorTransitionItem*>(s.getMap().value("edge-2"));
	QVERIFY(tr);
	TransitionAction* label = nullptr;
	for (QGraphicsItem* c : tr->childItems())
		if ((label = dynamic_cast<TransitionAction*>(c))) break;
	QVERIFY(label);
	label->setVisible(true);

	s.setCurrentTool(ToolType::Select);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(&s, &activate);
	label->grabMouse();
	QPointF anchor = label->scenePos();
	// a delta no grid of spacing 20 keeps: 25 and 18 would round to 20
	QPointF delta(25, 18);
	sceneMouse(&s, QEvent::GraphicsSceneMousePress, anchor, Qt::LeftButton);
	sceneMouse(&s, QEvent::GraphicsSceneMouseMove, anchor, Qt::LeftButton);
	QVERIFY(label->isDragging());
	QPointF startPos = label->pos();
	sceneMouse(&s, QEvent::GraphicsSceneMouseMove, anchor + delta, Qt::LeftButton);
	sceneMouse(&s, QEvent::GraphicsSceneMouseRelease, anchor + delta, Qt::NoButton);
	QVERIFY(QLineF(label->pos() - startPos, delta).length() < 1.0);
}

void TestScene::test_snap_roundtrip()
{
	// the snapped points save and reopen exactly
	SnapScope snap(20);
	CyberiadaSMEditorTransitionItem* tr = loadPolyline();
	QVERIFY(tr);
	dragDot(tr, 3, {QPointF(533, 186)});
	if (QTest::currentTestFailed()) return;
	dragDot(tr, 1, {QPointF(128, 307)});
	if (QTest::currentTestFailed()) return;
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	QList<QPointF> before = route(tr, t);
	QCOMPARE(before.at(1), QPointF(120, 300));
	QCOMPARE(before.last(), QPointF(540, 200));

	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QString path = dir.filePath("snapped.graphml");
	model->saveAsDocument(path, Cyberiada::formatCyberiada10);
	QVERIFY(model->loadDocument(path));
	scene->loadScene();
	tr = dynamic_cast<CyberiadaSMEditorTransitionItem*>(scene->getMap().value("t0"));
	QVERIFY(tr);
	t = static_cast<const Cyberiada::Transition*>(model->idToElement("t0"));
	QCOMPARE(route(tr, t), before);
}

#include "l4_runner.h"
L4_TEST_MAIN("scene", TestScene)
CyberiadaSMEditorStateItem* TestScene::stateItem(const Cyberiada::ID& id)
{
	return dynamic_cast<CyberiadaSMEditorStateItem*>(scene->getMap().value(id));
}

// a nested state's top-left from its parent's top-left, as drawn
QPointF TestScene::sceneOffset(const Cyberiada::ID& id)
{
	QGraphicsItem* item = scene->getMap().value(id);
	const Cyberiada::Element* e = model->idToElement(QString(id.c_str()));
	QGraphicsItem* parent = scene->getMap().value(e->get_parent()->get_id());
	return item->sceneBoundingRect().topLeft() - parent->sceneBoundingRect().topLeft();
}

// the same, as another tool reads it from the file: the region's top-left and
// the state's own (PNST 1044 7.2.1)
static QPointF libraryOffset(const QString& path, const Cyberiada::ID& id)
{
	Cyberiada::LocalDocument d;
	d.open(path.toStdString(), Cyberiada::formatDetect, Cyberiada::geometryFormatCyberiada10);
	const Cyberiada::State* s = dynamic_cast<const Cyberiada::State*>(d.find_element_by_id(id));
	const Cyberiada::State* p = s ? dynamic_cast<const Cyberiada::State*>(s->get_parent()) : nullptr;
	if (!s || !p) return QPointF(-1e9, -1e9);
	Cyberiada::Rect r = s->get_geometry_rect();
	QPointF offset(r.x, r.y);
	if (p->has_region_geometry()) {
		offset += QPointF(p->get_region_geometry_rect().x, p->get_region_geometry_rect().y);
	}
	return offset;
}

static bool closePoints(const QPointF& a, const QPointF& b)
{
	return QLineF(a, b).length() < 0.01;
}

void TestScene::test_regions_computed()
{
	// a document without the marker is drawn with the regions computed from the
	// texts, as before, and holds them as stored without a change (EDIT-NODE-15)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QVERIFY(model->regionsStored());
	QCOMPARE(model->undoStack()->count(), 0);
	QVERIFY(model->undoStack()->isClean());
	CyberiadaSMEditorStateItem* s = stateItem("node-0-0");
	QVERIFY(s && s->getRegion());
	StateTitle* title = nullptr;
	for (QGraphicsItem* child : s->childItems()) {
		if (!title) title = dynamic_cast<StateTitle*>(child);
	}
	QVERIFY(title);
	// the header is the title, there is no footer, the region spans the width
	QMarginsF bands = s->contentInset();
	QCOMPARE(bands, QMarginsF(0, title->fullHeight(), 0, 0));
	Cyberiada::Rect r;
	QVERIFY(CyberiadaSMModel::regionRect(model->idToElement("node-0-0"), r));
	QCOMPARE(s->getRegion()->pos(), QPointF(r.x, r.y));
	QCOMPARE(r.y, bands.top() / 2.0);
}

void TestScene::test_regions_stored()
{
	// a document with the marker is drawn from its region rects: a library
	// layout keeps the nested states where the library placed them
	const QString path = "diagrams/regions-stored.graphml";
	QVERIFY(model->loadDocument(path));
	scene->loadScene();
	QVERIFY(model->regionsStored());
	CyberiadaSMEditorStateItem* c = stateItem("c");
	QVERIFY(c && c->getRegion());
	Cyberiada::Rect r;
	QVERIFY(CyberiadaSMModel::regionRect(model->idToElement("c"), r));
	QCOMPARE(r.width, 896.0);
	QCOMPARE(r.height, 230.0);
	QCOMPARE(c->getRegion()->pos(), QPointF(r.x, r.y));
	QCOMPARE(c->getRegion()->rect().size(), QSizeF(r.width, r.height));
	QVERIFY(closePoints(sceneOffset("c::a"), libraryOffset(path, "c::a")));
	QVERIFY(closePoints(sceneOffset("c::b"), libraryOffset(path, "c::b")));
}

void TestScene::test_regions_save_reload()
{
	// a save writes every region and the marker: another tool reads the nested
	// states where the editor draws them, and a reload draws the same
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QPointF nested = scene->getMap().value("node-0-0-1")->scenePos();
	QPointF offset = sceneOffset("node-0-0-1");
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath("regions.graphml");
	model->saveAsDocument(path, Cyberiada::formatCyberiada10, false);
	QVERIFY(closePoints(libraryOffset(path, "node-0-0-1"), offset));
	QVERIFY(closePoints(libraryOffset(path, "node-0-0-2"), sceneOffset("node-0-0-2")));

	QVERIFY(model->loadDocument(path));
	scene->loadScene();
	QVERIFY(model->regionsStored());
	QVERIFY(closePoints(scene->getMap().value("node-0-0-1")->scenePos(), nested));
}

void TestScene::test_bands_fit_text()
{
	// a new entry takes its place in the header: the top edge moves up, the
	// region and the nested states stay, in one undo step (EDIT-NODE-16)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* s = stateItem("node-0-0");
	QVERIFY(s);
	QRectF before = s->sceneBoundingRect();
	QRectF region = s->getRegion()->sceneBoundingRect();
	QPointF nested = scene->getMap().value("node-0-0-1")->scenePos();
	qreal header = s->contentInset().top();
	int steps = model->undoStack()->count();

	QVERIFY(model->newAction(model->elementToIndex(model->idToElement("node-0-0")),
							 Cyberiada::actionEntry, QString(), QString(), "first()"));
	s = stateItem("node-0-0");
	QRectF after = s->sceneBoundingRect();
	qreal grown = s->contentInset().top() - header;
	QVERIFY(grown > 0);
	QCOMPARE(after.top(), before.top() - grown);
	QCOMPARE(after.bottom(), before.bottom());
	QCOMPARE(s->getRegion()->sceneBoundingRect(), region);
	QVERIFY(closePoints(scene->getMap().value("node-0-0-1")->scenePos(), nested));
	QCOMPARE(model->undoStack()->count(), steps + 1);

	model->undoStack()->undo();
	s = stateItem("node-0-0");
	QCOMPARE(s->sceneBoundingRect(), before);
	QCOMPARE(s->contentInset().top(), header);
}

void TestScene::test_simple_state_fits_text()
{
	// a simple state grows down to hold a new internal transition, its top and
	// texts staying, in one undo step; it never shrinks on its own (EDIT-NODE-16)
	QVERIFY(model->loadDocument("diagrams/regions-stored.graphml"));
	scene->loadScene();
	Cyberiada::Element* e = model->idToElement("c::a");
	QModelIndex index = model->elementToIndex(e);
	Cyberiada::Rect rect = static_cast<Cyberiada::State*>(e)->get_geometry_rect();
	const double compact = 70.0;
	QVERIFY(model->updateGeometry(index, Cyberiada::Rect(rect.x, rect.y - (rect.height - compact) / 2.0,
														  rect.width, compact)));
	QRectF before = stateItem("c::a")->sceneBoundingRect();

	// the entry still fits: nothing moves
	QVERIFY(model->newAction(index, Cyberiada::actionEntry, QString(), QString(), "lamp()"));
	QCOMPARE(stateItem("c::a")->sceneBoundingRect(), before);

	// the source end of the edge to c::b lies on the right border
	auto sourceY = [this]() {
		const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("c::a-c::b"));
		const Cyberiada::State* a = static_cast<const Cyberiada::State*>(model->idToElement("c::a"));
		return a->get_geometry_rect().y + t->get_source_point().y;
	};
	const double sourceBefore = sourceY();
	int steps = model->undoStack()->count();
	QVERIFY(model->newAction(index, Cyberiada::actionTransition, "EVT", QString(), "handle()"));
	CyberiadaSMEditorStateItem* s = stateItem("c::a");
	QRectF after = s->sceneBoundingRect();
	QVERIFY(after.height() > before.height());
	QCOMPARE(after.top(), before.top());
	QCOMPARE(after.left(), before.left());
	QCOMPARE(after.width(), before.width());
	qreal textBottom = 0.0;
	for (QGraphicsItem* child : s->childItems()) {
		StateAction* action = dynamic_cast<StateAction*>(child);
		if (action) textBottom = std::max(textBottom, s->mapRectFromItem(action, action->boundingRect()).bottom());
	}
	QVERIFY(std::fabs(textBottom - s->rect().bottom()) < 0.01);
	// an end on an unmoved border keeps its place (EDIT-EDGE-1)
	QVERIFY(std::fabs(sourceY() - sourceBefore) < 0.01);
	QCOMPARE(model->undoStack()->count(), steps + 1);

	model->undoStack()->undo();
	QCOMPARE(stateItem("c::a")->sceneBoundingRect(), before);
	model->undoStack()->redo();
	QCOMPARE(stateItem("c::a")->sceneBoundingRect(), after);

	// a removed text leaves the room; a resize below the texts is kept (the
	// undo rebuilt the document)
	e = model->idToElement("c::a");
	index = model->elementToIndex(e);
	QVERIFY(model->deleteAction(index, 1));
	QCOMPARE(stateItem("c::a")->sceneBoundingRect(), after);
	rect = static_cast<Cyberiada::State*>(e)->get_geometry_rect();
	QVERIFY(model->updateGeometry(index, Cyberiada::Rect(rect.x, rect.y, rect.width, compact / 2.0)));
	QCOMPARE(stateItem("c::a")->sceneBoundingRect().height(), compact / 2.0);
}

void TestScene::test_resize_keeps_bands()
{
	// a resize moves the region with the border and keeps the bands
	QVERIFY(model->loadDocument("diagrams/regions-stored.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* c = stateItem("c");
	QVERIFY(c);
	QMarginsF bands = c->contentInset();
	Cyberiada::Element* e = model->idToElement("c");
	Cyberiada::Rect rect = static_cast<Cyberiada::State*>(e)->get_geometry_rect();
	QVERIFY(model->updateGeometry(model->elementToIndex(e),
								  Cyberiada::Rect(rect.x + 20, rect.y + 30, rect.width + 40, rect.height + 60)));
	c = stateItem("c");
	QCOMPARE(c->contentInset(), bands);
	Cyberiada::Rect r;
	QVERIFY(CyberiadaSMModel::regionRect(e, r));
	QCOMPARE(CyberiadaSMModel::regionMargins(static_cast<Cyberiada::State*>(e)->get_geometry_rect(), r), bands);
}

void TestScene::test_reparent_into_region()
{
	// a state moved into a composite keeps its place: it is re-based into the
	// region, not into the composite rect (EDIT-NODE-3)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	QPointF before = scene->getMap().value("node-0-1")->scenePos();
	QVERIFY(model->updateParent(model->elementToIndex(model->idToElement("node-0-1")), "node-0-0"));
	QVERIFY(model->idToElement("node-0-1")->get_parent()->get_id() == "node-0-0");
	QVERIFY(closePoints(scene->getMap().value("node-0-1")->scenePos(), before));
}

void TestScene::test_font_change_moves_nothing()
{
	// a font change is a view change: the composite, its region and the nested
	// states stay; a text taller than its band is cut, the whole text in its
	// tooltip (EDIT-NODE-16)
	QVERIFY(model->loadDocument("diagrams/regions-stored.graphml"));
	scene->loadScene();
	CyberiadaSMEditorStateItem* c = stateItem("c");
	QVERIFY(c);
	QRectF box = c->sceneBoundingRect();
	QRectF region = c->getRegion()->sceneBoundingRect();
	QPointF nested = scene->getMap().value("c::a")->scenePos();
	QMarginsF bands = c->contentInset();
	SettingsManager& settings = SettingsManager::instance();
	const int size = settings.getFontSize(fontRoleStateAction);
	struct FontGuard {
		int size;
		~FontGuard() { SettingsManager::instance().setFontSize(fontRoleStateAction, size); }
	} guard{size};
	settings.setFontSize(fontRoleStateAction, size * 3);

	c = stateItem("c");
	QCOMPARE(c->sceneBoundingRect(), box);
	QCOMPARE(c->getRegion()->sceneBoundingRect(), region);
	QCOMPARE(scene->getMap().value("c::a")->scenePos(), nested);
	QCOMPARE(c->contentInset(), bands);
	int cut = 0;
	for (QGraphicsItem* child : c->childItems()) {
		StateAction* action = dynamic_cast<StateAction*>(child);
		if (!action || !action->isCut()) continue;
		cut++;
		QVERIFY(action->fullHeight() > action->boundingRect().height());
		QVERIFY(c->mapRectFromItem(action, action->boundingRect()).bottom() <= c->rect().bottom() + 0.01);
		QCOMPARE(action->toolTip(), action->toPlainText());
	}
	QVERIFY(cut > 0);
	QCOMPARE(model->undoStack()->count(), 0);

	settings.setFontSize(fontRoleStateAction, size);
	for (QGraphicsItem* child : stateItem("c")->childItems()) {
		StateAction* action = dynamic_cast<StateAction*>(child);
		if (action) QVERIFY(!action->isCut() && action->toolTip().isEmpty());
	}
}

void TestScene::test_formal_comment_gains_item()
{
	// a formal comment created geometry-less has no scene item (EDIT-META-6 keeps
	// CGML_META and components off the scene); when an edit gives it geometry it must
	// gain its item in-session, not only after a reload (polygon P-7/P-8)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	scene->loadScene();
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("node-0-0"));
	QVERIFY(parent);
	Cyberiada::Comment* fc = model->newFormalComment(parent, "a formal note");
	QVERIFY(fc);
	Cyberiada::ID id = fc->get_id();
	QVERIFY(!fc->has_geometry());                   // created geometry-less
	QVERIFY(!scene->getMap().contains(id));         // so it is not drawn yet
	QVERIFY(model->updateGeometry(model->elementToIndex(fc), Cyberiada::Rect(0, 0, 100, 40)));
	QVERIFY(fc->has_geometry());
	QVERIFY(scene->getMap().contains(id));          // the edit created its item in-session
}

#include "l4-scene.moc"
