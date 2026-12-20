/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The items of an architecture (docs/ARCH.md, The items)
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

#ifndef CYBERIADA_SM_EDITOR_ARCH_ITEMS_H
#define CYBERIADA_SM_EDITOR_ARCH_ITEMS_H

#include <QPainterPath>
#include <cfloat>

#include "arch_layout.h"
#include "cyberiadasm_editor_items.h"

class CyberiadaSMEditorScene;

// how a port's name is drawn (docs/ARCH.md, Drawing)
struct ArchPortStyle {
    // a board pin on the top or the bottom: read upwards
    bool rotated = false;
    // a device's port alone on its side: the name off its lead, under the title band
    bool lead = false;
    // power and ground: the symbol says it
    bool named = true;
    // a board pin with a port on it: its name bold
    bool used = false;
    // in the coordinates of the drawing
    double bandBottom = -DBL_MAX;
    double blockBottom = DBL_MAX;
    // a device's side port: half its block, so the names of the two sides never meet
    double maxWidth = DBL_MAX;
};

// a link of a block: a click on its icon opens the program or the architecture (EDIT-ARCH-18)
struct ArchLink {
    enum Kind { Program, Architecture };
    Kind kind = Program;
    // as stored: relative to the document
    QString file;
    // in the item coordinates; the area is what a click takes: the icon, the chip of a board
    QRectF icon;
    QRectF area;
    // why the architecture was not read: the icon is dimmed
    QString reason;
};

// a block of a board under its title, or a pin of it: gray until the system uses it (EDIT-ARCH-33)
struct ArchBoardBlock {
    enum Kind { None, Hardware, Timer, NewTimer, Pin, Port };
    Kind    kind = None;
    // the part: serial, blink, the port of a pin; of a free pin its name
    QString id;
    // drawn: the name of a used one, else of the hardware
    QString text;
    bool    used = false;
    // a double click adds it
    bool    adds = false;
    QRectF  rect;
};

// read-only in stage 3: selectable, not movable; the scene's ArchLayout gives the geometry
class ArchItem: public CyberiadaSMEditorAbstractItem {
    Q_OBJECT
public:
    ArchItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent);

    QRectF boundingRect() const override { return bounds; }
    QRectF borderRect() const override { return mapRectToScene(border); }
    // the net the item belongs to, -1 for none
    virtual int net() const { return -1; }

protected:
    CyberiadaSMEditorScene* archScene() const;
    const ArchLayout* layout() const;
    const ArchNets* nets() const;
    bool inHighlightedNet(int itemNet) const;
    // selected as a whole: of a board with a timer selected the timer is (EDIT-ARCH-32)
    bool selectedItself() const;
    // the colour of the lines: the selection, the run mark, the element colour, black
    QColor lineColor() const;
    // at the absolute point of the layout, mapped into the parent item
    void placeAt(const QPointF& scenePoint);

    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

    QRectF bounds;
    // the block or the dot alone: the bounds hold the texts and the widths of the lines too
    QRectF border;
};

class ArchElementItem: public ArchItem {
    Q_OBJECT
public:
    ArchElementItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                    const ArchElementPlace& place);
    int type() const override { return ArchElementType; }
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
    QPainterPath shape() const override;

    // the link icons: the program, the architecture
    QList<ArchLink> links() const;
    // the link under the point; false for none
    bool linkAt(const QPointF& pos, ArchLink* link) const;
    // the file a double click at the point opens, relative to the document; empty for none
    QString fileAt(const QPointF& pos) const;
    // View > Compact pins hides an unwired board pin
    bool portDrawn(const ArchPortPlace& port) const;
    // the port of the pin or the free pin is the selected part
    bool pinSelected(const ArchPortPlace& port) const;
    // the height of the title band of a block
    static double titleBand();
    // the side of a readable symbol with its inset: the design size of the symbols, else
    // the title's height
    static double symbolArea();
    // the square of the symbol in a block, relative to its centre: under the title and the lines,
    // on the line of the lone side ports, beside their names
    static QRectF symbolRect(const ArchElementPlace& place);
    // the texts of the items for ArchLayout
    static ArchMetrics metrics();
    // the board areas (docs/ARCH.md, Drawing), in the item coordinates
    QRectF runRect() const;
    // the hardware, the timers and, where one may be added, the + of one more timer
    QList<ArchBoardBlock> boardBlocks() const;
    // what a click at the point is for: a block, a pin of the board
    ArchBoardBlock blockAt(const QPointF& pos) const;
    static void paintLinkIcon(QPainter* painter, const ArchLink& link);

