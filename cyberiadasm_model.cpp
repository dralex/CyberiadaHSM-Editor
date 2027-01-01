/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The State Machine Model implementation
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

#include <QIcon>
#include <QPixmap>
#include <QList>
#include <QMimeData>
#include <QRegularExpression>
#include <QDebug>
#include <QFile>
#include <QFileInfo>

#include <cmath>
#include <algorithm>

#include "cyberiadasm_model.h"
#include "cyberiadasm_undo.h"
#include "gesture_log.h"
#include "myassert.h"
#include "cyberiada_constants.h"
#include "code_highlighter.h"
#include "diagram_guard.h"
#include "subject_fragment.h"
#include "edge_geometry.h"

// the state machine an element belongs to (the element itself when it is one)
static const Cyberiada::Element* containingMachine(const Cyberiada::Element* e)
{
	while (e && e->get_type() != Cyberiada::elementSM) e = e->get_parent();
	return e;
}

// a point name unused among the parent's children: in, in2, in3, ...
// (an entry/exit point carries a non-empty name, PNST 1044 8.3.1, EDIT-SEM-7)
static Cyberiada::Name pointName(const Cyberiada::ElementCollection* parent, const std::string& base)
{
	for (int n = 1; ; n++) {
		std::string candidate = n == 1 ? base : base + std::to_string(n);
		bool taken = false;
		if (parent) {
			Cyberiada::ConstElementList children = parent->get_children();
			for (Cyberiada::ConstElementList::const_iterator i = children.begin(); i != children.end(); i++) {
				if ((*i)->get_name() == candidate) { taken = true; break; }
			}
		}
		if (!taken) return candidate;
	}
}

// SEM-8: a submachine state's connection point is named after a point of the
// referenced machine (libcyberiadaml 8.1). For a new point of `pointType` on
// `parent`: keep the default name (PointDefault) when parent is not a submachine
// state or its reference is external/unresolved; mirror a still-free point of the
// referenced machine (PointMirror, name in *out); or refuse (PointRefuse) when the
// referenced machine has no free matching point
enum { PointDefault, PointMirror, PointRefuse };
static int submachinePointName(Cyberiada::LocalDocument* root, const Cyberiada::ElementCollection* parent,
							   Cyberiada::ElementType pointType, QString* out)
{
	if (!root || !parent || parent->get_type() != Cyberiada::elementSubmachineState) return PointDefault;
	Cyberiada::ID ref = static_cast<const Cyberiada::SubmachineState*>(parent)->get_submachine_reference();
	const Cyberiada::Element* target = ref.empty() ? NULL : root->find_element_by_id(ref);
	if (!target || target->get_type() != Cyberiada::elementSM) return PointDefault;   // external: unchecked
	Cyberiada::ConstElementList kids = parent->get_children();
	Cyberiada::ConstElementList pts = static_cast<const Cyberiada::ElementCollection*>(target)->get_children();
	for (Cyberiada::ConstElementList::const_iterator p = pts.begin(); p != pts.end(); p++) {
		if ((*p)->get_type() != pointType || (*p)->get_name().empty()) continue;
		bool used = false;
		for (Cyberiada::ConstElementList::const_iterator k = kids.begin(); k != kids.end(); k++)
			if ((*k)->get_name() == (*p)->get_name()) { used = true; break; }
		if (!used) { *out = QString::fromStdString((*p)->get_name()); return PointMirror; }
	}
	return PointRefuse;
}

// SEM-8 for a rename: a submachine state's connection point may only be named after
// a point (of the same kind) of the referenced machine. An external/unresolved
// reference is unchecked (as creation treats it), and a point outside a submachine
// state is not constrained here.
static bool submachinePointNameAllowed(Cyberiada::LocalDocument* root,
									   const Cyberiada::Element* point, const Cyberiada::Name& name)
{
	if (!point) return true;
	Cyberiada::ElementType t = point->get_type();
	if (t != Cyberiada::elementEntryPoint && t != Cyberiada::elementExitPoint) return true;
	const Cyberiada::Element* parent = point->get_parent();
	if (!root || !parent || parent->get_type() != Cyberiada::elementSubmachineState) return true;
	Cyberiada::ID ref = static_cast<const Cyberiada::SubmachineState*>(parent)->get_submachine_reference();
	const Cyberiada::Element* target = ref.empty() ? NULL : root->find_element_by_id(ref);
	if (!target || target->get_type() != Cyberiada::elementSM) return true;   // external: unchecked
	Cyberiada::ConstElementList pts = static_cast<const Cyberiada::ElementCollection*>(target)->get_children();
	for (Cyberiada::ConstElementList::const_iterator p = pts.begin(); p != pts.end(); p++) {
		if ((*p)->get_type() == t && !(*p)->get_name().empty() && (*p)->get_name() == name) return true;
	}
	return false;
}

// the session log helpers: a model mutation is written as its batch verb (see
// batch_script.cpp) so a recorded session replays as a test. logAction is a
// no-op while a mouse gesture is in flight (the gesture records the same edit)
// and while logging is off, so these are cheap.
namespace {
	// escape a trailing text field into one physical line (\\ and \n)
	QString logEsc(const QString& s)
	{
		QString r;
		r.reserve(s.size());
		for (int i = 0; i < s.size(); i++) {
			QChar c = s.at(i);
			if (c == QChar('\\')) r += "\\\\";
			else if (c == QChar('\n')) r += "\\n";
			else r += c;
		}
		return r;
	}
	QString logNum(double v) { return QString::number(v, 'g', 10); }
	QString logRect(const Cyberiada::Rect& r)
	{
		return logNum(r.x) + " " + logNum(r.y) + " " + logNum(r.width) + " " + logNum(r.height);
	}
	QString logPt(const Cyberiada::Point& p) { return logNum(p.x) + " " + logNum(p.y); }
	QString qid(const Cyberiada::Element* e) { return QString::fromStdString(e->get_id()); }
	// the CyberiadaML action notation the batch parser reads back
	QString logActionText(const Cyberiada::Action& a)
	{
		QString behaviour = QString::fromStdString(a.get_behavior());
		if (a.get_type() == Cyberiada::actionEntry) return "entry/ " + behaviour;
		if (a.get_type() == Cyberiada::actionExit) return "exit/ " + behaviour;
		QString head = QString::fromStdString(a.get_trigger());
		QString guard = QString::fromStdString(a.get_guard());
		if (!guard.isEmpty()) head += " [" + guard + "]";
		// the defer flag renders as its behaviour (EVENT / defer), EDIT-TEXT-6
		if (a.get_propagation() == Cyberiada::eventPropagationDefer) return head + "/ defer";
		return head + "/ " + behaviour;
	}
}

CyberiadaSMModel::CyberiadaSMModel(QObject *parent):
	QAbstractItemModel(parent)
{
	root = NULL;
	undo = new QUndoStack(this);
	undo->setUndoLimit(100);
	undoDepth = 0;
	undoBeforeOk = true;
	fileFormat = Cyberiada::formatCyberiada10;
	icons[Cyberiada::elementRoot] = QIcon(":/Icons/images/sm-root.png");
	icons[Cyberiada::elementSM] = QIcon(":/Icons/images/sm.png");
	icons[Cyberiada::elementSimpleState] = QIcon(":/Icons/images/state.png");
	icons[Cyberiada::elementCompositeState] = QIcon(":/Icons/images/state-comp.png"); 
	icons[Cyberiada::elementComment] = QIcon(":/Icons/images/comment.png");
	icons[Cyberiada::elementFormalComment] = QIcon(":/Icons/images/comment-machine.png");
	icons[Cyberiada::elementInitial] = QIcon(":/Icons/images/init-state.png");
	icons[Cyberiada::elementFinal] = QIcon(":/Icons/images/final-state.png");
	icons[Cyberiada::elementChoice] = QIcon(":/Icons/images/choice.png");
	icons[Cyberiada::elementTerminate] = QIcon(":/Icons/images/terminate.png");
	icons[Cyberiada::elementShallowHistory] = QIcon(":/Icons/images/shallow-history.png");
	icons[Cyberiada::elementDeepHistory] = QIcon(":/Icons/images/deep-history.png");
	icons[Cyberiada::elementSubmachineState] = QIcon(":/Icons/images/state-submachine.png");
	icons[Cyberiada::elementEntryPoint] = QIcon(":/Icons/images/entry-point.png");
	icons[Cyberiada::elementExitPoint] = QIcon(":/Icons/images/exit-point.png");
	icons[Cyberiada::elementTransition] = QIcon(":/Icons/images/trans.png");;
	// an architecture borrows the nearest kinds until its own tools (docs/ARCH.md, stage 4)
	icons[Cyberiada::elementArchitecture] = QIcon(":/Icons/images/arch-root.png");
	icons[Cyberiada::elementArchElement] = icons[Cyberiada::elementSimpleState];
	icons[Cyberiada::elementPort] = icons[Cyberiada::elementEntryPoint];
	icons[Cyberiada::elementJunction] = QIcon(":/Icons/images/junction.png");
	icons[Cyberiada::elementLevel] = icons[Cyberiada::elementCompositeState];
	icons[Cyberiada::elementConnection] = icons[Cyberiada::elementTransition];
	// the greyed SM icon marks a state machine with no geometry, not drawn on the
	// scene (EDIT-STRUCT-11)
	QPixmap smPixmap(":/Icons/images/sm.png");
	grayedSMIcon = smPixmap.isNull() ? emptyIcon
		: QIcon(icons[Cyberiada::elementSM].pixmap(smPixmap.size(), QIcon::Disabled));

	cyberiadaStateMimeType = CYBERIADA_MIME_TYPE_STATE;
}

CyberiadaSMModel::~CyberiadaSMModel()
{
	// the undo stack is a child object, destroyed after this body by ~QObject; its
	// destructor emits cleanChanged, which the window turns into a tab-title refresh
	// that reads rootDocument() - clear the pointer so that read sees no document
	// instead of the freed one
	delete root;
	root = NULL;
}

void CyberiadaSMModel::reset()
{
	bool readOnlyBefore = readOnlyDocument();
	m_boundaryRenames.clear();
	beginResetModel();
	if (root) {
		root->reset();
	}
	// a new document has no file
	filePath.clear();
	fileFormat = Cyberiada::formatCyberiada10;
	endResetModel();
	if (readOnlyDocument() != readOnlyBefore) emit readOnlyChanged(readOnlyDocument());
}

bool CyberiadaSMModel::loadDocument(const QString& path, bool reconstruct, bool reconstruct_sm, bool strict)
{
	Cyberiada::LocalDocument* new_doc = NULL;

	lastLoadError.clear();
	m_boundaryRenames.clear();
	try {
		new_doc = new Cyberiada::LocalDocument();
		// an architecture opens too, in its own mode (EDIT-ARCH-1)
		new_doc->open(path.toStdString(), Cyberiada::formatDetect, Cyberiada::geometryFormatQt,
					  reconstruct, reconstruct_sm, false, false, false, strict, true);
		DiagramGuard::check(*new_doc);
	} catch (const Cyberiada::XMLException& e) {
		lastLoadError = tr("XML graphml error:\n") + QString(e.str().c_str());
	} catch (const Cyberiada::CybMLException& e) {
		lastLoadError = tr("Wrong format of the Cyberiada graphml file:\n") + QString(e.str().c_str());
	} catch (const Cyberiada::Exception& e) {
		lastLoadError = tr("Cannot load state machine graph:\n") + QString(e.str().c_str());
	}

	if (!lastLoadError.isEmpty()) {
		if (new_doc) {
			delete new_doc;
		}
		return false;
	}

	bool readOnlyBefore = readOnlyDocument();
	beginResetModel();
	if (root) {
		delete root;
		root = NULL;
	}
	root = new_doc;
	// the file says what it is
	m_newDocumentFA = false;
	filePath = QString(root->get_file_path().c_str());
	fileFormat = root->get_file_format();
	// the library's regions are the frames of the nested elements (EDIT-NODE-15)
	if (reconstruct) markRegionsStored();
	// recover loose transition endpoints onto their borders (EDIT-EDGE-1); an
	// inspected document shows the stored geometry as-is, so it is exempt
	if (!m_inspected) {
		clearEmptyMarks();
		recoverTransitionEndpoints();
	}
	endResetModel();
	// contain children the title band pushed past the border (EDIT-NODE-1); runs
	// with valid indices after the reset, its undo steps dropped by the clear below
	if (!m_inspected) {
		recoverContainment();
	}
	undo->clear();
	if (readOnlyDocument() != readOnlyBefore) emit readOnlyChanged(readOnlyDocument());
	return true;
}

bool CyberiadaSMModel::readOnly() const
{
	return locked || m_inspected || m_readOnlyFlag;
}

bool CyberiadaSMModel::machineReadOnly() const
{
	return readOnly() || isArchitecture();
}

bool CyberiadaSMModel::isArchitecture() const
{
	return root && root->is_architecture();
}

void CyberiadaSMModel::setInspected(bool on)
{
	if (m_inspected == on) return;
	bool before = readOnlyDocument();
	m_inspected = on;
	emit inspectedChanged(on);
	if (readOnlyDocument() != before) emit readOnlyChanged(readOnlyDocument());
}

void CyberiadaSMModel::leaveInspection()
{
	if (!m_inspected) return;
	bool before = readOnlyDocument();
	m_inspected = false;
	// the scene reloads in the editing layout and adopts the regions (EDIT-NODE-15)
	beginResetModel();
	recoverTransitionEndpoints();
	endResetModel();
	recoverContainment();
	emit inspectedChanged(false);
	if (readOnlyDocument() != before) emit readOnlyChanged(readOnlyDocument());
}

bool CyberiadaSMModel::isFA() const
{
	if (root && !root->get_state_machines().empty()) return root->is_fa();
	return m_newDocumentFA;
}

void CyberiadaSMModel::setNewDocumentFA(bool on)
{
	if (m_newDocumentFA == on) return;
	m_newDocumentFA = on;
	emit documentTypeChanged();
}

bool CyberiadaSMModel::setFA(bool on)
{
	if (machineReadOnly()) return false;
	if (isFA() == on) return true;
	if (!root || root->get_state_machines().empty()) {
		setNewDocumentFA(on);
		return true;
	}
	return setDocumentChoice(CYBERIADA_META_TYPE, on ? CYBERIADA_META_TYPE_FA : "", tr("document type"));
}

void CyberiadaSMModel::setReadOnlyFlag(bool on)
{
	if (m_readOnlyFlag == on) return;
	bool before = readOnlyDocument();
	m_readOnlyFlag = on;
	if (readOnlyDocument() != before) emit readOnlyChanged(readOnlyDocument());
}

// the snapshot is the Cyberiada 1.0 encoding of the document in memory; an
// absent or empty document encodes as an empty string
std::string CyberiadaSMModel::snapshot(bool* ok) const
{
	if (ok) *ok = true;
	// the format needs a state machine or an architecture: a document without one is empty
	if (!root || (root->get_state_machines().empty() && !root->is_architecture())) return std::string();
	std::string buffer;
	try {
		root->encode(buffer, Cyberiada::formatCyberiada10);
	} catch (const Cyberiada::Exception& e) {
		// a failed encode returns "": the caller must not record it as an undo
		// boundary, or restoreSnapshot("") would reset the document
		qWarning() << "cannot snapshot the document:" << e.str().c_str();
		if (ok) *ok = false;
		return std::string();
	}
	return buffer;
}

void CyberiadaSMModel::beginUndoStep(const QString& text)
{
	if (undoDepth++ == 0) {
		undoText = text;
		undoBefore = snapshot(&undoBeforeOk);
	} else if (undoText.isEmpty()) {
		// the gesture is named by its first mutation
		undoText = text;
	}
}

void CyberiadaSMModel::endUndoStep()
{
	if (undoDepth == 0) return;
	if (--undoDepth > 0) return;
	bool afterOk = true;
	std::string after = snapshot(&afterOk);
	// a failed snapshot at either boundary must not become an undo step: it
	// would restore "" and reset the whole document
	if (!undoBeforeOk || !afterOk) return;
	if (after == undoBefore) return;
	undo->push(new DocumentStep(this, undoText.isEmpty() ? tr("edit") : undoText, undoBefore, after));
}

void CyberiadaSMModel::resetUndoGesture()
{
	// a lost release (a modal menu ate it, or a leaked grab) can leave a scope open;
	// force it closed so the next top-level gesture is captured as its own step
	undoDepth = 0;
	undoText.clear();
	undoBefore.clear();
	undoBeforeOk = true;
}

void CyberiadaSMModel::restoreSnapshot(const std::string& snapshot)
{
	beginResetModel();
	if (!root) {
		root = new Cyberiada::LocalDocument();
	}
	if (snapshot.empty()) {
		root->reset();
	} else {
		// the format argument is the input hint as well as the detected result
		Cyberiada::DocumentFormat f = Cyberiada::formatDetect;
		Cyberiada::String format_str;
		try {
			root->decode(snapshot, f, format_str, Cyberiada::geometryFormatQt,
						 false, false, false, false, false, false, true);
		} catch (const Cyberiada::Exception& e) {
			// the snapshot came from this very document: a failure is a defect
			qWarning() << "cannot restore the document:" << e.str().c_str();
		}
	}
	// the decode resets the file identity with the rest of the document
	root->set_file(filePath.toStdString(), fileFormat);
	endResetModel();
}

bool CyberiadaSMModel::replaceDocument(const std::string& buffer, const QString& text, bool* changed)
{
	if (changed) *changed = false;
	if (readOnly()) return false;
	bool ok = true;
	std::string before = snapshot(&ok);
	if (ok && before == buffer) return true;
	beginUndoStep(text);
	restoreSnapshot(buffer);
	endUndoStep();
	if (changed) *changed = true;
	return true;
}

// the mutations of one call form one step unless a gesture is open
class UndoScope {
public:
	UndoScope(CyberiadaSMModel* model, const QString& text): model(model) { model->beginUndoStep(text); }
	~UndoScope() { model->endUndoStep(); }
private:
	CyberiadaSMModel* model;
};

bool CyberiadaSMModel::changeDocument(const QString& text, const std::function<bool()>& change)
{
	if (readOnly() || !root) return false;
	bool ok = true;
	std::string before = snapshot(&ok);
	if (!ok) return false;
	UndoScope scope(this, text);
	bool done = false;
	beginResetModel();
	try {
		done = change();
	} catch (...) {
		endResetModel();
		restoreSnapshot(before);
		throw;
	}
	endResetModel();
	if (!done) restoreSnapshot(before);
	return done;
}

bool CyberiadaSMModel::newArchitecture(const QString& name, const QString& platform, bool block)
{
	if (readOnly() || (root && (!root->get_state_machines().empty() || root->is_architecture()))) return false;
	beginResetModel();
	if (!root) root = new Cyberiada::LocalDocument();
	root->reset_architecture(name.toStdString(), platform.toStdString());
	// a circuit is so without the record (ARCH-extension 3.4)
	if (block) root->meta().set_string(ARCH_META_SCHEME, ARCH_SCHEME_BLOCK);
	root->set_file(filePath.toStdString(), fileFormat);
	endResetModel();
	emit documentTypeChanged();
	return true;
}

static bool isState(const Cyberiada::Element* element);

// the part of the states that hold their texts on a picture taken for a seed: the rest is let grow
static const double SEED_FIT = 0.75;
// around the elements of a state whose own box is not told, of its height
static const double SEED_MARGIN = 0.02;

// the box of the element and of all the states around the told ones: one left without it is drawn far too large
static QRectF seedOf(const Cyberiada::Element* element, QMap<QString, QRectF>* places)
{
	const QString id = QString::fromStdString(element->get_id());
	QRectF inner;
	if (const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(element)) {
		for (const Cyberiada::Element* child: c->get_children()) inner |= seedOf(child, places);
	}
	if (places->contains(id)) return places->value(id);
	if (!isState(element) || inner.isEmpty()) return inner;
	const double margin = inner.height() * SEED_MARGIN;
	places->insert(id, inner.adjusted(-margin, -margin, margin, margin));
	return places->value(id);
}

void CyberiadaSMModel::followFile(const QString& file)
{
	filePath = QFileInfo(file).absoluteFilePath();
	fileFormat = Cyberiada::formatCyberiada10;
	if (root) root->set_file(filePath.toStdString(), fileFormat);
}

