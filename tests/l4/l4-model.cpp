/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process model contract test (see docs/TESTING.md, L4)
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

#include <sstream>

#include <QtTest>
#include <functional>
#include <cmath>
#include <QAbstractItemModelTester>
#include <QIcon>
#include <QMimeData>
#include "cyberiadasm_model.h"
#include "project_files.h"
#include "settings_manager.h"
#include "cyberiada_constants.h"
#include "subject_fragment.h"

class TestModel: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_load();
	void test_reload();
	void test_unsupported();
	void test_update_title();
	void test_title_rules();
	void test_actions();
	void test_event_name_unicode();
	void test_new_elements();
	void test_update_id();
	void test_reparent();
	void test_subjects();
	void test_subject_on_transition();
	void test_paste_comment_subject_ids();
	void test_read_only();
	void test_delete();
	void test_geometry_declaration();
	void test_undo_redo();
	void test_move_subjects();
	void test_reparent_free_slot();
	void test_paste_free_slot();
	void test_paste_grows_packed_parent();
	void test_paste_internal_transition();
	void test_paste_self_loop_auto_routes();
	void test_snap_to_grid();
	void test_undo_reset();
	void test_reconstruct_geometry();
	void test_recover_loose_endpoint();
	void test_recover_keeps_corner_endpoint();
	void test_resize_parent_holds_children();
	void test_sm_not_drawn_mark();
	void test_tree_drag_flags();
	void test_grow_holds_rect_children();
	void test_retarget_refuses_cross_machine();
	void test_reparent_across_machines_reconciles_transitions();
	void test_move_within_parent_maintains_containment();
	void test_unique_machine_name();
	void test_submachine_point_rename_guarded();
	void test_new_submachine_state_clears_siblings();
	void test_fragment_one_field();
	void test_fragment_reconcile();

private:
	static bool rectsOverlap(const Cyberiada::Rect& a, const Cyberiada::Rect& b);
	QModelIndex indexOf(const char* id);
	QString documentDump();
	CyberiadaSMModel* model;
	QAbstractItemModelTester* tester;
};

QModelIndex TestModel::indexOf(const char* id)
{
	return model->elementToIndex(model->idToElement(id));
}

QString TestModel::documentDump()
{
	std::ostringstream os;
	os << *static_cast<const Cyberiada::Element*>(model->rootDocument());
	return QString(os.str().c_str());
}

void TestModel::initTestCase()
{
	model = new CyberiadaSMModel(this);
	// the tester checks the model invariants and the signal legality
	// through every reset and mutation below
	tester = new QAbstractItemModelTester(
		model, QAbstractItemModelTester::FailureReportingMode::QtTest, this);
}

void TestModel::test_load()
{
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	QVERIFY(model->rootIndex().isValid());
	QVERIFY(model->documentIndex().isValid());
	QVERIFY(model->firstSMIndex().isValid());
	// the state machine: 2 top children (node-0 + 3 edges attached to it)
	QCOMPARE(model->rowCount(model->firstSMIndex()), 5);
	QModelIndex state = indexOf("node-0-0-1");
	QVERIFY(state.isValid());
	QVERIFY(model->isStateIndex(state));
	QVERIFY(!model->data(state, Qt::DisplayRole).toString().isEmpty());
}

void TestModel::test_reload()
{
	// a second load resets the model cleanly
	QVERIFY(model->loadDocument("diagrams/hierarchy.graphml"));
	QVERIFY(model->idToElement("n0::n1::n0"));
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	QVERIFY(model->idToElement("node-0-0-1"));
}

void TestModel::test_update_title()
{
	QModelIndex state = indexOf("node-0-0-1");
	QSignalSpy spy(model, &CyberiadaSMModel::dataChanged);
	QVERIFY(model->updateTitle(state, "Renamed"));
	QCOMPARE(spy.count(), 1);
	QCOMPARE(model->data(state, Qt::DisplayRole).toString(), QString("Renamed"));
}

void TestModel::test_title_rules()
{
	// the states of one level are told apart by name: an empty or a taken
	// name is refused without a signal; the vertices carry no name
	QModelIndex state = indexOf("node-0-0-1");
	QSignalSpy spy(model, &CyberiadaSMModel::dataChanged);
	QVERIFY(!model->updateTitle(state, ""));
	QVERIFY(!model->updateTitle(state, "  "));
	QVERIFY(!model->updateTitle(state, "node 0-0-2"));
	QCOMPARE(spy.count(), 0);
	QVERIFY(model->updateTitle(state, "NODE 0-0-2"));
	QVERIFY(model->updateTitle(state, "Renamed"));
	QCOMPARE(spy.count(), 2);
	QVERIFY(model->updateTitle(indexOf("node-0-0-0"), ""));
}

void TestModel::test_actions()
{
	QModelIndex state = indexOf("node-0-0-2");
	QSignalSpy spy(model, &CyberiadaSMModel::dataChanged);
	QVERIFY(model->newAction(state, Cyberiada::actionEntry, "", "", "init()"));
	QVERIFY(model->updateAction(state, 0, "", "ready", "start()"));
	QVERIFY(model->deleteAction(state, 0));
	QCOMPARE(spy.count(), 3);
	const Cyberiada::State* s =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-0-2"));
	QVERIFY(!s->has_actions());

	// a multiline behaviour is kept, but blank lines cannot be stored: they
	// separate the action blocks in the document text format
	QVERIFY(model->newAction(state, Cyberiada::actionEntry, "", "", "a();\n\nb();"));
	QCOMPARE(QString(s->get_actions()[0].get_behavior().c_str()), QString("a();\nb();"));
	QVERIFY(model->updateAction(state, 0, "", "", "\n  x();\n\n\ny();  "));
	QCOMPARE(QString(s->get_actions()[0].get_behavior().c_str()), QString("x();\ny();"));
	QVERIFY(model->deleteAction(state, 0));
}

void TestModel::test_event_name_unicode()
{
	// event names may use any script's letters (Cyrillic), not only ASCII
	QModelIndex state = indexOf("node-0-0-2");
	const Cyberiada::State* s =
		static_cast<const Cyberiada::State*>(model->idToElement("node-0-0-2"));

	// an internal transition (a state action) with a Cyrillic event name
	QVERIFY(model->newAction(state, Cyberiada::actionTransition,
							 QString::fromUtf8("ТАЙМЕР"), "", QString::fromUtf8("код()")));
	QCOMPARE(QString::fromUtf8(s->get_actions()[0].get_trigger().c_str()),
			 QString::fromUtf8("ТАЙМЕР"));
	QVERIFY(model->deleteAction(state, 0));

	// a stray non-word character is still refused (the grammar still applies)
	QVERIFY(!model->newAction(state, Cyberiada::actionTransition, "a:b", "", ""));

	// an edge transition with a Cyrillic event name
	Cyberiada::StateMachine* sm = model->rootDocument()->get_state_machines().front();
	QVERIFY(sm);
	Cyberiada::Element* src = model->idToElement("node-0-0-1");
	Cyberiada::Element* tgt = model->idToElement("node-0-0-2");
	QVERIFY(src && tgt);
	Cyberiada::Transition* t = model->newTransition(sm, Cyberiada::transitionExternal, src, tgt,
													Cyberiada::Action());
	QVERIFY(t);
	QModelIndex ti = model->elementToIndex(t);
	QVERIFY(model->updateAction(ti, 0, QString::fromUtf8("ВКЛ"), "", ""));
	QCOMPARE(QString::fromUtf8(t->get_action().get_trigger().c_str()), QString::fromUtf8("ВКЛ"));
	QVERIFY(model->deleteElement(ti));
}

void TestModel::test_new_elements()
{
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("node-0"));
	QVERIFY(parent);
	QSignalSpy spy(model, &CyberiadaSMModel::rowsInserted);
	Cyberiada::State* s = model->newState(parent, "Fresh");
	QVERIFY(s);
	QCOMPARE(spy.count(), 1);
	QModelIndex idx = model->elementToIndex(s);
	QVERIFY(idx.isValid());
	QCOMPARE(model->indexToElement(idx), s);
}

