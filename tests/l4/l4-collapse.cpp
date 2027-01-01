/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process test of the collapsed states (see docs/TESTING.md, L4)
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
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QUndoStack>
#include <cmath>
#include <sstream>
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_state_item.h"
#include "cyberiadasm_editor_transition_item.h"
#include "cyberiadasm_editor_subject_item.h"
#include "cyberiadasm_properties_widget.h"
#include "cyberiadasm_dump.h"
#include "settings_manager.h"
#include "dotsignal.h"

// diagrams/collapsed.graphml: a (Idle) and b (Done) outside, c (Composite) collapsed over c1, c2 and
// the exit point x1 on its right border; e1 a -> c1, e2 c1 -> c2, e3 c2 -> b, e4 c -> c1, e5 x1 -> b
class TestCollapse: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_drawn();
	void test_mark_only();
	void test_refused();
	void test_last_child();
	void test_empty_mark();
	void test_transition_cut();
	void test_nested_collapsed();
	void test_label();
	void test_drag_cut_end();
	void test_drag_target_end();
	void test_drag_far_side();
	void test_rebind_cut_end();
	void test_drag_drawn_end();
	void test_segment_insert();
	void test_move_and_resize();
	void test_border_point();
	void test_links();
	void test_link_handle();
	void test_plus();
	void test_minus();
	void test_drop();
	void test_creation();
	void test_tree_selection();
	void test_expand_around();
	void test_selection_moves_up();
	void test_marks();
	void test_property();
	void test_dump();

private:
	QGraphicsItem* item(const char* id) { return scene->getMap().value(id); }
	CyberiadaSMEditorStateItem* state(const char* id) { return dynamic_cast<CyberiadaSMEditorStateItem*>(item(id)); }
	CyberiadaSMEditorTransitionItem* edge(const char* id) { return dynamic_cast<CyberiadaSMEditorTransitionItem*>(item(id)); }
	const Cyberiada::Transition* transition(const char* id);
	QModelIndex index(const char* id) { return model->elementToIndex(model->idToElement(id)); }
	bool collapse(const char* id, bool on = true) { return model->setCollapsed(index(id), on); }
	void mouse(QEvent::Type type, const QPointF& p, Qt::MouseButtons buttons);
	void drag(const QList<QPointF>& path);
	void click(const QPointF& p);
	QList<QPointF> route(const char* id);
	// the vertices of the stored polyline in the scene
	QList<QPointF> bends(const char* id);
	CyberiadaSMModel* model = nullptr;
	CyberiadaSMEditorScene* scene = nullptr;
};

static const qreal TOUCH = 0.1;

static bool same(const QPointF& a, const QPointF& b)
{
	return QLineF(a, b).length() < TOUCH;
}

// on the rounded border of a box
static bool onBorder(const QRectF& box, const QPointF& p)
{
	qreal r = ROUNDED_RECT_RADIUS;
	return box.adjusted(-TOUCH, -TOUCH, TOUCH, TOUCH).contains(p) &&
		(!box.adjusted(TOUCH, TOUCH, -TOUCH, -TOUCH).contains(p) || !box.adjusted(r, r, -r, -r).contains(p));
}

const Cyberiada::Transition* TestCollapse::transition(const char* id)
{
	return static_cast<const Cyberiada::Transition*>(model->idToElement(id));
}

void TestCollapse::mouse(QEvent::Type type, const QPointF& p, Qt::MouseButtons buttons)
{
	QGraphicsSceneMouseEvent event(type);
	event.setScenePos(p);
	event.setScreenPos(p.toPoint());
	event.setButton(Qt::LeftButton);
	event.setButtons(buttons);
	QApplication::sendEvent(scene, &event);
}

void TestCollapse::drag(const QList<QPointF>& path)
{
	mouse(QEvent::GraphicsSceneMousePress, path.first(), Qt::LeftButton);
	for (int i = 1; i < path.size(); i++) mouse(QEvent::GraphicsSceneMouseMove, path[i], Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, path.last(), Qt::NoButton);
}

void TestCollapse::click(const QPointF& p)
{
	mouse(QEvent::GraphicsSceneMousePress, p, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, p, Qt::NoButton);
}