bool CyberiadaSMModel::layOut(const QString& undoText, const QString& verb, bool frame, const std::function<void(bool)>& layout)
{
	// rebuild the state machine border only when it was explicitly present, so a
	// single frameless machine stays frameless (read before the geometry is
	// cleaned); a document with several machines gets every border from the
	// library anyway, the machines placed side by side (EDIT-NODE-4)
	Cyberiada::StateMachineList sms = root->get_state_machines();
	bool reconstruct_sm = !sms.empty();
	for (Cyberiada::StateMachineList::const_iterator sm = sms.begin(); sm != sms.end(); sm++) {
		if (!(*sm)->has_geometry()) { reconstruct_sm = false; break; }
	}
	UndoScope scope(this, undoText);
	beginResetModel();
	try {
		layout(reconstruct_sm || frame);
	} catch (const Cyberiada::Exception&) {
		endResetModel();
		return false;
	}
	markRegionsStored();
	endResetModel();
	GestureLog::instance().logAction(verb);
	return true;
}

bool CyberiadaSMModel::reconstructGeometry(Cyberiada::LayoutRouting routing, bool frame)
{
	if (machineReadOnly() || !root) return false;
	return layOut(tr("geometry reconstruction"), "reconstruct", frame, [this, routing](bool reconstruct_sm) {
		root->reconstruct_geometry(reconstruct_sm, routing);
	});
}

bool CyberiadaSMModel::updateGeometry(Cyberiada::LayoutRouting routing)
{
	if (readOnly() || !root) return false;
	// the drawn elements keep their places, the geometry-less ones are laid
	// out around them (EDIT-NODE-4); the same border rule as the reconstruction
	return layOut(tr("geometry update"), "update-geometry", false, [this, routing](bool reconstruct_sm) {
		root->update_geometry(reconstruct_sm, routing);
	});
}

// the layout pushes apart what lies on each other and the rest with it: a mark told on a state beside it is left
// to the flow
static void clearMarks(const Cyberiada::ElementCollection* parent, QMap<QString, QRectF>* places)
{
	const Cyberiada::ConstElementList children = parent->get_children();
	for (const Cyberiada::Element* mark: children) {
		const QString id = QString::fromStdString(mark->get_id());
		if (const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(mark)) clearMarks(c, places);
		if (!mark->has_point_geometry() || !places->contains(id)) continue;
		for (const Cyberiada::Element* state: children) {
			if (isState(state) && places->value(QString::fromStdString(state->get_id())).intersects(places->value(id))) {
				places->remove(id);
				break;
			}
		}
	}
}

bool CyberiadaSMModel::arrangeGeometry(const QMap<QString, QRectF>& boxes, Cyberiada::LayoutRouting routing, bool frame)
{
	if (machineReadOnly() || !root) return false;
	return layOut(tr("geometry reconstruction"), "reconstruct", frame, [&](bool reconstruct_sm) {
		root->reconstruct_geometry(reconstruct_sm, routing);
		QMap<QString, QRectF> places = boxes;
		for (const Cyberiada::StateMachine* sm: root->get_state_machines()) {
			seedOf(sm, &places);
			clearMarks(sm, &places);
		}
		// so large that most of the states hold their texts
		QList<double> factors;
		for (QMap<QString, QRectF>::const_iterator i = places.constBegin(); i != places.constEnd(); ++i) {
			const Cyberiada::Element* e = idToElement(i.key());
			if (!e || !isState(e) || i.value().width() < 1.0 || i.value().height() < 1.0) continue;
			const Cyberiada::Rect r = static_cast<const Cyberiada::ElementCollection*>(e)->get_geometry_rect();
			factors << qMax(r.width / i.value().width(), r.height / i.value().height());
		}
		std::sort(factors.begin(), factors.end());
		const double factor = factors.isEmpty() ? 1.0 : factors.at(qMax(0, int(std::ceil(SEED_FIT * factors.size())) - 1));
		// the places are of the page
		root->clean_geometry();
		root->set_geometry(Cyberiada::geometryFormatLegacyYED);
		for (QMap<QString, QRectF>::const_iterator i = places.constBegin(); i != places.constEnd(); ++i) {
			Cyberiada::Element* e = idToElement(i.key());
			if (!e) continue;
			const QRectF r(i.value().topLeft() * factor, i.value().size() * factor);
			if (e->has_point_geometry()) {
				static_cast<Cyberiada::Vertex*>(e)->update_geometry(Cyberiada::Point(r.center().x(), r.center().y()));
			} else if (r.width() < 1.0 || r.height() < 1.0) {
				continue;
			} else if (Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(e)) {
				c->update_geometry(Cyberiada::Rect(r.x(), r.y(), r.width(), r.height()));
			} else if (Cyberiada::Comment* c = dynamic_cast<Cyberiada::Comment*>(e)) {
				c->update_geometry(Cyberiada::Rect(r.x(), r.y(), r.width(), r.height()));
			} else if (Cyberiada::ChoicePseudostate* c = dynamic_cast<Cyberiada::ChoicePseudostate*>(e)) {
				c->update_geometry(Cyberiada::Rect(r.x(), r.y(), r.width(), r.height()));
			}
		}
		root->convert_geometry(Cyberiada::geometryFormatQt);
		root->arrange_geometry(reconstruct_sm, routing);
		root->convert_geometry(Cyberiada::geometryFormatQt);
	});
}

bool CyberiadaSMModel::regionsStored() const
{
	return root && root->meta().regions_stored();
}

void CyberiadaSMModel::markRegionsStored()
{
	if (!root || root->meta().regions_stored()) return;
	root->meta().set_regions_stored(true);
	root->update_metainfo_element();
}

void CyberiadaSMModel::storeRegions()
{
	if (machineReadOnly()) return;
	markRegionsStored();
}

void CyberiadaSMModel::setRegion(Cyberiada::Element* element, const Cyberiada::Rect& region)
{
	Cyberiada::State* state = dynamic_cast<Cyberiada::State*>(element);
	if (machineReadOnly() || !state) return;
	state->update_region_geometry_rect(region);
}

bool CyberiadaSMModel::regionRect(const Cyberiada::Element* element, Cyberiada::Rect& out)
{
	const Cyberiada::State* state = dynamic_cast<const Cyberiada::State*>(element);
	if (!state || !state->is_composite_state() || !state->has_region_geometry()) return false;
	out = state->get_region_geometry_rect();
	return true;
}

QMarginsF CyberiadaSMModel::regionMargins(const Cyberiada::Rect& rect, const Cyberiada::Rect& region)
{
	// Qt frames: the rect by its centre, the region off that centre
	return QMarginsF(rect.width / 2.0 + region.x - region.width / 2.0,
					 rect.height / 2.0 + region.y - region.height / 2.0,
					 rect.width / 2.0 - region.x - region.width / 2.0,
					 rect.height / 2.0 - region.y - region.height / 2.0);
}

bool CyberiadaSMModel::updateBands(const QModelIndex& index, const Cyberiada::Rect& rect,
								   const Cyberiada::Rect& region)
{
	if (machineReadOnly()) return false;
	Cyberiada::State* state = dynamic_cast<Cyberiada::State*>(indexToElement(index));
	if (!state || !state->has_geometry() || !state->has_region_geometry()) return false;
	UndoScope scope(this, tr("geometry"));
	Cyberiada::Rect current = state->get_geometry_rect();
	if (current.almost_equal(rect)) {
		state->update_region_geometry_rect(region);
		emit dataChanged(index, index);
		return true;
	}
	// updateGeometry keeps the region's place off the centre and adds the size
	// change of the border: preset it so that it lands on the region asked for
	state->update_region_geometry_rect(Cyberiada::Rect(region.x, region.y,
		region.width - (rect.width - current.width), region.height - (rect.height - current.height)));
	if (!updateGeometry(index, rect, false, true)) return false;
	// the moved border may reach out of the parent's region
	growToFitChildren(state);
	return true;
}

bool CyberiadaSMModel::growToFitText(const QModelIndex& index, const Cyberiada::Rect& rect)
{
	if (machineReadOnly()) return false;
	Cyberiada::State* state = dynamic_cast<Cyberiada::State*>(indexToElement(index));
	if (!state || !state->has_geometry()) return false;
	UndoScope scope(this, tr("geometry"));
	// reattach=false: the item re-bases the incident endpoints through sizeChanged,
	// holding their absolute place (EDIT-EDGE-1)
	if (!updateGeometry(index, rect, false, false)) return false;
	// the grown border may reach out of the parent's region
	growToFitChildren(state);
	return true;
}

// a shown comment inside a state is given a text-sized geometry by its item
// (EDIT-NODE-11) so the state grows to contain it (EDIT-NODE-2, polygon P-4);
// a comment with no state container (an SM-direct one) keeps no stored rect and
// floats on the frame (EDIT-NODE-13), so it is left geometry-less
bool CyberiadaSMModel::growToFitComment(const QModelIndex& index, const Cyberiada::Rect& rect)
{
	if (readOnly()) return false;
	Cyberiada::Element* element = indexToElement(index);
	if (!element || !Cyberiada::element_is_comment(element)) return false;
	Cyberiada::State* parent = dynamic_cast<Cyberiada::State*>(element->get_parent());
	if (!parent || !parent->has_geometry()) return false;
	UndoScope scope(this, tr("comment geometry"));
	if (!updateGeometry(index, rect, false, false)) return false;
	// the comment now counts in the content: grow the state about its centre to
	// contain it, keeping the siblings in place
	growToFitChildren(element, false);
	return true;
}

// the written document declares its geometry (7.1): the editor writes the
// exact sizes or none at all; the yEd formats carry no metainformation
void CyberiadaSMModel::declareGeometry(Cyberiada::DocumentFormat f, bool skip_geometry)
{
	if (!root || f != Cyberiada::formatCyberiada10) return;
	Cyberiada::DocumentGeometryDeclaration g = skip_geometry ?
		Cyberiada::geometryDeclarationNone : Cyberiada::geometryDeclarationFull;
	if (root->meta().get_geometry() == g) return;
	root->meta().set_geometry(g);
	root->update_metainfo_element();
	QModelIndex comment_index = elementToIndex(root->get_meta_element());
	emit dataChanged(comment_index, comment_index);
	emit dataChanged(documentIndex(), documentIndex());
}

void CyberiadaSMModel::saveDocument(bool round)
{
	if (readOnly()) return;
	if (root && !root->get_file_path().empty()) {
		declareGeometry(root->get_file_format(), false);
		root->save(round);
		undo->setClean();
	}
}

void CyberiadaSMModel::saveAsDocument(const QString& path, Cyberiada::DocumentFormat f,
									  bool round, bool skip_geometry, bool check_initial,
									  bool strict_actions, bool skip_empty_behavior)
{
	if (root) {
		declareGeometry(f, skip_geometry);
		root->save_as(path.toStdString(), f, round, skip_geometry, check_initial,
					  strict_actions, skip_empty_behavior);
		filePath = QString(root->get_file_path().c_str());
		fileFormat = root->get_file_format();
		undo->setClean();
	}
}

void CyberiadaSMModel::saveAsDocument(const QString& path, Cyberiada::DocumentFormat f, bool round)
{
	if (root) {
		declareGeometry(f, false);
		root->save_as(path.toStdString(), f, round);
		filePath = QString(root->get_file_path().c_str());
		fileFormat = root->get_file_format();
		undo->setClean();
	}
}

QVariant CyberiadaSMModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid() || index == rootIndex())
		return QVariant();

	const Cyberiada::Element *element;
	int column = index.column();
	
	switch(role) {
	case Qt::DisplayRole:
	case Qt::ToolTipRole:
	case Qt::EditRole:
		element = static_cast<const Cyberiada::Element*>(index.internalPointer());
		MY_ASSERT(element);		
		if (column == 0) {
			if (element->get_type() == Cyberiada::elementRoot) {
				const Cyberiada::Document* doc = static_cast<const Cyberiada::Document*>(element);
				MY_ASSERT(doc);
				return QString(doc->meta().get_string(CYBERIADA_META_NAME).c_str());
			} else if (element->get_type() == Cyberiada::elementTransition) {
				const Cyberiada::Transition* trans = static_cast<const Cyberiada::Transition*>(element);
				// an end may be unresolvable for the moment a reparent removes then
				// re-adds a referenced node (the model is queried between the two
				// signals): fall back to the raw id rather than assert
				QString id = trans->source_element_id().c_str();
				const Cyberiada::Element* source = idToElement(id);
				QString source_name = source ? source->get_name().c_str() : QString();
				if (source_name.isEmpty()) {
					source_name = QString("[") + id + "]";
				}
				id = trans->target_element_id().c_str();
				const Cyberiada::Element* target = idToElement(id);
				QString target_name = target ? target->get_name().c_str() : QString();
				if (target_name.isEmpty()) {
					target_name = QString("[") + id + "]";
				}				
				return QString(source_name + " -> " + target_name);
			} else if (element->get_type() == Cyberiada::elementConnection) {
				const Cyberiada::Connection* connection = static_cast<const Cyberiada::Connection*>(element);
				return QString(connectionEndName(connection->source_element_id()) + " -> " +
							   connectionEndName(connection->target_element_id()));
			} else if (element->get_type() == Cyberiada::elementArchitecture) {
				return tr("Architecture");
			} else if (element->get_type() == Cyberiada::elementArchElement && role != Qt::EditRole) {
				const Cyberiada::ArchElement* arch = static_cast<const Cyberiada::ArchElement*>(element);
				QString name = QString::fromStdString(arch->get_name());
				if (!arch->get_title().empty()) name += QString::fromUtf8(" \u00b7 ") + QString::fromStdString(arch->get_title());
				return name;
			} else {
				QString name = element->get_name().c_str();
				// a state machine with no geometry is not drawn on the scene: show
				// its name bracketed in the tree (EDIT-STRUCT-11); the rename editor
				// (EditRole) keeps the plain name
				if (role != Qt::EditRole &&
					element->get_type() == Cyberiada::elementSM && !element->has_geometry()) {
					QString base = name.isEmpty() ? QString(element->get_id().c_str()) : name;
					return QString("[") + base + "]";
				}
				if (name.isEmpty()) {
					name = QString("[") + element->get_id().c_str() + "]";
				}
				return name;
			}
		} else {
			return QVariant();
		}
	case Qt::DecorationRole:
		if (column == 0) {
			return QVariant(getIndexIcon(index));
		} else {
			return QVariant();
		}
	default:
		return QVariant();
	}
}

// a port as element.port, a junction by its id (EDIT-ARCH-17)
QString CyberiadaSMModel::connectionEndName(const Cyberiada::ID& id) const
{
	const Cyberiada::Element* end = idToElement(QString::fromStdString(id));
	if (!end) return QString("[") + QString::fromStdString(id) + "]";
	if (end->get_type() == Cyberiada::elementPort && end->get_parent()) {
		return QString::fromStdString(end->get_parent()->get_name() + "." + end->get_name());
	}
	return QString::fromStdString(end->get_id());
}

QIcon CyberiadaSMModel::getElementIcon(Cyberiada::ElementType type) const
{
	if (icons.find(type) != icons.end()) {
		return icons[type];
	} else {
		return emptyIcon;
	}	
}

QIcon CyberiadaSMModel::getIndexIcon(const QModelIndex& index) const
{
	if (!index.isValid() || index == rootIndex()) return emptyIcon;
	const Cyberiada::Element *element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	// a not-drawn state machine (no geometry) carries the greyed icon (EDIT-STRUCT-11)
	if (element->get_type() == Cyberiada::elementSM && !element->has_geometry()) {
		return grayedSMIcon;
	}
	// the root of an architecture carries the icon of the architectures (EDIT-ARCH-21)
	if (element->get_type() == Cyberiada::elementRoot && root && root->is_architecture()) {
		return getElementIcon(Cyberiada::elementArchitecture);
	}
	return getElementIcon(element->get_type());
}

bool CyberiadaSMModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
	if (machineReadOnly()) return false;
	if(index.isValid() && role == Qt::EditRole && index.column() == 0) {
		return updateTitle(index, value.toString());
	}
	return false;
}

bool CyberiadaSMModel::updateID(const QModelIndex& index, const QString& new_value)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("id"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (new_value.size() == 0) {
		// empty id is not allowed
		return false;
	}
	Cyberiada::ID new_id(new_value.toStdString());
	if (root->find_element_by_id(new_id) != NULL) {
		// the id is already available in the document
		return false;
	}
	Cyberiada::ID old_id = element->get_id();
	element->set_id(new_id);
	// transitions reference elements by id; keep them consistent
	// (comment subject ids are not updated yet)
	Cyberiada::StateMachineList sms = root->get_state_machines();
	for (Cyberiada::StateMachineList::iterator i = sms.begin(); i != sms.end(); i++) {
		std::vector<Cyberiada::Transition*> transitions = (*i)->get_transitions();
		for (std::vector<Cyberiada::Transition*>::iterator j = transitions.begin();
			 j != transitions.end(); j++) {
			Cyberiada::Transition* t = *j;
			if (t->source_element_id() == old_id || t->target_element_id() == old_id) {
				t->update(t->source_element_id() == old_id ? new_id : t->source_element_id(),
						  t->target_element_id() == old_id ? new_id : t->target_element_id());
				QModelIndex ti = elementToIndex(t);
				emit dataChanged(ti, ti);
			}
		}
	}
	GestureLog::instance().logAction("update-id " + QString::fromStdString(old_id) + " " +
									 QString::fromStdString(new_id));
	emit dataChanged(index, index);
	return true;
}

static bool isState(const Cyberiada::Element* element)
{
	return element->get_type() == Cyberiada::elementSimpleState ||
		element->get_type() == Cyberiada::elementCompositeState;
}

// another state of the same level already carries the name
static bool siblingStateNamed(const Cyberiada::Element* element, const Cyberiada::Name& name)
{
	const Cyberiada::ElementCollection* parent =
		dynamic_cast<const Cyberiada::ElementCollection*>(element->get_parent());
	if (!parent || !parent->has_children()) return false;
	Cyberiada::ConstElementList children = parent->get_children();
	for (Cyberiada::ConstElementList::const_iterator i = children.begin(); i != children.end(); i++) {
		if (*i != element && isState(*i) && (*i)->get_name() == name) return true;
	}
	return false;
}

bool CyberiadaSMModel::updateTitle(const QModelIndex& index, const QString& new_value)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("rename"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	// the document meta comment (CGML_META) is not editable
	if (root && element == root->get_meta_element()) return false;
	Cyberiada::Name new_name(new_value.toStdString());
	// the states of one level are told apart by name; the vertices have none
	if (isState(element) && (new_value.trimmed().isEmpty() || siblingStateNamed(element, new_name))) {
		return false;
	}
	// an entry/exit point carries a non-empty name (EDIT-SEM-7); a submachine state's
	// point is named after a point of the referenced machine (EDIT-SEM-8)
	if (element->get_type() == Cyberiada::elementEntryPoint ||
	    element->get_type() == Cyberiada::elementExitPoint) {
		if (new_value.trimmed().isEmpty()) return false;
		if (!submachinePointNameAllowed(root, element, new_name)) return false;
	}
	// a transition carries no name; its text is the action label, not a title (PNST 1044)
	if (element->get_type() == Cyberiada::elementTransition) return false;
	element->set_name(new_name);
	GestureLog::instance().logAction("rename " + qid(element) + " " + logEsc(new_value));
	emit dataChanged(index, index);
	reconcileFragments();
	return true;
}