void TestModel::test_update_id()
{
	// the transition endpoints must follow the renamed state id
	QModelIndex state = indexOf("node-0-0-1");
	QSignalSpy spy(model, &CyberiadaSMModel::dataChanged);
	QVERIFY(model->updateID(state, "central"));
	QVERIFY(spy.count() >= 1);
	QVERIFY(model->idToElement("central"));
	QVERIFY(!model->idToElement("node-0-0-1"));
	const Cyberiada::Transition* t =
		static_cast<const Cyberiada::Transition*>(model->idToElement("edge-0"));
	QVERIFY(t);
	QCOMPARE(t->source_element_id(), Cyberiada::ID("central"));
	QCOMPARE(t->target_element_id(), Cyberiada::ID("central"));
	QVERIFY(model->updateID(indexOf("central"), "node-0-0-1"));
}

void TestModel::test_reparent()
{
	QVERIFY(model->updateParent(indexOf("node-0-1"), "node-0-0"));
	const Cyberiada::Element* moved = model->idToElement("node-0-1");
	QVERIFY(moved);
	QCOMPARE(moved->get_parent()->get_id(), Cyberiada::ID("node-0-0"));
}

void TestModel::test_subjects()
{
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("node-0"));
	Cyberiada::Comment* c = model->newComment(parent, "A note");
	QVERIFY(c);
	QModelIndex comment = model->elementToIndex(c);
	QSignalSpy spy(model, &CyberiadaSMModel::dataChanged);
	QVERIFY(model->newCommentSubject(comment, model->idToElement("node-0-0-2"),
									 Cyberiada::commentSubjectElement, QString()));
	QCOMPARE(c->get_subjects().size(), (size_t)1);
	QVERIFY(model->deleteCommentSubject(comment, 0));
	QVERIFY(!c->has_subjects());
	QCOMPARE(spy.count(), 2);
}