QList<QPointF> TestCollapse::route(const char* id)
{
	QList<QPointF> points;
	QPainterPath path = edge(id)->path();
	for (int i = 0; i < path.elementCount(); i++) points << QPointF(path.elementAt(i));
	return points;
}

QList<QPointF> TestCollapse::bends(const char* id)
{
	QList<QPointF> points;
	if (!transition(id)->has_polyline()) return points;
	for (const Cyberiada::Point& p : transition(id)->get_geometry_polyline()) {
		points << QPointF(p.x, p.y) + edge(id)->sourceCenter();
	}
	return points;
}

void TestCollapse::initTestCase()
{
	SettingsManager::instance().setShowText(true);
	SettingsManager::instance().overrideSnapMode(false);
	model = new CyberiadaSMModel(this);
	scene = new CyberiadaSMEditorScene(model, this);
}

void TestCollapse::init()
{
	QVERIFY(model->loadDocument("diagrams/collapsed.graphml"));
	scene->loadScene();
	scene->setCurrentTool(ToolType::Select);
	QEvent activate(QEvent::WindowActivate);
	QApplication::sendEvent(scene, &activate);
}

void TestCollapse::test_drawn()
{
	// EDIT-COLL-1/2/5: the collapsed state is a box with a centred name; its content is hidden but
	// for the point on the border
	QRectF box = item("c")->sceneBoundingRect();
	QVERIFY(!item("c1")->isVisible() && !item("c2")->isVisible());
	QVERIFY(item("x1")->isVisible());
	QVERIFY(!edge("e2")->isVisible() && !edge("e4")->isVisible());
	QVERIFY(edge("e1")->isVisible() && edge("e3")->isVisible() && edge("e5")->isVisible());
	int start = 0;
	SubjectFragment::Field name;
	name.kind = SubjectFragment::fieldName;
	EditableTextItem* title = state("c")->fieldText(name, &start);
	QVERIFY(title);
	QCOMPARE(title->sceneBoundingRect().center(), box.center());

	QVERIFY(collapse("c", false));
	QCOMPARE(item("c")->sceneBoundingRect(), box);
	for (const char* id : {"c1", "c2", "x1", "e1", "e2", "e3", "e4", "e5"}) QVERIFY2(item(id)->isVisible(), id);
	QVERIFY(title->sceneBoundingRect().bottom() < box.center().y());
	QCOMPARE(scene->auditOrphans(), QStringList());

	// an action of the collapsed state is not drawn
	QVERIFY(model->newAction(index("c"), Cyberiada::actionEntry, QString(), QString(), "run();"));
	QVERIFY(collapse("c"));
	for (QGraphicsItem* child : item("c")->childItems()) {
		if (dynamic_cast<StateAction*>(child)) QVERIFY(!child->isVisible());
	}
	// the new action has grown the state
	QCOMPARE(title->sceneBoundingRect().center(), item("c")->sceneBoundingRect().center());
}

void TestCollapse::test_mark_only()
{
	// EDIT-COLL-3/9: one undo step, nothing but the mark changes
	std::ostringstream before, after;
	QVERIFY(collapse("c", false));
	int steps = model->undoStack()->count();
	before << *model->rootDocument();
	QVERIFY(collapse("c"));
	QCOMPARE(model->undoStack()->count(), steps + 1);
	QVERIFY(collapse("c"));
	QCOMPARE(model->undoStack()->count(), steps + 1);
	QVERIFY(CyberiadaSMModel::isCollapsed(model->idToElement("c")));
	model->undoStack()->undo();
	QVERIFY(!CyberiadaSMModel::isCollapsed(model->idToElement("c")));
	QVERIFY(item("c1")->isVisible());
	after << *model->rootDocument();
	QCOMPARE(QString::fromStdString(after.str()), QString::fromStdString(before.str()));
	model->undoStack()->redo();
	QVERIFY(!item("c1")->isVisible());
}

void TestCollapse::test_refused()
{
	QVERIFY(!collapse("a"));
	QVERIFY(!collapse("x1"));
	model->setInspected(true);
	QVERIFY(!collapse("c", false));
	QVERIFY(!item("c1")->isVisible());
	model->setInspected(false);
}