bool CyberiadaSMModel::updateSubmachineReference(const QModelIndex& index, const QString& new_value)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("submachine reference"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element || element->get_type() != Cyberiada::elementSubmachineState) return false;
	if (new_value.trimmed().isEmpty()) return false;
	// a submachine state never references its own machine (PNST 1044 8.1.1)
	const Cyberiada::Element* own = containingMachine(element);
	if (own && own->get_id() == new_value.trimmed().toStdString()) return false;
	static_cast<Cyberiada::SubmachineState*>(element)->set_submachine_reference(new_value.toStdString());
	GestureLog::instance().logAction("set-submachine-reference " + qid(element) + " " + logEsc(new_value));
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::setColor(const QModelIndex& index, const QString& color)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("color"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (!Cyberiada::element_set_color(element, color.toStdString())) return false;
	GestureLog::instance().logAction("set-color " + qid(element) + " " + logEsc(color));
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::isCollapsed(const Cyberiada::Element* e)
{
	return e && e->get_type() == Cyberiada::elementCompositeState && e->has_children() &&
		static_cast<const Cyberiada::State*>(e)->is_collapsed();
}

const Cyberiada::Element* CyberiadaSMModel::collapsedAround(const Cyberiada::Element* e)
{
	const Cyberiada::Element* found = nullptr;
	for (const Cyberiada::Element* p = e ? e->get_parent() : nullptr; p; p = p->get_parent()) {
		if (isCollapsed(p)) found = p;
	}
	return found;
}

bool CyberiadaSMModel::isWithin(const Cyberiada::Element* e, const Cyberiada::Element* container)
{
	for (; e; e = e->get_parent()) {
		if (e == container) return true;
	}
	return false;
}

bool CyberiadaSMModel::canCollapse(const Cyberiada::Element* e) const
{
	// the FA subset has no collapsed states
	return e && e->get_type() == Cyberiada::elementCompositeState && e->has_children() && !readOnly() && !isFA();
}

bool CyberiadaSMModel::setCollapsed(const QModelIndex& index, bool on)
{
	Cyberiada::Element* element = indexToElement(index);
	if (!canCollapse(element)) return false;
	Cyberiada::State* state = static_cast<Cyberiada::State*>(element);
	if (state->is_collapsed() == on) return true;
	UndoScope scope(this, on ? tr("collapse") : tr("expand"));
	state->set_collapsed(on);
	GestureLog::instance().logAction((on ? "collapse " : "expand ") + qid(element));
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::expandAround(const QModelIndex& index)
{
	const Cyberiada::Element* element = indexToElement(index);
	if (!element || readOnly()) return false;
	std::vector<const Cyberiada::Element*> hidden(1, element);
	if (element->get_type() == Cyberiada::elementTransition) {
		// a transition is hidden with its ends
		const Cyberiada::Transition* t = static_cast<const Cyberiada::Transition*>(element);
		hidden.push_back(idToElement(QString::fromStdString(t->source_element_id())));
		hidden.push_back(idToElement(QString::fromStdString(t->target_element_id())));
	}
	bool found = false;
	UndoScope scope(this, tr("expand"));
	for (const Cyberiada::Element* e : hidden) {
		for (const Cyberiada::Element* p = e ? e->get_parent() : nullptr; p; p = p->get_parent()) {
			if (isCollapsed(p) && setCollapsed(elementToIndex(p), false)) found = true;
		}
	}
	return found;
}

void CyberiadaSMModel::clearEmptyMark(Cyberiada::Element* e)
{
	Cyberiada::State* state = dynamic_cast<Cyberiada::State*>(e);
	if (state && !state->has_children()) state->set_collapsed(false);
}

void CyberiadaSMModel::clearEmptyMarks()
{
	Cyberiada::StateMachineList sms = root->get_state_machines();
	for (Cyberiada::StateMachine* sm : sms) {
		const Cyberiada::ElementList states = sm->find_elements_by_type(Cyberiada::elementSimpleState);
		for (Cyberiada::Element* state : states) clearEmptyMark(state);
	}
}

// blank lines separate the action blocks in the document text format, so a
// stored behaviour must not contain them - the saved file would not load back
static QString normalizedBehaviour(const QString& behaviour)
{
	QString s = behaviour;
	s.replace(QRegularExpression("[ \t\r]*\n([ \t\r]*\n)+"), "\n");
	return s.trimmed();
}

// EDIT-TEXT-6: 'EVENT / defer' is an internal reaction with the defer flag, not a
// behaviour literally named 'defer'; store it as the flag (as libcyberiadaml does
// on load) so the action round-trips, clearing the behaviour text
static Cyberiada::EventPropagation deferPropagation(std::string& behaviour)
{
	if (behaviour == "defer") { behaviour.clear(); return Cyberiada::eventPropagationDefer; }
	return Cyberiada::eventPropagationNone;
}

// another outgoing transition of the choice already carries the 'else' guard
// (the default branch of a choice is unique)
static bool choiceHasElse(const Cyberiada::LocalDocument* root, const Cyberiada::Element* choice,
						  const Cyberiada::Element* exclude)
{
	if (!root || !choice) return false;
	Cyberiada::ConstStateMachineList sms = root->get_state_machines();
	for (Cyberiada::ConstStateMachineList::const_iterator s = sms.begin(); s != sms.end(); s++) {
		std::vector<const Cyberiada::Transition*> trans = (*s)->get_transitions();
		for (std::vector<const Cyberiada::Transition*>::const_iterator t = trans.begin(); t != trans.end(); t++) {
			if (static_cast<const Cyberiada::Element*>(*t) == exclude) continue;
			if ((*t)->source_element_id() == choice->get_id() &&
				(*t)->get_action().get_guard() == "else") {
				return true;
			}
		}
	}
	return false;
}

// an initial or entry-point pseudostate already has an outgoing transition
// (its single default transition, EDIT-SEM-2)
static bool sourceHasOutgoing(const Cyberiada::LocalDocument* root, const Cyberiada::Element* source,
							  const Cyberiada::Element* exclude)
{
	if (!root || !source) return false;
	Cyberiada::ConstStateMachineList sms = root->get_state_machines();
	for (Cyberiada::ConstStateMachineList::const_iterator s = sms.begin(); s != sms.end(); s++) {
		std::vector<const Cyberiada::Transition*> trans = (*s)->get_transitions();
		for (std::vector<const Cyberiada::Transition*>::const_iterator t = trans.begin(); t != trans.end(); t++) {
			if (static_cast<const Cyberiada::Element*>(*t) == exclude) continue;
			if ((*t)->source_element_id() == source->get_id()) return true;
		}
	}
	return false;
}

// an event name follows the CyberiadaML action grammar: word characters, spaces
// and dots and an optional (parameters); a trigger outside it (a stray ':' and the
// like) saves an action that fails a strict reload (EDIT-TEXT-5)
static bool validEventName(const QString& trigger)
{
	if (trigger.isEmpty()) return true;
	// UseUnicodeProperties so \w matches any script's letters (Cyrillic, etc.),
	// not just ASCII - PNST 1044 event names may be non-Latin
	static const QRegularExpression re(
		QRegularExpression::anchoredPattern("\\w((\\w| |\\.)*\\w)?(\\(\\w+\\))?"),
		QRegularExpression::UseUnicodePropertiesOption);
	return re.match(trigger).hasMatch();
}

bool CyberiadaSMModel::updateAction(const QModelIndex& index,
									int action_index, const QString& new_trigger, const QString& new_guard,
									const QString& new_behaviour)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("action"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() == Cyberiada::elementSimpleState || element->get_type() == Cyberiada::elementCompositeState) {
		Cyberiada::State* state = static_cast<Cyberiada::State*>(element);
		std::vector<Cyberiada::Action>& actions = state->get_actions();
		if (action_index < 0 || action_index >= actions.size()) {
			return false;
		}
		Cyberiada::Action& a = actions[action_index];
		std::string behaviour = normalizedBehaviour(new_behaviour).toStdString();
        if (a.get_type() != Cyberiada::actionTransition) {
			a.update(behaviour);
        } else {
			if (new_trigger.length() == 0) return false;
			if (!validEventName(new_trigger)) return false;
			Cyberiada::EventPropagation prop = deferPropagation(behaviour);
			a.update(new_trigger.toStdString(), new_guard.toStdString(), behaviour, prop);
		}
    } else if (element->get_type() == Cyberiada::elementTransition) {
		Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
		Cyberiada::Element* src = idToElement(trans->source_element_id().c_str());
		if (src && src->get_type() == Cyberiada::elementChoice) {
			// an outgoing edge of a choice carries only a guard or the default
			// 'else', never a trigger or a behaviour, and only one edge is 'else'
			if (!new_trigger.trimmed().isEmpty() || !new_behaviour.trimmed().isEmpty()) return false;
			QString guard = new_guard.trimmed();
			if (guard.isEmpty()) return false;
			if (guard == "else" && choiceHasElse(root, src, element)) return false;
			trans->get_action().update(std::string(), guard.toStdString(), std::string());
		} else {
			// a transition action may have no trigger (initial, completion)
			if (new_trigger.isEmpty() && new_guard.isEmpty() && new_behaviour.trimmed().isEmpty()) return false;
			if (!validEventName(new_trigger)) return false;
			// a single newline in the guard is kept (a manually wrapped guard); a blank
			// line is collapsed so it never serializes as a block separator
			trans->get_action().update(new_trigger.toStdString(),
									   normalizedBehaviour(new_guard).toStdString(),
									   normalizedBehaviour(new_behaviour).toStdString());
		}
	} else {
		return false;
	}
	{
		// read back the stored action so the notation matches exactly
		int idx = action_index;
		QString text;
		if (element->get_type() == Cyberiada::elementSimpleState ||
			element->get_type() == Cyberiada::elementCompositeState) {
			Cyberiada::State* st = static_cast<Cyberiada::State*>(element);
			if (idx >= 0 && (size_t)idx < st->get_actions().size())
				text = logActionText(st->get_actions().at(idx));
		} else {
			idx = 0;
			text = logActionText(static_cast<Cyberiada::Transition*>(element)->get_action());
		}
		GestureLog::instance().logAction("update-action " + qid(element) + " " +
										 QString::number(idx) + " " + logEsc(text));
	}
	emit dataChanged(index, index);
	reconcileFragments();
	return true;
}

bool CyberiadaSMModel::updateTrigger(const QModelIndex& index, int action_index, const QString& new_trigger)
{
	if (machineReadOnly()) return false;
	Cyberiada::Element* element = indexToElement(index);
	if (!element || new_trigger.isEmpty() || !validEventName(new_trigger)) return false;
	UndoScope scope(this, tr("action"));
	Cyberiada::Action* action = nullptr;
	if (element->get_type() == Cyberiada::elementSimpleState || element->get_type() == Cyberiada::elementCompositeState) {
		std::vector<Cyberiada::Action>& actions = static_cast<Cyberiada::State*>(element)->get_actions();
		if (action_index < 0 || (size_t)action_index >= actions.size()) return false;
		action = &actions[action_index];
		if (action->get_type() != Cyberiada::actionTransition) return false;
	} else if (element->get_type() == Cyberiada::elementTransition) {
		Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
		const Cyberiada::Element* src = idToElement(trans->source_element_id().c_str());
		// an edge of a choice and of an initial vertex has no trigger
		if (src && (src->get_type() == Cyberiada::elementChoice || src->get_type() == Cyberiada::elementInitial)) return false;
		action_index = 0;
		action = &trans->get_action();
	} else {
		return false;
	}
	action->update(new_trigger.toStdString(), action->get_guard(), action->get_behavior(), action->get_propagation());
	GestureLog::instance().logAction("update-action " + qid(element) + " " +
									 QString::number(action_index) + " " + logEsc(logActionText(*action)));
	emit dataChanged(index, index);
	reconcileFragments();
	return true;
}

bool CyberiadaSMModel::newAction(const QModelIndex& index, Cyberiada::ActionType type, const QString& trigger, const QString& guard,
								 const QString& behaviour)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("action"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() == Cyberiada::elementSimpleState || element->get_type() == Cyberiada::elementCompositeState) {
		Cyberiada::State* state = static_cast<Cyberiada::State*>(element);
		std::vector<Cyberiada::Action>& actions = state->get_actions();
		std::string new_behaviour = normalizedBehaviour(behaviour).toStdString();
		if (type == Cyberiada::actionTransition) { 
			if (trigger.length() == 0) return false;
			if (!validEventName(trigger)) return false;
			Cyberiada::EventPropagation prop = deferPropagation(new_behaviour);
			actions.push_back(Cyberiada::Action(trigger.toStdString(), guard.toStdString(), new_behaviour, prop));
		} else {
			// at most one entry and one exit block per state (PNST 1044 6.8.1, EDIT-STRUCT-10)
			for (std::vector<Cyberiada::Action>::const_iterator a = actions.begin(); a != actions.end(); a++) {
				if (a->get_type() == type) return false;
			}
			actions.push_back(Cyberiada::Action(type, new_behaviour));
		}
	} else if (element->get_type() == Cyberiada::elementTransition) {
		if (trigger.isEmpty() && guard.isEmpty() && behaviour.trimmed().isEmpty()) return false;
		if (!validEventName(trigger)) return false;
		Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
		if (trans->has_action()) {
			// should edit available action
			return false;
		}
		trans->get_action().update(trigger.toStdString(),
								   normalizedBehaviour(guard).toStdString(),
								   normalizedBehaviour(behaviour).toStdString());
	} else {
		return false;
	}
	{
		QString text;
		if (element->get_type() == Cyberiada::elementSimpleState ||
			element->get_type() == Cyberiada::elementCompositeState) {
			Cyberiada::State* st = static_cast<Cyberiada::State*>(element);
			if (!st->get_actions().empty()) text = logActionText(st->get_actions().back());
		} else {
			text = logActionText(static_cast<Cyberiada::Transition*>(element)->get_action());
		}
		GestureLog::instance().logAction("new-action " + qid(element) + " " + logEsc(text));
	}
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::deleteAction(const QModelIndex& index, int action_index)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("action"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() == Cyberiada::elementSimpleState || element->get_type() == Cyberiada::elementCompositeState) {
		Cyberiada::State* state = static_cast<Cyberiada::State*>(element);
		std::vector<Cyberiada::Action>& actions = state->get_actions();
		if (action_index < 0 || action_index >= actions.size()) {
			return false;
		}
		actions.erase(actions.begin() + static_cast<size_t>(action_index));
	} else if (element->get_type() == Cyberiada::elementTransition) {
		Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
		if (!trans->has_action()) {
			return false;
		}
		trans->get_action().clear();
	} else {
		return false;
	}
	{
		int idx = element->get_type() == Cyberiada::elementTransition ? 0 : action_index;
		GestureLog::instance().logAction("delete-action " + qid(element) + " " + QString::number(idx));
	}
	emit dataChanged(index, index);
	reconcileFragments();
	return true;
}

bool CyberiadaSMModel::updateGeometry(const QModelIndex& index, const Cyberiada::Point& point, bool record)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("geometry"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (!element->has_point_geometry()) return false;
	Cyberiada::Vertex* v = static_cast<Cyberiada::Vertex*>(element);
	if (v->has_geometry()) {
		Cyberiada::Point cur = v->get_geometry_point();
		if (std::fabs(cur.x - point.x) < 0.001 && std::fabs(cur.y - point.y) < 0.001) return true;
	}
	v->update_geometry(point);
	// a derived re-base is reproduced on replay, so it records no gesture
	if (record) GestureLog::instance().logAction("move " + qid(element) + " " + logPt(point));
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::updateGeometry(const QModelIndex& index, const Cyberiada::Rect& rect, bool record, bool reattach)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("geometry"));
	Cyberiada::Element* element = indexToElement(index);
    if (!element) return false;
    if (!element->has_rect_geometry()) return false;
    // an update that leaves the rect unchanged is not a user gesture: skip it so
    // it pushes no undo step and records no (possibly id-less, unreplayable) move
    // - a scene item may re-apply its own geometry while it is being built
    Cyberiada::Rect current;
    if (element->get_type() == Cyberiada::elementChoice) {
        current = static_cast<Cyberiada::ChoicePseudostate*>(element)->get_geometry_rect();
    } else if (element->get_type() == Cyberiada::elementComment ||
               element->get_type() == Cyberiada::elementFormalComment) {
        current = static_cast<Cyberiada::Comment*>(element)->get_geometry_rect();
    } else {
        current = static_cast<Cyberiada::ElementCollection*>(element)->get_geometry_rect();
    }
    if (current.valid && rect.valid && current.almost_equal(rect)) return true;
    // a border set on a geometry-less document (format "none") is otherwise lost:
    // its snapshot omits geometry, so the change neither saves nor undoes. Adopt
    // the Qt format so the rect is serialised, undoable and persisted.
    if (rect.valid && root && root->get_geometry_format() == Cyberiada::geometryFormatNone) {
        root->set_geometry(Cyberiada::geometryFormatQt);
    }
    if (element->get_type() == Cyberiada::elementChoice) {
		Cyberiada::ChoicePseudostate* choice = static_cast<Cyberiada::ChoicePseudostate*>(element);
		choice->update_geometry(rect);
	} else if (element->get_type() == Cyberiada::elementComment || element->get_type() == Cyberiada::elementFormalComment) {
		Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(element);
        comment->update_geometry(rect);
	} else {
		Cyberiada::ElementCollection* ec = static_cast<Cyberiada::ElementCollection*>(element);
		// the region keeps its bands: its place off the centre stays and it takes
		// the size change of the border (EDIT-NODE-15)
		Cyberiada::State* st = dynamic_cast<Cyberiada::State*>(ec);
		if (st && st->has_region_geometry()) {
			Cyberiada::Rect r = st->get_region_geometry_rect();
			st->update_region_geometry_rect(!(current.valid && rect.valid) ? Cyberiada::Rect() :
				Cyberiada::Rect(r.x, r.y, std::max(0.0, r.width + rect.width - current.width),
								std::max(0.0, r.height + rect.height - current.height)));
		}
        ec->update_geometry(rect);
	}
	// a derived grow (growToFitChildren) is reproduced on replay by re-creating
	// the child, so it must not record a gesture of its own
	if (record) GestureLog::instance().logAction("move " + qid(element) + " " + logRect(rect));
	emit dataChanged(index, index);
	// a grow (the rect got larger) may reach the element's siblings: push them
	// clear so a container never overlaps a peer (NODE-6). A plain move (same
	// size) or a shrink pushes nothing.
	if (current.valid && rect.valid &&
		(rect.width > current.width + 0.01 || rect.height > current.height + 0.01)) {
		pushSiblingsClear(element, current, rect);
	}
	// the bends of a stored loop are model geometry: they follow every resize, while
	// the item layer re-clamps only the endpoints (EDIT-EDGE-22)
	if (current.valid && rect.valid) {
		reattachLoopBends(element, current, rect, !reattach);
	}
	// a model-driven size change moved the border out from under the attached
	// transition endpoints; snap them back onto it. The interactive border drag
	// passes reattach=false and re-clamps in the item layer instead (EDIT-EDGE-1).
	if (reattach && current.valid && rect.valid) {
		reattachTransitions(element, current, rect);
		reattachCommentLinks(element, current, rect);
		// a state may not shrink below its children: the interactive drag clamps the
		// border to the content, so a model-driven resize (the move verb) re-contains
		// them too, or a child is left drawn outside the shrunk parent (EDIT-NODE-1)
		Cyberiada::ElementCollection* coll = dynamic_cast<Cyberiada::ElementCollection*>(element);
		if (coll && !coll->get_children().empty()) {
			growToFitChildren(coll->get_children().front(), false);  // grow about the centre, children keep their places
		}
	}
	return true;
}

