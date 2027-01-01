/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The State Machine Editor Scene
 *
 * Copyright (C) 2024 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * Based on the Qt Visual Graph Editor (QVGE)
 * Copyright (C) 2016-2021 Ars L. Masiuk's <ars.masiuk@gmail.com>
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

#ifndef CYBERIADA_SM_EDITOR_SCENE_HEADER
#define CYBERIADA_SM_EDITOR_SCENE_HEADER

#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QSet>
#include <QMenu>
#include <QByteArrayList>
#include <QList>
#include <QGraphicsItem>
#include <QMultiMap>
#include <QHash>
#include <QDebug>
#include <QScopedPointer>
#include <string>

#include "arch_edit.h"
#include "arch_layout.h"

#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_items.h"
#include "cyberiadasm_editor_state_item.h"
#include "cyberiadasm_editor_transition_item.h"
#include "cyberiada_constants.h"
#include "code_highlighter.h"
#include "find_query.h"

class ArchElementItem;
class CyberiadaSMEditorSubjectItem;
class EditableTextItem;
struct ArchBoardBlock;

class CyberiadaSMEditorScene: public QGraphicsScene {
Q_OBJECT

public:
    CyberiadaSMEditorScene(CyberiadaSMModel* model, QObject *parent = NULL);
    virtual ~CyberiadaSMEditorScene();

    void  reset();
	
    // void  setGridSize(int newSize);
    // int   getGridSize() const { return gridSize; }

    // bool  isGridEnabled() const	{ return gridEnabled; }
    // bool  isGridSnapEnabled() const { return gridSnap; }

    void  setGridPen(const QPen& gridPen);
    const QPen& getGridPen() const { return gridPen; }

    // fit: the view follows the whole scene (a fresh document); a rebuild
    // after an undo keeps the view where it is
    void  loadScene(bool fit = true);
    // hold the computed regions of a document without the marker as stored
    void  adoptRegions();

    QMap<Cyberiada::ID, QGraphicsItem*>& getMap() { return elementIdToItemMap; }
    // an architecture: the drawn geometry and the nets (docs/ARCH.md), null otherwise
    const ArchLayout* archLayout() const { return layoutOfArch.data(); }
    const ArchNets* archNets() const { return netsOfArch.data(); }
    // the sides of the block, the level or the comment a press at the scene point drags (the
    // CornerFlags bits): the right, the bottom, both at their corner (EDIT-ARCH-28)
    int archResizeSides(const QString& id, const QPointF& point) const;
    // the net of the selected port, wire or junction, -1 for none
    int archHighlightNet() const { return highlightedArchNet; }
    // what has an error or a warning of the check, by the ids of the findings: the blocks of the
    // elements, the ports and the wire ends are outlined till the next edit (EDIT-ARCH-15)
    void setCheckMarks(const QStringList& ids);
    bool checkMarked(const QString& element) const { return checkMarksOn && checkMarks.contains(element); }
    // an export turns them off
    bool checkMarksShown() const { return checkMarksOn; }
    void setCheckMarksShown(bool on);
    // a file named relative to the document, opened by the window (EDIT-ARCH-13)
    void requestOpenFile(const QString& file);
    // F2 or a double click on a title band: the window asks for the new id (EDIT-ARCH-13)
    void requestArchRename(const QString& id) { emit archRenameRequested(id); }
    // the file of the link icon at the point (EDIT-ARCH-18); empty for none
    QString archLinkAt(const QPointF& point) const;
    // the element type of the element tool of an architecture (EDIT-ARCH-3)
    void setArchElementType(const QString& type) { archElementType = type; }
    QString archToolElementType() const { return archElementType; }
    // a wire is being drawn by the Wire tool (EDIT-ARCH-8)
    bool archWiring() const { return archWire.active; }
    // the items of the ids selected, the others not; <board>.<id>: a part of the board
    void archSelect(const QStringList& ids);
    // a gesture refused: the reason at the point and archEditRefused
    void archRefused(const QString& reason, const QPointF& at);
    // the selected part of a board, <board>.<id>: a component, a timer, a port or a free pin; empty
    // for none
    QString selectedArchPart() const { return archPart; }
    // the id of the one of the board
    QString archPartOf(const QString& board) const;
    // the types of the timers the platform has
    QStringList archPartTypes() const;
    // a double click adds the gray parts of a board, so they have their +: the tab is edited, the
    // platform is described, no export (EDIT-ARCH-33)
    bool archAddsParts() const;
    // the platform has ports for the pins
    bool archAddsPorts() const;
    // drawn again when an architecture it refers to changed on the disk (EDIT-ARCH-19)
    bool refreshArchReferences();
    // the drawn comment links of a comment in the subject order (EDIT-EDGE-6/17-20)
    QList<CyberiadaSMEditorSubjectItem*> subjectLinks(const Cyberiada::ID& comment) const;
    // the ids of the selected elements in the document order (${selection}, EDIT-PLUG-9)
    QStringList selectedIds() const;
    // the id of the machine of the last selected element, where the new elements go;
    // empty when it is gone (a machine parameter, EDIT-PLUG-66)
    QString currentStateMachineId() const;
    // the graphics items in the scene that no live owner tracks: a child item not in
    // its owner's ownedChildren(), or a stray top-level item (a handle left behind by a
    // rebuild). Empty when the scene graph is consistent (EDIT-UI-8). Read by the
    // polygon via the `== audit` dump section (--dump-audit)
    QStringList auditOrphans() const;