void TestCollapse::test_last_child()
{
	// EDIT-COLL-10
	for (const char* id : {"c1", "c2"}) QVERIFY(model->deleteElement(index(id)));
	QVERIFY(static_cast<const Cyberiada::State*>(model->idToElement("c"))->is_collapsed());
	QVERIFY(model->deleteElement(index("x1")));
	QVERIFY(!static_cast<const Cyberiada::State*>(model->idToElement("c"))->is_collapsed());
	model->undoStack()->undo();
	QVERIFY(CyberiadaSMModel::isCollapsed(model->idToElement("c")));

	QVERIFY(model->updateParent(index("x1"), "b") || model->deleteElement(index("x1")));
	QVERIFY(!static_cast<const Cyberiada::State*>(model->idToElement("c"))->is_collapsed());
}

void TestCollapse::test_empty_mark()
{
	Cyberiada::State* b = static_cast<Cyberiada::State*>(model->idToElement("b"));
	b->set_collapsed(true);
	QVERIFY(!CyberiadaSMModel::isCollapsed(b));
}

void TestCollapse::test_transition_cut()
{
	// EDIT-COLL-4: the drawn part lies on the full route and ends on the border
	QRectF box = item("c")->sceneBoundingRect();
	QList<QPointF> in = route("e1"), out = route("e3");
	QCOMPARE(in.size(), 2);
	QCOMPARE(out.size(), 2);
	QVERIFY(onBorder(box, in.last()));
	QVERIFY(onBorder(box, out.first()));
	QVERIFY(qAbs(in.last().x() - box.left()) < TOUCH);
	QVERIFY(qAbs(out.first().x() - box.right()) < TOUCH);
	QVERIFY(collapse("c", false));
	QList<QPointF> full = route("e1");
	QVERIFY(same(full.first(), in.first()));
	QLineF line(full.first(), full.last());
	qreal t = (in.last().x() - line.x1()) / line.dx();
	QVERIFY(same(line.pointAt(t), in.last()));
}

void TestCollapse::test_nested_collapsed()
{
	// EDIT-COLL-4: the outermost collapsed state cuts, and the inner one after it
	Cyberiada::Element* inner = model->newState(static_cast<Cyberiada::ElementCollection*>(model->idToElement("c1")),
												"Deep", Cyberiada::Action(), Cyberiada::Rect(0, 0, 40, 20));
	QVERIFY(inner);
	Cyberiada::ID deep = inner->get_id();
	QVERIFY(!item(deep.c_str())->isVisible());
	const Cyberiada::Element* e1 = transition("e1");
	QVERIFY(model->updateGeometry(index("e1"), Cyberiada::ID("a"), deep));
	// a retarget renames the transition
	Cyberiada::ID moved = e1->get_id();
	QVERIFY(onBorder(item("c")->sceneBoundingRect(), route(moved.c_str()).last()));
	QVERIFY(collapse("c1"));
	QVERIFY(onBorder(item("c")->sceneBoundingRect(), route(moved.c_str()).last()));
	QVERIFY(collapse("c", false));
	QVERIFY(item("c1")->isVisible() && !item(deep.c_str())->isVisible());
	QVERIFY(onBorder(item("c1")->sceneBoundingRect(), route(moved.c_str()).last()));
}

void TestCollapse::test_label()
{
	// EDIT-COLL-6: a label stored inside the box is drawn on the drawn part, the place is kept
	QPointF inside = item("c")->sceneBoundingRect().center() - edge("e1")->sourceCenter();
	QVERIFY(model->updateLabel(index("e1"), Cyberiada::Rect(inside.x(), inside.y(), 40, 20)));
	QList<QPointF> in = route("e1");
	QVERIFY(same(edge("e1")->labelSceneRect().center(), (in.first() + in.last()) / 2));
	QCOMPARE(transition("e1")->get_label_rect().x, inside.x());
	QVERIFY(collapse("c", false));
	QVERIFY(same(edge("e1")->labelSceneRect().center(), item("c")->sceneBoundingRect().center()));
}