void TestModel::test_subject_on_transition()
{
	Cyberiada::StateMachine* sm = static_cast<Cyberiada::StateMachine*>(
		model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::Comment* c = model->newComment(sm, "A note on the transition");
	QVERIFY(c);
	// the transitions stay the last children, so the comment goes before them
	QCOMPARE(sm->get_children().back()->get_type(), Cyberiada::elementTransition);
	QVERIFY(model->elementToIndex(c).row() < model->rowCount(model->firstSMIndex()) - 1);
	Cyberiada::Element* t = model->idToElement("edge-2");
	QVERIFY(t);
	QVERIFY(model->newCommentSubject(model->elementToIndex(c), t,
									 Cyberiada::commentSubjectElement, QString()));
	QCOMPARE(c->get_subjects().size(), (size_t)1);
	QCOMPARE(c->get_subjects().front().get_element()->get_id(), Cyberiada::ID("edge-2"));
	// a transition has no name (CGML-8.5-4): a name fragment is refused, a data
	// fragment of its label (edge-2 triggers 'LABEL') is accepted
	QVERIFY(!model->newCommentSubject(model->elementToIndex(c), t, Cyberiada::commentSubjectName, "LABEL"));
	QVERIFY(model->newCommentSubject(model->elementToIndex(c), t, Cyberiada::commentSubjectData, "LABEL"));
	// deleting the transition strips the subject pointing at it
	QVERIFY(model->deleteElement(model->elementToIndex(t)));
	QVERIFY(!c->has_subjects());
}

// every comment subject-link id in a subtree, for the uniqueness check
static void collectSubjectIds(const Cyberiada::Element* e, QStringList& ids)
{
	if (e->get_type() == Cyberiada::elementComment || e->get_type() == Cyberiada::elementFormalComment) {
		const std::vector<Cyberiada::CommentSubject>& subs =
			static_cast<const Cyberiada::Comment*>(e)->get_subjects();
		for (size_t i = 0; i < subs.size(); i++) ids << QString::fromStdString(subs[i].get_id());
	}
	if (const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(e)) {
		Cyberiada::ConstElementList ch = c->get_children();
		for (Cyberiada::ConstElementList::const_iterator i = ch.begin(); i != ch.end(); ++i)
			collectSubjectIds(*i, ids);
	}
}

void TestModel::test_paste_comment_subject_ids()
{
	// pasting a composite that holds a comment with a subject link gives the copy
	// fresh subject-link edge ids and leaves the original's untouched, so a strict
	// reload does not reject a duplicate edge id (polygon P-13)
	Cyberiada::StateMachine* sm = static_cast<Cyberiada::StateMachine*>(
		model->indexToElement(model->firstSMIndex()));
	QVERIFY(sm);
	Cyberiada::State* comp = model->newState(sm, "Comp", Cyberiada::Action(),
											 Cyberiada::Rect(-500, -400, 300, 220));
	Cyberiada::State* child = model->newState(comp, "Child", Cyberiada::Action(),
											  Cyberiada::Rect(0, 0, 120, 80));
	Cyberiada::Comment* note = model->newComment(comp, "note");
	QVERIFY(comp && child && note);
	QVERIFY(model->newCommentSubject(model->elementToIndex(note), child,
									 Cyberiada::commentSubjectElement, QString()));
	QCOMPARE(note->get_subjects().size(), (size_t)1);
	Cyberiada::ID origId = note->get_subjects()[0].get_id();

	QVERIFY(model->pasteElement(sm, comp) != NULL);

	// the original's subject link is unchanged; across the document every subject
	// link id is unique (no duplicate edge the strict loader would reject)
	QCOMPARE(note->get_subjects().size(), (size_t)1);
	QCOMPARE(note->get_subjects()[0].get_id(), origId);
	QCOMPARE(QString::fromStdString(note->get_subjects()[0].get_element()->get_id()),
			 QString::fromStdString(child->get_id()));
	QStringList ids;
	collectSubjectIds(model->rootDocument(), ids);
	QCOMPARE(ids.size(), 2);
	QSet<QString> unique;
	for (int i = 0; i < ids.size(); i++) unique.insert(ids.at(i));
	QCOMPARE(unique.size(), ids.size());
}

// a state "Moving" with entry/ motor.on() and TIMEOUT [count > 3] / stop(), a
// transition EV [g] / beh(), a comment "Check the sensor" and a note to link
struct FragmentFixture {
	Cyberiada::State* state = nullptr;
	Cyberiada::Element* transition = nullptr;
	Cyberiada::Comment* other = nullptr;
	Cyberiada::Comment* note = nullptr;
	int internal = -1;
};

static bool setupFragments(CyberiadaSMModel* model, FragmentFixture& f)
{
	if (!model->loadDocument("diagrams/geometry.graphml")) return false;
	f.state = static_cast<Cyberiada::State*>(model->idToElement("node-0-0-2"));
	f.transition = model->idToElement("edge-2");
	QModelIndex si = model->elementToIndex(f.state);
	if (!model->updateTitle(si, "Moving") ||
		!model->newAction(si, Cyberiada::actionEntry, QString(), QString(), "motor.on()") ||
		!model->newAction(si, Cyberiada::actionTransition, "TIMEOUT", "count > 3", "stop()") ||
		!model->updateAction(model->elementToIndex(f.transition), 0, "EV", "g", "beh()")) return false;
	f.internal = int(f.state->get_actions().size()) - 1;
	Cyberiada::ElementCollection* parent = static_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0"));
	f.other = model->newComment(parent, "Check the sensor");
	f.note = model->newComment(parent, "A note");
	return f.other && f.note;
}

void TestModel::test_fragment_one_field()
{
	// a fragment lies inside one field: the name, an event, a guard, a behaviour
	// or a body - as the strict reading checks (EDIT-STRUCT-12)
	FragmentFixture f;
	QVERIFY(setupFragments(model, f));
	const Cyberiada::CommentSubjectType N = Cyberiada::commentSubjectName, D = Cyberiada::commentSubjectData;
	QVERIFY(model->subjectAllowed(f.note, f.state, N, "Mov"));
	QVERIFY(!model->subjectAllowed(f.note, f.state, N, "motor"));
	QVERIFY(model->subjectAllowed(f.note, f.state, D, "motor.on"));
	QVERIFY(model->subjectAllowed(f.note, f.state, D, "count > 3"));
	QVERIFY(model->subjectAllowed(f.note, f.state, D, "stop()"));
	QVERIFY(!model->subjectAllowed(f.note, f.state, D, "TIMEOUT [count"));
	QVERIFY(!model->subjectAllowed(f.note, f.state, D, "entry/"));
	QVERIFY(!model->subjectAllowed(f.note, f.state, D, "/ stop"));
	QVERIFY(!model->subjectAllowed(f.note, f.state, D, QString()));
	// a transition has no name (CGML-8.5-4): a name fragment is refused, a data
	// fragment of its label is accepted
	QVERIFY(!model->subjectAllowed(f.note, f.transition, N, "EV"));
	QVERIFY(model->subjectAllowed(f.note, f.transition, D, "EV"));
	QVERIFY(model->subjectAllowed(f.note, f.transition, D, "beh"));
	QVERIFY(!model->subjectAllowed(f.note, f.transition, D, "EV [g"));
	QVERIFY(model->subjectAllowed(f.note, f.other, D, "sensor"));
	QVERIFY(!model->subjectAllowed(f.note, f.other, N, "sensor"));
	// the first occurrence in the search order is the commented one
	SubjectFragment::Place p = SubjectFragment::locate(f.state, D, "o");
	QVERIFY(p.found());
	QCOMPARE(p.field.kind, SubjectFragment::fieldBehaviour);
	QCOMPARE(p.field.text, QString("motor.on()"));
	QCOMPARE(p.offset, 1);
	p = SubjectFragment::locate(f.state, D, "T");
	QCOMPARE(p.field.kind, SubjectFragment::fieldTrigger);
	QCOMPARE(p.field.action, f.internal);
	QCOMPARE(SubjectFragment::defaultFragment(f.state, D), QString("motor.on()"));
	QCOMPARE(SubjectFragment::defaultFragment(f.transition, N), QString());
	QCOMPARE(SubjectFragment::defaultFragment(f.transition, D), QString("EV"));
	// the drawn texts place the fields where the items show them
	SubjectFragment::DrawnAction d = SubjectFragment::stateAction(f.state->get_actions().at(size_t(f.internal)));
	QCOMPARE(d.text, QString("TIMEOUT [count > 3] / stop()"));
	QCOMPARE(d.text.mid(d.guard, 9), QString("count > 3"));
	QCOMPARE(d.text.mid(d.behaviour), QString("stop()"));
	d = SubjectFragment::transitionLabel(static_cast<Cyberiada::Transition*>(f.transition)->get_action());
	QCOMPARE(d.text, QString("EV [g] / beh()"));
	QCOMPARE(d.text.mid(d.guard, 1), QString("g"));
	QCOMPARE(d.text.mid(d.behaviour), QString("beh()"));
}

void TestModel::test_fragment_reconcile()
{
	// an edit that drops a fragment turns the subject into an element one in the
	// same undo step, keeping its id and source point (EDIT-STRUCT-13)
	FragmentFixture f;
	QVERIFY(setupFragments(model, f));
	QModelIndex ni = model->elementToIndex(f.note);
	QModelIndex si = model->elementToIndex(f.state);
	QVERIFY(model->newCommentSubject(ni, f.state, Cyberiada::commentSubjectData, "stop()",
									 Cyberiada::Point(10, 0)));
	QVERIFY(model->newCommentSubject(ni, f.state, Cyberiada::commentSubjectName, "Mov"));
	QVERIFY(model->newCommentSubject(ni, f.other, Cyberiada::commentSubjectData, "sensor"));
	Cyberiada::ID id = f.note->get_subjects().at(0).get_id();
	QSignalSpy spy(model, &CyberiadaSMModel::dataChanged);
	// a kept fragment stays
	QVERIFY(model->updateAction(si, f.internal, "TIMEOUT", "count > 4", "stop(); log()"));
	QCOMPARE(f.note->get_subjects().at(0).get_type(), Cyberiada::commentSubjectData);
	int steps = model->undoStack()->count();
	QVERIFY(model->updateAction(si, f.internal, "TIMEOUT", "count > 4", "halt()"));
	QCOMPARE(model->undoStack()->count(), steps + 1);
	{
		const Cyberiada::CommentSubject& s = f.note->get_subjects().at(0);
		QCOMPARE(s.get_type(), Cyberiada::commentSubjectElement);
		QCOMPARE(s.get_element(), static_cast<const Cyberiada::Element*>(f.state));
		QCOMPARE(s.get_id(), id);
		QVERIFY(s.has_geometry_source_point());
		QCOMPARE(s.get_geometry_source_point().x, 10.0);
	}
	QVERIFY(spy.count() >= 2);   // the state and the comment
	// the undo brings the fragment back with the text; it re-creates the
	// elements, so they are fetched again by id
	QString noteId = QString::fromStdString(f.note->get_id());
	QString otherId = QString::fromStdString(f.other->get_id());
	model->undoStack()->undo();
	f.note = static_cast<Cyberiada::Comment*>(model->idToElement(noteId));
	f.other = static_cast<Cyberiada::Comment*>(model->idToElement(otherId));
	f.state = static_cast<Cyberiada::State*>(model->idToElement("node-0-0-2"));
	QVERIFY(f.note && f.other && f.state);
	QCOMPARE(f.note->get_subjects().size(), size_t(3));
	QCOMPARE(f.note->get_subjects().at(0).get_type(), Cyberiada::commentSubjectData);
	QCOMPARE(QString::fromStdString(f.note->get_subjects().at(0).get_fragment()), QString("stop()"));
	ni = model->elementToIndex(f.note);
	si = model->elementToIndex(f.state);
	// a rename, a deleted action and a comment body do the same
	QVERIFY(model->updateTitle(si, "Idle"));
	QCOMPARE(f.note->get_subjects().at(1).get_type(), Cyberiada::commentSubjectElement);
	QVERIFY(model->deleteAction(si, f.internal));
	QCOMPARE(f.note->get_subjects().at(0).get_type(), Cyberiada::commentSubjectElement);
	QVERIFY(model->updateCommentBody(model->elementToIndex(f.other), "Check it"));
	QCOMPARE(f.note->get_subjects().at(2).get_type(), Cyberiada::commentSubjectElement);
}

void TestModel::test_unsupported()
{
	// a diagram the editor would damage is refused by the name of its state, the open
	// document stays (EDIT-IO-10)
	const QString before = documentDump();
	QVERIFY(!model->loadDocument("diagrams/do-activity.graphml"));
	QVERIFY2(model->loadError().contains("the do activity of the state 'Idle'"), qPrintable(model->loadError()));
	QVERIFY(!model->loadDocument("diagrams/two-regions.graphml"));
	QVERIFY2(model->loadError().contains("several regions of the state 'Parallel'"), qPrintable(model->loadError()));
	QCOMPARE(documentDump(), before);
	QVERIFY(ProjectFiles::readDocument("diagrams/two-regions.graphml").isNull());
}

void TestModel::test_read_only()
{
	// a read-only document refuses every mutation, so an editing handler missing
	// the check still cannot damage the file (EDIT-MODE-4, EDIT-INSPECT-1)
	QModelIndex state = indexOf("node-0");
	QVERIFY(state.isValid());
	QVERIFY(model->flags(state) & Qt::ItemIsEditable);

	// an inspected document is read-only as well
	model->setInspected(true);
	QVERIFY(model->readOnly() && model->readOnlyDocument());
	model->setInspected(false);
	QVERIFY(!model->readOnly());

	model->setReadOnlyFlag(true);
	QVERIFY(model->readOnly());
	QString before = documentDump();

	QVERIFY(!model->updateTitle(state, "Renamed"));
	QVERIFY(!model->updateID(state, "node-renamed"));
	QVERIFY(!model->updateGeometry(state, Cyberiada::Rect(0, 0, 10, 10)));
	QVERIFY(!model->updateCommentBody(state, "text"));
	QVERIFY(!model->newAction(state, Cyberiada::actionEntry, "entry", "", "act();"));
	QVERIFY(!model->deleteAction(state, 0));
	QVERIFY(!model->deleteElement(state));
	QVERIFY(!model->newState(static_cast<Cyberiada::ElementCollection*>(
								 model->idToElement("node-0")), "Fresh"));
	QVERIFY(!model->newComment(static_cast<Cyberiada::ElementCollection*>(
								   model->idToElement("node-0")), "A note"));
	QVERIFY(!model->newStateMachine("Another"));
	QVERIFY(!model->setData(state, "Renamed", Qt::EditRole));

	// the tree is locked as well: nothing is renamed or dragged in place
	Qt::ItemFlags f = model->flags(state);
	QVERIFY(!(f & Qt::ItemIsEditable));
	QVERIFY(!(f & Qt::ItemIsDragEnabled));
	QVERIFY(!(f & Qt::ItemIsDropEnabled));
	QVERIFY(f & Qt::ItemIsSelectable);

	QCOMPARE(documentDump(), before);

	model->setReadOnlyFlag(false);
	QVERIFY(!model->readOnly());
	QString title = QString(model->idToElement("node-0")->get_name().c_str());
	QVERIFY(model->updateTitle(state, "Renamed"));
	QVERIFY(model->updateTitle(state, title));
	QCOMPARE(documentDump(), before);
	QVERIFY(model->flags(state) & Qt::ItemIsEditable);
}

void TestModel::test_delete()
{
	// a comment subject pointing at the doomed state is stripped and the
	// attached transitions are removed with the state
	Cyberiada::Comment* c = static_cast<Cyberiada::Comment*>(
		model->newComment(static_cast<Cyberiada::ElementCollection*>(
							  model->idToElement("node-0")), "Doomed note"));
	QVERIFY(model->newCommentSubject(model->elementToIndex(c),
									 model->idToElement("node-0-0-1"),
									 Cyberiada::commentSubjectElement, QString()));
	QSignalSpy spy(model, &CyberiadaSMModel::rowsRemoved);
	QVERIFY(model->deleteElement(indexOf("node-0-0-1")));
	QVERIFY(spy.count() >= 1);
	QVERIFY(!model->idToElement("node-0-0-1"));
	QVERIFY(!model->idToElement("edge-0"));
	QVERIFY(!model->idToElement("edge-1"));
	QVERIFY(!c->has_subjects());
}

void TestModel::test_geometry_declaration()
{
	// the written document declares the geometry the editor writes: full,
	// or none when the geometry is skipped; the parameter is edited as well
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QString path = dir.filePath("declared.graphml");
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	const Cyberiada::DocumentMetainformation& meta = model->rootDocument()->meta();
	QCOMPARE(meta.get_geometry(), Cyberiada::geometryDeclarationAbsent);

	model->saveAsDocument(path, Cyberiada::formatCyberiada10, true);
	QCOMPARE(meta.get_geometry(), Cyberiada::geometryDeclarationFull);
	model->saveAsDocument(path, Cyberiada::formatCyberiada10, true, true, false, false, false);
	QCOMPARE(meta.get_geometry(), Cyberiada::geometryDeclarationNone);

	// the declaration survives the file
	CyberiadaSMModel written(this);
	QVERIFY(written.loadDocument(path));
	QCOMPARE(written.rootDocument()->meta().get_geometry(), Cyberiada::geometryDeclarationNone);

	QModelIndex doc = model->documentIndex();
	QVERIFY(model->updateMetainformation(doc, CYBERIADA_META_GEOMETRY, CYBERIADA_META_GEOM_SHORT));
	QCOMPARE(meta.get_geometry(), Cyberiada::geometryDeclarationShort);
	QVERIFY(!model->updateMetainformation(doc, CYBERIADA_META_GEOMETRY, "wide"));
	QVERIFY(model->updateMetainformation(doc, CYBERIADA_META_GEOMETRY, ""));
	QCOMPARE(meta.get_geometry(), Cyberiada::geometryDeclarationAbsent);
	QVERIFY(meta.get_string(CYBERIADA_META_GEOMETRY).empty());
}

void TestModel::test_recover_loose_endpoint()
{
	// a loaded transition endpoint that sits off its state's border is snapped back
	// onto it (EDIT-EDGE-1 recovery on load); inspect mode keeps the stored geometry
	QTemporaryDir dir; QVERIFY(dir.isValid());
	QString path = dir.filePath("loose.graphml");
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	// node-0-0-1 is 300x150 (half-extents 150x75); shove edge-2's source point far
	// past the right border, save it loose, then reload
	QModelIndex e2 = model->elementToIndex(model->idToElement("edge-2"));
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("edge-2"));
	Cyberiada::Point tp = t->has_geometry_target_point() ? t->get_target_point() : Cyberiada::Point();
	QVERIFY(model->updateGeometry(e2, Cyberiada::Point(300, 0), tp));
	model->saveAsDocument(path, Cyberiada::formatCyberiada10, true);

	CyberiadaSMModel reloaded(this);
	QVERIFY(reloaded.loadDocument(path));
	const Cyberiada::Transition* rt = static_cast<const Cyberiada::Transition*>(reloaded.idToElement("edge-2"));
	QVERIFY(rt && rt->has_geometry_source_point());
	Cyberiada::Point sp = rt->get_source_point();
	QVERIFY(qAbs(sp.x) <= 150.0 + 0.01 && qAbs(sp.y) <= 75.0 + 0.01);                 // inside the half-extents
	QVERIFY(qAbs(qAbs(sp.x) - 150.0) < 0.01 || qAbs(qAbs(sp.y) - 75.0) < 0.01);       // and on an edge

	// an inspected document is exempt: the loose point is shown as stored
	CyberiadaSMModel inspected(this);
	inspected.setInspected(true);
	QVERIFY(inspected.loadDocument(path));
	const Cyberiada::Transition* it = static_cast<const Cyberiada::Transition*>(inspected.idToElement("edge-2"));
	QVERIFY(it && qAbs(it->get_source_point().x - 300.0) < 0.01);

	// leaving the inspection recovers it as a load does, with no undo step (EDIT-INSPECT-4)
	inspected.leaveInspection();
	QVERIFY(!inspected.inspected() && !inspected.readOnly());
	it = static_cast<const Cyberiada::Transition*>(inspected.idToElement("edge-2"));
	QVERIFY(it && it->has_geometry_source_point());
	Cyberiada::Point lp = it->get_source_point();
	QVERIFY(qAbs(qAbs(lp.x) - 150.0) < 0.01 || qAbs(qAbs(lp.y) - 75.0) < 0.01);
	QCOMPARE(inspected.undoStack()->count(), 0);
}