    // Comment the Selection (EDIT-TOOL-17): the fragment the selection of a text being
    // edited comments - the target, the kind and the text - when it lies in one field
    bool  selectionFragment(const EditableTextItem* text, Cyberiada::Element** target,
                            Cyberiada::CommentSubjectType* type, QString* fragment) const;
    // the drawn comments of the text's machine that may comment it
    QList<Cyberiada::Comment*> selectionComments(const EditableTextItem* text) const;
    // end the edit and link the comment, or a new one placed beside the target (an
    // empty id), to the selected fragment in one undo step
    bool  commentSelection(EditableTextItem* text, const Cyberiada::ID& comment);
    // the same once the selection is read: the menu reads it before the edit ends
    bool  commentFragment(Cyberiada::Element* target, Cyberiada::CommentSubjectType type,
                          const QString& fragment, const Cyberiada::ID& comment);

    // the union of the visible items only (unlike itemsBoundingRect, which
    // counts hidden dots and text)
    QRectF visibleItemsBoundingRect() const;
    // the visible diagram with the scene margin around it
    QRectF diagramRect() const;
    // keep the scene rect around the content (padded), so the view can reach and
    // frame the objects however far they sit from the origin
    void updateSceneRect();
    // convert any point labels to rect labels before an interactive save (edit mode)
    void migrateLabelsToRect();

    // true while a model reset takes the editing focus: the focus-out of a text
    // item discards its unfinished edit (the document is about to be freed)
    static bool discardsEdits(const QGraphicsItem* item);
    // end the edit of the focused text as a click outside does (EDIT-KEYS-10), or
    // leaving the document as it is (EDIT-KEYS-11)
    void  commitTextEdit();
    void  abandonTextEdit();
    // the edit of the focused text abandoned as by its Esc, the text as it was (EDIT-KEYS-11)
    void  cancelTextEdit();
    // a text of the canvas is being edited: it may hold what the document has not
    bool  textEdited() const;
    void  noteTextEdit() { emit textEditChanged(); }

    void  setCurrentTool(ToolType tool);
    ToolType getCurrentTool() { return currentTool; }
    // the document is inspected or locked by a plugin run (EDIT-PLUG-41)
    bool  readOnly() const { return model && model->readOnly(); }
    // the document offers the creation tool: an FA one has a subset (EDIT-MODE-7), a block
    // diagram no junction (EDIT-ARCH-38)
    bool  hasTool(ToolType tool) const;
    // of an architecture: a block diagram or a circuit
    ArchScheme archScheme() const;
    // the scheme takes an element of the type: a block diagram none of the circuit (EDIT-ARCH-38)
    bool  hasArchElement(const QString& type) const;
    // the mode whose toolbar the document has (document_mode.h)
    QString toolMode() const;
    // the elements a plugin session marks, apart from the selection (EDIT-PLUG-40);
    // an id the scene does not show and a state machine are left out
    void  setRunMarks(const QStringList& active, const QStringList& fired);
    // the marks of a side of a diff tab, by element id (EDIT-MODE-11)
    void  setDiffMarks(const QMap<QString, CyberiadaSMEditorAbstractItem::RunMark>& marks);
    // the changed fields of the pairs: ranges of the drawn texts, the others cleared
    void  setDiffTextMarks(const QHash<EditableTextItem*, FindRanges>& marks);
    const QStringList& runActive() const { return runMarkedActive; }
    const QStringList& runFired() const { return runMarkedFired; }
    // a drawn text changed, joined or left the scene: the find searches again (EDIT-FIND-8)
    void  noteTextsChanged() { emit textsChanged(); }
    // the find marks are drawn; an export turns them off (EDIT-FIND-4)
    bool  findMarksShown() const { return findMarksOn; }
    void  setFindMarksShown(bool on);
    // a tool for one gesture: the select tool is back with the mouse release
    void  beginTransientTool(ToolType tool);