void TestCollapse::test_drag_cut_end()
{
	// EDIT-COLL-7: the source end of e3 slides along the right border; one polyline point is made and
	// the next drag moves the same one
	QRectF box = item("c")->sceneBoundingRect();
	int steps = model->undoStack()->count();
	scene->clearSelection();
	edge("e3")->setSelected(true);
	edge("e3")->getDot(0)->setVisible(true);
	QPointF from = edge("e3")->getDot(0)->scenePos();
	QVERIFY(same(from, route("e3").first()));
	QPointF to(box.right() + 5, box.top() + 50);
	drag({from, from + QPointF(4, -4), to});
	QCOMPARE(model->undoStack()->count(), steps + 1);
	QCOMPARE(bends("e3").size(), 1);
	QVERIFY(same(bends("e3").first(), QPointF(box.right(), box.top() + 50)));
	QVERIFY(same(route("e3").first(), bends("e3").first()));
	QCOMPARE(route("e3").size(), 2);
	QCOMPARE(transition("e3")->source_element_id(), Cyberiada::ID("c2"));

	edge("e3")->getDot(0)->setVisible(true);
	from = edge("e3")->getDot(0)->scenePos();
	drag({from, from + QPointF(0, 10), from + QPointF(0, 30)});
	QCOMPARE(bends("e3").size(), 1);
	QVERIFY(same(bends("e3").first(), QPointF(box.right(), box.top() + 80)));

	// expanded, it is an ordinary point that stays
	QVERIFY(collapse("c", false));
	QCOMPARE(route("e3").size(), 3);
	QVERIFY(same(route("e3").at(1), QPointF(box.right(), box.top() + 80)));
}

void TestCollapse::test_drag_target_end()
{
	QRectF box = item("c")->sceneBoundingRect();
	scene->clearSelection();
	edge("e1")->setSelected(true);
	DotSignal* dot = edge("e1")->targetDot();
	dot->setVisible(true);
	QPointF from = dot->scenePos();
	// over the collapsed state itself the end stays on the border
	drag({from, from + QPointF(10, 20), QPointF(box.left() + 15, box.bottom() - 40)});
	QCOMPARE(bends("e1").size(), 1);
	QVERIFY(same(bends("e1").first(), QPointF(box.left(), box.bottom() - 40)));
	QVERIFY(same(route("e1").last(), bends("e1").first()));
	QCOMPARE(transition("e1")->target_element_id(), Cyberiada::ID("c1"));
}

void TestCollapse::test_drag_far_side()
{
	// the far side is not reached by the line from outside: the end stays on the near one
	QRectF box = item("c")->sceneBoundingRect();
	edge("e1")->setSelected(true);
	edge("e1")->targetDot()->setVisible(true);
	QPointF from = edge("e1")->targetDot()->scenePos();
	drag({from, from + QPointF(20, 0), QPointF(box.right() + 10, box.center().y() + 20)});
	QVERIFY(onBorder(box, route("e1").last()));
	QVERIFY(qAbs(route("e1").last().x() - box.left()) < TOUCH);
}

void TestCollapse::test_rebind_cut_end()
{
	// EDIT-COLL-7: released over another element the end is bound to it, without the hidden bends
	QRectF box = item("c")->sceneBoundingRect();
	int steps = model->undoStack()->count();
	edge("e1")->setSelected(true);
	edge("e1")->targetDot()->setVisible(true);
	QPointF from = edge("e1")->targetDot()->scenePos();
	const Cyberiada::Element* e1 = transition("e1");
	QPointF b = item("b")->sceneBoundingRect().center();
	drag({from, QPointF(box.center().x(), box.bottom() + 60), b - QPointF(30, 0)});
	Cyberiada::ID moved = e1->get_id();
	QCOMPARE(transition(moved.c_str())->target_element_id(), Cyberiada::ID("b"));
	QCOMPARE(bends(moved.c_str()).size(), 0);
	QCOMPARE(route(moved.c_str()).size(), 2);
	QVERIFY(onBorder(item("b")->sceneBoundingRect(), route(moved.c_str()).last()));
	QCOMPARE(model->undoStack()->count(), steps + 1);
}

void TestCollapse::test_drag_drawn_end()
{
	// EDIT-COLL-5: the drawn end is not bound to the collapsed state, which would hide the transition
	edge("e1")->setSelected(true);
	edge("e1")->getDot(0)->setVisible(true);
	QPointF from = edge("e1")->getDot(0)->scenePos();
	QPointF centre = item("c")->sceneBoundingRect().center();
	drag({from, from + QPointF(20, 0), centre});
	QCOMPARE(transition("e1")->source_element_id(), Cyberiada::ID("a"));
	QVERIFY(edge("e1")->isVisible());
}