void TestModel::test_recover_keeps_corner_endpoint()
{
	// an endpoint on a rounded corner of a state is on its border: a reload keeps
	// it on the arc instead of snapping it to the sharp corner (EDIT-EDGE-1/15)
	QTemporaryDir dir; QVERIFY(dir.isValid());
	QString path = dir.filePath("corner.graphml");
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	// node-0-0-1 is 300x150: its bottom right arc is centred at (140, 65)
	QModelIndex e2 = model->elementToIndex(model->idToElement("edge-2"));
	const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(model->idToElement("edge-2"));
	Cyberiada::Point tp = t->has_geometry_target_point() ? t->get_target_point() : Cyberiada::Point();
	double c = ROUNDED_RECT_RADIUS * std::sqrt(0.5);
	Cyberiada::Point corner(150.0 - ROUNDED_RECT_RADIUS + c, 75.0 - ROUNDED_RECT_RADIUS + c);
	QVERIFY(model->updateGeometry(e2, corner, tp));
	model->saveAsDocument(path, Cyberiada::formatCyberiada10, true);

	CyberiadaSMModel reloaded(this);
	QVERIFY(reloaded.loadDocument(path));
	const Cyberiada::Transition* rt = static_cast<const Cyberiada::Transition*>(reloaded.idToElement("edge-2"));
	QVERIFY(rt && rt->has_geometry_source_point());
	QVERIFY(qAbs(rt->get_source_point().x - corner.x) < 0.01);
	QVERIFY(qAbs(rt->get_source_point().y - corner.y) < 0.01);
}

void TestModel::test_resize_parent_holds_children()
{
	// a composite resized through the model (the move verb) may not shrink below its
	// children; it grows back to contain them, never leaving one outside (EDIT-NODE-1)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* parent =
		static_cast<Cyberiada::ElementCollection*>(model->idToElement("node-0-0"));
	QVERIFY(parent);
	// shrink node-0-0 (600x150-ish, holding node-0-0-2 out at x=225) to a tiny box
	Cyberiada::Rect pr = parent->get_geometry_rect();
	QVERIFY(model->updateGeometry(model->elementToIndex(parent), Cyberiada::Rect(pr.x, pr.y, 40, 40)));

	Cyberiada::Rect grown = parent->get_geometry_rect();
	QVERIFY(grown.width > 40.0 && grown.height > 40.0);          // grew back
	// every child sits inside the (grown) parent half-extents
	const Cyberiada::ElementList& kids = parent->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); ++i) {
		Cyberiada::ElementCollection* cc = dynamic_cast<Cyberiada::ElementCollection*>(*i);
		if (!cc || !cc->has_rect_geometry()) continue;
		Cyberiada::Rect cr = cc->get_geometry_rect();
		if (!cr.valid) continue;
		QVERIFY(qAbs(cr.x) + cr.width / 2.0 <= grown.width / 2.0 + 1.5);
		QVERIFY(qAbs(cr.y) + cr.height / 2.0 <= grown.height / 2.0 + 1.5);
	}
}