    // the collapsed state drawn in place of a hidden element, of a hidden end for a
    // transition; null for a drawn element (EDIT-COLL-12)
    CyberiadaSMEditorAbstractItem* coverOf(const Cyberiada::Element* element) const;

    void addSMItem(Cyberiada::ElementType type);
    CyberiadaSMEditorTransitionItem* addTransition(CyberiadaSMEditorAbstractItem* source, CyberiadaSMEditorAbstractItem* target);
    // draw a transition with a rubber-band line, creating it on release over a
    // valid target (used by sources that cannot seed a self-loop)
    void beginTransitionDraw(CyberiadaSMEditorAbstractItem* source, const QPointF& press);
    // re-route the bare self-loops of a state, or of all states (EDIT-EDGE-22)
    void refreshLoops(const Cyberiada::ID& stateId = Cyberiada::ID());

    // the scene rect of the state machine whose content changed most recently
    // (for the zoom-to-SM action); a null rect if none is known
    QRectF recentlyModifiedSMRect() const;

    // the platformLanguage of the document (EDIT-TEXT-7): the raw value and
    // its rules, null when empty or unknown
    QString codeLanguageName() const { return codeLanguageValue; }
    const CodeLanguage* codeLanguage() const { return codeLanguagePtr; }
    // the markupLanguage of the document (EDIT-TEXT-11): the raw value and its markup
    QString markupLanguageName() const { return markupLanguageValue; }
    CodeMarkup markupLanguage() const { return CodeStyle::findMarkup(markupLanguageValue); }

signals:
    void  toolChanged(ToolType tool);
    // the canvas selection, for the structure tree (the scene knows no window)
    void  elementSelected(const QModelIndex& index);
    void  codeLanguageChanged(const QString& value);
    void  markupLanguageChanged(const QString& value);
    void  textsChanged();
    // an edit of a text began or ended
    void  textEditChanged();
    // the absolute path of a file to open (EDIT-ARCH-13)
    void  openFileRequested(const QString& path);
    // an edit of an architecture refused: the reason (shown at the cursor too)
    void  archEditRefused(const QString& reason);
    // of an element or a level; of a part <board>.<id>
    void  archRenameRequested(const QString& id);
    // a gray part was double clicked: a built-in component, a port on the pin, none of them for a
    // timer; the window asks for the rest (EDIT-ARCH-33, EDIT-ARCH-34)
    void  archPartRequested(const QString& board, const QString& component, const QString& pin);
    void  archPartSelected();
    // a line of a block diagram was double clicked: the ports of the element it links, at the point; the
    // window opens the circuit with the parts the net passes selected (EDIT-ARCH-39)
    void  archCircuitRequested(const QString& element, const QStringList& ports, const QPointF& at);
    // the System tool placed an element of the type: the window asks for its file (EDIT-ARCH-19);
    // grid: the step the gesture snaps to, 0 for none
    void  archSystemRequested(const QString& type, const QPointF& point, double grid);

public slots:
	void  slotElementSelected(const QModelIndex& index);
    void  slotModelDataChanged(const QModelIndex & topLeft, const QModelIndex & bottomRight);
    void  slotRowsInserted(const QModelIndex& parent, int first, int last);
    void  slotRowsAboutToBeRemoved(const QModelIndex& parent, int first, int last);
    void  slotRowsRemoved(const QModelIndex& parent, int first, int last);
    void  slotSMSizeChanged(CyberiadaSMEditorAbstractItem::CornerFlags side, qreal d);
	
    // void  enableGrid(bool on = true);
    // void  enableGridSnap(bool on = true);
    void  slotGridSettingsChanged();
    void  slotServiceObjectsChanged();
    // the CGML_COMPONENT comment items follow the visibility preference (EDIT-META-6)
    void  slotComponentCommentsChanged(bool show);
    void  slotSelectionChanged();
    void  slotModelAboutToBeReset();
    void  slotModelReset();
    // re-path the links: a geometry change or a change of a drawn text (a fragment
    // underline, EDIT-EDGE-21)
    void  updateSubjectLinks();

protected:
    void  drawBackground(QPainter *painter, const QRectF &);
    void  mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void  mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void  mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void  mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void  keyPressEvent(QKeyEvent* event) override;

private:
    // hide what the collapsed states cover and cut the lines at their borders (EDIT-COLL-2/4/5)
    void  applyCollapsed();
    // of a collection, the outermost collapsed state around it; true when something changed
    bool  coverItems(const Cyberiada::Element* collection, const Cyberiada::Element* cover);
    void  updateCoveredMarks();
    void  setCoveredSelection(const Cyberiada::ID& id);
    void  updateCoveredSelection();
    // the document has a collapsed state
    bool  hasCollapsed = false;
    // a hidden element selected in the tree and the state with the dashed border
    Cyberiada::ID coveredSelection;
    Cyberiada::ID coveredSelectionState;

