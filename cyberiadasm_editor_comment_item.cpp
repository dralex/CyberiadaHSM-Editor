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

#include <QDebug>
#include <QPainter>
#include <QColor>
#include <QFileInfo>
#include <QTextDocument>
#include "arch_layout.h"
#include "cyberiadasm_editor_comment_item.h"
#include "cyberiadasm_editor_scene.h"
#include "myassert.h"
#include "cyberiada_constants.h"
#include "fontmanager.h"
#include "settings_manager.h"
#include "cyberiadasm_model.h"

/* -----------------------------------------------------------------------------
 * Comment Item
 * ----------------------------------------------------------------------------- */

CyberiadaSMEditorCommentItem::CyberiadaSMEditorCommentItem(QObject *parent_object,
                                                           CyberiadaSMModel *model,
                                                           Cyberiada::Element *element,
                                                           QGraphicsItem *parent,
                                                           QMap<Cyberiada::ID, QGraphicsItem*>& elementItem) :
    CyberiadaSMEditorAbstractItem(model, element, parent),
    // QObject(parent_object),
    elementIdToItemMap(elementItem)
{
    comment = static_cast<const Cyberiada::Comment*>(element);
    owner = dynamic_cast<CyberiadaSMEditorScene*>(parent_object);

    if (const ArchCommentPlace* place = archPlace()) {
        setPos(place->center);
    } else if (comment->has_geometry()) {
        Cyberiada::Rect r = comment->get_geometry_rect();
        setPos(QPointF(r.x, r.y));
    }

    // the comment name: bold, at the top, shown only when the name is set
    title = new EditableTextItem(comment->get_name().c_str(), this);
    title->setFontRole(fontRoleStateTitle);
    title->setTextAlignment(Qt::AlignLeft);
    // the text keeps an inset on both sides of the box (see setTextPosition)
    title->setTextMargin(2 * COMMENT_TEXT_MARGIN);
    title->setVisible(SettingsManager::instance().getShowText() && comment->has_name() &&
                      !comment->get_name().empty());
    connect(title, &EditableTextItem::editingFinished, this, &CyberiadaSMEditorCommentItem::onTitleChanged);

    body = new EditableTextItem(comment->get_body().c_str(), this);
    body->setVisible(SettingsManager::instance().getShowText());
    body->setPos(-boundingRect().width() / 2 + 15, - boundingRect().height() / 2);
    connect(body, &EditableTextItem::editingFinished, this, &CyberiadaSMEditorCommentItem::onBodyChanged);

    body->setFontRole(element->get_type() == Cyberiada::elementFormalComment ?
                      fontRoleFormalComment : fontRoleComment);
    applyBodyRole();
    body->setTextAlignment(Qt::AlignLeft);
    body->setTextMargin(2 * COMMENT_TEXT_MARGIN);
    // the preference switched: the body is drawn again and the box follows it
    connect(&SettingsManager::instance(), &SettingsManager::renderMarkdownCommentsChanged, this, [this]() {
        prepareGeometryChange();
        applyBodyRole();
        setTextPosition();
        update();
    });

    commentBrush = QBrush(QColor(0xff, 0xcc, 0));

    setAcceptHoverEvents(true);
    setFlags(ItemIsSelectable | ItemSendsGeometryChanges);

    setTextPosition();

    initializeDots();
    setDotsPosition();
    hideDots();
    // the transition tool draws a comment link from any of its 8 border boxes (EDIT-TOOL-15)
    enableTransitionSourceDots(QList<int>() << GrabberTop << GrabberBottom << GrabberLeft
                               << GrabberRight << GrabberTopLeft << GrabberTopRight
                               << GrabberBottomLeft << GrabberBottomRight);
}


CyberiadaSMEditorCommentItem::~CyberiadaSMEditorCommentItem() {
}

QRectF CyberiadaSMEditorCommentItem::boundingRect() const
{
    MY_ASSERT(model);
    MY_ASSERT(model->rootDocument());
    if (!comment->has_geometry()) {
        if (!SettingsManager::instance().getShowText()) {
            return QRectF(-20, -10, 40, 20);
        }
        return body->boundingRect();
    }
    Cyberiada::Rect r = comment->get_geometry_rect();
    double height = r.height;
    // an architecture draws its note down to the end of its text (docs/ARCH.md, Drawing)
    if (const ArchCommentPlace* place = archPlace()) height = place->size.height();
    return QRectF(- r.width / 2,
                  - r.height / 2,
                  r.width,
                  height);
}

const ArchCommentPlace* CyberiadaSMEditorCommentItem::archPlace() const
{
    // the item is built before it joins its scene
    const ArchLayout* layout = owner ? owner->archLayout() : nullptr;
    return layout ? layout->comment(QString::fromStdString(element->get_id())) : nullptr;
}

double CyberiadaSMEditorCommentItem::textHeight(const Cyberiada::Comment* comment, double width)
{
    // the same with the text hidden: the toggle hides the text, the layout stays
    // as the items wrap them: the box width less the text margin
    double textWidth = width - 2 * COMMENT_TEXT_MARGIN;
    auto measure = [textWidth](const std::string& text, FontRole role) {
        QTextDocument document;
        document.setDefaultFont(FontManager::instance().font(role));
        document.setPlainText(QString::fromStdString(text));
        document.setTextWidth(textWidth);
        return document.size().height();
    };
    double height = 0;
    if (comment->has_name() && !comment->get_name().empty()) height += measure(comment->get_name(), fontRoleStateTitle);
    return height + measure(comment->get_body(), comment->get_type() == Cyberiada::elementFormalComment ?
                                                 fontRoleFormalComment : fontRoleComment);
}

void CyberiadaSMEditorCommentItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    if (!comment->has_geometry()) return;

    QPen pen = QPen(Qt::black, 1, Qt::SolidLine);
    QBrush brush = commentBrush;
    if (Cyberiada::element_has_color(element)) {
        pen.setColor(QColor(QString::fromStdString(Cyberiada::element_get_color(element))));
    }
    if (isSelected()) {
        SettingsManager& sm = SettingsManager::instance();
        pen.setColor(sm.getSelectionColor());
        pen.setWidth(sm.getSelectionBorderWidth());
        QColor fillColor = sm.getSelectionColor();
        fillColor.setAlpha(200);
        brush.setColor(fillColor);
    }

    painter->setPen(pen);
    painter->setBrush(brush);

    QRectF r = boundingRect();

    const QPointF points[] = {
        QPointF(r.left(), r.top()),
        QPointF(r.right() - COMMENT_ANGLE_CORNER, r.top()),
        QPointF(r.right(), r.top() + COMMENT_ANGLE_CORNER),
        QPointF(r.right(), r.bottom()),
        QPointF(r.left(), r.bottom())
    };

    painter->drawConvexPolygon(points, 5);

    Cyberiada::ElementType type = element->get_type();
    if (type == Cyberiada::elementFormalComment) {
        painter->setBrush(QBrush(Qt::black));
    } else {
        painter->setBrush(brush);
    }

    const QPointF triangle[] = {
        QPointF(r.right() - COMMENT_ANGLE_CORNER, r.top()),
        QPointF(r.right(), r.top() + COMMENT_ANGLE_CORNER),
        QPointF(r.right()- COMMENT_ANGLE_CORNER, r.top() + COMMENT_ANGLE_CORNER)
    };

    painter->drawConvexPolygon(triangle, 3);
}

void CyberiadaSMEditorCommentItem::onBodyChanged()
{
    model->updateCommentBody(model->elementToIndex(element), body->sourceText());
}

void CyberiadaSMEditorCommentItem::onTitleChanged()
{
    model->updateTitle(model->elementToIndex(element), title->toPlainText());
}

void CyberiadaSMEditorCommentItem::setTextPosition()
{
    // the text is left-aligned and stacked from the top: the name (bold, when
    // set) then the body below it; the wrap width follows the box after a resize
    title->updateTextWidth();
    body->updateTextWidth();
    QRectF r = boundingRect();
    const qreal margin = COMMENT_TEXT_MARGIN;
    qreal top = r.top();
    if (title->isVisible()) {
        title->setPos(r.left() + margin, top);
        top += title->boundingRect().height();
    }
    body->setPos(r.left() + margin, top);
}

// Markdown by the comment's markup, else code (EDIT-TEXT-11); a formal comment's
// own dMarkup is never empty here, so the document default does not reach it
void CyberiadaSMEditorCommentItem::applyBodyRole()
{
    if (CyberiadaSMModel::isMarkupBody(element)) {
        body->setCodeRole(codeRoleMarkup);
        body->setMarkupOverride(QString::fromStdString(comment->get_markup()));
    } else {
        body->setCodeRole(codeRoleFormalComment);
    }
    // a Markdown body is drawn rendered when the preference asks (EDIT-TEXT-14)
    QString path = model ? model->documentPath() : QString();
    body->setMarkdownRendering(SettingsManager::instance().getRenderMarkdownComments(),
                               path.isEmpty() ? QString() : QFileInfo(path).absolutePath());
}

EditableTextItem* CyberiadaSMEditorCommentItem::fieldText(const SubjectFragment::Field& field, int* start) const
{
    *start = 0;
    if (field.kind == SubjectFragment::fieldName) return title;
    // a rendered body has no source offsets: the link ends on the border (EDIT-TEXT-14)
    return field.kind == SubjectFragment::fieldBody && !body->isRendered() ? body : nullptr;
}

QList<QGraphicsItem*> CyberiadaSMEditorCommentItem::ownedChildren() const
{
    QList<QGraphicsItem*> owned = CyberiadaSMEditorAbstractItem::ownedChildren();
    if (title) owned.append(title);
    if (body) owned.append(body);
    return owned;
}

void CyberiadaSMEditorCommentItem::syncFromModel()
{
    prepareGeometryChange();
    if (const ArchCommentPlace* place = archPlace()) {
        setPos(place->center);
    } else if (comment->has_geometry()) {
        Cyberiada::Rect r = comment->get_geometry_rect();
        setPos(r.x, r.y);
    }
    // refresh the name and its visibility
    QString name = comment->has_name() ? QString::fromStdString(comment->get_name()) : QString();
    if (title->toPlainText() != name) title->setPlainText(name);
    title->setVisible(SettingsManager::instance().getShowText() && !name.isEmpty());
    // refresh the body too, so the auto-sized box re-lays-out when the body changes
    // (otherwise a stale box survives an edit and disagrees on save/reopen)
    QString bodyText = QString::fromStdString(comment->get_body());
    if (body->sourceText() != bodyText) body->setSourceText(bodyText);
    applyBodyRole();
    body->setVisible(SettingsManager::instance().getShowText());
    setTextPosition();
    fitToText();
    CyberiadaSMEditorAbstractItem::syncFromModel();
}

void CyberiadaSMEditorCommentItem::fitToText()
{
    // a shown comment inside a state is sized to its text and makes the state
    // grow to contain it (EDIT-NODE-2); a hidden comment, or one not in a state,
    // stays geometry-less and is laid out by the scene (EDIT-NODE-5)
    if (comment->has_geometry()) return;
    if (!SettingsManager::instance().getShowText()) return;
    QRectF b = boundingRect();
    if (b.width() <= 0.0 || b.height() <= 0.0) return;
    model->growToFitComment(model->elementToIndex(element),
                            Cyberiada::Rect(pos().x(), pos().y(), b.width(), b.height()));
}