void TestModel::test_undo_redo()
{
	// every mutation is one undo step that brings the exact document back;
	// the elements are re-resolved by id, the restore replaces them all
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	QUndoStack* stack = model->undoStack();
	QCOMPARE(stack->count(), 0);
	QVERIFY(stack->isClean());

	QString d0 = documentDump();
	QVERIFY(model->updateTitle(indexOf("node-0-1"), "Undone"));
	QString d1 = documentDump();
	QVERIFY(d1 != d0);
	QCOMPARE(stack->count(), 1);
	QVERIFY(!stack->isClean());
	stack->undo();
	QCOMPARE(documentDump(), d0);
	// the file identity survives the restore
	QCOMPARE(QString(model->rootDocument()->get_file_path().c_str()), QString("diagrams/geometry.graphml"));
	QCOMPARE(int(model->rootDocument()->get_file_format()), int(Cyberiada::formatCyberiada10));
	stack->redo();
	QCOMPARE(documentDump(), d1);

	// a refused mutation pushes nothing
	QVERIFY(!model->updateTitle(indexOf("node-0-1"), ""));
	QCOMPARE(stack->count(), 1);

	// a bracketed gesture is one step whatever it writes
	model->beginUndoStep("gesture");
	QVERIFY(model->updateGeometry(indexOf("node-0-1"), Cyberiada::Rect(390, 15, 150, 150)));
	QVERIFY(model->updateGeometry(indexOf("node-0-1"), Cyberiada::Rect(400, 25, 150, 150)));
	QVERIFY(model->updateGeometry(indexOf("node-0-1"), Cyberiada::Rect(410, 35, 160, 160)));
	model->endUndoStep();
	QCOMPARE(stack->count(), 2);
	stack->undo();
	QCOMPARE(documentDump(), d1);
	stack->redo();

	// the structural mutations: each restores exactly
	struct Case { const char* name; std::function<bool()> run; };
	QList<Case> cases = {
		{"delete a state with its transitions", [&]() { return model->deleteElement(indexOf("node-0-0-1")); }},
		{"reparent", [&]() { return model->updateParent(indexOf("node-0-1"), "node-0-0"); }},
		{"new state", [&]() { return model->newState(static_cast<Cyberiada::ElementCollection*>(
			model->idToElement("node-0")), "Fresh", Cyberiada::Action(), Cyberiada::Rect(0, 0, 100, 50)) != NULL; }},
		{"new action", [&]() { return model->newAction(indexOf("node-0-0-2"), Cyberiada::actionEntry, "", "", "in()"); }},
		{"update action", [&]() { return model->updateAction(indexOf("node-0-0-2"), 0, "", "", "out()"); }},
		{"delete action", [&]() { return model->deleteAction(indexOf("node-0-0-2"), 0); }},
		{"id", [&]() { return model->updateID(indexOf("node-0-1"), "renamed-id"); }},
		{"metainformation", [&]() { return model->updateMetainformation(model->documentIndex(), "name", "undone"); }},
	};
	for (const Case& c : cases) {
		QString before = documentDump();
		int steps = stack->count();
		QVERIFY2(c.run(), c.name);
		QString after = documentDump();
		QVERIFY2(after != before, c.name);
		QVERIFY2(stack->count() > steps, c.name);
		while (stack->count() > steps && stack->canUndo() && stack->index() > steps) stack->undo();
		QVERIFY2(documentDump() == before, c.name);
		while (stack->canRedo()) stack->redo();
		QString redone = documentDump();
		if (redone != after) {
			int at = 0;
			while (at < redone.size() && at < after.size() && redone[at] == after[at]) at++;
			qWarning() << c.name << "differs at" << at
					   << "\n  after:" << after.mid(qMax(0, at - 60), 160)
					   << "\n  redone:" << redone.mid(qMax(0, at - 60), 160);
		}
		QVERIFY2(redone == after, c.name);
	}

	// the clean state follows the save
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	model->saveAsDocument(dir.filePath("undo.graphml"), Cyberiada::formatCyberiada10);
	QVERIFY(stack->isClean());
	QVERIFY(model->updateTitle(indexOf("node-0-0-2"), "Dirty"));
	QVERIFY(!stack->isClean());
	stack->undo();
	QVERIFY(stack->isClean());
}

void TestModel::test_reconstruct_geometry()
{
	// reconstruction strips and rebuilds the whole geometry as one atomic undo
	// step; the structure (ids, kinds, nesting) is untouched
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	QUndoStack* stack = model->undoStack();
	QCOMPARE(stack->count(), 0);

	QString before = documentDump();
	QVERIFY(model->reconstructGeometry());
	QString after = documentDump();
	QVERIFY(after != before);                 // the geometry was rebuilt
	QCOMPARE(stack->count(), 1);              // exactly one undo step
	QVERIFY(indexOf("node-0-0-0").isValid()); // the elements survive, resolvable by id
	QVERIFY(indexOf("node-0-0-1").isValid());

	stack->undo();
	QCOMPARE(documentDump(), before);         // atomic restore of the old layout
	stack->redo();
	QCOMPARE(documentDump(), after);
}

void TestModel::test_move_subjects()
{
	// a comment outside a subtree points into it; reparenting copies the
	// subtree and frees the original, and the subject follows the copy
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("G"));
	Cyberiada::Comment* note = model->newComment(sm, "Into the subtree", Cyberiada::Rect(0, 0, 100, 40));
	QVERIFY(note);
	QString note_id = QString(note->get_id().c_str());
	Cyberiada::Element* inner = model->idToElement("node-0-0-1");
	QVERIFY(model->newCommentSubject(model->elementToIndex(note), inner,
									 Cyberiada::commentSubjectElement, QString()));
	QVERIFY(model->updateParent(indexOf("node-0-0"), "node-0-1"));
	Cyberiada::Element* moved = model->idToElement("node-0-0-1");
	QVERIFY(moved && moved != inner);
	const Cyberiada::Comment* c = static_cast<const Cyberiada::Comment*>(model->idToElement(note_id));
	QCOMPARE(int(c->get_subjects().size()), 1);
	QCOMPARE(c->get_subjects()[0].get_element(), static_cast<const Cyberiada::Element*>(moved));
	QVERIFY(documentDump().contains("to: 'node-0-0-1'"));
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	model->saveAsDocument(dir.filePath("moved.graphml"), Cyberiada::formatCyberiada10);
}

bool TestModel::rectsOverlap(const Cyberiada::Rect& a, const Cyberiada::Rect& b)
{
	const double tol = 0.5;   // edge-touching is not an overlap
	return a.x - a.width / 2 < b.x + b.width / 2 - tol &&
		   b.x - b.width / 2 < a.x + a.width / 2 - tol &&
		   a.y - a.height / 2 < b.y + b.height / 2 - tol &&
		   b.y - b.height / 2 < a.y + a.height / 2 - tol;
}

void TestModel::test_reparent_free_slot()
{
	// a child reparented onto a spot already taken by a sibling is relocated to a
	// free slot instead of overlapping it (EDIT-NODE-6)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* p = model->newState(sm, "PR", Cyberiada::Action(), Cyberiada::Rect(0, 0, 600, 400));
	Cyberiada::State* a = model->newState(p, "AR", Cyberiada::Action(), Cyberiada::Rect(0, 0, 120, 80));
	QVERIFY(p && a);
	Cyberiada::ID p_id = p->get_id(), a_id = a->get_id();
	// a sibling of P sharing P's frame origin: its absolute place coincides with A,
	// so a plain reparent would drop it onto A
	Cyberiada::State* b = model->newState(sm, "BR", Cyberiada::Action(), Cyberiada::Rect(0, 0, 120, 80));
	QVERIFY(b);
	Cyberiada::ID b_id = b->get_id();
	QVERIFY(model->updateParent(indexOf(b_id.c_str()), p_id));
	Cyberiada::Element* moved = model->idToElement(b_id.c_str());
	QVERIFY(moved);
	QCOMPARE(moved->get_parent()->get_id(), p_id);
	Cyberiada::Rect ar = static_cast<const Cyberiada::ElementCollection*>(
		model->idToElement(a_id.c_str()))->get_geometry_rect();
	Cyberiada::Rect br = static_cast<const Cyberiada::ElementCollection*>(moved)->get_geometry_rect();
	QVERIFY(!rectsOverlap(ar, br));
}

