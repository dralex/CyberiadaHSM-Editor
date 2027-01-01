/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The State Machine Model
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

#ifndef CYBERIADA_SM_MODEL_HEADER
#define CYBERIADA_SM_MODEL_HEADER

#include <QAbstractItemModel>
#include <functional>
#include <QUndoStack>
#include <QIcon>
#include <QDateTime>
#include <QMarginsF>
#include <QRectF>
#include <cyberiada/cyberiadamlpp.h>

class CyberiadaSMModel: public QAbstractItemModel {
Q_OBJECT

public:
	CyberiadaSMModel(QObject *parent);
	~CyberiadaSMModel();

	// CORE FUNCTIONALITY
	void                                reset();
    // void                                createDocument();
	bool                                loadDocument(const QString& path, bool reconstruct = false,
	                                                 bool reconstruct_sm = false, bool strict = false);
	// strip the whole geometry and rebuild it from scratch as one atomic undo step
	// (frame: with the border of the machine where it has none)
	bool                                reconstructGeometry(Cyberiada::LayoutRouting routing = Cyberiada::layoutRoutingPolyline,
	                                                        bool frame = false);
	bool                                updateGeometry(Cyberiada::LayoutRouting routing = Cyberiada::layoutRoutingPolyline);
	// the same, arranged as the boxes of the elements on a picture, by their ids (EDIT-LLM-35)
	bool                                arrangeGeometry(const QMap<QString, QRectF>& boxes, Cyberiada::LayoutRouting routing,
	                                                    bool frame = false);
	const QString&                      loadError() const { return lastLoadError; }
	// the file identity (empty for a new document)
	const QString&                      documentPath() const { return filePath; }
	// the file the project, the platform's HAL and the links are of: the document's, else the
	// one it was made from (EDIT-ARCH-16)
	const QString&                      baseFile() const { return filePath.isEmpty() ? m_baseFile : filePath; }
	void                                setBaseFile(const QString& file) { m_baseFile = file; }
	// a new document of a file that is not there yet: the user saves it (EDIT-LLM-34)
	void                                followFile(const QString& file);
	void                                saveDocument(bool round = false);
	void                                saveAsDocument(const QString& path, Cyberiada::DocumentFormat f,
	                                                   bool round, bool skip_geometry,
	                                                   bool check_initial, bool strict_actions,
	                                                   bool skip_empty_behavior);
	// the inspected, the flagged or the plugin-locked document is never modified
	bool                                readOnly() const;
	// read-only, or an architecture: no states, transitions or pseudostates (docs/ARCH.md, Editing)
	bool                                machineReadOnly() const;
	// an edit of the document as one undo step around a model reset; a change returning
	// false or throwing leaves the document as it was (docs/ARCH.md, Editing)
	bool                                changeDocument(const QString& text, const std::function<bool()>& change);
	// the empty document becomes an architecture of the platform, no undo step (EDIT-ARCH-1)
	bool                                newArchitecture(const QString& name, const QString& platform, bool block = false);
	// the renames of the boundary elements (old, new) since the document was read: the diagrams
	// that refer to it follow them at a save (EDIT-ARCH-26)
	void                                noteBoundaryRename(const QString& id, const QString& newId) { m_boundaryRenames << qMakePair(id, newId); }
	const QList<QPair<QString, QString>>& boundaryRenames() const { return m_boundaryRenames; }
	// the document of an inspection tab, read and drawn as stored (EDIT-INSPECT-2):
	// set before a load or a snapshot restore, which then skip the recovery
	bool                                inspected() const { return m_inspected; }
	void                                setInspected(bool on);
	// the inspection ends: the recovery and the editing layout, as one model reset
	// that pushes no undo step (EDIT-INSPECT-4)
	void                                leaveInspection();
	// the read-only flag of the tab (EDIT-MODE-4): the editing layout is kept
	bool                                readOnlyFlag() const { return m_readOnlyFlag; }
	void                                setReadOnlyFlag(bool on);
	// inspected or flagged: no editor is offered, a plugin lock aside
	bool                                readOnlyDocument() const { return m_inspected || m_readOnlyFlag; }
	// a document of the architecture dialect (EDIT-ARCH-1)
	bool                                isArchitecture() const;
	// a finite automaton: type/ fa in the metainformation (EXT-FA 5); an empty
	// document is one when it is to become one (File > New > FA diagram)
	bool                                isFA() const;
	// the empty document gets type/ fa with its first state machine (EDIT-MODE-5)
	void                                setNewDocumentFA(bool on);
	// HSM <-> FA: type/ fa written or removed as one undo step; an empty document
	// only changes what it is to become (EDIT-MODE-5)
	bool                                setFA(bool on);
	void                                saveAsDocument(const QString& path, Cyberiada::DocumentFormat f, bool round = false);