bool CyberiadaSMModel::updateLabel(const QModelIndex& index, const Cyberiada::Point& label_point)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("label"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() != Cyberiada::elementTransition) return false;
	Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
	trans->update_label(label_point);
	{
		QString verb = "label " + qid(element);
		if (label_point.valid) verb += " " + logPt(label_point);
		GestureLog::instance().logAction(verb);
	}
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::updateLabel(const QModelIndex& index, const Cyberiada::Rect& label_rect)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("label"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() != Cyberiada::elementTransition) return false;
	Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
	trans->update_label(label_rect);
	{
		QString verb = "label " + qid(element);
		if (label_rect.valid) verb += " " + logRect(label_rect);
		GestureLog::instance().logAction(verb);
	}
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::updateGeometry(const QModelIndex& index, const Cyberiada::Point& source, const Cyberiada::Point& target)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("geometry"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() != Cyberiada::elementTransition) return false;
	Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
    // TODO
    trans->update(source, target);
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::updateGeometry(const QModelIndex& index, const Cyberiada::Polyline& pl)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("geometry"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() != Cyberiada::elementTransition) return false;
	Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
	// TODO
    trans->update(pl);
	{
		QString verb = "polyline " + qid(element);
		for (Cyberiada::Polyline::const_iterator i = pl.begin(); i != pl.end(); i++) {
			verb += " " + logPt(*i);
		}
		GestureLog::instance().logAction(verb);
	}
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::updateGeometry(const QModelIndex &index, const Cyberiada::ID &source, const Cyberiada::ID &target)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("geometry"));
    Cyberiada::Element* element = indexToElement(index);
    if (!element) return false;
    if (element->get_type() != Cyberiada::elementTransition) return false;
    Cyberiada::Transition* trans = static_cast<Cyberiada::Transition*>(element);
    Cyberiada::Element* se = root->find_element_by_id(source);
    Cyberiada::Element* te = root->find_element_by_id(target);
    if (se == NULL || te == NULL) {
        // the id isn't available in the document
        return false;
    }
    // EDIT-STRUCT-4: a retarget must keep both ends in one machine; a cross-machine
    // rebind corrupts the document (an edge that spans two machines), so refuse it
    Cyberiada::StateMachine* sm = root->get_parent_sm(se);
    if (!sm || root->get_parent_sm(te) != sm) return false;
    trans->update(source, target);
    // the id encodes the endpoints (source-target); a retarget renames it so a
    // transition drawn as a loop no longer keeps its loop id
    Cyberiada::ID base = source + "-" + target;
    Cyberiada::ID newId = base;
    for (int n = 2; root->find_element_by_id(newId) != NULL &&
                    root->find_element_by_id(newId) != element; n++) {
        newId = base + "-" + std::to_string(n);
    }
    if (newId != element->get_id()) {
        element->set_id(newId);
    }
    emit dataChanged(index, index);
    return true;
}

// the half-extent the children of pc need from its centre, on each axis; the
// parent's own rect is excluded, so this is the bare content the border must
// hold. Children are stored parent-centre-relative, so |centre| + half-size is
// the reach; a point pseudostate reaches its vertex radius about its point.
void CyberiadaSMModel::childrenHalfExtent(const Cyberiada::ElementCollection* pc,
										  double& halfW, double& halfH) const
{
	halfW = 0.0;
	halfH = 0.0;
	if (!pc) return;
	Cyberiada::ConstElementList kids = pc->get_children();
	for (Cyberiada::ConstElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if (isConnectionPoint(*i)) continue;
		const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(*i);
		if (c && c->has_geometry()) {
			Cyberiada::Rect cr = c->get_geometry_rect();
			halfW = std::max(halfW, std::fabs(cr.x) + cr.width / 2.0);
			halfH = std::max(halfH, std::fabs(cr.y) + cr.height / 2.0);
			continue;
		}
		const Cyberiada::Vertex* v = dynamic_cast<const Cyberiada::Vertex*>(*i);
		if (v && v->has_point_geometry() && v->has_geometry()) {
			Cyberiada::Point vp = v->get_geometry_point();
			halfW = std::max(halfW, std::fabs(double(vp.x)) + double(VERTEX_POINT_RADIUS));
			halfH = std::max(halfH, std::fabs(double(vp.y)) + double(VERTEX_POINT_RADIUS));
		}
	}
}

// the children's bounding box relative to pc's centre (each edge), or all-zero if none
void CyberiadaSMModel::childrenExtent(const Cyberiada::ElementCollection* pc,
									  double& left, double& right, double& top, double& bottom,
									  bool pointRadius) const
{
	left = right = top = bottom = 0.0;
	bool any = false;
	if (!pc) return;
	Cyberiada::ConstElementList kids = pc->get_children();
	for (Cyberiada::ConstElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		if (isConnectionPoint(*i)) continue;
		double l, r, t, b;
		// count every rect child the resize holds in place (a state, a rect choice,
		// a comment) so sizing and holding cover the same set, then point children
		Cyberiada::Rect cr;
		if (elementRect(*i, cr)) {
			l = cr.x - cr.width / 2.0; r = cr.x + cr.width / 2.0;
			t = cr.y - cr.height / 2.0; b = cr.y + cr.height / 2.0;
		} else {
			const Cyberiada::Vertex* v = dynamic_cast<const Cyberiada::Vertex*>(*i);
			if (!(v && v->has_point_geometry() && v->has_geometry())) continue;
			Cyberiada::Point vp = v->get_geometry_point();
			// the save writes a frameless/stored rect around the point centres, not
			// the drawn circles; the load-time grow must measure the same way or it
			// inflates the border by the radius on reopen (EDIT-NODE-17)
			double pad = pointRadius ? VERTEX_POINT_RADIUS : 0.0;
			l = vp.x - pad; r = vp.x + pad;
			t = vp.y - pad; b = vp.y + pad;
		}
		if (!any) { left = l; right = r; top = t; bottom = b; any = true; }
		else { left = std::min(left, l); right = std::max(right, r);
			   top = std::min(top, t); bottom = std::max(bottom, b); }
	}
}

// shift every direct child of pc by (dx, dy) so it holds its absolute place when
// the parent centre moves during a directional grow
void CyberiadaSMModel::rebaseChildren(Cyberiada::ElementCollection* pc, double dx, double dy)
{
	if (!pc || (std::fabs(dx) < 1e-6 && std::fabs(dy) < 1e-6)) return;
	Cyberiada::ElementList kids = pc->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		// a rect child (a state, a choice or a comment) and a point child (a
		// pseudostate or an entry/exit point) each hold their absolute place
		Cyberiada::Rect cr;
		if (elementRect(*i, cr)) {
			updateGeometry(elementToIndex(*i), Cyberiada::Rect(cr.x + dx, cr.y + dy, cr.width, cr.height), false);
			continue;
		}
		Cyberiada::Vertex* v = dynamic_cast<Cyberiada::Vertex*>(*i);
		if (v && v->has_point_geometry() && v->has_geometry()) {
			Cyberiada::Point vp = v->get_geometry_point();
			updateGeometry(elementToIndex(v), Cyberiada::Point(vp.x + dx, vp.y + dy), false);
		}
	}
}

bool CyberiadaSMModel::clearStateMachineBorder(const QModelIndex& index)
{
	if (machineReadOnly() || !root) return false;
	Cyberiada::Element* el = indexToElement(index);
	if (!el || el->get_type() != Cyberiada::elementSM) return false;
	Cyberiada::ElementCollection* sm = static_cast<Cyberiada::ElementCollection*>(el);
	if (!sm->has_geometry()) return false;   // already frameless, nothing to clear
	// one undo step: the before-snapshot is taken here, before the re-base, so undo
	// restores both the children and the border
	UndoScope scope(this, tr("clear border"));
	// the border centre is the rect's x,y (Qt centre coords); +centre maps the
	// children back to global coordinates, the inverse of the adopt-a-border re-base
	Cyberiada::Rect c = sm->get_geometry_rect();
	rebaseChildren(sm, c.x, c.y);
	updateGeometry(index, Cyberiada::Rect(), false);
	return true;
}

// the box of a sibling that is pushed: a rect element or a point vertex, as centre
// and half sizes; false for one without geometry
static bool siblingBox(const Cyberiada::Element* s, double& cx, double& cy, double& hw, double& hh)
{
	const Cyberiada::ElementCollection* sc = dynamic_cast<const Cyberiada::ElementCollection*>(s);
	const Cyberiada::Vertex* sv = dynamic_cast<const Cyberiada::Vertex*>(s);
	if (sc && sc->has_geometry()) {
		Cyberiada::Rect r = sc->get_geometry_rect();
		cx = r.x; cy = r.y; hw = r.width / 2.0; hh = r.height / 2.0;
		return true;
	}
	if (sv && sv->has_point_geometry() && sv->has_geometry()) {
		Cyberiada::Point p = sv->get_geometry_point();
		cx = p.x; cy = p.y; hw = hh = VERTEX_POINT_RADIUS;
		return true;
	}
	return false;
}

// move a pushed sibling of gp towards (x, y), settled in a slot clear of the other
// children too - a push can shove it into a third sibling (a cascade overlap);
// freeChildCentre resolves it and is a no-op when the push sufficed
void CyberiadaSMModel::settleSibling(Cyberiada::ElementCollection* gp, Cyberiada::Element* s,
									 double hw, double hh, double x, double y)
{
	Cyberiada::Point f = freeChildCentre(gp, s, hw * 2.0, hh * 2.0, Cyberiada::Point(x, y));
	if (s->has_rect_geometry()) {
		updateGeometry(elementToIndex(s), Cyberiada::Rect(f.x, f.y, hw * 2.0, hh * 2.0), false);
	} else {
		updateGeometry(elementToIndex(s), Cyberiada::Point(f.x, f.y), false);
	}
}

// pc just grew from oldRect to newRect (same parent-centre frame); shift the
// siblings it grew into outward by the per-side expansion so they no longer
// overlap it. Every sibling on a side moves by the same amount, so their mutual
// spacing is kept and no new sibling-sibling overlap appears; the caller's
// walk-up then grows pc's parent to re-contain the pushed siblings.
void CyberiadaSMModel::pushSiblingsClear(Cyberiada::Element* pc,
										 const Cyberiada::Rect& oldRect,
										 const Cyberiada::Rect& newRect)
{
	if (!pc) return;
	Cyberiada::ElementCollection* gp = dynamic_cast<Cyberiada::ElementCollection*>(pc->get_parent());
	if (!gp) return;   // a top-level pc has no siblings

	double oL = oldRect.x - oldRect.width / 2.0,  oR = oldRect.x + oldRect.width / 2.0;
	double oT = oldRect.y - oldRect.height / 2.0, oB = oldRect.y + oldRect.height / 2.0;
	double nL = newRect.x - newRect.width / 2.0,  nR = newRect.x + newRect.width / 2.0;
	double nT = newRect.y - newRect.height / 2.0, nB = newRect.y + newRect.height / 2.0;
	double eL = std::max(0.0, oL - nL), eR = std::max(0.0, nR - oR);
	double eT = std::max(0.0, oT - nT), eB = std::max(0.0, nB - oB);
	if (eL == 0.0 && eR == 0.0 && eT == 0.0 && eB == 0.0) return;

	Cyberiada::ElementList kids = gp->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		Cyberiada::Element* s = *i;
		double cx, cy, hw, hh;
		if (s == pc || !siblingBox(s, cx, cy, hw, hh)) continue;
		double sl = cx - hw, sr = cx + hw, st = cy - hh, sb = cy + hh;
		// skip a pre-existing overlap (not ours) and a sibling pc never reached
		bool overOld = sl < oR && oL < sr && st < oB && oT < sb;
		bool overNew = sl < nR && nL < sr && st < nB && nT < sb;
		if (overOld || !overNew) continue;
		double dx = 0.0, dy = 0.0;
		if (sl >= oR)      dx = eR;
		else if (sr <= oL) dx = -eL;
		if (st >= oB)      dy = eB;
		else if (sb <= oT) dy = -eT;
		if (dx == 0.0 && dy == 0.0) continue;
		settleSibling(gp, s, hw, hh, cx + dx, cy + dy);
	}
}

// pc was dropped (a drag released within its parent, the move verb): it stays, and
// each sibling it overlaps moves out the shorter way, away from it, to the placement
// gap (EDIT-NODE-6); the caller's growToFitChildren re-contains them
void CyberiadaSMModel::pushOverlappedSiblings(Cyberiada::Element* pc)
{
	Cyberiada::Rect pr;
	if (!pc || !elementRect(pc, pr) || pr.width <= 0.0 || pr.height <= 0.0) return;
	// the states drop; a comment or a choice is placed as it is (the GUI drop)
	Cyberiada::ElementType t = pc->get_type();
	if (t != Cyberiada::elementSimpleState && t != Cyberiada::elementCompositeState &&
		t != Cyberiada::elementSubmachineState) return;
	Cyberiada::ElementCollection* gp = dynamic_cast<Cyberiada::ElementCollection*>(pc->get_parent());
	if (!gp) return;
	double pL = pr.x - pr.width / 2.0,  pR = pr.x + pr.width / 2.0;
	double pT = pr.y - pr.height / 2.0, pB = pr.y + pr.height / 2.0;
	Cyberiada::ElementList kids = gp->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		Cyberiada::Element* s = *i;
		double cx, cy, hw, hh;
		if (s == pc || !siblingBox(s, cx, cy, hw, hh)) continue;
		double sl = cx - hw, sr = cx + hw, st = cy - hh, sb = cy + hh;
		if (!(sl < pR && pL < sr && st < pB && pT < sb)) continue;
		double dx = cx >= pr.x ? pR + PLACEMENT_GAP - sl : pL - PLACEMENT_GAP - sr;
		double dy = cy >= pr.y ? pB + PLACEMENT_GAP - st : pT - PLACEMENT_GAP - sb;
		if (std::fabs(dx) <= std::fabs(dy)) dy = 0.0;
		else dx = 0.0;
		settleSibling(gp, s, hw, hh, cx + dx, cy + dy);
	}
}

// find a centre in pc's child frame where a (w x h) box clears every existing
// child (skipping `skip` and transitions): keep `preferred` when it is already
// free, else the nearest free slot on a grid around it, else right of the content.
// paste/reparent place the incoming child clear of its new siblings (EDIT-NODE-6);
// the caller's growToFitChildren then grows pc to re-contain a slot that spilt out.
Cyberiada::Point CyberiadaSMModel::freeChildCentre(const Cyberiada::ElementCollection* pc,
                                                   const Cyberiada::Element* skip,
                                                   double w, double h,
                                                   const Cyberiada::Point& preferred) const
{
	if (w <= 0.0 || h <= 0.0) return preferred;   // no box to place
	struct Box { double l, r, t, b; };
	std::vector<Box> taken;
	double contentRight = 0.0;
	if (pc) {
		Cyberiada::ConstElementList kids = pc->get_children();
		for (Cyberiada::ConstElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
			if (*i == skip || (*i)->get_type() == Cyberiada::elementTransition) continue;
			double cx, cy, hw, hh;
			const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(*i);
			const Cyberiada::Vertex* v = dynamic_cast<const Cyberiada::Vertex*>(*i);
			// a comment is a sibling box as well
			const Cyberiada::Comment* m = dynamic_cast<const Cyberiada::Comment*>(*i);
			if ((c && c->has_geometry()) || (m && m->has_geometry())) {
				Cyberiada::Rect r = c ? c->get_geometry_rect() : m->get_geometry_rect();
				if (r.width <= 0.0 || r.height <= 0.0) continue;
				cx = r.x; cy = r.y; hw = r.width / 2.0; hh = r.height / 2.0;
			} else if (v && v->has_point_geometry() && v->has_geometry()) {
				Cyberiada::Point p = v->get_geometry_point();
				cx = p.x; cy = p.y; hw = hh = VERTEX_POINT_RADIUS;
			} else {
				continue;
			}
			Box box = { cx - hw, cx + hw, cy - hh, cy + hh };
			taken.push_back(box);
			contentRight = taken.size() == 1 ? box.r : std::max(contentRight, box.r);
		}
	}
	if (taken.empty()) return preferred;   // nothing to clear, keep the position

	const double g = PLACEMENT_GAP, hw = w / 2.0, hh = h / 2.0;
	// a box centred at (cx, cy) sits clear of every taken box with a g gap
	auto clear = [&](double cx, double cy) {
		for (size_t k = 0; k < taken.size(); k++) {
			const Box& t = taken[k];
			if (cx - hw < t.r + g && t.l - g < cx + hw &&
				cy - hh < t.b + g && t.t - g < cy + hh) return false;
		}
		return true;
	};
	if (clear(preferred.x, preferred.y)) return preferred;

	// scan expanding rings around the preferred centre - the nearest free slot
	const double stepX = w + g, stepY = h + g;
	for (int ring = 1; ring <= 8; ring++) {
		for (int dr = -ring; dr <= ring; dr++) {
			for (int dc = -ring; dc <= ring; dc++) {
				int ar = dr < 0 ? -dr : dr, ac = dc < 0 ? -dc : dc;
				if ((ar > ac ? ar : ac) != ring) continue;   // ring perimeter only
				double cx = preferred.x + dc * stepX, cy = preferred.y + dr * stepY;
				if (clear(cx, cy)) return Cyberiada::Point(cx, cy);
			}
		}
	}
	// packed: place right of the content (x-clearance alone makes it non-overlapping)
	return Cyberiada::Point(contentRight + hw + g, preferred.y);
}

bool CyberiadaSMModel::growToFitChildren(Cyberiada::Element* moved, bool directional, bool pointRadius)
{
	if (machineReadOnly() || !moved) return false;
	// re-entrancy guard: the re-base below writes child geometry, which can loop
	// back here through the scene
	if (m_growing) return false;
	m_growing = true;
	bool grew = false;
	// walk up: a grown parent may in turn no longer fit its own parent. Stop at
	// a collection without a real rectangle - a rect-less SM keeps no border and
	// reconstructs it from its content, so it must not be given a stored rect.
	for (Cyberiada::Element* e = moved; e; ) {
		Cyberiada::ElementCollection* pc =
			dynamic_cast<Cyberiada::ElementCollection*>(e->get_parent());
		if (!pc || !pc->has_geometry()) break;
		Cyberiada::Rect pr = pc->get_geometry_rect();
		if (!std::isfinite(pr.x) || !std::isfinite(pr.y)) break;
		if (pr.width <= 0.0 || pr.height <= 0.0 || pc->get_id().empty()) break;
		double cl, cr, ct, cb;
		childrenExtent(pc, cl, cr, ct, cb, pointRadius);
		if (!(std::isfinite(cl) && std::isfinite(cr) && std::isfinite(ct) && std::isfinite(cb))) {
			e = pc;
			continue;
		}
		// the children are placed in the region: the border holds them with its
		// bands, the region keeping them as the border moves (EDIT-NODE-15)
		Cyberiada::Rect region;
		if (regionRect(pc, region)) {
			QMarginsF m = regionMargins(pr, region);
			// a band only pushes the border outward; a border shrunk smaller than
			// its own region (a mid-shrink degenerate state) makes a margin negative,
			// which would pull the content envelope in and undergrow the parent,
			// leaving an off-centre child outside it (polygon P-5/P-6, EDIT-NODE-2)
			cl += region.x - std::max(0.0, m.left());  cr += region.x + std::max(0.0, m.right());
			ct += region.y - std::max(0.0, m.top());   cb += region.y + std::max(0.0, m.bottom());
		}
		if (directional) {
			// extend each edge outward to include the content, keeping the edges
			// the content does not push, and re-base the children to hold their
			// absolute place - the directional counterpart of the drag grow
			double L = std::min(-pr.width / 2.0, cl),  R = std::max(pr.width / 2.0, cr);
			double T = std::min(-pr.height / 2.0, ct), B = std::max(pr.height / 2.0, cb);
			if (R - L != pr.width || B - T != pr.height) {
				double offX = (L + R) / 2.0, offY = (T + B) / 2.0;   // centre shift
				rebaseChildren(pc, -offX, -offY);                    // hold children absolute
				updateGeometry(elementToIndex(pc),
							   Cyberiada::Rect(pr.x + offX, pr.y + offY, R - L, B - T), false);
				grew = true;
			}
		} else {
			// contain the new child by growing about the current centre (children
			// keep their stored positions) - used on create, where the freshly
			// placed child is the only one that may fall outside
			double halfW = std::max(std::fabs(cl), std::fabs(cr));
			double halfH = std::max(std::fabs(ct), std::fabs(cb));
			double newW = std::max((double)pr.width, 2.0 * halfW);
			double newH = std::max((double)pr.height, 2.0 * halfH);
			if (newW > pr.width + 0.001 || newH > pr.height + 0.001) {
				updateGeometry(elementToIndex(pc), Cyberiada::Rect(pr.x, pr.y, newW, newH), false);
				grew = true;
			}
		}
		e = pc;
	}
	m_growing = false;
	return grew;
}

// a node's box in its parent's frame: its rect, or a point vertex's drawn circle
static bool nodeBox(const Cyberiada::Element* e, Cyberiada::Rect& box)
{
	if (CyberiadaSMModel::elementRect(e, box)) return box.width > 0.0 && box.height > 0.0;
	const Cyberiada::Vertex* v = dynamic_cast<const Cyberiada::Vertex*>(e);
	if (!v || !v->has_point_geometry() || !v->has_geometry()) return false;
	Cyberiada::Point p = v->get_geometry_point();
	box = Cyberiada::Rect(p.x, p.y, 2.0 * VERTEX_POINT_RADIUS, 2.0 * VERTEX_POINT_RADIUS);
	return true;
}