void TestModel::test_paste_free_slot()
{
	// pasting into a populated parent: the copy clears the source (own-width offset)
	// and any other child it would land on (EDIT-NODE-6)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* p = model->newState(sm, "PP", Cyberiada::Action(), Cyberiada::Rect(0, 0, 600, 400));
	Cyberiada::State* a = model->newState(p, "AP", Cyberiada::Action(), Cyberiada::Rect(-100, 0, 120, 80));
	// B sits where A's paste offset (own width + 20) would land the copy
	Cyberiada::State* b = model->newState(p, "BP", Cyberiada::Action(), Cyberiada::Rect(60, 0, 120, 80));
	QVERIFY(p && a && b);
	Cyberiada::Rect ar = a->get_geometry_rect(), br = b->get_geometry_rect();
	Cyberiada::Element* copy = model->pasteElement(p, a);
	QVERIFY(copy);
	Cyberiada::Rect cr = static_cast<const Cyberiada::ElementCollection*>(copy)->get_geometry_rect();
	QVERIFY(!rectsOverlap(cr, ar));
	QVERIFY(!rectsOverlap(cr, br));
}

void TestModel::test_paste_grows_packed_parent()
{
	// a parent packed by its child grows to re-contain a pasted copy pushed outside
	// its border (EDIT-NODE-2), and the two children stay clear (EDIT-NODE-6)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* p = model->newState(sm, "PG", Cyberiada::Action(), Cyberiada::Rect(0, 0, 140, 100));
	Cyberiada::State* a = model->newState(p, "AG", Cyberiada::Action(), Cyberiada::Rect(0, 0, 120, 80));
	QVERIFY(p && a);
	double before = p->get_geometry_rect().width;
	Cyberiada::Element* copy = model->pasteElement(p, a);
	QVERIFY(copy);
	QVERIFY(p->get_geometry_rect().width > before);   // grew to hold the copy
	Cyberiada::Rect cr = static_cast<const Cyberiada::ElementCollection*>(copy)->get_geometry_rect();
	QVERIFY(!rectsOverlap(cr, a->get_geometry_rect()));
}

void TestModel::test_grow_holds_rect_children()
{
	// a directional grow holds a rect choice and a comment in place too (EDIT-NODE-5):
	// sizing and holding must cover the same children, and a geometry-less comment is
	// never given a fabricated rect - without that, the degenerate rect aborts the
	// encode with the library's "Crytical error" (EDIT-ROBUST-1; polygon P-90)
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* p = model->newState(sm, "P", Cyberiada::Action(), Cyberiada::Rect(0, 0, 200, 150));
	Cyberiada::State* c = model->newState(p, "C", Cyberiada::Action(), Cyberiada::Rect(0, 0, 60, 40));
	Cyberiada::ChoicePseudostate* ch = model->newChoice(p, Cyberiada::Rect(-60, 0, 40, 40));
	Cyberiada::Comment* note = model->newComment(p, "a comment inside a composite that is rather long");
	QVERIFY(p && c && ch && note);
	QVERIFY(!note->has_geometry());   // created without a rect, laid out by the scene

	// drive the child far outside the parent to force the directional grow (which
	// re-bases every held child by the centre offset) and then encode. Without the
	// fix a 0x0 rect is fabricated for the comment and the bound computation aborts;
	// the whole sequence is guarded so a regression fails cleanly instead of killing
	// the process
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	bool threw = false;
	try {
		model->updateGeometry(model->elementToIndex(c), Cyberiada::Rect(320, 320, 60, 40));
		model->growToFitChildren(c);
		model->saveAsDocument(dir.filePath("p90.graphml"), Cyberiada::formatCyberiada10, false);
	} catch (...) {
		threw = true;
	}
	QVERIFY2(!threw, "a geometry-less child produced a degenerate rect that aborted the grow/save");

	// the comment is still geometry-less: the grow neither counts nor relocates it
	QVERIFY(!note->has_geometry());
	// the grown parent contains the held choice (EDIT-NODE-1/5)
	Cyberiada::Rect pr = p->get_geometry_rect();
	Cyberiada::Rect chr = ch->get_geometry_rect();
	const double tol = 1.0;
	QVERIFY2(chr.x - chr.width / 2.0 >= -pr.width / 2.0 - tol
			 && chr.x + chr.width / 2.0 <= pr.width / 2.0 + tol
			 && chr.y - chr.height / 2.0 >= -pr.height / 2.0 - tol
			 && chr.y + chr.height / 2.0 <= pr.height / 2.0 + tol,
			 "the choice is outside the grown parent");
}

void TestModel::test_retarget_refuses_cross_machine()
{
	// a transition endpoint retarget may not cross state machines (EDIT-STRUCT-4): the
	// model refuses a rebind whose new end is in another machine, so the edge keeps its
	// endpoints. Without the guard the retarget made a cross-machine edge that corrupted
	// the document order on save-reopen (polygon P-57/P-60); a same-machine rebind works.
	QVERIFY(model->loadDocument("diagrams/two-sm-bordered.graphml"));
	Cyberiada::StateMachine* smM = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("M"));
	QVERIFY(smM);
	Cyberiada::Element* mS = model->idToElement("mS");   // a state in machine M
	Cyberiada::Element* wS = model->idToElement("wS");   // a state in machine W
	QVERIFY(mS && wS);
	// a second state in M so a within-M transition can be drawn
	Cyberiada::State* mS2 = model->newState(smM, "M2", Cyberiada::Action(), Cyberiada::Rect(80, 50, 120, 80));
	QVERIFY(mS2);
	Cyberiada::Transition* t = model->newTransition(smM, Cyberiada::transitionExternal, mS, mS2, Cyberiada::Action());
	QVERIFY(t);
	Cyberiada::ID beforeTarget = t->target_element_id();

	// retarget the target to wS (in machine W): refused, the endpoint is unchanged
	QVERIFY2(!model->updateGeometry(model->elementToIndex(t), mS->get_id(), wS->get_id()),
			 "a cross-machine retarget was accepted");
	QCOMPARE(QString(t->target_element_id().c_str()), QString(beforeTarget.c_str()));

	// a same-machine retarget still works (the guard does not block a legal rebind)
	Cyberiada::State* mS3 = model->newState(smM, "M3", Cyberiada::Action(), Cyberiada::Rect(0, 120, 120, 80));
	QVERIFY(mS3);
	QVERIFY2(model->updateGeometry(model->elementToIndex(t), mS->get_id(), mS3->get_id()),
			 "a same-machine retarget was refused");
	QCOMPARE(QString(t->target_element_id().c_str()), QString(mS3->get_id().c_str()));
}

