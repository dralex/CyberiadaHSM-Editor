/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The State Machine Editor State Item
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

#ifndef CYBERIADASMEDITORSTATEITEM_H
#define CYBERIADASMEDITORSTATEITEM_H


#include <QObject>
#include <QCoreApplication>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsRectItem>
#include <QPainter>
#include <QDebug>

#include "dotsignal.h"
#include "editable_text_item.h"
#include "cyberiadasm_editor_items.h"
#include "cyberiadasm_editor_transition_item.h"

/* -----------------------------------------------------------------------------
 * State Item
 * ----------------------------------------------------------------------------- */

class StateRegion;
class StateTitle;
class StateAction;

class CyberiadaSMEditorStateItem : public CyberiadaSMEditorAbstractItem //, ItemWithText
{
    Q_OBJECT
    //Q_PROPERTY(QPointF previousPosition READ previousPosition WRITE setPreviousPosition NOTIFY previousPositionChanged)
    friend class StateTitle;

public:
    explicit CyberiadaSMEditorStateItem(QObject *parent_object,
                       CyberiadaSMModel *model,
                       Cyberiada::Element *element,
                       QGraphicsItem *parent = NULL);
    ~CyberiadaSMEditorStateItem();

    virtual int type() const { return StateItem; }

    QPainterPath shape() const override;
    void setPreviousPosition(const QPointF previousPosition);

    void setRect(qreal x, qreal y, qreal w, qreal h);
    void setRect(const QRectF &rect);
    QRectF rect() const;
    qreal x() const;
    qreal y() const;
    qreal width() const;
    qreal height() const;
    QString name() const;

    // a bare state - only a name, no actions and no nested states - shows the name
    // centred in the box; adding any action or child moves it to the top header
    bool isNameOnly() const;

    // drawn without its actions and nested elements, the name centred (EDIT-COLL-1)
    bool isCollapsed() const { return CyberiadaSMModel::isCollapsed(element); }
    // the plus of a collapsed state in the item coordinates: a click expands it
    QRectF collapseMark() const;
    // a hidden element is selected in the tree: a dashed border (EDIT-COLL-12)
    void setInnerSelected(bool on);

    StateRegion* getRegion();
    // create the region on demand when the state turned composite: it gets the
    // region computed from its texts (EDIT-NODE-15)
    StateRegion* ensureRegion();
    // draw the stored region; a document without the marker gets the computed
    // one, held in the model as stored (EDIT-NODE-15)
    void updateRegion();

    QRectF boundingRect() const override;

    // a composite floors at its content plus the action inset (a simple state
    // has no children and keeps the base minimum)
    qreal minimumWidth() const override;
    qreal minimumHeight() const override;
    // a composite reserves the title / entry / exit / internal blocks as an inset
    // the children may not enter
    QMarginsF contentInset() const override;
    qreal minSpanHeight() const override;

    void syncFromModel() override;
    // the title draws the name, an action item its action (EDIT-EDGE-21)
    EditableTextItem* fieldText(const SubjectFragment::Field& field, int* start) const override;
    QList<QGraphicsItem*> ownedChildren() const override;

    void setTextPosition();

    // the action a double click on the free space adds, or -1
    int missingActionType() const;

    // the entry action follows View > FA symbols and the FA mode (EDIT-MODE-8)
    void refreshFASymbols();

private:
    void initializeActions();
    // an FA document drawn with View > FA symbols: the entry action is its symbol
    bool faSymbols() const;
    bool m_faSymbols = false;
    // the bands the texts take in the current font: the header (the title, the
    // entry, the internal transitions) and the footer (the exit)
    void textBands(qreal& top, qreal& bottom) const;
    // the region the texts leave in the state rect (Qt, off the state centre)
    Cyberiada::Rect computedRegion() const;
    // a changed text gives its band the text height: the border moves around the
    // region; a simple state grows to hold its texts (EDIT-NODE-16)
    void fitBands();
    QString headerText() const;
    QString footerText() const;
    void addAction(Cyberiada::ActionType type);
    void addInternalTransition();
    // a state can self-loop, so it draws with the self-loop-then-retarget seed
    void startTransition() override;
    void updateSizeToFitChildren(CyberiadaSMEditorAbstractItem* child) override;

signals:
    void rectChanged(CyberiadaSMEditorStateItem *rect);
    // void previousPositionChanged();
    // void clicked(CyberiadaSMEditorStateItem *rect);
    // void signalMove(QGraphicsItem *item, qreal dx, qreal dy);
    void aboutToDelete();

private slots:
    void onTextItemSizeChanged();
    void onActionDeleted(StateAction* signalOwner);
    void onActionChanged(StateAction* signalOwner);