static bool boxesOverlap(const Cyberiada::Rect& a, const Cyberiada::Rect& b)
{
	return std::fabs(a.x - b.x) * 2.0 < a.width + b.width &&
		   std::fabs(a.y - b.y) * 2.0 < a.height + b.height;
}

bool CyberiadaSMModel::canCenterInParent(const Cyberiada::Element* e) const
{
	Cyberiada::Rect box;
	if (!e || e->get_type() == Cyberiada::elementSM || !nodeBox(e, box)) return false;
	// a frameless machine frames its content, a submachine holds only its connectors
	const Cyberiada::ElementCollection* pc = dynamic_cast<const Cyberiada::ElementCollection*>(e->get_parent());
	return pc && pc->has_geometry() &&
		(pc->get_type() == Cyberiada::elementCompositeState || pc->get_type() == Cyberiada::elementSM);
}

bool CyberiadaSMModel::centerInParent(const QModelIndex& index, Qt::Orientation orientation)
{
	if (machineReadOnly()) return false;
	Cyberiada::Element* element = indexToElement(index);
	if (!canCenterInParent(element)) return false;
	Cyberiada::Rect box;
	nodeBox(element, box);
	bool horizontal = (orientation == Qt::Horizontal);
	double& axis = horizontal ? box.x : box.y;
	double from = axis;
	if (std::fabs(from) < GEOMETRY_TOLERANCE) return true;   // already centred: no step, no log
	axis = 0.0;
	UndoScope scope(this, tr("center"));
	Cyberiada::Rect r;
	if (elementRect(element, r)) {
		r.x = box.x; r.y = box.y;
		if (!updateGeometry(index, r, false)) return false;
	} else if (!updateGeometry(index, Cyberiada::Point(box.x, box.y), false)) {
		return false;
	}
	// the node stays exactly centred; a sibling it covers is pushed clear along the
	// axis, away from the node (one on the axis goes the way the node moved), then
	// settled clear of the others (EDIT-NODE-6)
	Cyberiada::ElementCollection* pc = static_cast<Cyberiada::ElementCollection*>(element->get_parent());
	Cyberiada::ElementList kids = pc->get_children();
	for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
		Cyberiada::Element* s = *i;
		Cyberiada::Rect sb;
		if (s == element || !nodeBox(s, sb) || !boxesOverlap(box, sb)) continue;
		double& at = horizontal ? sb.x : sb.y;
		double reach = (horizontal ? box.width + sb.width : box.height + sb.height) / 2.0 + PLACEMENT_GAP;
		at = (at > 0.0 || (at == 0.0 && from < 0.0)) ? reach : -reach;
		Cyberiada::Point f = freeChildCentre(pc, s, sb.width, sb.height, Cyberiada::Point(sb.x, sb.y));
		Cyberiada::Rect sr;
		if (elementRect(s, sr)) {
			updateGeometry(elementToIndex(s), Cyberiada::Rect(f.x, f.y, sr.width, sr.height), false);
		} else {
			updateGeometry(elementToIndex(s), f, false);
		}
	}
	// grow about the centre: a directional grow re-bases the node off the axis
	growToFitChildren(element, false);
	GestureLog::instance().logAction("center " + qid(element) + (horizontal ? " h" : " v"));
	return true;
}

// EDIT-SEM-4: a submachine state may hold only entry/exit connection points
static bool submachineParent(const Cyberiada::ElementCollection* parent)
{
	return parent && parent->get_type() == Cyberiada::elementSubmachineState;
}

bool CyberiadaSMModel::updateParent(const QModelIndex &index, const Cyberiada::ID &new_parent_id)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("reparent"));
    Cyberiada::Element* element = indexToElement(index);
    if (!element) return false;
    Cyberiada::ElementCollection* new_parent = dynamic_cast<Cyberiada::ElementCollection*>(idToElement(new_parent_id.c_str()));
    if (!new_parent) return false;
    // a submachine state holds only entry/exit connection points (EDIT-SEM-4)
    if (submachineParent(new_parent)
        && element->get_type() != Cyberiada::elementEntryPoint
        && element->get_type() != Cyberiada::elementExitPoint) return false;
    // reparenting into the element itself or one of its descendants would free
    // the target subtree mid-move (use-after-free in move()): refuse it
    for (const Cyberiada::Element* a = new_parent; a; a = a->get_parent()) {
        if (a == element) return false;
    }
    // a drop onto the current parent is not a re-parent, but it is still a move
    // within it: skip move() and the reparent log, yet run the same containment and
    // no-overlap maintenance below so a drag (snap-to-grid included) keeps the laws
    bool same_parent = (parent(index) == elementToIndex(new_parent));
    // at most one initial pseudostate, and one history pseudostate of each kind,
    // per parent region (EDIT-SEM-1, EDIT-SEM-6): refuse a reparent that would add
    // a second one of the moved element's kind to the target
    Cyberiada::ElementType t = element->get_type();
    if (!same_parent && (t == Cyberiada::elementInitial
                         || t == Cyberiada::elementShallowHistory
                         || t == Cyberiada::elementDeepHistory)) {
        const Cyberiada::ElementList& siblings = new_parent->get_children();
        for (Cyberiada::ElementList::const_iterator i = siblings.begin(); i != siblings.end(); i++) {
            if ((*i)->get_type() == t) return false;
        }
    }
    // move() frees the original element, so capture the id before the call
    Cyberiada::ID moved_id = element->get_id();
    // a move that crosses machines strands the subtree's transitions in the old
    // machine (EDIT-STRUCT-4): note it now, reconcile them once the move is done
    Cyberiada::StateMachine* src_sm = root ? root->get_parent_sm(element) : NULL;
    Cyberiada::StateMachine* dst_sm = root ? root->get_parent_sm(new_parent) : NULL;
    bool cross_machine = !same_parent && src_sm && dst_sm && src_sm != dst_sm;
    if (!same_parent) {
        move(element, new_parent);
    }
    // move()/a same-parent drag keeps the child's absolute position but does not grow
    // the parent to re-contain it. On a re-parent the drop may also land on a sibling
    // of the NEW parent, so relocate the incoming child to a free slot (as paste and
    // create do); on a same-parent drag the child stays where the user dropped it (we
    // never relocate a dragged element), the siblings it overlaps move out of its way
    // (EDIT-NODE-6) and the parent grows — EDIT-NODE-2.
    if (Cyberiada::Element* moved = idToElement(moved_id.c_str())) {
        if (!same_parent) {
            Cyberiada::Rect r;
            if (elementRect(moved, r)) {
                Cyberiada::Point f = freeChildCentre(new_parent, moved, r.width, r.height,
                                                     Cyberiada::Point(r.x, r.y));
                if (f.x != r.x || f.y != r.y) {
                    updateGeometry(elementToIndex(moved),
                                   Cyberiada::Rect(f.x, f.y, r.width, r.height), false);
                }
            }
        } else {
            pushOverlappedSiblings(moved);
        }
        growToFitChildren(moved);
    }
    if (cross_machine) {
        reconcileMachineTransitions();
        reconcileMachineSubjects();
    }
    if (!same_parent) {
        GestureLog::instance().logAction("reparent " + QString::fromStdString(moved_id) + " " +
                                         QString::fromStdString(new_parent_id));
    }
    return true;
}

bool CyberiadaSMModel::updateCommentBody(const QModelIndex& index, const QString& body)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("comment"));
	Cyberiada::Element* element = indexToElement(index);
	if (!element) return false;
	if (element->get_type() != Cyberiada::elementComment &&
		element->get_type() != Cyberiada::elementFormalComment) return false;
	// the document meta comment (CGML_META) is not editable
	if (root && element == root->get_meta_element()) return false;
	Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(element);
	QStringList kept;
	const QString text = m_bodyKeeper && isComponentComment(element) ? m_bodyKeeper(comment, body, &kept) : body;
	comment->set_body(text.toStdString());
	GestureLog::instance().logAction("update-comment " + qid(element) + " " + logEsc(text));
	emit dataChanged(index, index);
	reconcileFragments();
	if (!kept.isEmpty()) emit linesKept(index, kept);
	return true;
}

bool CyberiadaSMModel::updateMetainformation(const QModelIndex& index, const QString& parameter, const QString& new_value)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("metainformation"));
	if (!root || index != documentIndex()) {
		return false;
	}
	Cyberiada::DocumentMetainformation& meta = root->meta();
	Cyberiada::String name = parameter.toStdString();
	Cyberiada::String value = new_value.toStdString();
	if (name == CYBERIADA_META_STANDARD_VERSION) {
		meta.standard_version = value;
	} else if (name == CYBERIADA_META_TRANSITION_ORDER) {
		if (value == CYBERIADA_META_AO_EXIT) meta.transition_order = Cyberiada::transitionOrderExit;
		else if (value == CYBERIADA_META_AO_ACTION ||
				 value == CYBERIADA_META_AO_TRANSITION) meta.transition_order = Cyberiada::transitionOrderAction;
		else if (value == METAINFORMATION_VALUE_NONE) meta.transition_order = Cyberiada::transitionOrderNone;
		else return false;
	} else if (name == CYBERIADA_META_EVENT_PROPAGATION) {
		if (value == CYBERIADA_META_EP_PROPAGATE) meta.event_propagation = Cyberiada::docEventPropagationPropagate;
		else if (value == CYBERIADA_META_EP_BLOCK) meta.event_propagation = Cyberiada::docEventPropagationBlock;
		else if (value == METAINFORMATION_VALUE_NONE) meta.event_propagation = Cyberiada::docEventPropagationNone;
		else return false;
	} else if (name == CYBERIADA_META_GEOMETRY) {
		// "none" is a declaration here, the empty value removes the parameter
		if (value == CYBERIADA_META_GEOM_NONE) meta.set_geometry(Cyberiada::geometryDeclarationNone);
		else if (value == CYBERIADA_META_GEOM_SHORT) meta.set_geometry(Cyberiada::geometryDeclarationShort);
		else if (value == CYBERIADA_META_GEOM_FULL) meta.set_geometry(Cyberiada::geometryDeclarationFull);
		else if (value.empty()) meta.set_geometry(Cyberiada::geometryDeclarationAbsent);
		else return false;
	} else if (name == CYBERIADA_META_NAME) {
		// the document name and its metainformation entry are one thing
		root->set_name(value);
	} else {
		meta.set_string(name, value);
	}
	GestureLog::instance().logAction("update-meta " + parameter + " " + logEsc(new_value));
	// re-serialize the meta comment; save() does not do it
	root->update_metainfo_element();
	QModelIndex comment_index = elementToIndex(root->get_meta_element());
	emit dataChanged(comment_index, comment_index);
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::removeMetainformation(const QModelIndex& index, const QString& parameter)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("metainformation"));
	if (!root || index != documentIndex()) {
		return false;
	}
	// only the free-form parameters are removable
	Cyberiada::String name = parameter.toStdString();
	if (name == CYBERIADA_META_STANDARD_VERSION || name == CYBERIADA_META_TRANSITION_ORDER ||
		name == CYBERIADA_META_EVENT_PROPAGATION || name == CYBERIADA_META_GEOMETRY ||
		name == CYBERIADA_META_NAME) {
		return false;
	}
	root->meta().remove_string(name);
	GestureLog::instance().logAction("remove-meta " + parameter);
	root->update_metainfo_element();
	QModelIndex comment_index = elementToIndex(root->get_meta_element());
	emit dataChanged(comment_index, comment_index);
	emit dataChanged(index, index);
	return true;
}

bool CyberiadaSMModel::isComponentComment(const Cyberiada::Element* e)
{
	if (!e || e->get_type() != Cyberiada::elementFormalComment) return false;
	const std::string& name = e->get_name();
	const size_t len = sizeof(CYBERIADA_COMPONENT_NODE_TITLE) - 1;
	return name.compare(0, len, CYBERIADA_COMPONENT_NODE_TITLE) == 0 &&
	       (name.size() == len || name[len] == ' ');
}

bool CyberiadaSMModel::isMetainformation(const Cyberiada::Element* e)
{
	return e && e->get_type() == Cyberiada::elementFormalComment && e->get_name() == CYBERIADA_META_NODE_TITLE;
}

bool CyberiadaSMModel::isReservedComment(const Cyberiada::Element* e)
{
	return isMetainformation(e) || isComponentComment(e);
}

bool CyberiadaSMModel::isMarkupBody(const Cyberiada::Element* e)
{
	if (!e) return false;
	if (e->get_type() == Cyberiada::elementComment) return true;
	if (e->get_type() != Cyberiada::elementFormalComment || isReservedComment(e)) return false;
	// a formal comment has no document default (compat spec 1.9 CGML-9.3-3)
	const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(e);
	return CodeStyle::findMarkup(QString::fromStdString(comment->get_markup())) == codeMarkupMarkdown;
}

bool CyberiadaSMModel::setDocumentChoice(const QString& key, const QString& value, const QString& undoText)
{
	if (readOnly()) return false;
	UndoScope scope(this, undoText);
	// a document exists with a state machine only: the one the first drawn
	// element would create
	if (!root || root->get_state_machines().empty()) {
		if (!newStateMachine(tr("New State Machine").toStdString())) return false;
	}
	if (value.isEmpty()) {
		return removeMetainformation(documentIndex(), key);
	}
	return updateMetainformation(documentIndex(), key, value);
}

bool CyberiadaSMModel::setPlatformLanguage(const QString& value)
{
	return setDocumentChoice(METAINFORMATION_KEY_PLATFORM_LANGUAGE, value, tr("platform language"));
}

bool CyberiadaSMModel::setMarkupLanguage(const QString& value)
{
	return setDocumentChoice(METAINFORMATION_KEY_MARKUP_LANGUAGE, value, tr("markup language"));
}

// the library keeps the transitions after the other children, so a new
// element lands before the first transition of the collection
static int newElementRow(Cyberiada::ElementCollection* parent)
{
    if (!parent) return 0;
    const Cyberiada::ElementList& children = parent->get_children();
    int row = 0;
    for (Cyberiada::ElementList::const_iterator i = children.begin(); i != children.end(); i++, row++) {
        if ((*i)->get_type() == Cyberiada::elementTransition) break;
    }
    return row;
}

// the states of one level are told apart by name, so a fresh one gets the
// base name, else the base with the smallest free numeric suffix
Cyberiada::Name CyberiadaSMModel::uniqueStateName(const Cyberiada::ElementCollection *parent,
                                                  const Cyberiada::Name &base) const
{
	if (!parent || !parent->has_children()) return base;
	Cyberiada::ConstElementList children = parent->get_children();
	for (int n = 0; ; n++) {
		Cyberiada::Name candidate = n == 0 ? base : base + " " + std::to_string(n);
		bool taken = false;
		for (Cyberiada::ConstElementList::const_iterator i = children.begin(); i != children.end(); i++) {
			if (isState(*i) && (*i)->get_name() == candidate) { taken = true; break; }
		}
		if (!taken) return candidate;
	}
}

Cyberiada::Name CyberiadaSMModel::uniqueMachineName(const Cyberiada::Name &base) const
{
	if (!root) return base;
	Cyberiada::StateMachineList sms = root->get_state_machines();
	for (int n = 0; ; n++) {
		Cyberiada::Name candidate = n == 0 ? base : base + " " + std::to_string(n);
		bool taken = false;
		for (Cyberiada::StateMachineList::const_iterator i = sms.begin(); i != sms.end(); i++) {
			if ((*i)->get_name() == candidate) { taken = true; break; }
		}
		if (!taken) return candidate;
	}
}