void TestCollapse::test_segment_insert()
{
	// a bend drawn on the visible part of a transition cut at its source follows the hidden ones
	QRectF box = item("c")->sceneBoundingRect();
	QPointF c2 = edge("e3")->sourceCenter();
	QPointF hidden(box.right() - 20, box.top() + 30);
	Cyberiada::Polyline pl;
	pl.push_back(Cyberiada::Point(hidden.x() - c2.x(), hidden.y() - c2.y()));
	QVERIFY(model->updateGeometry(index("e3"), pl));
	QList<QPointF> out = route("e3");
	QCOMPARE(out.size(), 2);
	// clear of the label in the middle
	QPointF middle = out.first() + (out.last() - out.first()) / 5;
	scene->clearSelection();
	edge("e3")->setSelected(true);
	drag({middle, middle + QPointF(0, 10), middle + QPointF(0, 40)});
	QCOMPARE(bends("e3").size(), 2);
	QVERIFY(same(bends("e3").first(), hidden));
	QVERIFY(same(bends("e3").last(), middle + QPointF(0, 40)));
	QVERIFY(onBorder(box, route("e3").first()));
}

void TestCollapse::test_move_and_resize()
{
	// EDIT-COLL-11: the cut follows the box; the hidden elements move and hold their places with it
	QRectF box = item("c")->sceneBoundingRect();
	QPointF inner = item("c1")->scenePos();
	QPointF grab = box.center() + QPointF(0, 60);
	drag({grab, grab + QPointF(5, 20), grab + QPointF(10, 60)});
	QRectF moved = item("c")->sceneBoundingRect();
	QVERIFY(same(moved.center(), box.center() + QPointF(10, 60)));
	QVERIFY(same(item("c1")->scenePos(), inner + QPointF(10, 60)));
	QVERIFY(onBorder(moved, route("e1").last()));
	QVERIFY(onBorder(moved, route("e3").first()));
	QVERIFY(same(edge("e1")->targetDot()->scenePos(), route("e1").last()));

	QPointF bottom(moved.center().x(), moved.bottom() - 2);
	drag({bottom, bottom + QPointF(0, 20), bottom + QPointF(0, 40)});
	QRectF grown = item("c")->sceneBoundingRect();
	QVERIFY(grown.height() > moved.height() + 30);
	QVERIFY(same(item("c1")->scenePos(), inner + QPointF(10, 60)));
	bottom = QPointF(grown.center().x(), grown.bottom() - 2);
	drag({bottom, bottom - QPointF(0, 100), QPointF(grown.center().x(), grown.top() + 10)});
	QVERIFY(item("c")->sceneBoundingRect().contains(item("c1")->sceneBoundingRect()));
}

void TestCollapse::test_border_point()
{
	// EDIT-COLL-2: a drawn point moves along the border; one inside is hidden
	QRectF box = item("c")->sceneBoundingRect();
	QPointF from = item("x1")->scenePos();
	drag({from, from + QPointF(-5, 20), from + QPointF(-10, 30)});
	QVERIFY(item("x1")->isVisible());
	QVERIFY(same(item("x1")->scenePos(), QPointF(box.right(), from.y() + 30)));
	QVERIFY(collapse("c", false));
	from = item("x1")->scenePos();
	drag({from, from + QPointF(-20, 0), from + QPointF(-60, 0)});
	QVERIFY(collapse("c"));
	QVERIFY(!item("x1")->isVisible());
	QVERIFY(edge("e5")->isVisible());
	QVERIFY(onBorder(box, route("e5").first()));
}