    // the gestures of an architecture (cyberiadasm_editor_scene_arch.cpp, docs/ARCH.md Input):
    // true when the event is taken
    bool  archPress(QGraphicsSceneMouseEvent* event);
    bool  archMove(QGraphicsSceneMouseEvent* event);
    bool  archRelease(QGraphicsSceneMouseEvent* event);
    // on a junction: its two wires joined into one (EDIT-ARCH-10)
    bool  archDoubleClick(QGraphicsSceneMouseEvent* event);
    // Esc: the gesture in progress dropped; true when there was one
    bool  archCancel();

    void  archShowPreview(const QPainterPath& path);
    void  archDropPreview();
    // a note edited in the model alone (its text) is drawn by the layout of before: laid out
    // again by a posted call, the item that asked is still in its handler
    void  archNoteEdited(const Cyberiada::Element* note);
    void  archRelayout();
    // the port drawn at the point: its element id, else empty
    QString archPortAt(const QPointF& point, QString* port, QPointF* anchor) const;
    // a wire end at the point: a port, a junction or, when taken, a point on a wire
    bool  archEndAt(const QPointF& point, bool onWire, Qt::KeyboardModifiers mods, ArchWireEnd* end,
                    QPointF* anchor) const;
    // a point on a wire slid to the grid line within its segment
    QPointF archOnWire(const QPointF& point, Qt::KeyboardModifiers mods) const;
    // the block, the level or the comment whose border at the point is dragged: its id, else empty
    QString archBorderAt(const QPointF& point, int* sides) const;
    // the next bend of the drawn wire
    QPointF archBend(const QPointF& point, Qt::KeyboardModifiers mods) const;
    // the move of the dragged item that brings it on the grid (EDIT-ARCH-23)
    QPointF archOnGrid(const QPointF& delta, Qt::KeyboardModifiers mods) const;
    // the handle of the selected wire at the point: its id, else empty (EDIT-ARCH-24)
    QString archHandleAt(const QPointF& point, bool* source) const;
    void  archRewirePreview(const QPointF& point, Qt::KeyboardModifiers mods);
    void  archDragPreview(const QPointF& delta);
    struct ArchDrag {
        enum Kind { None, Element, Port, Junction, Level, Comment, Segment, WireEnd, Resize } kind = None;
        QString id;
        QString port;
        // of a wire end
        bool source = false;
        int segment = -1;
        // of a resize: the sides dragged (the CornerFlags bits) and the rect at the press
        int sides = 0;
        QRectF rect;
        QPointF press;
        // the absolute point the item is anchored at: its centre, the port, the junction
        QPointF origin;
        bool moved = false;
        // the file of the link icon under the press: a release in place opens it
        QString link;
        // the port of the board the pressed pin has, <board>.<id>: a release in place selects it again
        QString part;
        // why a double click was refused: shown at its release, which hides a tooltip
        QString refused;
    } archDrag;
    struct ArchWireDraw {
        bool active = false;
        ArchWireEnd start;
        // the anchor of the start, then the bends
        QPolygonF points;
    } archWire;
    bool archBanding = false;
    QPointF archBandStart;
    QString archElementType;
    // the selected part, <board>.<id>: its board is the selected item (EDIT-ARCH-33)
    QString archPart;
    QString partBeforeReset;
    void setArchPart(const QString& path);
    // the board at the point and what of it is there, nullptr for none
    ArchElementItem* archBoardAt(const QPointF& point, ArchBoardBlock* block) const;
    void archPartGesture(const QString& board, const ArchBoardBlock& block);
    QGraphicsPathItem* archPreview = nullptr;
    // the highlighting follows the platformLanguage and markupLanguage parameters
    void updateTextLanguages();
    void  addItemsRecursively(QGraphicsItem* parent, Cyberiada::ElementCollection* element);
    void addSceneItem(QGraphicsItem* item);
    QGraphicsItem* addElementItem(Cyberiada::Element* element, QGraphicsItem* parent_item);
    // the items of an architecture collection: the levels hold theirs, the wires last
    void  addArchItems(QGraphicsItem* parent, Cyberiada::ElementCollection* collection);
    void  updateArchHighlight();
    void  slotCompactPinsChanged(bool on);
    QGraphicsItem* graphicsParentFor(const Cyberiada::Element* parent);
    QPointF freePlace(const Cyberiada::ElementCollection* parent, const QSizeF& size);
    // the centre of the attached view's viewport in scene coordinates, or the
    // scene-rect centre when no view is attached (batch/headless)
    QPointF viewportCentre() const;
    // a centre for a new state-machine border that overlaps no existing machine
    QPointF freeStateMachinePlace(const QSizeF& size);
    // grow a bordered state machine (symmetrically, keeping its centre) so a
    // newly added child fits inside it
    void extendStateMachineForChild(CyberiadaSMEditorAbstractItem* smItem, QGraphicsItem* child);
    void  removeItemsForElement(Cyberiada::Element* element);
    // show/hide the transition source boxes on all items when the tool changes
    void  refreshToolDecorations();
    // an item about to be deleted must not stay the mouse grabber or the focus
    // item: Qt keeps a raw pointer and would deliver the pending event to the
    // freed object (a use-after-free crash on a mid-gesture model reset)
    void  releaseInputFor(QGraphicsItem* item);
    void  updateItemsRecursively(CyberiadaSMEditorAbstractItem* parent, Cyberiada::ElementCollection* element);
    // the links are few: any structural change rebuilds them all after the element
    // items, a geometry change only re-paths them; the selected links stay selected
    void  rebuildSubjectLinks();
    void  clearSubjectLinks();
    void  addSubjectLinks(Cyberiada::Element* element);
    // the links of a comment no longer match its drawable subjects (a subject added,
    // removed or an end gone): a retarget or a point change keeps the items
    bool  subjectLinksStale(const Cyberiada::Comment* comment) const;