Cyberiada::StateMachine *CyberiadaSMModel::newStateMachine(const Cyberiada::String &sm_name, const Cyberiada::Rect &r)
{
	if (machineReadOnly()) return NULL;
	UndoScope scope(this, tr("new state machine"));
    if (root == NULL) {
        root = new Cyberiada::LocalDocument();
    }
    // the first machine of a new FA diagram makes it one (EDIT-MODE-5)
    bool becomesFA = m_newDocumentFA && root->get_state_machines().empty();
    if (becomesFA) root->meta().set_string(CYBERIADA_META_TYPE, CYBERIADA_META_TYPE_FA);

    // a degenerate size is meaningless and saves a zero width/height Rect the
    // strict load rejects: drop it so the machine auto-sizes like a menu one (P-38)
    Cyberiada::Rect rect = r;
    if (rect.valid && (rect.width <= 0.0 || rect.height <= 0.0)) rect = Cyberiada::Rect();

    // the document's machines carry distinct names (EDIT-META-5): dedupe the default
    // or a colliding name so two machines are never created with the same name
    Cyberiada::Name name = uniqueMachineName(sm_name);
    int row = rowCount(rootIndex());
    beginInsertRows(rootIndex(), row, row);
    Cyberiada::StateMachine* element = root->new_state_machine(name, rect);
    endInsertRows();
    // the meta comment lives in the machine: written once it exists
    if (becomesFA && element) root->update_metainfo_element();

    if (element) {
        QString verb = "new-sm";
        if (rect.valid) verb += " " + logRect(rect);
        verb += " " + logEsc(QString::fromStdString(name));
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::State *CyberiadaSMModel::newState(Cyberiada::ElementCollection *parent, const Cyberiada::String &state_name,
                                             const Cyberiada::Action &a, const Cyberiada::Rect &r, const Cyberiada::Rect &region,
                                             const Cyberiada::Color &color)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new state"));
    if (root == NULL) {
        return nullptr;
    }

    // one hierarchy level tells its states apart by name (EDIT-STRUCT-2, PNST 1044):
    // a create at a name a sibling already holds is deduped, as a paste is, so the
    // saved document never carries two siblings of the same name (P-43/44/45)
    Cyberiada::Name name = state_name.empty() ? state_name : uniqueStateName(parent, state_name);

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::State* element = root->new_state(parent, name, a, r, region, color);
    endInsertRows();
    // keep siblings clear (EDIT-NODE-6): a create asked at a taken spot - the GUI
    // pre-picks a free place, a script may pass overlapping coords - is relocated.
    // a default create carries no concrete rect yet (the scene sizes it later): skip
    Cyberiada::Rect er;
    if (element && elementRect(element, er) && er.valid && er.width > 0.0 && er.height > 0.0) {
        Cyberiada::Point f = freeChildCentre(parent, element, er.width, er.height,
                                             Cyberiada::Point(er.x, er.y));
        if (f.x != er.x || f.y != er.y) {
            updateGeometry(elementToIndex(element),
                           Cyberiada::Rect(f.x, f.y, er.width, er.height), false);
        }
    }
    // a child placed past the parent border grows the parent to contain it (about
    // the centre - a freshly created child keeps the siblings where they are)
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-state " + qid(parent);
        if (r.valid) verb += " " + logRect(r);
        verb += " " + logEsc(QString::fromStdString(state_name));
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::InitialPseudostate *CyberiadaSMModel::newInitial(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::InitialPseudostate* element = root->new_initial(parent, p);
    endInsertRows();
    // a vertex placed past the parent border grows the parent to contain it (EDIT-NODE-1/2)
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-initial " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::FinalState *CyberiadaSMModel::newFinal(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::FinalState* element = root->new_final(parent, p);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-final " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::ChoicePseudostate *CyberiadaSMModel::newChoice(Cyberiada::ElementCollection *parent, const Cyberiada::Rect &r,
                                                          const Cyberiada::Color &color)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::ChoicePseudostate* element = root->new_choice(parent, r, color);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-choice " + qid(parent);
        if (r.valid) verb += " " + logRect(r);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::TerminatePseudostate *CyberiadaSMModel::newTerminate(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::TerminatePseudostate* element = root->new_terminate(parent, p);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-terminate " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::HistoryPseudostate *CyberiadaSMModel::newShallowHistory(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::HistoryPseudostate* element = root->new_shallow_history(parent, p);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-shallow-history " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::HistoryPseudostate *CyberiadaSMModel::newDeepHistory(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::HistoryPseudostate* element = root->new_deep_history(parent, p);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-deep-history " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::SubmachineState *CyberiadaSMModel::newSubmachineState(Cyberiada::ElementCollection *parent, const Cyberiada::ID &reference, const Cyberiada::Rect &r)
{
	if (machineReadOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new element"));
    if (root == NULL) {
        return nullptr;
    }

    // the reference is set later in the properties; default to another
    // machine of the document, never to the machine that holds the state
    // (PNST 1044 8.1.1, EDIT-SEM-8)
    Cyberiada::ID ref = reference;
    if (ref.empty()) {
        const Cyberiada::Element* own = containingMachine(parent);
        Cyberiada::ElementList sms = root->find_elements_by_type(Cyberiada::elementSM);
        for (Cyberiada::ElementList::const_iterator i = sms.begin(); i != sms.end(); i++) {
            if (*i != own) { ref = (*i)->get_id(); break; }
        }
        if (ref.empty()) ref = "submachine";
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::SubmachineState* element = root->new_submachine_state(parent, ref, Cyberiada::Name(), r);
    endInsertRows();
    // keep siblings clear (EDIT-NODE-6): a submachine state placed at a taken spot is
    // relocated to a free slot, as a plain state is (P-97/P-102)
    Cyberiada::Rect er;
    if (element && elementRect(element, er) && er.valid && er.width > 0.0 && er.height > 0.0) {
        Cyberiada::Point f = freeChildCentre(parent, element, er.width, er.height,
                                             Cyberiada::Point(er.x, er.y));
        if (f.x != er.x || f.y != er.y) {
            updateGeometry(elementToIndex(element),
                           Cyberiada::Rect(f.x, f.y, er.width, er.height), false);
        }
    }
    if (element) growToFitChildren(element, false);

    if (element) {
        GestureLog::instance().logAction("new-submachine-state " + qid(parent));
    }
    return element;
}

Cyberiada::ConnectionPoint *CyberiadaSMModel::newEntryPoint(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
    if (root == NULL) {
        return nullptr;
    }
	// SEM-8: on a submachine state, name the point after a free point of the
	// referenced machine, or refuse when it has none
	QString mirror;
	int st = submachinePointName(root, parent, Cyberiada::elementEntryPoint, &mirror);
	if (st == PointRefuse) return NULL;
	Cyberiada::Name name = (st == PointMirror) ? mirror.toStdString() : pointName(parent, tr("in", "entry point name").toStdString());
	UndoScope scope(this, tr("new element"));
    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::ConnectionPoint* element = root->new_entry(parent, name, p);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-entry-point " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::ConnectionPoint *CyberiadaSMModel::newExitPoint(Cyberiada::ElementCollection *parent, const Cyberiada::Point &p)
{
	if (machineReadOnly()) return NULL;
    if (root == NULL) {
        return nullptr;
    }
	// SEM-8: on a submachine state, name the point after a free point of the
	// referenced machine, or refuse when it has none
	QString mirror;
	int st = submachinePointName(root, parent, Cyberiada::elementExitPoint, &mirror);
	if (st == PointRefuse) return NULL;
	Cyberiada::Name name = (st == PointMirror) ? mirror.toStdString() : pointName(parent, tr("out", "exit point name").toStdString());
	UndoScope scope(this, tr("new element"));
    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::ConnectionPoint* element = root->new_exit(parent, name, p);
    endInsertRows();
    if (element) growToFitChildren(element, false);

    if (element) {
        QString verb = "new-exit-point " + qid(parent);
        if (p.valid) verb += " " + logPt(p);
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::Transition *CyberiadaSMModel::newTransition(Cyberiada::StateMachine *sm, Cyberiada::TransitionType ttype,
                                                       Cyberiada::Element *source, Cyberiada::Element *target,
                                                       const Cyberiada::Action &action, const Cyberiada::Polyline &pl,
                                                       const Cyberiada::Point &sp, const Cyberiada::Point &tp,
                                                       const Cyberiada::Point &label_point, const Cyberiada::Rect &label_rect,
                                                       const Cyberiada::Color &color)
{
	if (machineReadOnly()) return NULL;
	// the transition's event name must follow the action grammar, or the saved edge
	// action fails a strict reload (EDIT-TEXT-5)
	if (!validEventName(QString::fromStdString(action.get_trigger()))) return NULL;
	// a transition belongs to the machine of its source; a target in another machine
	// is invalid (EDIT-STRUCT-4). Derive the SM from the source so a stale caller-supplied
	// sm (the scene's currentSM) cannot mis-parent it or wrongly reject it.
	Cyberiada::StateMachine* real_sm = (root && source) ? root->get_parent_sm(source) : NULL;
	if (!real_sm || (target && root->get_parent_sm(target) != real_sm)) return NULL;
	sm = real_sm;
	// EDIT-SEM-2: an initial or entry-point pseudostate is the source of at most one
	// transition; a second makes the document unencodable and crashes the save
	if (source && (source->get_type() == Cyberiada::elementInitial ||
	               source->get_type() == Cyberiada::elementEntryPoint) &&
	    sourceHasOutgoing(root, source, NULL)) return NULL;
	UndoScope scope(this, tr("new transition"));
    if (root == NULL) {
        return nullptr;
    }

    int row = rowCount(elementToIndex(sm));
    beginInsertRows(elementToIndex(sm), row, row);
    Cyberiada::Transition* element = root->new_transition(sm, ttype, source, target, action, pl, sp, tp, label_point, label_rect, color);
    endInsertRows();

    if (element) {
        QString verb = "new-transition " + qid(sm) + " " + qid(source) + " " + qid(target);
        // append the action notation only for a non-empty action, so an
        // ordinary drawn edge stays a bare new-transition
        if (!action.get_trigger().empty() || !action.get_guard().empty() ||
            !action.get_behavior().empty()) {
            verb += " " + logEsc(logActionText(action));
        }
        GestureLog::instance().logAction(verb);
    }
    return element;
}

Cyberiada::Comment *CyberiadaSMModel::newComment(Cyberiada::ElementCollection *parent, const Cyberiada::String &body,
                                                 const Cyberiada::Rect &rect, const Cyberiada::Color &color, const Cyberiada::String &markup)
{
	if (readOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new comment"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::Comment* element = root->new_comment(parent, body, rect, color, markup);
    endInsertRows();

    if (element) {
        GestureLog::instance().logAction("new-comment " + qid(parent) + " " +
                                         logEsc(QString::fromStdString(body)));
    }
    return element;
}

Cyberiada::Comment *CyberiadaSMModel::newFormalComment(Cyberiada::ElementCollection *parent, const Cyberiada::String &body,
                                                       const Cyberiada::Rect &rect, const Cyberiada::Color &color,
                                                       const Cyberiada::String &markup)
{
	if (readOnly()) return NULL;
	if (submachineParent(parent)) return NULL;
	UndoScope scope(this, tr("new comment"));
    if (root == NULL) {
        return nullptr;
    }

    int row = newElementRow(parent);
    beginInsertRows(elementToIndex(parent), row, row);
    Cyberiada::Comment* element = root->new_formal_comment(parent, body, rect, color, markup);
    endInsertRows();

    if (element) {
        GestureLog::instance().logAction("new-formal-comment " + qid(parent) + " " +
                                         logEsc(QString::fromStdString(body)));
    }
    return element;
}

const Cyberiada::ElementTypes& CyberiadaSMModel::archSubjectTypes()
{
	static const Cyberiada::ElementTypes types = { Cyberiada::elementArchElement, Cyberiada::elementPort,
												   Cyberiada::elementJunction, Cyberiada::elementLevel,
												   Cyberiada::elementConnection };
	return types;
}

bool CyberiadaSMModel::isSubjectTarget(const Cyberiada::Element* element) const
{
	if (!root || !element) return false;
	if (root->is_architecture()) {
		const Cyberiada::ElementTypes& types = archSubjectTypes();
		return std::find(types.begin(), types.end(), element->get_type()) != types.end();
	}
	return element->get_type() != Cyberiada::elementRoot && element->get_type() != Cyberiada::elementSM;
}

bool CyberiadaSMModel::subjectAllowed(const Cyberiada::Comment* comment, const Cyberiada::Element* target,
									  Cyberiada::CommentSubjectType type, const QString& fragment) const
{
	if (!comment || target == comment || !isSubjectTarget(target)) return false;
	// an architecture is one scope and has no machine
	if (!root->is_architecture()) {
		const Cyberiada::StateMachine* machine = root->get_parent_sm(comment);
		if (!machine || machine != root->get_parent_sm(target)) return false;
	}
	if (type == Cyberiada::commentSubjectElement) return true;
	// one field holds it, as the strict reading checks (PNST 1044 6.7)
	return SubjectFragment::locate(target, type, fragment).found();
}

static Cyberiada::Comment* commentOf(Cyberiada::Element* element)
{
	return element && Cyberiada::element_is_comment(element) ? static_cast<Cyberiada::Comment*>(element) : nullptr;
}

static QString logSubjectKind(Cyberiada::CommentSubjectType type, const QString& fragment)
{
	if (type == Cyberiada::commentSubjectName) return " name " + logEsc(fragment);
	if (type == Cyberiada::commentSubjectData) return " data " + logEsc(fragment);
	return QString();
}

bool CyberiadaSMModel::newCommentSubject(const QModelIndex& index, Cyberiada::Element* target,
                                         Cyberiada::CommentSubjectType type, const QString& fragment,
                                         const Cyberiada::Point& source, const Cyberiada::Point& targetPoint)
{
	if (readOnly()) return false;
    Cyberiada::Comment* comment = commentOf(indexToElement(index));
    if (!subjectAllowed(comment, target, type, fragment)) return false;
	// a fragment subject has no target point (PNST 1044 9.1.1)
	Cyberiada::Point tp = type == Cyberiada::commentSubjectElement ? targetPoint : Cyberiada::Point();
	UndoScope scope(this, tr("subject"));
	try {
		if (type == Cyberiada::commentSubjectElement) {
			root->add_comment_to_element(comment, target, source, tp);
		} else if (type == Cyberiada::commentSubjectName) {
			root->add_comment_to_element_name(comment, target, fragment.toStdString(), source, tp);
		} else {
			root->add_comment_to_element_body(comment, target, fragment.toStdString(), source, tp);
		}
	} catch (const Cyberiada::Exception&) {
		return false;
	}
    {
        QString verb = "new-subject " + qid(comment) + " " + qid(target);
        if (source.valid) {
            verb += " at " + logPt(source);
            if (tp.valid) verb += " " + logPt(tp);
        }
        GestureLog::instance().logAction(verb + logSubjectKind(type, fragment));
    }
    emit dataChanged(index, index);
    return true;
}

bool CyberiadaSMModel::updateSubjectGeometry(const QModelIndex& index, int subject_index,
                                             const Cyberiada::Point& source, const Cyberiada::Point& targetPoint,
                                             const Cyberiada::Polyline& pl)
{
	if (readOnly()) return false;
    Cyberiada::Comment* comment = commentOf(indexToElement(index));
    if (!comment || subject_index < 0 || (size_t)subject_index >= comment->get_subjects().size()) return false;
    const Cyberiada::CommentSubject& old = comment->get_subjects().at(size_t(subject_index));
    if (old.has_fragment() && targetPoint.valid) return false;
    bool points = !(old.get_geometry_source_point().valid == source.valid &&
                    (!source.valid || logPt(old.get_geometry_source_point()) == logPt(source)) &&
                    old.get_geometry_target_point().valid == targetPoint.valid &&
                    (!targetPoint.valid || logPt(old.get_geometry_target_point()) == logPt(targetPoint)));
    QString oldBends, newBends;
    for (const Cyberiada::Point& p : old.get_geometry_polyline()) oldBends += " " + logPt(p);
    for (const Cyberiada::Point& p : pl) newBends += " " + logPt(p);
	UndoScope scope(this, tr("subject"));
    comment->update_subject_geometry(size_t(subject_index), source, targetPoint, pl);
    if (points) {
        QString verb = "subject-points " + qid(comment) + " " + QString::number(subject_index);
        if (source.valid) {
            verb += " " + logPt(source);
            if (targetPoint.valid) verb += " " + logPt(targetPoint);
        }
        GestureLog::instance().logAction(verb);
    }
    if (oldBends != newBends) {
        GestureLog::instance().logAction("subject-polyline " + qid(comment) + " " +
                                         QString::number(subject_index) + newBends);
    }
    emit dataChanged(index, index);
    return true;
}

bool CyberiadaSMModel::updateCommentSubject(const QModelIndex& index, int subject_index,
                                            Cyberiada::Element* target,
                                            Cyberiada::CommentSubjectType type, const QString& fragment)
{
	if (readOnly()) return false;
    Cyberiada::Comment* comment = commentOf(indexToElement(index));
    if (!comment || subject_index < 0 || (size_t)subject_index >= comment->get_subjects().size()) return false;
    if (!subjectAllowed(comment, target, type, fragment)) return false;
	UndoScope scope(this, tr("subject"));
	try {
		root->update_comment_subject(comment, size_t(subject_index), target, type, fragment.toStdString());
	} catch (const Cyberiada::Exception&) {
		return false;
	}
    GestureLog::instance().logAction("retarget-subject " + qid(comment) + " " + QString::number(subject_index) +
                                     " " + qid(target) + logSubjectKind(type, fragment));
    emit dataChanged(index, index);
    return true;
}

bool CyberiadaSMModel::deleteCommentSubject(const QModelIndex& index, int subject_index)
{
	if (readOnly()) return false;
	UndoScope scope(this, tr("subject"));
    Cyberiada::Element* element = indexToElement(index);
    if (!element) return false;
    if (element->get_type() != Cyberiada::elementComment &&
        element->get_type() != Cyberiada::elementFormalComment) return false;
    Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(element);
    if (subject_index < 0 || (size_t)subject_index >= comment->get_subjects().size()) return false;
    comment->remove_subject((size_t)subject_index);
    GestureLog::instance().logAction("delete-subject " + qid(element) + " " +
                                     QString::number(subject_index));
    emit dataChanged(index, index);
    return true;
}

// the subjects hold raw element pointers - collect the subtree to be
// deleted so the referencing subjects can be stripped first
static void collectElements(Cyberiada::Element* element, Cyberiada::ElementList* elements)
{
    elements->push_back(element);
    if (element->has_children()) {
        Cyberiada::ElementCollection* collection = static_cast<Cyberiada::ElementCollection*>(element);
        const Cyberiada::ElementList& children = collection->get_children();
        for (Cyberiada::ElementList::const_iterator i = children.begin(); i != children.end(); i++) {
            collectElements(*i, elements);
        }
    }
}

void CyberiadaSMModel::reconcileFragments()
{
	if (!root) return;
	Cyberiada::ElementList elements;
	collectElements(root, &elements);
	for (Cyberiada::Element* e : elements) {
		if (!Cyberiada::element_is_comment(e)) continue;
		Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(e);
		bool changed = false;
		for (size_t i = 0; i < comment->get_subjects().size(); i++) {
			const Cyberiada::CommentSubject& s = comment->get_subjects().at(i);
			Cyberiada::Element* target = const_cast<Cyberiada::Element*>(s.get_element());
			if (!s.has_fragment() || !target ||
				SubjectFragment::locate(target, s.get_type(), QString::fromStdString(s.get_fragment())).found()) {
				continue;
			}
			// the same target keeps the id, the source point and the bends
			root->update_comment_subject(comment, i, target, Cyberiada::commentSubjectElement, std::string());
			changed = true;
		}
		if (changed) {
			QModelIndex ci = elementToIndex(comment);
			emit dataChanged(ci, ci);
		}
	}
}

bool CyberiadaSMModel::deleteElement(const QModelIndex &index)
{
	if (machineReadOnly()) return false;
	// a save writes the metainformation through the document: without its node it would crash
	if (isMetainformation(indexToElement(index))) return false;
	UndoScope scope(this, tr("delete"));
    Cyberiada::Element* child_element = indexToElement(index);
    if (!child_element) return false;
    Cyberiada::ElementCollection* parent_element = dynamic_cast<Cyberiada::ElementCollection*>(child_element->get_parent());
    MY_ASSERT(parent_element);

    // the top-level delete cascades to the attached transitions; the replay
    // delete cascades the same way, so only the outermost call is logged
    if (deleteDepth == 0) {
        GestureLog::instance().logAction("delete " + qid(child_element));
    }
    deleteDepth++;

    // strip the comment subjects referencing the deleted elements
    Cyberiada::ElementList doomed;
    collectElements(child_element, &doomed);
    Cyberiada::StateMachineList sms = root->get_state_machines();
    for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); s++) {
        Cyberiada::ElementList comments = (*s)->find_elements_by_type(Cyberiada::elementComment);
        Cyberiada::ElementList formal = (*s)->find_elements_by_type(Cyberiada::elementFormalComment);
        comments.insert(comments.end(), formal.begin(), formal.end());
        for (Cyberiada::ElementList::iterator c = comments.begin(); c != comments.end(); c++) {
            Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(*c);
            bool changed = false;
            for (size_t i = comment->get_subjects().size(); i > 0; i--) {
                const Cyberiada::Element* target = comment->get_subjects().at(i - 1).get_element();
                for (Cyberiada::ElementList::const_iterator d = doomed.begin(); d != doomed.end(); d++) {
                    if (*d == target) {
                        comment->remove_subject(i - 1);
                        changed = true;
                        break;
                    }
                }
            }
            if (changed) {
                QModelIndex ci = elementToIndex(comment);
                emit dataChanged(ci, ci);
            }
        }
    }

    // delete the transitions attached to the doomed subtree - the saved
    // document must not keep edges with missing endpoints
    for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); s++) {
        Cyberiada::ElementList transitions = (*s)->find_elements_by_type(Cyberiada::elementTransition);
        for (Cyberiada::ElementList::iterator t = transitions.begin(); t != transitions.end(); t++) {
            Cyberiada::Transition* tr = static_cast<Cyberiada::Transition*>(*t);
            bool attached = false, inside = false;
            for (Cyberiada::ElementList::const_iterator d = doomed.begin(); d != doomed.end(); d++) {
                if (*d == *t) { inside = true; break; }
                if ((*d)->get_id() == tr->source_element_id() ||
                    (*d)->get_id() == tr->target_element_id()) {
                    attached = true;
                }
            }
            if (!inside && attached) {
                deleteElement(elementToIndex(tr));
            }
        }
    }

    int row = child_element->index();
    beginRemoveRows(elementToIndex(parent_element), row, row);
    parent_element->remove_element(child_element->get_id());
    clearEmptyMark(parent_element);
    endRemoveRows();
    deleteDepth--;
    return true;
}

Qt::ItemFlags CyberiadaSMModel::flags(const QModelIndex &index) const
{
	if (!index.isValid()) {
		return Qt::NoItemFlags;
	}
	Qt::ItemFlags default_flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
	if (machineReadOnly()) {
		return default_flags;
	}
	if (isSMIndex(index)) {
		return Qt::ItemIsDropEnabled | default_flags;
	}
	// a state or the initial pseudostate is renamed in place
	if (isStateIndex(index) || isInitialIndex(index)) {
		default_flags |= Qt::ItemIsEditable;
	}
	// any reparentable element can be dragged (EDIT-TOOL-13)
	if (isDraggableIndex(index)) {
		default_flags |= Qt::ItemIsDragEnabled;
	}
	// a state can receive a dropped element
	if (isStateIndex(index)) {
		default_flags |= Qt::ItemIsDropEnabled;
	}
	return default_flags;
}

bool CyberiadaSMModel::hasIndex(int row, int column, const QModelIndex & parent) const
{
	if (!parent.isValid()) {
		return row == 0;
	}
	if (parent == rootIndex()) {
		return row == 0;
	}
	if (column != 0) {
		return false;
	}
	const Cyberiada::Element *parent_element = static_cast<const Cyberiada::Element*>(parent.internalPointer());
	MY_ASSERT(parent_element);
	if(parent_element->has_children()) {
		return row >= 0 && row < int(parent_element->children_count());
	} else {
		return false;
	}
}

QModelIndex CyberiadaSMModel::index(int row, int column, const QModelIndex &parent) const
{
    //qDebug() << "index" << row << column << (void*)parent.internalPointer();
	if (!parent.isValid() || !hasIndex(row, column, parent)) {
		//qDebug() << "index result: empty";
		return rootIndex();
	}
	if (parent == rootIndex()) {
		return createIndex(row, column, (void*)root);
	}
	const Cyberiada::ElementCollection* parent_element = static_cast<const Cyberiada::ElementCollection*>(parent.internalPointer());
	MY_ASSERT(parent_element);
	const Cyberiada::Element* child_element = parent_element->get_element(size_t(row));
	MY_ASSERT(child_element);
	//qDebug() << "index result: child" << row << column << (void*)child_element;
	return createIndex(row, column, (void*)child_element);
}

QModelIndex CyberiadaSMModel::parent(const QModelIndex &index) const
{
	//qDebug() << "parent" << index.row() << index.column() << (void*)index.internalPointer();
	if (!index.isValid() || index == rootIndex()) {
		//qDebug() << "parent result: empty";
		return QModelIndex();
	}
	if (index == documentIndex()) {
		return rootIndex();
	}
	if (isSMIndex(index)) {
		//qDebug() << "parent result: root";
		return documentIndex();
	}
	const Cyberiada::Element* child_element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(child_element);
	const Cyberiada::Element* parent_element = child_element->get_parent();
	MY_ASSERT(parent_element);
	if (parent_element == root) {
		//qDebug() << "parent result: root2";		
		return documentIndex();
	}
	//qDebug() << "parent result" << parent_element->index() << 0 << (void*)parent_element;
	return createIndex(parent_element->index(), 0, (void*)parent_element);
}

int CyberiadaSMModel::rowCount(const QModelIndex &parent) const
{
	//qDebug() << "row count" << (void*)parent.internalPointer();
	const Cyberiada::Element* element;
	if (!parent.isValid()) {
		return 1;
	} else if (parent == rootIndex()) {
		if (root) {
			return 1;
		} else {
			return 0;
		}
	} else {
		element = static_cast<const Cyberiada::Element*>(parent.internalPointer());
	}
	MY_ASSERT(element);
	return element->children_count();
}

int CyberiadaSMModel::columnCount(const QModelIndex &) const
{
	return 1;
}

bool CyberiadaSMModel::hasChildren(const QModelIndex & parent) const
{
	return rowCount(parent) > 0;
}

QModelIndex CyberiadaSMModel::rootIndex() const
{
	return createIndex(0, 0, (void*)this);
}

QModelIndex CyberiadaSMModel::documentIndex() const
{
	if (root) {
		return createIndex(0, 0, (void*)root);
	} else {
		return QModelIndex();
	}
}

QModelIndex CyberiadaSMModel::firstSMIndex() const
{
	if (root) {
		std::vector<Cyberiada::StateMachine*> sms = root->get_state_machines();
		if (sms.size() == 0) {
			return QModelIndex();
		} else {
			return elementToIndex(sms.front());
		}
	} else {
		return QModelIndex();
	}
}

QModelIndex CyberiadaSMModel::elementToIndex(const Cyberiada::Element* element) const
{
	if (element == NULL) return QModelIndex();
	if (element->is_root()) {
		return documentIndex();
	} else {
		const Cyberiada::Element* parent = element->get_parent();
        MY_ASSERT(parent);
		return index(element->index(), 0, elementToIndex(parent));
	}
}

const Cyberiada::Element* CyberiadaSMModel::indexToElement(const QModelIndex& index) const
{
	if (!index.isValid()) return NULL;
	if (index == documentIndex()) return root;
	return static_cast<const Cyberiada::Element*>(index.internalPointer());
}

Cyberiada::Element* CyberiadaSMModel::indexToElement(const QModelIndex& index)
{
	if (!index.isValid()) return NULL;
	if (index == documentIndex()) return root;
	return static_cast<Cyberiada::Element*>(index.internalPointer());
}

const Cyberiada::Element* CyberiadaSMModel::idToElement(const QString& id) const
{
	MY_ASSERT(root);
	return root->find_element_by_id(id.toStdString());
}

Cyberiada::Element* CyberiadaSMModel::idToElement(const QString& id)
{
	MY_ASSERT(root);
	return root->find_element_by_id(id.toStdString());
}

const Cyberiada::LocalDocument* CyberiadaSMModel::rootDocument() const
{
	if (root) {
		return root;
	} else {
		return NULL;
	}
}

Cyberiada::LocalDocument* CyberiadaSMModel::rootDocument()
{
	if (root) {
		return root;
	} else {
		return NULL;
	}
}

QString CyberiadaSMModel::editorView() const
{
	if (!root) return QString();
	return QString::fromStdString(root->meta().get_string("cyberiadaEditorView"));
}

void CyberiadaSMModel::setEditorView(const QString& value)
{
	if (!root || readOnly()) return;
	root->meta().set_string("cyberiadaEditorView", value.toStdString());
	root->update_metainfo_element();
}

bool CyberiadaSMModel::writeSnapshotFile(const QString& path) const
{
	if (!root) return false;
	std::string buffer;
	try {
		root->encode(buffer, Cyberiada::formatCyberiada10);
	} catch (const Cyberiada::Exception& e) {
		qWarning() << "cannot snapshot the document for the session log:" << e.str().c_str();
		return false;
	}
	QFile f(path);
	if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
	f.write(buffer.data(), buffer.size());
	f.close();
	return true;
}

bool CyberiadaSMModel::isStateIndex(const QModelIndex& index) const
{
	return isSimpleStateIndex(index) || isCompositeStateIndex(index);
}

bool CyberiadaSMModel::isSMIndex(const QModelIndex& index) const
{
	if (!index.isValid()) return false;
	const Cyberiada::Element* element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	return element->get_type() == Cyberiada::elementSM;
}

bool CyberiadaSMModel::isSimpleStateIndex(const QModelIndex& index) const
{
	if (!index.isValid()) return false;
	const Cyberiada::Element* element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	return element->get_type() == Cyberiada::elementSimpleState;
}

bool CyberiadaSMModel::isCompositeStateIndex(const QModelIndex& index) const
{
	if (!index.isValid()) return false;
	const Cyberiada::Element* element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	return element->get_type() == Cyberiada::elementCompositeState;
}

bool CyberiadaSMModel::isInitialIndex(const QModelIndex& index) const
{
	if (!index.isValid()) return false;
	const Cyberiada::Element* element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	return element->get_type() == Cyberiada::elementInitial;
}

bool CyberiadaSMModel::isDraggableIndex(const QModelIndex& index) const
{
	if (!index.isValid()) return false;
	const Cyberiada::Element* element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	// the metainformation node is special and never moved
	if (root && element == root->get_meta_element()) return false;
	switch (element->get_type()) {
	case Cyberiada::elementSimpleState:
	case Cyberiada::elementCompositeState:
	case Cyberiada::elementSubmachineState:
	case Cyberiada::elementInitial:
	case Cyberiada::elementFinal:
	case Cyberiada::elementTerminate:
	case Cyberiada::elementChoice:
	case Cyberiada::elementShallowHistory:
	case Cyberiada::elementDeepHistory:
	case Cyberiada::elementComment:
	case Cyberiada::elementFormalComment:
		return true;
	default:
		// the state machine, a transition, an entry/exit connector, the root
		return false;
	}
}

bool CyberiadaSMModel::isTransitionIndex(const QModelIndex& index) const
{
	if (!index.isValid()) return false;
	const Cyberiada::Element* element = static_cast<const Cyberiada::Element*>(index.internalPointer());
	MY_ASSERT(element);
	return element->get_type() == Cyberiada::elementTransition;
}

Qt::DropActions CyberiadaSMModel::supportedDropActions() const
{
	return Qt::MoveAction;
}

// the offset of a parent chain in the local geometry formats: the sum of
// the ancestor positions and their region places up to the state machine
static void ancestorsOffset(const Cyberiada::Element* parent, double& x, double& y)
{
    x = y = 0.0;
    for (const Cyberiada::Element* e = parent;
         e && e->get_type() != Cyberiada::elementSM && e->get_type() != Cyberiada::elementRoot;
         e = e->get_parent()) {
        if (e->has_rect_geometry()) {
            const Cyberiada::Rect& r = static_cast<const Cyberiada::ElementCollection*>(e)->get_geometry_rect();
            x += r.x;
            y += r.y;
            // the nested elements are placed in the region (EDIT-NODE-3)
            Cyberiada::Rect region;
            if (CyberiadaSMModel::regionRect(e, region)) {
                x += region.x;
                y += region.y;
            }
        }
    }
}

static double elementRectWidth(const Cyberiada::Element* element)
{
    if (!element->has_rect_geometry()) return 0.0;
    Cyberiada::ElementType type = element->get_type();
    if (type == Cyberiada::elementChoice) {
        return static_cast<const Cyberiada::ChoicePseudostate*>(element)->get_geometry_rect().width;
    } else if (type == Cyberiada::elementComment || type == Cyberiada::elementFormalComment) {
        return static_cast<const Cyberiada::Comment*>(element)->get_geometry_rect().width;
    }
    return static_cast<const Cyberiada::ElementCollection*>(element)->get_geometry_rect().width;
}

// the rect of a rect-geometry element (choice/comment/collection); false otherwise
bool CyberiadaSMModel::elementRect(const Cyberiada::Element* element, Cyberiada::Rect& out)
{
    // a type with rect geometry but no stored rect (e.g. a comment created without
    // one) has no place to hold; never fabricate a degenerate 0x0 rect for it
    if (!element->has_rect_geometry() || !element->has_geometry()) return false;
    Cyberiada::ElementType type = element->get_type();
    if (type == Cyberiada::elementChoice) {
        out = static_cast<const Cyberiada::ChoicePseudostate*>(element)->get_geometry_rect();
    } else if (type == Cyberiada::elementComment || type == Cyberiada::elementFormalComment) {
        out = static_cast<const Cyberiada::Comment*>(element)->get_geometry_rect();
    } else {
        out = static_cast<const Cyberiada::ElementCollection*>(element)->get_geometry_rect();
    }
    return true;
}

static void shiftGeometry(Cyberiada::Element* element, double dx, double dy)
{
    Cyberiada::ElementType type = element->get_type();
    if (!element->has_geometry()) return;
    if (element->has_point_geometry()) {
        Cyberiada::Vertex* v = static_cast<Cyberiada::Vertex*>(element);
        Cyberiada::Point p = v->get_geometry_point();
        v->update_geometry(Cyberiada::Point(p.x + dx, p.y + dy));
    } else if (element->has_rect_geometry()) {
        if (type == Cyberiada::elementChoice) {
            Cyberiada::ChoicePseudostate* c = static_cast<Cyberiada::ChoicePseudostate*>(element);
            Cyberiada::Rect r = c->get_geometry_rect();
            c->update_geometry(Cyberiada::Rect(r.x + dx, r.y + dy, r.width, r.height));
        } else if (type == Cyberiada::elementComment || type == Cyberiada::elementFormalComment) {
            Cyberiada::Comment* c = static_cast<Cyberiada::Comment*>(element);
            Cyberiada::Rect r = c->get_geometry_rect();
            c->update_geometry(Cyberiada::Rect(r.x + dx, r.y + dy, r.width, r.height));
        } else {
            Cyberiada::ElementCollection* ec = static_cast<Cyberiada::ElementCollection*>(element);
            Cyberiada::Rect r = ec->get_geometry_rect();
            ec->update_geometry(Cyberiada::Rect(r.x + dx, r.y + dy, r.width, r.height));
        }
    }
}

void CyberiadaSMModel::move(Cyberiada::Element* element, Cyberiada::ElementCollection* target_parent)
{
    QModelIndex srcindex = elementToIndex(element);
	QModelIndex parentindex = parent(srcindex);	
	QModelIndex dstindex;
	
    if (target_parent != NULL) {
        dstindex = elementToIndex(target_parent);
	} else {
        // TODO
        // dstindex = statesRootIndex();
        dstindex = rootIndex();
	}

	MY_ASSERT(srcindex.isValid());

	int remove_index = srcindex.row();
    Cyberiada::ElementCollection* source_parent = dynamic_cast<Cyberiada::ElementCollection*>(element->get_parent());

    if (target_parent == NULL || source_parent == NULL) {
		return;
	}

    // remove_element() frees the original, so deep-copy the element into the
    // new parent first and remove the original afterwards; every comment
    // subject of the document that pointed into the subtree follows the copy
    Cyberiada::Element* copied = element->copy(target_parent);
    if (Cyberiada::ElementCollection* subtree = dynamic_cast<Cyberiada::ElementCollection*>(copied)) {
        root->rebind_subjects(*subtree);
    }

    // the geometry is parent-relative: keep the absolute position
    Cyberiada::DocumentGeometryFormat gf = root->get_geometry_format();
    if (gf == Cyberiada::geometryFormatQt || gf == Cyberiada::geometryFormatCyberiada10) {
        double ox, oy, nx, ny;
        ancestorsOffset(source_parent, ox, oy);
        ancestorsOffset(target_parent, nx, ny);
        shiftGeometry(copied, ox - nx, oy - ny);
    }

	beginRemoveRows(parentindex, remove_index, remove_index);
    source_parent->remove_element(element->get_id());
    clearEmptyMark(source_parent);
	endRemoveRows();

	int add_index = newElementRow(target_parent);
	beginInsertRows(dstindex, add_index, add_index);
    target_parent->add_element(copied);
    endInsertRows();

    QModelIndex newIndex = elementToIndex(copied);
    emit dataChanged(newIndex, newIndex);
    // use in case scene::updateItemsRecursively is not used in scene::slotModelDataChanged
    QModelIndex newTargetIndex = elementToIndex(target_parent);
    QModelIndex newSourceIndex = elementToIndex(source_parent);
    emit dataChanged(newTargetIndex, newTargetIndex);
    emit dataChanged(newSourceIndex, newSourceIndex);
}

void CyberiadaSMModel::reconcileMachineTransitions()
{
    if (!root) return;
    // collect every transition first: a delete mutates the machines' children, so
    // never iterate those lists while changing them
    std::vector<Cyberiada::Transition*> all;
    Cyberiada::StateMachineList sms = root->get_state_machines();
    for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); s++) {
        std::vector<Cyberiada::Transition*> trans = (*s)->get_transitions();
        all.insert(all.end(), trans.begin(), trans.end());
    }
    // a transition must sit in the one machine of both its ends (EDIT-STRUCT-4). A
    // cross-machine reparent can leave it joining two machines, parented away from
    // its ends, or (the moved subtree's ids are reissued under the new parent)
    // referencing a vanished end: in every such case the edge is unencodable, so
    // delete it, as deleting an endpoint does (EDIT-STRUCT-5).
    std::vector<Cyberiada::Transition*> doomed;
    for (size_t i = 0; i < all.size(); i++) {
        Cyberiada::Transition* tr = all[i];
        Cyberiada::Element* src = idToElement(tr->source_element_id().c_str());
        Cyberiada::Element* tgt = idToElement(tr->target_element_id().c_str());
        Cyberiada::StateMachine* ssm = src ? root->get_parent_sm(src) : NULL;
        Cyberiada::StateMachine* tsm = tgt ? root->get_parent_sm(tgt) : NULL;
        if (!ssm || ssm != tsm || tr->get_parent() != ssm) {
            doomed.push_back(tr);
        }
    }
    for (size_t i = 0; i < doomed.size(); i++) {
        deleteElement(elementToIndex(doomed[i]));
    }
}

void CyberiadaSMModel::reconcileMachineSubjects()
{
    if (!root) return;
    // a comment's subject is an edge from the comment to its target; it lives in the
    // comment's machine graph. A cross-machine reparent can move one end away, so the
    // edge would join two machines - unencodable, the same defect reconcileMachine-
    // Transitions repairs (EDIT-STRUCT-4). Sever such a subject, as deleting a target
    // does, so the saved document keeps no cross-machine link.
    Cyberiada::StateMachineList sms = root->get_state_machines();
    for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); s++) {
        Cyberiada::ElementList comments = (*s)->find_elements_by_type(Cyberiada::elementComment);
        Cyberiada::ElementList formal = (*s)->find_elements_by_type(Cyberiada::elementFormalComment);
        comments.insert(comments.end(), formal.begin(), formal.end());
        for (Cyberiada::ElementList::iterator c = comments.begin(); c != comments.end(); c++) {
            Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(*c);
            Cyberiada::StateMachine* csm = root->get_parent_sm(comment);
            bool changed = false;
            for (size_t i = comment->get_subjects().size(); i > 0; i--) {
                const Cyberiada::Element* target = comment->get_subjects().at(i - 1).get_element();
                Cyberiada::StateMachine* tsm = target ? root->get_parent_sm(target) : NULL;
                if (target && tsm == csm) continue;
                comment->remove_subject(i - 1);
                changed = true;
            }
            if (changed) {
                QModelIndex ci = elementToIndex(comment);
                emit dataChanged(ci, ci);
            }
        }
    }
}

// pre-order (parent before children) walk of a subtree into a flat list
static void collectSubtree(Cyberiada::Element* e, std::vector<Cyberiada::Element*>& out)
{
    out.push_back(e);
    if (Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(e)) {
        const Cyberiada::ElementList& kids = c->get_children();
        for (Cyberiada::ElementList::const_iterator i = kids.begin(); i != kids.end(); i++) {
            collectSubtree(*i, out);
        }
    }
}

// a fresh vertex-style id, qualified by a nested parent, unique in the document
// (mirrors Document::generate_vertex_id, which is private)
static Cyberiada::ID freshVertexId(const Cyberiada::Document* root, const Cyberiada::Element* parent)
{
    std::string base;
    if (parent && parent->get_type() != Cyberiada::elementRoot &&
        parent->get_type() != Cyberiada::elementSM) {
        base = parent->get_id() + "::";
    }
    for (int n = 0; ; n++) {
        Cyberiada::ID cand = base + "n" + std::to_string(n);
        if (!root->find_element_by_id(cand)) return cand;
    }
}

// a fresh transition id (source-target, then source-target#N) unique in the document
static Cyberiada::ID freshTransitionId(const Cyberiada::Document* root,
                                       const Cyberiada::ID& s, const Cyberiada::ID& t)
{
    Cyberiada::ID base = s + "-" + t;
    Cyberiada::ID cand = base;
    for (int n = 0; root->find_element_by_id(cand); n++) {
        cand = base + "#" + std::to_string(n);
    }
    return cand;
}

// offset a transition's stored points so a copy does not overlap its original
static void shiftTransition(Cyberiada::Transition* t, double dx, double dy)
{
    Cyberiada::Point sp = t->has_geometry_source_point() ? t->get_source_point() : Cyberiada::Point();
    Cyberiada::Point tp = t->has_geometry_target_point() ? t->get_target_point() : Cyberiada::Point();
    if (sp.valid) sp = Cyberiada::Point(sp.x + dx, sp.y + dy);
    if (tp.valid) tp = Cyberiada::Point(tp.x + dx, tp.y + dy);
    if (sp.valid || tp.valid) t->update(sp, tp);
    if (t->has_polyline()) {
        Cyberiada::Polyline pl = t->get_geometry_polyline();
        for (size_t i = 0; i < pl.size(); i++) pl[i] = Cyberiada::Point(pl[i].x + dx, pl[i].y + dy);
        t->update(pl);
    }
    if (t->has_geometry_label_point()) {
        Cyberiada::Point lp = t->get_label_point();
        t->update_label(Cyberiada::Point(lp.x + dx, lp.y + dy));
    } else if (t->has_geometry_label_rect()) {
        Cyberiada::Rect lr = t->get_label_rect();
        t->update_label(Cyberiada::Rect(lr.x + dx, lr.y + dy, lr.width, lr.height));
    }
}

// snap a centre-relative point onto the nearest edge of a (2hw x 2hh) border box
static Cyberiada::Point clampPointOntoBorder(double x, double y, double hw, double hh)
{
    double cx = qBound(-hw, x, hw);
    double cy = qBound(-hh, y, hh);
    if ((hh - qAbs(cy)) <= (hw - qAbs(cx)))   // nearer top/bottom -> snap y
        cy = (cy >= 0.0) ? hh : -hh;
    else                                      // nearer a side -> snap x
        cx = (cx >= 0.0) ? hw : -hw;
    return Cyberiada::Point(cx, cy);
}

void CyberiadaSMModel::reattachTransitions(Cyberiada::Element* node,
                                           const Cyberiada::Rect& oldRect,
                                           const Cyberiada::Rect& newRect)
{
    if (!root || !node) return;
    // only a rect state carries border-attached endpoints; a vertex or a choice
    // keeps its endpoint at the centre by convention (EDIT-EDGE-2/3/4)
    Cyberiada::ElementType t = node->get_type();
    if (t != Cyberiada::elementSimpleState && t != Cyberiada::elementCompositeState &&
        t != Cyberiada::elementSubmachineState) return;
    // a pure move keeps the size, so the centre-relative endpoints follow it
    if (qAbs(newRect.width - oldRect.width) < 0.01 && qAbs(newRect.height - oldRect.height) < 0.01) return;
    double hw = newRect.width / 2.0, hh = newRect.height / 2.0;
    if (hw <= 0.0 || hh <= 0.0) return;
    Cyberiada::StateMachine* sm = root->get_parent_sm(node);
    if (!sm) return;
    const Cyberiada::ID& id = node->get_id();
    std::vector<Cyberiada::Transition*> trans = sm->get_transitions();
    for (size_t i = 0; i < trans.size(); i++) {
        Cyberiada::Transition* tr = trans[i];
        bool onSrc = tr->source_element_id() == id && tr->has_geometry_source_point();
        bool onTgt = tr->target_element_id() == id && tr->has_geometry_target_point();
        if (!onSrc && !onTgt) continue;
        Cyberiada::Point sp = tr->has_geometry_source_point() ? tr->get_source_point() : Cyberiada::Point();
        Cyberiada::Point tp = tr->has_geometry_target_point() ? tr->get_target_point() : Cyberiada::Point();
        if (onSrc) sp = clampPointOntoBorder(sp.x, sp.y, hw, hh);
        if (onTgt) tp = clampPointOntoBorder(tp.x, tp.y, hw, hh);
        updateGeometry(elementToIndex(tr), sp, tp);
    }
}

void CyberiadaSMModel::reattachLoopBends(Cyberiada::Element* node,
                                         const Cyberiada::Rect& oldRect,
                                         const Cyberiada::Rect& newRect,
                                         bool holdAbsolute)
{
    if (!root || !node) return;
    Cyberiada::ElementType t = node->get_type();
    if (t != Cyberiada::elementSimpleState && t != Cyberiada::elementCompositeState &&
        t != Cyberiada::elementSubmachineState) return;
    // a pure move keeps the size, so the centre-relative bends follow it
    if (qAbs(newRect.width - oldRect.width) < 0.01 && qAbs(newRect.height - oldRect.height) < 0.01) return;
    Cyberiada::StateMachine* sm = root->get_parent_sm(node);
    if (!sm) return;
    // the rects are centre-based in the parent frame (Qt geometry)
    QPointF shift = holdAbsolute ? QPointF(newRect.x - oldRect.x, newRect.y - oldRect.y) : QPointF();
    const Cyberiada::ID& id = node->get_id();
    std::vector<Cyberiada::Transition*> trans = sm->get_transitions();
    for (size_t i = 0; i < trans.size(); i++) {
        Cyberiada::Transition* tr = trans[i];
        if (tr->source_element_id() != id || tr->target_element_id() != id) continue;
        if (!tr->has_polyline() || tr->get_geometry_polyline().empty()) continue;
        Cyberiada::Polyline pl = tr->get_geometry_polyline();
        for (size_t j = 0; j < pl.size(); j++) {
            QPointF v = EdgeGeometry::rebaseLoopBend(QPointF(pl[j].x, pl[j].y),
                                                     oldRect.width / 2.0, oldRect.height / 2.0,
                                                     newRect.width / 2.0, newRect.height / 2.0, shift);
            pl[j] = Cyberiada::Point(v.x(), v.y());
        }
        updateGeometry(elementToIndex(tr), pl);
    }
}

// a point on a rounded corner of a state, the drawn arc an endpoint is released on
// (EDIT-EDGE-15), is on its border as well as one on a straight edge (EDIT-EDGE-1)
static bool onRoundedCorner(double x, double y, double hw, double hh)
{
    double rx = std::min<double>(ROUNDED_RECT_RADIUS, hw), ry = std::min<double>(ROUNDED_RECT_RADIUS, hh);
    double ax = qAbs(x) - (hw - rx), ay = qAbs(y) - (hh - ry);
    if (ax <= 0.0 || ay <= 0.0) return false;    // not in a corner square
    double d = std::sqrt((ax / rx) * (ax / rx) + (ay / ry) * (ay / ry));
    return qAbs(d - 1.0) * std::min(rx, ry) <= ARC_TOLERANCE;
}

// clamp a stored endpoint onto nodeId's border when it is a rect state; returns
// whether it moved (an on-border point and a non-rect/point node are left alone)
static bool recoverEndpoint(Cyberiada::Document* root, const Cyberiada::ID& nodeId, Cyberiada::Point& p)
{
    if (!p.valid || !root) return false;
    Cyberiada::Element* n = root->find_element_by_id(nodeId);
    if (!n) return false;
    Cyberiada::ElementType t = n->get_type();
    if (t != Cyberiada::elementSimpleState && t != Cyberiada::elementCompositeState &&
        t != Cyberiada::elementSubmachineState) return false;
    Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(n);
    if (!c) return false;
    Cyberiada::Rect r = c->get_geometry_rect();
    if (!r.valid || r.width <= 0.0 || r.height <= 0.0) return false;
    if (onRoundedCorner(p.x, p.y, r.width / 2.0, r.height / 2.0)) return false;
    Cyberiada::Point q = clampPointOntoBorder(p.x, p.y, r.width / 2.0, r.height / 2.0);
    if (logPt(q) == logPt(p)) return false;    // already on the border: no change
    p = q;
    return true;
}

// gather the composites (and the SM) below e, deepest first
static void collectCompositesPostOrder(Cyberiada::Element* e,
                                       std::vector<Cyberiada::ElementCollection*>& out)
{
    Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(e);
    if (!c) return;
    const Cyberiada::ElementList& kids = c->get_children();
    for (Cyberiada::ElementList::const_iterator k = kids.begin(); k != kids.end(); ++k) {
        collectCompositesPostOrder(*k, out);
    }
    out.push_back(c);
}

void CyberiadaSMModel::recoverContainment()
{
    if (!root || machineReadOnly()) return;
    // the title band pushes a composite's region down (EDIT-NODE-15), so a child at
    // the stored bottom may fall a few px past the border; growToFitChildren accounts
    // for the band and grows the composite about its centre, children keeping places.
    // pointRadius=false: a pseudostate is measured by its centre, as the save wrote
    // the rect, so a border already bounding the point centres is not re-grown by the
    // drawn circle's radius - the reopen is identical to the saved document (EDIT-NODE-17)
    std::vector<Cyberiada::ElementCollection*> order;
    Cyberiada::StateMachineList sms = root->get_state_machines();
    for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); ++s) {
        collectCompositesPostOrder(*s, order);
    }
    for (size_t i = 0; i < order.size(); i++) {
        Cyberiada::ElementCollection* pc = order[i];
        if (!pc->has_geometry()) continue;
        const Cyberiada::ElementList& kids = pc->get_children();
        if (!kids.empty()) growToFitChildren(kids.front(), false, false);
    }
}

void CyberiadaSMModel::recoverTransitionEndpoints()
{
    if (!root) return;
    Cyberiada::StateMachineList sms = root->get_state_machines();
    for (Cyberiada::StateMachineList::iterator s = sms.begin(); s != sms.end(); ++s) {
        std::vector<Cyberiada::Transition*> trans = (*s)->get_transitions();
        for (size_t i = 0; i < trans.size(); i++) {
            Cyberiada::Transition* t = trans[i];
            Cyberiada::Point sp = t->has_geometry_source_point() ? t->get_source_point() : Cyberiada::Point();
            Cyberiada::Point tp = t->has_geometry_target_point() ? t->get_target_point() : Cyberiada::Point();
            bool a = recoverEndpoint(root, t->source_element_id(), sp);
            bool b = recoverEndpoint(root, t->target_element_id(), tp);
            if (a || b) t->update(sp, tp);
        }
    }
}

void CyberiadaSMModel::reattachCommentLinks(Cyberiada::Element* node,
                                            const Cyberiada::Rect& oldRect,
                                            const Cyberiada::Rect& newRect)
{
    if (!root || !node) return;
    // a pure move keeps the size, so the centre-relative link ends follow it
    if (qAbs(newRect.width - oldRect.width) < 0.01 && qAbs(newRect.height - oldRect.height) < 0.01) return;
    double hw = newRect.width / 2.0, hh = newRect.height / 2.0;
    if (hw <= 0.0 || hh <= 0.0) return;
    Cyberiada::StateMachine* sm = root->get_parent_sm(node);
    if (!sm) return;
    // a link's source point sits on its comment's border, its target point on the
    // subject element's border; snap whichever end attaches to the resized node
    Cyberiada::ElementList comments = sm->find_elements_by_type(Cyberiada::elementComment);
    Cyberiada::ElementList formal = sm->find_elements_by_type(Cyberiada::elementFormalComment);
    comments.insert(comments.end(), formal.begin(), formal.end());
    for (Cyberiada::Element* e : comments) {
        Cyberiada::Comment* c = static_cast<Cyberiada::Comment*>(e);
        bool selfResized = (c == node);
        const std::vector<Cyberiada::CommentSubject>& subs = c->get_subjects();
        for (size_t i = 0; i < subs.size(); i++) {
            const Cyberiada::CommentSubject& s = subs[i];
            bool fixSrc = selfResized && s.has_geometry_source_point();
            bool fixTgt = (s.get_element() == node) && s.has_geometry_target_point();
            if (!fixSrc && !fixTgt) continue;
            Cyberiada::Point sp = s.has_geometry_source_point() ? s.get_geometry_source_point() : Cyberiada::Point();
            Cyberiada::Point tp = s.has_geometry_target_point() ? s.get_geometry_target_point() : Cyberiada::Point();
            Cyberiada::Polyline pl = s.get_geometry_polyline();
            if (fixSrc) sp = clampPointOntoBorder(sp.x, sp.y, hw, hh);
            if (fixTgt && node->get_type() == Cyberiada::elementChoice) {
                // a comment point on a choice stays on its rhombus (EDIT-EDGE-17)
                QPointF q = EdgeGeometry::rhombusNearest(QPointF(tp.x, tp.y), hw, hh);
                tp = Cyberiada::Point(q.x(), q.y());
            } else if (fixTgt) {
                tp = clampPointOntoBorder(tp.x, tp.y, hw, hh);
            }
            c->update_subject_geometry(i, sp, tp, pl);
            emit dataChanged(elementToIndex(c), elementToIndex(c));
        }
    }
}

Cyberiada::Element* CyberiadaSMModel::pasteElement(Cyberiada::ElementCollection* parent,
                                                   const Cyberiada::Element* src)
{
    if (machineReadOnly() || !parent || !src || !root) return NULL;
    if (src->get_type() == Cyberiada::elementSM) return NULL;   // never paste a State Machine
    // a submachine state holds only entry/exit connection points (EDIT-SEM-4)
    if (submachineParent(parent)
        && src->get_type() != Cyberiada::elementEntryPoint
        && src->get_type() != Cyberiada::elementExitPoint) return NULL;

    const double PASTE_OFFSET = 20.0;
    UndoScope scope(this, tr("paste"));
    beginResetModel();

    // deep clone (keeps ids/names) into the target, then add it so the id
    // generators and remap see the whole subtree
    Cyberiada::Element* copied = src->copy(parent);
    parent->add_element(copied);
    if (Cyberiada::ElementCollection* subtree = dynamic_cast<Cyberiada::ElementCollection*>(copied)) {
        // rebind only the COPY's comment subjects to the copied targets; using the
        // whole document here re-bound the ORIGINALS' subjects to the copy too,
        // since the copy briefly shares its elements' ids with the originals
        subtree->rebind_subjects(*subtree);
    }

    std::vector<Cyberiada::Element*> all;
    collectSubtree(copied, all);

    // fresh ids for every node, recording old -> new (pre-order, so a parent's
    // new id is set before its children qualify against it)
    std::map<Cyberiada::ID, Cyberiada::ID> idmap;
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i]->get_type() == Cyberiada::elementTransition) continue;
        Cyberiada::ID oldId = all[i]->get_id();
        Cyberiada::ID newId = freshVertexId(root, all[i]->get_parent());
        all[i]->set_id(newId);
        idmap[oldId] = newId;
    }
    // remap the transitions: endpoints inside the pasted set follow the copies,
    // endpoints outside keep their original ids (a parallel transition)
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i]->get_type() != Cyberiada::elementTransition) continue;
        Cyberiada::Transition* t = static_cast<Cyberiada::Transition*>(all[i]);
        Cyberiada::ID s = t->source_element_id(), tg = t->target_element_id();
        if (idmap.count(s)) s = idmap[s];
        if (idmap.count(tg)) tg = idmap[tg];
        t->update(s, tg);
        t->set_id(freshTransitionId(root, s, tg));
    }

    // an internal transition (both endpoints inside the copied subtree) is stored
    // at the state-machine level, not in the subtree, so collectSubtree never sees
    // it; clone each such transition onto the copy so the paste keeps its own wiring
    if (Cyberiada::StateMachine* sm = root->get_parent_sm(copied)) {
        std::vector<Cyberiada::Transition*> internal;
        const Cyberiada::ElementList& sm_children = sm->get_children();
        for (Cyberiada::ElementList::const_iterator i = sm_children.begin(); i != sm_children.end(); i++) {
            if ((*i)->get_type() != Cyberiada::elementTransition) continue;
            Cyberiada::Transition* t = static_cast<Cyberiada::Transition*>(*i);
            if (idmap.count(t->source_element_id()) && idmap.count(t->target_element_id())) {
                internal.push_back(t);   // snapshot before adding the copies
            }
        }
        for (size_t i = 0; i < internal.size(); i++) {
            Cyberiada::Transition* t = static_cast<Cyberiada::Transition*>(internal[i]->copy(sm));
            Cyberiada::ID s = idmap[internal[i]->source_element_id()];
            Cyberiada::ID tg = idmap[internal[i]->target_element_id()];
            t->update(s, tg);
            t->set_id(freshTransitionId(root, s, tg));
            sm->add_element(t);
        }
    }

    // regenerate the copied comments' subject-link edge ids from the new comment
    // id and the rebound target ids. A comment subject is serialized as a graphml
    // edge whose id is <comment>-<target>; left unchanged, a pasted comment keeps
    // the original's subject-edge ids and clashes with them on a strict reload
    // (the duplicate-edge-id failure)
    for (size_t i = 0; i < all.size(); i++) {
        Cyberiada::Comment* cm = dynamic_cast<Cyberiada::Comment*>(all[i]);
        if (!cm || !cm->has_subjects()) continue;
        std::vector<Cyberiada::ID> used;
        size_t subs = cm->get_subjects().size();
        for (size_t si = 0; si < subs; si++) {
            const Cyberiada::CommentSubject& s = cm->get_subjects()[si];
            Cyberiada::Element* tgt = const_cast<Cyberiada::Element*>(s.get_element());
            Cyberiada::ID tid = tgt ? tgt->get_id() : Cyberiada::ID();
            Cyberiada::ID base = cm->get_id() + "-" + tid;
            Cyberiada::ID cand = base;
            for (int k = 0; root->find_element_by_id(cand)
                     || std::find(used.begin(), used.end(), cand) != used.end(); k++)
                cand = base + "#" + std::to_string(k);
            used.push_back(cand);
            if (cand == s.get_id()) continue;
            Cyberiada::CommentSubject ns = s.has_fragment()
                ? Cyberiada::CommentSubject(cand, tgt, s.get_type(), s.get_fragment(),
                                            s.get_geometry_source_point(),
                                            s.get_geometry_target_point(),
                                            s.get_geometry_polyline())
                : Cyberiada::CommentSubject(cand, tgt,
                                            s.get_geometry_source_point(),
                                            s.get_geometry_target_point(),
                                            s.get_geometry_polyline());
            cm->update_subject(si, ns);
        }
    }

    // a unique name for the pasted element among its new siblings
    if (isState(copied)) {
        copied->set_name(uniqueStateName(parent, copied->get_name()));
    }

    // shift the copy a little off the original (the subtree follows a node shift;
    // a standalone transition keeps its endpoints, so shift its points instead)
    if (copied->get_type() == Cyberiada::elementTransition) {
        Cyberiada::Transition* ct = static_cast<Cyberiada::Transition*>(copied);
        if (ct->source_element_id() == ct->target_element_id()) {
            // a self-loop's endpoints are anchored on the state border; a paste
            // shift would push them off it (EDGE-1) and the route would not survive
            // a reopen. Drop the stored route so the copy auto-routes to the next
            // free side of the state instead (EDIT-EDGE-22).
            ct->clean_geometry();
        } else {
            shiftTransition(ct, PASTE_OFFSET, PASTE_OFFSET);
        }
    } else {
        // clear the source's box so the copy does not overlap it (a sibling
        // overlap is a NODE-6 violation); shift a rect element by its own width
        double dx = PASTE_OFFSET, dy = PASTE_OFFSET;
        double w = elementRectWidth(copied);
        if (w > 0.0) { dx = w + PASTE_OFFSET; dy = 0.0; }
        shiftGeometry(copied, dx, dy);
        // that offset clears the source; if the shifted spot still overlaps another
        // existing child of the target parent, relocate the copy to a free slot
        Cyberiada::Rect r;
        if (elementRect(copied, r)) {
            Cyberiada::Point f = freeChildCentre(parent, copied, r.width, r.height,
                                                 Cyberiada::Point(r.x, r.y));
            if (f.x != r.x || f.y != r.y) shiftGeometry(copied, f.x - r.x, f.y - r.y);
        }
        // the copy may fall past the parent border; grow the parent to hold it
        growToFitChildren(copied);
    }

    endResetModel();
    // a copied comment follows the copy, whose new name may lose its fragment
    reconcileFragments();
    GestureLog::instance().logAction("paste " + qid(copied));
    return copied;
}