    void slotInspectedChanged(bool on) override;
    void slotServiceObjectsChanged(bool on) override;

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;

private:
    bool m_innerSelected = false;
    // the plus is pressed; the last click expanded the state, so its second half is no double click
    bool m_markPressed = false;
    bool m_toggledByClick = false;

    StateTitle* title;
    StateAction* entry = nullptr;
    StateAction* exit = nullptr;

    QRectF m_rect;
    StateRegion* region = nullptr;
    // the state rect less the region: the header, the footer and the sides
    QMarginsF m_bands;
    // the texts the bands were fitted to: a change refits them (EDIT-NODE-16)
    QString m_headerText;
    QString m_footerText;
    const Cyberiada::State* state;
    std::vector<StateAction*> actions;
    // the internal-transition action blocks (type actionTransition), tracked so
    // their height is reserved in the region inset and they can be laid out
    std::vector<StateAction*> internalActions;
    
    void updateParent(CyberiadaSMEditorAbstractItem* newParent);

    void setGrabbersPosition();
    void showGrabbers();
    void hideGrabbers();
};


/* -----------------------------------------------------------------------------
 * State Region Item
 * ----------------------------------------------------------------------------- */

class StateRegion : public QGraphicsRectItem
{
public:
    explicit StateRegion(QGraphicsItem *parent = NULL):
        QGraphicsRectItem(parent) {
        // the region spans the composite less its bands and sits above it, so
        // it must never intercept the border press that drives resize
        setAcceptedMouseButtons(Qt::NoButton);
        setAcceptHoverEvents(false);
    }

    bool getTopLine() { return topLine; }
    bool getBottomLine() { return bottomLine; }

    void setTopLine(bool topLine) {
        this->topLine = topLine;
    }

    void setBottomLine(bool bottomLine) {
        this->bottomLine = bottomLine;
    }

    void setVisibleRegon(bool on) {
        visible = on;
    }

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    bool topLine = false;
    bool bottomLine = false;
    bool visible = true;
};

/* -----------------------------------------------------------------------------
 * State Title Item
 * ----------------------------------------------------------------------------- */

class StateTitle : public EditableTextItem
{
    Q_DECLARE_TR_FUNCTIONS(StateTitle)
public:
    explicit StateTitle(const QString &text,
                        QGraphicsItem *parent = nullptr);

protected:
    void focusOutEvent(QFocusEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    QPointF startPos;
    bool isMoving = false;
    bool isLeftMouseButtonPressed = false;
};

/* -----------------------------------------------------------------------------
 * State Action Item
 * ----------------------------------------------------------------------------- */

class StateAction : public EditableTextItem
{
    Q_OBJECT
public:
    // symbol: an entry action drawn as its behaviour alone (EDIT-MODE-8)
    explicit StateAction(const Cyberiada::Action* action,
                         QGraphicsItem *parent = nullptr, bool symbol = false);

    QString getText();
    QString getBehavior();
    // an internal transition is edited whole ("EVENT [guard] / behaviour"); its
    // trigger and guard come back parsed, unlike the entry/exit keyword header
    QString getTrigger();
    QString getGuard();
    bool isTransition() const { return transition; }
    int protectedLength() const override { return typeText.length(); }

signals:
    void actionDeleted(StateAction* signalOwner);
    void actionUpdated(StateAction* signalOwner);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    // the entry/exit/do prefix is bold; an internal transition event name is bold
    // when a guard or behaviour follows it (a lonely event stays normal)
    void applyRichFormat() override;

private:
    // enter text editing consistently (caret past the keyword prefix, then the
    // base startEditing): shared by the double-click and the "Edit text" menu
    void beginTextEditing();

    QString typeText;
    bool transition = false;
};

#endif // CYBERIADASMEDITORSTATEITEM_H