	// DATA REPRESENTATION
	QVariant                            data(const QModelIndex& index, int role) const;	
	Qt::ItemFlags                       flags(const QModelIndex& index) const;
	bool                                hasIndex(int row, int column, const QModelIndex& parent = QModelIndex()) const;
	QModelIndex                         index(int row, int column, const QModelIndex& parent = QModelIndex()) const;
	QModelIndex                         parent(const QModelIndex& index) const;
	int                                 rowCount(const QModelIndex& parent = QModelIndex()) const;
	int                                 columnCount(const QModelIndex& parent = QModelIndex()) const;
	bool                                hasChildren(const QModelIndex& parent = QModelIndex()) const;
	QIcon                               getIndexIcon(const QModelIndex& index) const;
	QIcon                               getElementIcon(Cyberiada::ElementType type) const;
	
	// EDITING
	bool                                setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole);
	bool                                updateID(const QModelIndex& index, const QString& new_value);
	bool                                updateTitle(const QModelIndex& index, const QString& new_value);
	bool                                updateSubmachineReference(const QModelIndex& index, const QString& new_value);
	bool                                updateAction(const QModelIndex& index,
													 int action_index = -1,
                                                     const QString& new_trigger = QString(),
                                                     const QString& new_guard = QString(),
                                                     const QString& new_behaviour = QString());
	// the trigger alone, the rest of the action as it is
	bool                                updateTrigger(const QModelIndex& index, int action_index, const QString& new_trigger);
	bool                                newAction(const QModelIndex& index,
                                                  Cyberiada::ActionType type,
												  const QString& trigger = QString(),
												  const QString& guard = QString(),
												  const QString& behaviour = QString());
	bool                                deleteAction(const QModelIndex& index, int action_index = -1);
	bool                                updateGeometry(const QModelIndex& index, const Cyberiada::Point& point, bool record = true);
	bool                                updateGeometry(const QModelIndex& index, const Cyberiada::Rect& rect, bool record = true, bool reattach = true);
	bool                                updateGeometry(const QModelIndex& index, const Cyberiada::Point& source, const Cyberiada::Point& target);
    bool                                updateGeometry(const QModelIndex& index, const Cyberiada::Polyline& pl);
    bool                                updateGeometry(const QModelIndex& index, const Cyberiada::ID& source, const Cyberiada::ID& target);
    // the transition label position; an invalid point resets it to auto-placement
    bool                                updateLabel(const QModelIndex& index, const Cyberiada::Point& label_point);
    // the transition label box (position + size); an invalid rect resets it to auto-placement
    bool                                updateLabel(const QModelIndex& index, const Cyberiada::Rect& label_rect);
    bool                                setColor(const QModelIndex& index, const QString& color);
    // the decomposition of a composite state hidden or shown (EDIT-COLL-9)
    bool                                canCollapse(const Cyberiada::Element* e) const;
    bool                                setCollapsed(const QModelIndex& index, bool on);
    // expand every collapsed state around the element in one undo step (EDIT-COLL-12)
    bool                                expandAround(const QModelIndex& index);
    // drawn collapsed: the mark of a state without nested elements means nothing (EDIT-COLL-1)
    static bool                         isCollapsed(const Cyberiada::Element* e);
    // the outermost collapsed state the element is nested in, or null
    static const Cyberiada::Element*    collapsedAround(const Cyberiada::Element* e);
    // the element is the container or is nested in it
    static bool                         isWithin(const Cyberiada::Element* e, const Cyberiada::Element* container);
    bool                                updateParent(const QModelIndex& index, const Cyberiada::ID& new_parent_id);
    // grow the parent collection of a moved element so it contains all its rect
    // children (a programmatic move leaves a child outside, unlike an interactive
    // drag). directional: extend only the pushed edges and re-base the siblings to
    // hold their absolute place (paste/move); otherwise grow about the centre so
    // the existing children keep their stored positions (create).
    // pointRadius=false measures a pseudostate by its centre, not its drawn circle,
    // so a stored rect that bounds the point centres is left alone: the load-time
    // containment (recoverContainment) stays idempotent with what the save wrote
    // (EDIT-NODE-17), while interactive edits keep the circle inside the border
    bool                                growToFitChildren(Cyberiada::Element* moved, bool directional = true,
                                                          bool pointRadius = true);
    // the stored regions (EDIT-NODE-15): the document says its region rects are
    // the frames of the nested elements as drawn (regionGeometry/ stored)
    bool                                regionsStored() const;
    // mark the document once the scene holds every drawn region in the model;
    // the drawing does not change, so no undo step and no modification
    void                                storeRegions();
    // the region a scene item draws, written without an undo step: the computed
    // region of a document without the marker or of a promoted composite
    void                                setRegion(Cyberiada::Element* element, const Cyberiada::Rect& region);
    // a composite's border moves around its region, which keeps its place: a band
    // takes its text after a text change (EDIT-NODE-16); one undo step, no gesture
    bool                                updateBands(const QModelIndex& index, const Cyberiada::Rect& rect,
                                                    const Cyberiada::Rect& region);
    // a simple state grows to hold its texts after a text change (EDIT-NODE-16);
    // one undo step, no gesture; the caller re-bases the endpoints (sizeChanged)
    bool                                growToFitText(const QModelIndex& index, const Cyberiada::Rect& rect);
    bool                                growToFitComment(const QModelIndex& index, const Cyberiada::Rect& rect);
    // the region of a composite in its centre frame (Qt), false without one
    static bool                         regionRect(const Cyberiada::Element* element, Cyberiada::Rect& out);
    // the bands around the region: the state rect less the region, each side
    static QMarginsF                    regionMargins(const Cyberiada::Rect& rect, const Cyberiada::Rect& region);
    // a node with geometry in a drawn parent frame - a composite state or a bordered
    // machine; never on the top level (EDIT-TOOL-18)
    bool                                canCenterInParent(const Cyberiada::Element* e) const;
    // put the node on its parent's axis (x = 0 for Qt::Horizontal, y = 0 for
    // Qt::Vertical) in one undo step; the siblings it lands on move clear
    bool                                centerInParent(const QModelIndex& index, Qt::Orientation orientation);
    // an entry/exit point lies on its parent border (EDIT-NODE-14): it is not
    // content the border must contain, so it neither grows the parent nor
    // floors its resize (like a comment)
    static bool                         isConnectionPoint(const Cyberiada::Element* e) {
        return e && (e->get_type() == Cyberiada::elementEntryPoint ||
                     e->get_type() == Cyberiada::elementExitPoint);
    }
    // a CGML_COMPONENT formal comment: a machine-readable component descriptor whose
    // title is CYBERIADA_COMPONENT_NODE_TITLE, optionally followed by an instance name
    static bool                         isComponentComment(const Cyberiada::Element* e);
    // CGML_META, the metainformation: the document refers to it, it is not deleted
    static bool                         isMetainformation(const Cyberiada::Element* e);
    // CGML_META or CGML_COMPONENT: a fixed grammar, always code
    static bool                         isReservedComment(const Cyberiada::Element* e);
    // a comment body highlighted by its markup (EDIT-TEXT-11): every informal comment,
    // and a formal one whose own dMarkup is Markdown (not a reserved one)
    static bool                         isMarkupBody(const Cyberiada::Element* e);
    // the half-extent (from the collection centre, each axis) its children need;
    // the collection's own rect is excluded, so it is the bare content a border
    // must contain - the shared floor for resize clamps and auto-grow
    void                                childrenHalfExtent(const Cyberiada::ElementCollection* pc,
                                                           double& halfW, double& halfH) const;
    void                                childrenExtent(const Cyberiada::ElementCollection* pc,
                                                       double& left, double& right,
                                                       double& top, double& bottom,
                                                       bool pointRadius = true) const;
    // read an element's rect regardless of its concrete type (a state, a rect choice
    // or a comment); false (out untouched) for a point element. the shared reader for
    // the hold-in-place re-base on a container resize
    static bool                         elementRect(const Cyberiada::Element* element, Cyberiada::Rect& out);
    void                                rebaseChildren(Cyberiada::ElementCollection* pc, double dx, double dy);
    // clear a state machine's border in one undo step: re-base its children back to
    // global coordinates (the inverse of adding a border) so their absolute place is
    // kept, then drop the geometry; the machine becomes frameless at the origin
    bool                                clearStateMachineBorder(const QModelIndex& index);
    // shift pc's siblings out of the way when pc grew from oldRect to newRect
    void                                pushSiblingsClear(Cyberiada::Element* pc,
                                                          const Cyberiada::Rect& oldRect,
                                                          const Cyberiada::Rect& newRect);
    // move the siblings a dropped pc overlaps out of its way (EDIT-NODE-6)
    void                                pushOverlappedSiblings(Cyberiada::Element* pc);
    // move a pushed sibling towards (x, y), settled clear of the other children
    void                                settleSibling(Cyberiada::ElementCollection* gp, Cyberiada::Element* s,
                                                      double hw, double hh, double x, double y);
    // after a state node's rect changed through the model (a move verb, a grow to
    // fit children, a reparent), snap each incident stored transition endpoint back
    // onto the new border so the transition never hangs off it (EDIT-EDGE-1). A
    // pure move leaves the size alone and is a no-op (centre-relative endpoints
    // follow); the interactive border drag re-clamps in the item layer instead.
    void                                reattachTransitions(Cyberiada::Element* node,
                                                            const Cyberiada::Rect& oldRect,
                                                            const Cyberiada::Rect& newRect);
    // after any size change of a state node, the interactive drag included, move
    // the bends of its stored self-loops with the border they lie beyond, so a
    // loop stays outside the state (EDIT-EDGE-22); the other bends keep their
    // absolute place as the endpoints do on an interactive drag (holdAbsolute),
    // else they follow the centre as the model-clamped endpoints do
    void                                reattachLoopBends(Cyberiada::Element* node,
                                                          const Cyberiada::Rect& oldRect,
                                                          const Cyberiada::Rect& newRect,
                                                          bool holdAbsolute);
    // the same for the comment-link ends (EDIT-EDGE-19): on a model-driven resize
    // snap each link's source point onto the resized comment's border and each
    // link's target point onto the resized subject element's border
    void                                reattachCommentLinks(Cyberiada::Element* node,
                                                             const Cyberiada::Rect& oldRect,
                                                             const Cyberiada::Rect& newRect);
    // on load, snap any stored transition endpoint that sits off its state's border
    // back onto it — the EDIT-EDGE-1 recovery applied to a freshly opened document
    // (a loaded diagram may carry a loose endpoint; inspect mode is exempt)
    void                                recoverTransitionEndpoints();
    // grow each composite to contain its children on load (EDIT-NODE-1): sizes are
    // advisory (PNST 1044 7.2.2) and a child nests in its region (7.2.1), so authored
    // geometry may leave a child a few px past the title band; inspect mode is exempt
    void                                recoverContainment();
    // a centre in pc's child frame where a (w x h) box clears every existing child
    // (skipping `skip` and transitions); keeps `preferred` when it is already free,
    // else the nearest free slot (paste/reparent place the incoming child clear of
    // its new siblings instead of overlapping them)
    Cyberiada::Point                    freeChildCentre(const Cyberiada::ElementCollection* pc,
                                                        const Cyberiada::Element* skip,
                                                        double w, double h,
                                                        const Cyberiada::Point& preferred) const;
	bool                                updateCommentBody(const QModelIndex& index, const QString& body);
	// the body a component comment keeps of a new one: the lines a data description owns (EDIT-PROJ-19), the
	// kept ones told as name/ value
	typedef std::function<QString(const Cyberiada::Comment* comment, const QString& body, QStringList* kept)> BodyKeeper;
	void                                setBodyKeeper(const BodyKeeper& keeper) { m_bodyKeeper = keeper; }
    bool                                updateMetainformation(const QModelIndex& index, const QString& parameter, const QString& new_value);
    // drop a free-form metainformation parameter (the fixed ones cannot be removed)
    bool                                removeMetainformation(const QModelIndex& index, const QString& parameter);
    // the Edit > Language choice (EDIT-TEXT-9): the empty value removes the
    // parameter; an empty document gets its first state machine; one undo step
    bool                                setPlatformLanguage(const QString& value);
    // the Edit > Markup choice (EDIT-TEXT-12), as setPlatformLanguage
    bool                                setMarkupLanguage(const QString& value);

    // a default name unique among the sibling states of the parent
    Cyberiada::Name                     uniqueStateName(const Cyberiada::ElementCollection* parent,
                                                        const Cyberiada::Name& base) const;
    // a machine name unused among the document's state machines (EDIT-META-5)
    Cyberiada::Name                     uniqueMachineName(const Cyberiada::Name& base) const;
    Cyberiada::StateMachine*            newStateMachine(const Cyberiada::String& sm_name, const Cyberiada::Rect& r = Cyberiada::Rect());
    Cyberiada::State*                   newState(Cyberiada::ElementCollection* parent, const Cyberiada::String& state_name,
                                                 const Cyberiada::Action& a = Cyberiada::Action(), const Cyberiada::Rect& r = Cyberiada::Rect(),
                                                 const Cyberiada::Rect& region = Cyberiada::Rect(),
                                                 const Cyberiada::Color& color = Cyberiada::Color());
    Cyberiada::InitialPseudostate*      newInitial(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::FinalState*              newFinal(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::ChoicePseudostate*       newChoice(Cyberiada::ElementCollection* parent, const Cyberiada::Rect& r = Cyberiada::Rect(),
                                                  const Cyberiada::Color& color = Cyberiada::Color());
    Cyberiada::TerminatePseudostate*    newTerminate(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::HistoryPseudostate*      newShallowHistory(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::HistoryPseudostate*      newDeepHistory(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::SubmachineState*         newSubmachineState(Cyberiada::ElementCollection* parent, const Cyberiada::ID& reference, const Cyberiada::Rect& r = Cyberiada::Rect());
    Cyberiada::ConnectionPoint*         newEntryPoint(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::ConnectionPoint*         newExitPoint(Cyberiada::ElementCollection* parent, const Cyberiada::Point& p = Cyberiada::Point());
    Cyberiada::Transition*              newTransition(Cyberiada::StateMachine* sm, Cyberiada::TransitionType ttype,
                                                      Cyberiada::Element* source, Cyberiada::Element* target,
                                                      const Cyberiada::Action& action, const Cyberiada::Polyline& pl = Cyberiada::Polyline(),
                                                      const Cyberiada::Point& sp = Cyberiada::Point(),
                                                      const Cyberiada::Point& tp = Cyberiada::Point(),
                                                      const Cyberiada::Point& label_point = Cyberiada::Point(),
                                                      const Cyberiada::Rect& label_rect = Cyberiada::Rect(),
                                                      const Cyberiada::Color& color = Cyberiada::Color());
    Cyberiada::Comment*                 newComment(Cyberiada::ElementCollection* parent, const Cyberiada::String& body,
                                                   const Cyberiada::Rect& rect = Cyberiada::Rect(),
                                                   const Cyberiada::Color& color = Cyberiada::Color(),
                                                   const Cyberiada::String& markup = Cyberiada::String());
    Cyberiada::Comment*                 newFormalComment(Cyberiada::ElementCollection* parent, const Cyberiada::String& body,
                                                   const Cyberiada::Rect& rect = Cyberiada::Rect(),
                                                   const Cyberiada::Color& color = Cyberiada::Color(),
                                                   const Cyberiada::String& markup = Cyberiada::String());
    // deep-copy src into parent as a sibling: fresh ids, a unique name, remapped
    // internal transitions, and points shifted a little (for cut/copy/paste). The
    // returned element is the pasted copy, or NULL. A State Machine is never pasted.
    Cyberiada::Element*                 pasteElement(Cyberiada::ElementCollection* parent,
                                                     const Cyberiada::Element* src);

    // a new subject of the comment, its points in the model frame (EDIT-EDGE-18); refused
    // by the subject rules (EDIT-STRUCT-12)
    bool                                newCommentSubject(const QModelIndex& index, Cyberiada::Element* target,
                                                          Cyberiada::CommentSubjectType type, const QString& fragment,
                                                          const Cyberiada::Point& source = Cyberiada::Point(),
                                                          const Cyberiada::Point& targetPoint = Cyberiada::Point());
    // the points and the bends of subject subject_index; a fragment takes no target point
    bool                                updateSubjectGeometry(const QModelIndex& index, int subject_index,
                                                              const Cyberiada::Point& source,
                                                              const Cyberiada::Point& targetPoint,
                                                              const Cyberiada::Polyline& pl);
    // subject subject_index points at a new target, type or fragment (EDIT-STRUCT-12)
    bool                                updateCommentSubject(const QModelIndex& index, int subject_index,
                                                             Cyberiada::Element* target,
                                                             Cyberiada::CommentSubjectType type, const QString& fragment);
    // the subject rules: an element of the comment's machine, neither the machine nor the
    // comment itself; a name or data fragment lies in one field of the target (EDIT-STRUCT-12)
    bool                                subjectAllowed(const Cyberiada::Comment* comment, const Cyberiada::Element* target,
                                                       Cyberiada::CommentSubjectType type, const QString& fragment) const;
    // a comment link may end on it (EDIT-STRUCT-12, of an architecture EDIT-ARCH-25)
    bool                                isSubjectTarget(const Cyberiada::Element* element) const;
    // the types a link of an architecture ends on (ARCH-extension 11)
    static const Cyberiada::ElementTypes& archSubjectTypes();
    bool                                deleteCommentSubject(const QModelIndex& index, int subject_index);

    bool                                deleteElement(const QModelIndex& index);

	// DRAG & DROP
	Qt::DropActions                     supportedDropActions() const;
	bool                                dropMimeData(const QMimeData *data,
													 Qt::DropAction action, int row, int column, const QModelIndex &parent);
	QMimeData*                          mimeData(const QModelIndexList &indexes) const;
	QStringList                         mimeTypes() const;

	// INDEXES
	QModelIndex                         rootIndex() const;
	QModelIndex                         documentIndex() const;
	QModelIndex                         firstSMIndex() const;
	QModelIndex                         elementToIndex(const Cyberiada::Element* element) const;
	bool                                isSMIndex(const QModelIndex& index) const;
	bool                                isInitialIndex(const QModelIndex& index) const;
	bool                                isStateIndex(const QModelIndex& index) const;
	bool                                isSimpleStateIndex(const QModelIndex& index) const;
	// an element that can be dragged to a new parent in the tree (EDIT-TOOL-13):
	// a state, a pseudostate or a comment, but not the SM, a transition, an
	// entry/exit connector or the metainformation node
	bool                                isDraggableIndex(const QModelIndex& index) const;
	bool                                isCompositeStateIndex(const QModelIndex& index) const;
	bool                                isTransitionIndex(const QModelIndex& index) const;

	const Cyberiada::LocalDocument*     rootDocument() const;
	Cyberiada::LocalDocument*           rootDocument();

	// write the document to a file without touching its own file identity
	// (the session-log start snapshot); false if there is no document to write
	// or the encoding fails
	bool                                writeSnapshotFile(const QString& path) const;

	// the editor view saved in the document metainformation (cyberiadaEditorView);
	// setEditorView writes it quietly (no undo step) just before a save
	QString                             editorView() const;
	void                                setEditorView(const QString& value);

	// UNDO: one step per user gesture, the whole document snapshotted
	// around the mutations between the two calls (the calls nest; an
	// unbracketed mutation is a step of its own)
	QUndoStack*                         undoStack() { return undo; }
	void                                beginUndoStep(const QString& text);
	void                                endUndoStep();
	// drop a scope left open by a lost mouse release, so the next gesture is its own step
	void                                resetUndoGesture();
	void                                restoreSnapshot(const std::string& snapshot);
	// the Cyberiada 1.0 encoding of the document in memory; on failure returns ""
	// and sets ok to false; an empty document (no root or no state machine)
	// succeeds with an empty snapshot
	std::string                         snapshot(bool* ok = nullptr) const;
	// a plugin result: the document becomes the buffer as one undo step that keeps
	// the file identity; an equal buffer changes nothing (EDIT-PLUG-12); false when
	// the document is read-only
	bool                                replaceDocument(const std::string& buffer, const QString& text,
	                                                    bool* changed = nullptr);
	// a replace plugin run locks the document: readOnly() holds until it ends (EDIT-PLUG-22)
	void                                setLocked(bool value) { locked = value; }
	bool                                isLocked() const { return locked; }
	const Cyberiada::Element*           indexToElement(const QModelIndex& index) const;
	Cyberiada::Element*                 indexToElement(const QModelIndex& index);
	const Cyberiada::Element*           idToElement(const QString& id) const;
	QString                             connectionEndName(const Cyberiada::ID& id) const;
	Cyberiada::Element*                 idToElement(const QString& id);
	
private:
	// write or remove (empty value) a metainformation choice as one undo step,
	// giving an empty document its first state machine
	bool                                setDocumentChoice(const QString& key, const QString& value,
	                                                      const QString& undoText);
	void                                move(Cyberiada::Element* element, Cyberiada::ElementCollection* target_parent);
	// a state without nested elements keeps no collapsed mark (EDIT-COLL-10)
	void                                clearEmptyMark(Cyberiada::Element* e);
	void                                clearEmptyMarks();
	// a reparent across state machines leaves the moved subtree's transitions in the
	// source machine: restore EDIT-STRUCT-4 by deleting every edge that no longer sits
	// in the single machine of both its (still-resolvable) ends.
	void                                reconcileMachineTransitions();
	// a reparent across state machines can leave a comment and its subject target in
	// two machines: that link edge spans the graphs and is unencodable (it drops a
	// whole machine on save), so sever every subject whose target left the comment's
	// machine, as reconcileMachineTransitions does for transitions (EDIT-STRUCT-4).
	void                                reconcileMachineSubjects();
	void                                declareGeometry(Cyberiada::DocumentFormat f, bool skip_geometry);
	// a fragment subject whose fragment left its target's text becomes an element
	// subject of the same target (EDIT-STRUCT-13); called by the text mutators
	void                                reconcileFragments();
	
	Cyberiada::LocalDocument*           root;
	QString                             lastLoadError;
	QUndoStack*                         undo;
	// suppresses the session-log delete verb for the cascade deletions (an
	// attached transition removed with its endpoint) so a replay never
	// deletes an element the parent delete already removed
	int                                 deleteDepth = 0;
	int                                 undoDepth;
	QString                             undoText;
	std::string                         undoBefore;
	bool                                undoBeforeOk;
	bool                                m_growing = false;   // growToFitChildren re-entrancy guard
	// one undo step of a layout of the library, called with whether the machines have borders
	bool                                layOut(const QString& undoText, const QString& verb, bool frame,
	                                           const std::function<void(bool)>& layout);
	// set the marker of the stored regions (EDIT-NODE-15), no signal
	void                                markRegionsStored();
	bool                                locked = false;
	bool                                m_inspected = false;
	bool                                m_readOnlyFlag = false;
	QList<QPair<QString, QString>>      m_boundaryRenames;
	QString                             m_baseFile;
	bool                                m_newDocumentFA = false;
	// the file identity, restored after a snapshot decode
	QString                             filePath;
	Cyberiada::DocumentFormat           fileFormat;
	QString							   	cyberiadaStateMimeType;
	QIcon                              	emptyIcon;
	// the greyed SM icon for a state machine not drawn on the scene (EDIT-STRUCT-11)
	QIcon                              	grayedSMIcon;
	QMap<Cyberiada::ElementType, QIcon> icons;
	BodyKeeper                          m_bodyKeeper;

signals:
	void                                inspectedChanged(bool on);
	// isFA() of an empty document changed: no model change says it
	void                                documentTypeChanged();
	// readOnlyDocument() changed
	void                                readOnlyChanged(bool on);
	// an edit of the comment changed or removed lines its keeper kept: name/ value
	void                                linesKept(const QModelIndex& index, const QStringList& lines);
};

#endif