void TestCollapse::test_links()
{
	// EDIT-COLL-8
	Cyberiada::ElementCollection* machine =
		static_cast<Cyberiada::ElementCollection*>(model->idToElement("c")->get_parent());
	Cyberiada::Comment* outer = model->newComment(machine, "outer", Cyberiada::Rect(120, 400, 120, 60));
	QVERIFY(outer);
	for (const char* id : {"c1", "e2", "e1"}) {
		QVERIFY(model->newCommentSubject(model->elementToIndex(outer), model->idToElement(id),
										 Cyberiada::commentSubjectElement, QString()));
	}
	Cyberiada::Comment* inner = model->newComment(static_cast<Cyberiada::ElementCollection*>(model->idToElement("c")),
												  "inner", Cyberiada::Rect(0, 60, 60, 20));
	QVERIFY(inner);
	QVERIFY(model->newCommentSubject(model->elementToIndex(inner), model->idToElement("a"),
									 Cyberiada::commentSubjectElement, QString()));
	QList<CyberiadaSMEditorSubjectItem*> links = scene->subjectLinks(outer->get_id());
	QCOMPARE(links.size(), 3);
	QVERIFY(links[0]->isVisible() && onBorder(item("c")->sceneBoundingRect(), links[0]->targetEnd()));
	QVERIFY(!links[1]->isVisible());
	QVERIFY(links[2]->isVisible());
	QVERIFY(!scene->subjectLinks(inner->get_id()).first()->isVisible());
	QVERIFY(collapse("c", false));
	links = scene->subjectLinks(outer->get_id());
	for (CyberiadaSMEditorSubjectItem* link : links) QVERIFY(link->isVisible());
	QVERIFY(onBorder(item("c1")->sceneBoundingRect(), links[0]->targetEnd()));
	QVERIFY(scene->subjectLinks(inner->get_id()).first()->isVisible());
}

void TestCollapse::test_link_handle()
{
	// EDIT-COLL-8: the cut end springs back, but is taken by another element
	Cyberiada::ElementCollection* machine =
		static_cast<Cyberiada::ElementCollection*>(model->idToElement("c")->get_parent());
	Cyberiada::Comment* outer = model->newComment(machine, "outer", Cyberiada::Rect(120, 400, 120, 60));
	QVERIFY(model->newCommentSubject(model->elementToIndex(outer), model->idToElement("c1"),
									 Cyberiada::commentSubjectElement, QString()));
	scene->clearSelection();
	CyberiadaSMEditorSubjectItem* link = scene->subjectLinks(outer->get_id()).first();
	link->setSelected(true);
	QPointF end = link->targetEnd();
	int steps = model->undoStack()->count();
	drag({end, end + QPointF(10, -20), item("c")->sceneBoundingRect().center()});
	link = scene->subjectLinks(outer->get_id()).first();
	QCOMPARE(link->subject().get_element()->get_id(), Cyberiada::ID("c1"));
	QVERIFY(same(link->targetEnd(), end));
	QCOMPARE(model->undoStack()->count(), steps);
	link->setSelected(true);
	drag({end, end + QPointF(-20, -20), item("a")->sceneBoundingRect().center()});
	QCOMPARE(scene->subjectLinks(outer->get_id()).first()->subject().get_element()->get_id(), Cyberiada::ID("a"));
}

void TestCollapse::test_plus()
{
	// EDIT-COLL-9: a click on the plus expands; the second half of a double click does nothing
	QPointF plus = item("c")->mapToScene(state("c")->collapseMark().center());
	QRectF box = item("c")->sceneBoundingRect();
	int steps = model->undoStack()->count();
	click(plus);
	QVERIFY(!state("c")->isCollapsed());
	QCOMPARE(model->undoStack()->count(), steps + 1);
	QCOMPARE(item("c")->sceneBoundingRect(), box);
	mouse(QEvent::GraphicsSceneMouseDoubleClick, plus, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, plus, Qt::NoButton);
	QCOMPARE(model->undoStack()->count(), steps + 1);

	QVERIFY(collapse("c"));
	// pressed and dragged off, nothing happens
	drag({plus, plus + QPointF(100, 50)});
	QVERIFY(state("c")->isCollapsed());
	QCOMPARE(item("c")->sceneBoundingRect(), box);
	model->setInspected(true);
	click(plus);
	QVERIFY(state("c")->isCollapsed());
	model->setInspected(false);
}