void TestModel::test_reparent_across_machines_reconciles_transitions()
{
	// a reparent that carries a node into another machine strands the transitions it
	// left behind: an edge that now joins two machines is invalid (EDIT-STRUCT-4) and,
	// left in place, the save drops a whole machine (polygon P-14/P-15/P-16). The model
	// deletes every edge no longer sitting in the one machine of both its ends.
	QVERIFY(model->loadDocument("diagrams/two-sm-bordered.graphml"));
	Cyberiada::StateMachine* smM = dynamic_cast<Cyberiada::StateMachine*>(model->idToElement("M"));
	QVERIFY(smM);
	Cyberiada::Element* mS = model->idToElement("mS");   // a state in machine M
	QVERIFY(mS);

	// an edge from mS to a sibling mB, both in M
	Cyberiada::State* mB = model->newState(smM, "mB", Cyberiada::Action(), Cyberiada::Rect(80, 60, 120, 80));
	QVERIFY(mB);
	Cyberiada::Transition* stray = model->newTransition(smM, Cyberiada::transitionExternal, mS, mB, Cyberiada::Action());
	QVERIFY(stray);
	Cyberiada::ID strayId = stray->get_id();

	// a within-M edge whose ends are not moved out stays untouched
	Cyberiada::State* mK = model->newState(smM, "mK", Cyberiada::Action(), Cyberiada::Rect(80, 200, 120, 80));
	QVERIFY(mK);
	Cyberiada::Transition* kept = model->newTransition(smM, Cyberiada::transitionExternal, mS, mK, Cyberiada::Action());
	QVERIFY(kept);
	Cyberiada::ID keptId = kept->get_id();

	// drag mB into machine W: its edge from mS now joins M and W
	QVERIFY(model->updateParent(model->elementToIndex(mB), "W"));

	// the half-stranded edge is gone, the untouched within-M edge survives
	QVERIFY2(!model->idToElement(strayId.c_str()), "a cross-machine edge survived the reparent");
	QVERIFY2(model->idToElement(keptId.c_str()), "an untouched same-machine edge was dropped");

	// EDIT-STRUCT-4 holds everywhere and both machines survive a save-reopen
	Cyberiada::StateMachineList sms = model->rootDocument()->get_state_machines();
	for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); s++) {
		std::vector<Cyberiada::Transition*> ts = (*s)->get_transitions();
		for (size_t i = 0; i < ts.size(); i++) {
			const Cyberiada::Element* src = model->idToElement(ts[i]->source_element_id().c_str());
			const Cyberiada::Element* tgt = model->idToElement(ts[i]->target_element_id().c_str());
			QVERIFY(src && tgt);
			QCOMPARE(model->rootDocument()->get_parent_sm(src), *s);
			QCOMPARE(model->rootDocument()->get_parent_sm(tgt), *s);
		}
	}
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QString path = dir.filePath("reparented.graphml");
	model->saveAsDocument(path, Cyberiada::formatCyberiada10, true);
	CyberiadaSMModel written(this);
	QVERIFY(written.loadDocument(path));
	QCOMPARE(written.rootDocument()->get_state_machines().size(), (size_t)2);
}

void TestModel::test_move_within_parent_maintains_containment()
{
	// a move within the same parent (a drag release / a snapped drag) grows the parent
	// to re-contain the child (EDIT-NODE-2), just like a reparent — the dragged child
	// stays where it was dropped. Before the fix a same-parent updateParent
	// early-returned, so a snapped drag left the child outside its parent (polygon
	// P-101 / snap NODE-1).
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(
		model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* p = model->newState(sm, "P", Cyberiada::Action(), Cyberiada::Rect(0, 0, 200, 150));
	Cyberiada::State* a = model->newState(p, "A", Cyberiada::Action(), Cyberiada::Rect(-40, 0, 80, 60));
	QVERIFY(p && a);
	const double tol = 1.0;

	// move A to poke well outside P (centre still inside P, so a GUI drag would not
	// reparent), then a same-parent updateParent must grow P to re-contain it
	model->updateGeometry(model->elementToIndex(a), Cyberiada::Rect(260, 0, 80, 60));
	QVERIFY(model->updateParent(model->elementToIndex(a), p->get_id()));
	Cyberiada::Rect pr = p->get_geometry_rect();
	Cyberiada::Rect ar = a->get_geometry_rect();
	QVERIFY2(ar.x - ar.width / 2.0 >= -pr.width / 2.0 - tol
			 && ar.x + ar.width / 2.0 <= pr.width / 2.0 + tol
			 && ar.y - ar.height / 2.0 >= -pr.height / 2.0 - tol
			 && ar.y + ar.height / 2.0 <= pr.height / 2.0 + tol,
			 "the moved child is outside its parent");
}

void TestModel::test_unique_machine_name()
{
	// a new state machine gets a name distinct from the document's machines
	// (EDIT-META-5): newStateMachine dedupes the default/colliding name through this
	// helper, so the NewSM tool never makes two "New State Machine" machines (P-100).
	QVERIFY(model->loadDocument("diagrams/two-sm-bordered.graphml"));   // machines: Orchestrator, Worker
	QCOMPARE(QString(model->uniqueMachineName("Fresh").c_str()), QString("Fresh"));
	QCOMPARE(QString(model->uniqueMachineName("Orchestrator").c_str()), QString("Orchestrator 1"));
	QCOMPARE(QString(model->uniqueMachineName("Worker").c_str()), QString("Worker 1"));
}

void TestModel::test_submachine_point_rename_guarded()
{
	// a submachine state's entry/exit point may only be named after a point of the
	// referenced machine (EDIT-SEM-8), and never empty (EDIT-SEM-7). Without the guard
	// a rename to an action-like string broke the strict reload (polygon P-98/P-99).
	// machine R has entry points 'in','in2' and exit 'out'; sub mirrors R.
	QVERIFY(model->loadDocument("diagrams/submachine-points.graphml"));
	Cyberiada::Element* en = model->idToElement("sub::en");   // an entry point of submachine state sub
	QVERIFY(en && en->get_type() == Cyberiada::elementEntryPoint);
	QModelIndex idx = model->elementToIndex(en);

	// refused: a name that is not a point of the referenced machine, the wrong kind
	// (an exit name for an entry point), or empty — the point keeps its name
	QVERIFY2(!model->updateTitle(idx, "EV/ f()"), "an arbitrary submachine point name was accepted");
	QVERIFY2(!model->updateTitle(idx, "out"), "an exit-point name was accepted for an entry point");
	QVERIFY2(!model->updateTitle(idx, ""), "an empty point name was accepted");
	QCOMPARE(QString(en->get_name().c_str()), QString("in"));

	// accepted: another entry point of the referenced machine
	QVERIFY2(model->updateTitle(idx, "in2"), "a valid referenced-machine point name was refused");
	QCOMPARE(QString(en->get_name().c_str()), QString("in2"));
}

void TestModel::test_new_submachine_state_clears_siblings()
{
	// a new submachine state placed at a taken spot is relocated clear of its siblings
	// (EDIT-NODE-6), the same as a plain state — before the fix it overlapped (P-97/P-102)
	QVERIFY(model->loadDocument("diagrams/two-sm-bordered.graphml"));   // machines M and W
	Cyberiada::ElementCollection* m = static_cast<Cyberiada::ElementCollection*>(model->idToElement("M"));
	QVERIFY(m);
	Cyberiada::State* a = model->newState(m, "A", Cyberiada::Action(), Cyberiada::Rect(0, 0, 120, 80));
	QVERIFY(a);
	// a submachine state (referencing the other machine W) asked at A's exact spot
	Cyberiada::SubmachineState* sub = model->newSubmachineState(m, "W", Cyberiada::Rect(0, 0, 120, 80));
	QVERIFY(sub);
	QVERIFY2(!rectsOverlap(a->get_geometry_rect(), sub->get_geometry_rect()),
			 "the new submachine state overlaps a sibling");
}

static int countTransitions(Cyberiada::ElementCollection* sm)
{
	int n = 0;
	const Cyberiada::ElementList& kids = sm->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if ((*i)->get_type() == Cyberiada::elementTransition) n++;
	}
	return n;
}

void TestModel::test_paste_internal_transition()
{
	// pasting a composite that owns an internal transition (the parent to its own
	// descendant) reproduces that transition on the copy, wired to the copied ids
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::StateMachine* sm = static_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* p = model->newState(sm, "PI", Cyberiada::Action(), Cyberiada::Rect(0, 0, 300, 200));
	Cyberiada::State* c = model->newState(p, "CI", Cyberiada::Action(), Cyberiada::Rect(0, 0, 120, 80));
	QVERIFY(p && c);
	Cyberiada::Transition* t = model->newTransition(sm, Cyberiada::transitionExternal, p, c, Cyberiada::Action());
	QVERIFY(t);

	int before = countTransitions(sm);
	Cyberiada::Element* copy = model->pasteElement(sm, p);
	QVERIFY(copy);
	QCOMPARE(countTransitions(sm), before + 1);   // the copy carries its own internal transition

	// the reproduced transition connects the copied subtree, not the original p/c
	Cyberiada::ElementCollection* copyCol = static_cast<Cyberiada::ElementCollection*>(copy);
	Cyberiada::ID copyId = copy->get_id();
	bool found = false;
	const Cyberiada::ElementList& kids = sm->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if ((*i)->get_type() != Cyberiada::elementTransition) continue;
		Cyberiada::Transition* tr = static_cast<Cyberiada::Transition*>(*i);
		if (tr->source_element_id() != copyId) continue;
		Cyberiada::Element* tgt = model->idToElement(tr->target_element_id().c_str());
		QVERIFY(tgt && tgt->get_parent() == copyCol);   // the copied child, inside the copy
		QVERIFY(tr->target_element_id() != c->get_id());
		found = true;
	}
	QVERIFY(found);
}