    CyberiadaSMModel*              model;
	Cyberiada::StateMachine*       currentSM;
    QString                        codeLanguageValue;
    // the document was an FA one at the last look: its entry actions follow (EDIT-MODE-8)
    bool                           faDocument = false;
    void                           updateFAMode();
    const CodeLanguage*            codeLanguagePtr = nullptr;
    QString                        markupLanguageValue;
    QMap<Cyberiada::ID, QGraphicsItem*> elementIdToItemMap;
    QStringList                    runMarkedActive;
    QStringList                    runMarkedFired;
    bool                           findMarksOn = true;
    QMultiMap<Cyberiada::ID, CyberiadaSMEditorSubjectItem*> subjectItems;
    QScopedPointer<ArchLayout>     layoutOfArch;
    bool                           archRelayoutPosted = false;
    QScopedPointer<ArchNets>       netsOfArch;
    int                            highlightedArchNet = -1;
    QSet<QString>                  checkMarks;
    bool                           checkMarksOn = true;
	
    // int                            gridSize;
    // bool                           gridEnabled;
    // bool                           gridSnap;
    QPen                           gridPen;

    ToolType currentTool = ToolType::Select;
    bool transientTool = false;
    // the id of the state machine whose content changed most recently
    Cyberiada::ID lastModifiedSM;
    void noteModified(const QModelIndex& index);

    // element creation by a drawing/placement tool
    bool             creating = false;
    QPointF          creationStart;
    QGraphicsRectItem* creationPreview = nullptr;
    // the transition rubber-band draw (from a pseudostate or the choice)
    QGraphicsLineItem* transitionDrawLine = nullptr;
    CyberiadaSMEditorAbstractItem* transitionSource = nullptr;
    QPointF transitionPress;
    void  finishTransitionDraw(const QPointF& scenePos, Qt::KeyboardModifiers mods);
    // the transition tool drawn from a comment links it to the node, the comment or
    // the transition line under the release, the ends stored (EDIT-TOOL-15, EDIT-EDGE-18)
    void  finishSubjectDraw(CyberiadaSMEditorAbstractItem* comment, const QPointF& scenePos);
    bool  handleCreationPress(QGraphicsSceneMouseEvent* event);
    void  handleCreationMove(QGraphicsSceneMouseEvent* event);
    void  handleCreationRelease(QGraphicsSceneMouseEvent* event);
    // build the element for the active creation tool from a drawn scene rect
    // (a click passes a null-size rect and a default size is used)
    void  createByTool(ToolType tool, const QRectF& sceneRect);
    // the selection to bring back after a snapshot restore
    QList<Cyberiada::ID> selectedBeforeReset;
    bool discardingEdits = false;

    // the session logger: a left-button gesture is recorded as press/drag/
    // release, its intermediate moves decimated to a few pixels
    bool    loggingPressed = false;
    QPointF loggingLastPoint;
};

#endif
