/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The State Machine Editor Comment Item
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

#ifndef CYBERIADASM_EDITOR_COMMENT_ITEM_H
#define CYBERIADASM_EDITOR_COMMENT_ITEM_H

#include <QObject>
#include <QBrush>

#include "cyberiadasm_editor_items.h"
#include "editable_text_item.h"

/* -----------------------------------------------------------------------------
 * Comment Item
 * ----------------------------------------------------------------------------- */

class CyberiadaSMEditorCommentItem : public CyberiadaSMEditorAbstractItem //, public ItemWithText
{
    Q_OBJECT

public:
    explicit CyberiadaSMEditorCommentItem(QObject *parent_object,
                         CyberiadaSMModel *model,
                         Cyberiada::Element *element,
                         QGraphicsItem *parent,
                         QMap<Cyberiada::ID, QGraphicsItem*> &elementItem);
    ~CyberiadaSMEditorCommentItem();

    virtual int type() const { return CommentItem; }

    QRectF boundingRect() const override;

    void setTextPosition();
    // the height of the name and the body wrapped in a box of the width (the arch layout)
    static double textHeight(const Cyberiada::Comment* comment, double width);

    void syncFromModel() override;
    // the title draws the name, the body the body (EDIT-EDGE-21)
    EditableTextItem* fieldText(const SubjectFragment::Field& field, int* start) const override;
    QList<QGraphicsItem*> ownedChildren() const override;

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private slots:
    void onBodyChanged();
    void onTitleChanged();

private:
    void applyBodyRole();
    // the drawn rect of an architecture's comment (docs/ARCH.md, Drawing)
    const struct ArchCommentPlace* archPlace() const;
    class CyberiadaSMEditorScene* owner = nullptr;
    // give a shown, geometry-less comment in a state a text-sized rect so the
    // state grows to contain it (EDIT-NODE-2, polygon P-4)
    void fitToText();

    EditableTextItem* title = nullptr;   // the comment name, bold, at the top (when set)
    EditableTextItem* body = nullptr;
    QBrush commentBrush;

    const Cyberiada::Comment* comment;
    QMap<Cyberiada::ID, QGraphicsItem*>& elementIdToItemMap;
};

#endif // CYBERIADASM_EDITOR_COMMENT_ITEM_H