void TestModel::test_paste_self_loop_auto_routes()
{
	// a self-loop's endpoints sit on the state border; pasting it must not shift
	// them off (EDGE-1), so the copy drops its stored route and auto-routes to the
	// next free side (EDIT-EDGE-22). A paste of an ordinary edge still shifts.
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	Cyberiada::StateMachine* sm = static_cast<Cyberiada::StateMachine*>(model->idToElement("G"));
	QVERIFY(sm);
	Cyberiada::State* a = model->newState(sm, "A", Cyberiada::Action(), Cyberiada::Rect(0, 0, 200, 100));
	Cyberiada::State* b = model->newState(sm, "B", Cyberiada::Action(), Cyberiada::Rect(400, 0, 200, 100));
	QVERIFY(a && b);

	// a self-loop on A, carrying a stored route
	Cyberiada::Polyline loopPl;
	loopPl.push_back(Cyberiada::Point(100, 90));
	loopPl.push_back(Cyberiada::Point(40, 90));
	Cyberiada::Transition* loop = model->newTransition(sm, Cyberiada::transitionExternal, a, a,
	                                                   Cyberiada::Action(), loopPl,
	                                                   Cyberiada::Point(100, 50), Cyberiada::Point(40, 50));
	QVERIFY(loop && loop->has_geometry());

	Cyberiada::Element* loopCopy = model->pasteElement(sm, loop);
	QVERIFY(loopCopy && loopCopy->get_type() == Cyberiada::elementTransition);
	Cyberiada::Transition* lc = static_cast<Cyberiada::Transition*>(loopCopy);
	QCOMPARE(lc->source_element_id(), lc->target_element_id());   // still a self-loop
	QVERIFY(!lc->has_geometry());                                 // route dropped -> auto-routes

	// contrast: an ordinary edge keeps a (shifted) stored route on paste
	Cyberiada::Transition* edge = model->newTransition(sm, Cyberiada::transitionExternal, a, b,
	                                                   Cyberiada::Action(), Cyberiada::Polyline(),
	                                                   Cyberiada::Point(100, 0), Cyberiada::Point(-100, 0));
	QVERIFY(edge && edge->has_geometry());
	Cyberiada::Element* edgeCopy = model->pasteElement(sm, edge);
	QVERIFY(edgeCopy && edgeCopy->get_type() == Cyberiada::elementTransition);
	QVERIFY(static_cast<Cyberiada::Transition*>(edgeCopy)->has_geometry());
}

void TestModel::test_snap_to_grid()
{
	SettingsManager& sm = SettingsManager::instance();
	bool oldSnap = sm.getSnapMode();
	double oldGrid = sm.getGridSpacing();
	sm.setGridSpacing(25);

	sm.setSnapMode(false);
	QCOMPARE(snapToGrid(QPointF(12, 63), Qt::NoModifier), QPointF(12, 63));   // off: unchanged
	sm.setSnapMode(true);
	QCOMPARE(snapToGrid(QPointF(12, 63), Qt::NoModifier), QPointF(0, 75));    // 12->0, 63->75
	QCOMPARE(snapToGrid(QPointF(-12, -63), Qt::NoModifier), QPointF(0, -75)); // rounds toward the nearest line
	// the gesture's own Alt suspends it (EDIT-TOOL-9)
	QCOMPARE(snapToGrid(QPointF(12, 63), Qt::AltModifier), QPointF(12, 63));
	QCOMPARE(snapToGrid(QPointF(12, 63), Qt::ControlModifier), QPointF(0, 75));

	sm.setSnapMode(oldSnap);
	sm.setGridSpacing(oldGrid);
}

void TestModel::test_undo_reset()
{
	// a scope left open by a lost release must not swallow the next edit
	QVERIFY(model->loadDocument("diagrams/geometry.graphml"));
	QUndoStack* stack = model->undoStack();
	QModelIndex idx = model->elementToIndex(model->idToElement("node-0-1"));
	int base = stack->count();

	model->beginUndoStep("leaked");                 // a press whose release was lost
	QVERIFY(model->updateTitle(idx, "X"));          // nests, no step pushed yet
	QCOMPARE(stack->count(), base);
	model->resetUndoGesture();                      // the next gesture drops the leak

	QVERIFY(model->updateTitle(idx, "Y"));          // its own scope -> its own step
	QCOMPARE(stack->count(), base + 1);
}

// a state machine with no geometry is not drawn on the scene: the tree brackets
// its name and greys its icon, while the rename value stays plain (EDIT-STRUCT-11)
void TestModel::test_sm_not_drawn_mark()
{
	QVERIFY(model->loadDocument("diagrams/components.graphml"));
	QModelIndex sm = model->firstSMIndex();
	QVERIFY(sm.isValid());
	Cyberiada::Element* smEl = model->idToElement("G0");
	QVERIFY(smEl && !smEl->has_geometry());

	QCOMPARE(model->data(sm, Qt::DisplayRole).toString(), QString("[Components]"));
	// the inline-rename editor keeps the plain name
	QCOMPARE(model->data(sm, Qt::EditRole).toString(), QString("Components"));
	// the shown icon is the greyed one, not the normal SM icon
	QIcon normal = model->getElementIcon(Cyberiada::elementSM);
	QIcon shown = model->data(sm, Qt::DecorationRole).value<QIcon>();
	QVERIFY(!shown.isNull());
	QVERIFY(shown.cacheKey() != normal.cacheKey());

	// giving the SM a geometry rect makes it drawn: the mark is gone
	QVERIFY(model->updateGeometry(sm, Cyberiada::Rect(0, 0, 400, 300)));
	QVERIFY(smEl->has_geometry());
	QCOMPARE(model->data(sm, Qt::DisplayRole).toString(), QString("Components"));
	QCOMPARE(model->data(sm, Qt::DecorationRole).value<QIcon>().cacheKey(), normal.cacheKey());
}

// any reparentable element can be dragged in the tree; the SM, a transition, an
// entry/exit connector and the metainformation node cannot (EDIT-TOOL-13)
void TestModel::test_tree_drag_flags()
{
	QVERIFY(model->loadDocument("diagrams/components.graphml"));
	// a plain comment, a component (formal) comment and a state are draggable
	QVERIFY(model->flags(indexOf("nComment")).testFlag(Qt::ItemIsDragEnabled));
	QVERIFY(model->flags(indexOf("nComp")).testFlag(Qt::ItemIsDragEnabled));
	QVERIFY(model->flags(indexOf("n0")).testFlag(Qt::ItemIsDragEnabled));
	// the metainformation node and the state machine are not draggable
	QVERIFY(!model->flags(indexOf("nMeta")).testFlag(Qt::ItemIsDragEnabled));
	QVERIFY(!model->flags(indexOf("G0")).testFlag(Qt::ItemIsDragEnabled));
	QVERIFY(model->flags(indexOf("G0")).testFlag(Qt::ItemIsDropEnabled));
	// the mime data of a draggable element is encoded under the state mime type
	QMimeData* md = model->mimeData(QModelIndexList() << indexOf("nComment"));
	QVERIFY(md);
	QVERIFY(!model->mimeTypes().isEmpty());
	QVERIFY(!md->data(model->mimeTypes().first()).isEmpty());
	delete md;

	// a choice pseudostate is draggable
	QVERIFY(model->loadDocument("diagrams/choice.graphml"));
	QVERIFY(model->flags(indexOf("n0")).testFlag(Qt::ItemIsDragEnabled));

	// an entry/exit connector is not draggable, a standalone initial is
	QVERIFY(model->loadDocument("diagrams/unnamed-point.graphml"));
	QVERIFY(!model->flags(indexOf("ep0")).testFlag(Qt::ItemIsDragEnabled));
	QVERIFY(model->flags(indexOf("init")).testFlag(Qt::ItemIsDragEnabled));

	// a transition is not draggable
	QVERIFY(model->loadDocument("diagrams/comment-transition.graphml"));
	QVERIFY(!model->flags(indexOf("t0")).testFlag(Qt::ItemIsDragEnabled));
}

#include "l4_runner.h"
L4_TEST_MAIN("model", TestModel)
#include "l4-model.moc"