protected:
    void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    const ArchElementPlace* place() const;
    QRectF block() const;
    // the title band; of a board, its title line
    QRectF titleRect() const;
    QRectF boardInner() const;
    // the icons of the title band in their order; a board has its program in the run chip
    static QList<ArchLink> titleLinks(const ArchElementPlace& place);
    // the width they take at the right end of the band
    static double linksWidth(const ArchElementPlace& place);
    static QSizeF runSize(const QString& file);
    static QSizeF blockSize(const ArchBoardBlock& block);
    // the blocks of a row, not placed
    static QList<ArchBoardBlock> hardwareBlocks(const ArchElementPlace& place);
    static QList<ArchBoardBlock> timerBlocks(const ArchElementPlace& place);
    // the top of a row of a board: the hardware, the timers, the program
    enum BoardRow { HardwareRow, TimerRow, RunRow };
    double rowTop(const ArchElementPlace& place, BoardRow row) const;
    // where a block that takes no room fits: at the end of a row, else under the last one
    QRectF freeRect(const QSizeF& size, const QList<ArchBoardBlock>& blocks) const;
    // a device's block between the name columns of its sides of several ports
    static QRectF contentRect(const ArchElementPlace& place);
    // the parameter lines fit under the title band, else they go under the block
    static bool parametersInside(const ArchElementPlace& place, const QStringList& lines);
    static QStringList shownParameters(const ArchElementPlace& place, QList<bool>* defaults);
    // the parameter lines drawn outside the block (relative to its centre), else null
    static QRectF outside(const ArchElementPlace& place);
    // the least size of a board (docs/ARCH.md, Drawing)
    static QSizeF boardMinimum(const ArchElementPlace& place);
    // the band of a board's side its pin names take, 0 for a side of no pins
    static double boardLabelSpace(const ArchElementPlace& place, const QString& side);
    void paintSymbol(QPainter* painter, const QColor& color) const;
    void paintBoard(QPainter* painter, const QColor& color) const;
    void paintBlock(QPainter* painter, const ArchBoardBlock& block, const QColor& color) const;
    QString blockTip(const ArchBoardBlock& block) const;
    void paintTitle(QPainter* painter, const QRectF& band, const QColor& color) const;
    QString elementId;
};

// a stored port; a virtual one is drawn by its element
class ArchPortItem: public ArchItem {
    Q_OBJECT
public:
    ArchPortItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                 const ArchElementPlace& owner, const ArchPortPlace& port, const ArchNets* nets);
    int type() const override { return ArchPortType; }
    int net() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
    QPainterPath shape() const override;

    // the dot, the name inside the element; shared with the virtual ports of ArchElementItem
    static void paintPort(QPainter* painter, const QPointF& at, const QString& side, const QString& name,
                          const QColor& color, bool dimmed, const ArchPortStyle& style);
    static QRectF portRect(const QPointF& at, const QString& side, const QString& name, const ArchPortStyle& style);
    // in the coordinates of the element
    static ArchPortStyle style(const ArchElementPlace& owner, const ArchPortPlace& port);

private:
    const ArchPortPlace* place() const;
    static ArchPortStyle itemStyle(const ArchElementPlace& owner, const ArchPortPlace& port);
    QString elementId;
    QString portName;
};

class ArchJunctionItem: public ArchItem {
    Q_OBJECT
public:
    ArchJunctionItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                     const QPointF& scenePoint);
    int type() const override { return ArchJunctionType; }
    int net() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
};

class ArchWireItem: public ArchItem {
    Q_OBJECT
public:
    ArchWireItem(CyberiadaSMModel* model, Cyberiada::Element* element);
    int type() const override { return ArchWireType; }
    int net() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
    QPainterPath shape() const override;
    // the drawn route in the scene (the item stays at the origin)
    QPainterPath path() const;
    QPointF labelPoint() const;
    // the bounds follow the route: the layout is known once the item is in the scene
    void updateBounds();
    // the wire alone selected in a document that is edited: its ends have handles (EDIT-ARCH-24)
    bool handlesShown() const;
    // the handle at the scene point: the source's or the target's; false when there is none
    bool handleAt(const QPointF& point, bool* source) const;

private:
    const ArchWirePlace* place() const;
    QRectF labelRect() const;
};

// a line of the Devices view through the circuit: no element, not selected and not edited, its
// tooltip names what it passes (EDIT-ARCH-36)
class ArchNetLinkItem: public QGraphicsItem {
public:
    ArchNetLinkItem(const ArchNetLink& link, const ArchNets& nets);

    int type() const override { return CyberiadaSMEditorAbstractItem::ArchNetLinkType; }
    QRectF boundingRect() const override { return bounds; }
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
    const ArchNetLink& place() const { return link; }

private:
    ArchNetLink link;
    // of its two ends
    QList<int> nets;
    QRectF bounds;
};

class ArchLevelItem: public ArchItem {
    Q_OBJECT
public:
    ArchLevelItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                  const ArchElementPlace& place);
    int type() const override { return ArchLevelType; }
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
    QPainterPath shape() const override;
    QString title() const;
    // the title drawn at the top left of a level, with its padding
    static QSizeF titleSize(const ArchElementPlace& place);

protected:
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    static QString titleOf(const Cyberiada::Element* element);
};

#endif