void TestCollapse::test_minus()
{
	// EDIT-COLL-15: a click on the minus of the header collapses, a double click does it once
	QVERIFY(collapse("c", false));
	QPointF minus = item("c")->mapToScene(state("c")->collapseMark().center());
	QRectF box = item("c")->sceneBoundingRect();
	int steps = model->undoStack()->count();
	click(minus);
	QVERIFY(state("c")->isCollapsed());
	QCOMPARE(model->undoStack()->count(), steps + 1);
	QCOMPARE(item("c")->sceneBoundingRect(), box);
	mouse(QEvent::GraphicsSceneMouseDoubleClick, minus, Qt::LeftButton);
	mouse(QEvent::GraphicsSceneMouseRelease, minus, Qt::NoButton);
	QVERIFY(state("c")->isCollapsed());
	QCOMPARE(model->undoStack()->count(), steps + 1);
	model->undoStack()->undo();
	QVERIFY(!state("c")->isCollapsed());

	// pressed and dragged off, the state stays
	drag({minus, minus + QPointF(100, 50)});
	QVERIFY(!state("c")->isCollapsed());
	QCOMPARE(item("c")->sceneBoundingRect(), box);

	// drawn in a view, neither in an export nor in a read-only tab
	scene->clearSelection();
	QWidget view;
	auto drawn = [&](QWidget* widget) {
		QRectF rect = state("c")->rect();
		QImage image(rect.size().toSize(), QImage::Format_RGB32);
		image.fill(Qt::white);
		QPainter painter(&image);
		painter.translate(-rect.topLeft());
		QStyleOptionGraphicsItem option;
		item("c")->paint(&painter, &option, widget);
		painter.end();
		QImage blank(image.size(), image.format());
		blank.fill(Qt::white);
		QRect mark = state("c")->collapseMark().translated(-rect.topLeft()).toRect();
		return image.copy(mark) != blank.copy(mark);
	};
	QVERIFY(drawn(&view));
	QVERIFY(!drawn(nullptr));
	model->setInspected(true);
	QVERIFY(!drawn(&view));
	click(minus);
	QVERIFY(!state("c")->isCollapsed());
	model->setInspected(false);

	// inside the header, whatever its height
	QVERIFY(state("c")->collapseMark().bottom() <= state("c")->rect().top() + state("c")->contentInset().top());
	QVERIFY(collapse("c"));
	QVERIFY(drawn(nullptr));
}

void TestCollapse::test_drop()
{
	// EDIT-COLL-11: a state dropped on the collapsed one stays in the collection around it, apart
	const Cyberiada::Element* machine = model->idToElement("c")->get_parent();
	QPointF grab = item("b")->sceneBoundingRect().center() + QPointF(0, 30);
	QPointF over = item("c")->sceneBoundingRect().center() + QPointF(60, 30);
	drag({grab, grab - QPointF(50, 0), over});
	QCOMPARE(model->idToElement("b")->get_parent(), machine);
	QVERIFY(!item("b")->sceneBoundingRect().intersects(item("c")->sceneBoundingRect()));
	// the tree moves elements into it
	QVERIFY(model->updateParent(index("b"), "c"));
	QVERIFY(!item("b")->isVisible());
}

void TestCollapse::test_creation()
{
	// EDIT-COLL-11
	QPointF p = item("c")->sceneBoundingRect().center() + QPointF(0, 50);
	int count = scene->getMap().size();
	for (ToolType tool : {ToolType::NewState, ToolType::NewInitial, ToolType::NewComment}) {
		scene->setCurrentTool(tool);
		click(p);
	}
	QCOMPARE(scene->getMap().size(), count);
	scene->clearSelection();
	item("c")->setSelected(true);
	scene->addSMItem(Cyberiada::elementSimpleState);
	QCOMPARE(scene->getMap().size(), count);
}

void TestCollapse::test_tree_selection()
{
	// EDIT-COLL-12: the hidden element has no selected item; expanded, it gets one
	scene->slotElementSelected(index("c1"));
	QVERIFY(scene->selectedItems().isEmpty());
	QCOMPARE(scene->coverOf(model->idToElement("c1")), static_cast<CyberiadaSMEditorAbstractItem*>(state("c")));
	QCOMPARE(scene->coverOf(model->idToElement("e2")), static_cast<CyberiadaSMEditorAbstractItem*>(state("c")));
	QVERIFY(!scene->coverOf(model->idToElement("a")) && !scene->coverOf(model->idToElement("x1")));
	QVERIFY(collapse("c", false));
	QCOMPARE(scene->selectedIds(), QStringList("c1"));
	scene->slotElementSelected(index("a"));
	QCOMPARE(scene->selectedIds(), QStringList("a"));
}