bool CyberiadaSMModel::dropMimeData(const QMimeData *data,
                                    Qt::DropAction action,
                                    int row, int column,
                                    const QModelIndex &parent)
{
	if (machineReadOnly()) return false;
	UndoScope scope(this, tr("reparent"));
    if(action == Qt::IgnoreAction) {
		return true;
	}
	if(column > 0) return false;
    Cyberiada::Element* target_element = static_cast<Cyberiada::Element*>(parent.internalPointer());
    Cyberiada::ElementCollection* target_element_col = dynamic_cast<Cyberiada::ElementCollection*>(target_element);
    if (target_element_col == NULL) {
        return false;
    }
    // TODO check
    if (parent != rootIndex()) {
        MY_ASSERT(target_element);
        // MY_ASSERT(isStateIndex(parent));
	}
	if(data->hasFormat(cyberiadaStateMimeType)) {
        QByteArray encodedData = data->data(cyberiadaStateMimeType);
		QDataStream stream(&encodedData, QIODevice::ReadOnly);
        QStringList elements;
		while (!stream.atEnd()) {
			QString path;
			stream >> path;
            elements.append(path);
		}
        foreach(QString id_str, elements) {
            Cyberiada::Element* source_element = static_cast<Cyberiada::Element*>(idToElement(id_str));
            MY_ASSERT(source_element);
            Cyberiada::Element* source_parent = source_element->get_parent();
            if (source_parent == target_element)
                return false;

            move(source_element, target_element_col);
		}
		return true;
	} else {
		return false;
    }
}

QStringList CyberiadaSMModel::mimeTypes() const
{
	return QStringList(cyberiadaStateMimeType);
}

QMimeData* CyberiadaSMModel::mimeData(const QModelIndexList &indexes) const
{
	QMimeData *mimeData = new QMimeData;
	QByteArray encodedData;
	QDataStream stream(&encodedData, QIODevice::WriteOnly);
	foreach(QModelIndex index, indexes) {
		if (!isDraggableIndex(index)) continue;
		const Cyberiada::Element* element = indexToElement(index);
		MY_ASSERT(element);
        stream << QString(element->get_id().c_str());
	}
	mimeData->setData(cyberiadaStateMimeType, encodedData);	
	return mimeData;
}