void TestCollapse::test_expand_around()
{
	Cyberiada::Element* deep = model->newState(static_cast<Cyberiada::ElementCollection*>(model->idToElement("c1")),
											   "Deep", Cyberiada::Action(), Cyberiada::Rect(0, 0, 40, 20));
	Cyberiada::ID id = deep->get_id();
	QVERIFY(collapse("c1"));
	int steps = model->undoStack()->count();
	QVERIFY(model->expandAround(index(id.c_str())));
	QCOMPARE(model->undoStack()->count(), steps + 1);
	QVERIFY(item(id.c_str())->isVisible());
	QVERIFY(!model->expandAround(index(id.c_str())));
	model->undoStack()->undo();
	QVERIFY(!item("c1")->isVisible());
	QVERIFY(model->expandAround(index("e2")));
	QVERIFY(edge("e2")->isVisible());
}

void TestCollapse::test_selection_moves_up()
{
	// EDIT-COLL-12
	QVERIFY(collapse("c", false));
	scene->clearSelection();
	item("c2")->setSelected(true);
	QVERIFY(collapse("c"));
	QCOMPARE(scene->selectedIds(), QStringList("c"));
}

void TestCollapse::test_marks()
{
	// EDIT-COLL-13
	scene->setRunMarks({"c1"}, {});
	QCOMPARE(state("c")->runMarkColor(), QColor(RUN_ACTIVE_COLOR));
	QCOMPARE(state("c")->runMark(), CyberiadaSMEditorAbstractItem::runMarkNone);
	QVERIFY(collapse("c", false));
	QVERIFY(!state("c")->runMarkColor().isValid());
	QVERIFY(collapse("c"));
	QCOMPARE(state("c")->runMarkColor(), QColor(RUN_ACTIVE_COLOR));
	scene->setRunMarks({}, {});
	QVERIFY(!state("c")->runMarkColor().isValid());
	QMap<QString, CyberiadaSMEditorAbstractItem::RunMark> marks;
	marks.insert("c2", CyberiadaSMEditorAbstractItem::runMarkAdded);
	scene->setDiffMarks(marks);
	QCOMPARE(state("c")->runMarkColor(), QColor(DIFF_CHANGED_COLOR));
	marks.insert("c", CyberiadaSMEditorAbstractItem::runMarkRemoved);
	scene->setDiffMarks(marks);
	QCOMPARE(state("c")->runMarkColor(), QColor(DIFF_REMOVED_COLOR));
}

void TestCollapse::test_property()
{
	// EDIT-COLL-9: the row Collapsed
	CyberiadaSMPropertiesWidget view;
	view.setModel(model);
	auto flag = [&view](QtBoolPropertyManager** manager) -> QtProperty* {
		for (QtProperty* group : view.properties()) {
			for (QtProperty* row : group->subProperties()) {
				*manager = dynamic_cast<QtBoolPropertyManager*>(row->propertyManager());
				if (*manager) return row;
			}
		}
		return nullptr;
	};
	QtBoolPropertyManager* manager = nullptr;
	view.slotElementSelected(index("c"));
	QtProperty* row = flag(&manager);
	QVERIFY(row);
	QVERIFY(manager->value(row));
	manager->setValue(row, false);
	QVERIFY(!state("c")->isCollapsed());
	QVERIFY(collapse("c"));
	QVERIFY(manager->value(row));
	view.slotElementSelected(index("a"));
	QVERIFY(!flag(&manager));
}

void TestCollapse::test_dump()
{
	// EDIT-COLL-14
	std::ostringstream os;
	dumpScene(scene, model, os);
	QString dump = QString::fromStdString(os.str());
	QVERIFY(dump.contains("collapsed: yes"));
	QVERIFY(!dump.contains("'c1'") && !dump.contains("'e2'"));
	QVERIFY(dump.contains("'x1'") && dump.contains("'e1'"));
}

#include "l4_runner.h"
L4_TEST_MAIN("collapse", TestCollapse)
#include "l4-collapse.moc"
