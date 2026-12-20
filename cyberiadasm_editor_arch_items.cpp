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

#include <QFontMetricsF>
#include <QFile>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <QStyleOptionGraphicsItem>
#include <QSvgRenderer>
#include <QtMath>

#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_comment_item.h"
#include "cyberiadasm_editor_scene.h"
#include "element_library.h"
#include "fontmanager.h"
#include "settings_manager.h"
#include "svg_markers.h"

static const double PORT_RADIUS = 3;
static const double PORT_LABEL_GAP = 2;
static const double PORT_FONT_SCALE = 0.8;
static const double JUNCTION_RADIUS = 3.5;
static const double WIRE_WIDTH = 1.5;
static const double WIRE_HIT_WIDTH = 6;
// thinner than a wire: it stands for the ones of the circuit
static const double NET_LINK_WIDTH = 0.8;
// the half side of the handle at the end of a selected wire, as of a transition's points
static const double HANDLE_HALF = 4;
static const QColor HANDLE_COLOR(Qt::green);
// an element with a finding of the check (EDIT-ARCH-15)
static const QColor CHECK_COLOR(Qt::red);
static const double CHECK_WIDTH = 2;
static const double ARROW_SIZE = 8;
static const double ARROW_HALF_ANGLE = M_PI / 6;
// the ? of an unknown type in the symbol square
static const double UNKNOWN_MARK_SCALE = 0.8;
static const double TITLE_PADDING = 3;
static const double SYMBOL_INSET = 6;
// a small symbol keeps this part of its side as the inset
static const double SYMBOL_INSET_PARTS = 8;
static const double BOARD_GAP = 6;
static const double BOARD_PADDING = 4;
static const double LABEL_GAP = 2;
// the clock of a timer: the hands in parts of its radius, the stroke
static const double CLOCK_MINUTE = 0.7;
static const double CLOCK_HOUR = 0.5;
static const double CLOCK_WIDTH = 1.2;
// before the text of what a double click adds
static const char* const ADD_MARK = "+ ";
// the design size of the symbols (ELEMENTS.md): a block keeps it under its parameter lines
static const double SYMBOL_READABLE = 24;
// of the side of a symbol: the blank above and below its drawing
static const double SYMBOL_BLANK_PARTS = 8;
// the net members a tooltip lists before an ellipsis
static const int TIP_MEMBERS = 8;
static const QColor DIMMED_COLOR(170, 170, 170);
static const QColor DEFAULT_VALUE_COLOR(140, 140, 140);
static const QColor LEVEL_FILL(244, 246, 250);
static const QColor LEVEL_BORDER(200, 205, 215);
static const QColor INTERNAL_FILL(248, 248, 248);
static const char* const UNKNOWN_MARK = "?";
static const char* const TITLE_SEPARATOR = " · ";
static const char* const RUN_MARK = "run ";
// between a link icon and what is beside it
static const double LINK_GAP = 4;
// the icon of an architecture that was not read
static const double LINK_DIMMED = 0.35;
static const char* const PROGRAM_ICON = ":/Icons/images/sm-root.svg";
static const char* const ARCHITECTURE_ICON = ":/Icons/images/arch-root.svg";

static bool showText()
{
    return SettingsManager::instance().getShowText();
}

static QFont titleFont()
{
    return FontManager::instance().font(fontRoleStateTitle);
}

static QFont textFont()
{
    return FontManager::instance().font(fontRoleStateAction);
}

static QFont portFont()
{
    QFont f = textFont();
    if (f.pixelSize() > 0) f.setPixelSize(qMax(FONT_SIZE_MIN, int(f.pixelSize() * PORT_FONT_SCALE)));
    else f.setPointSizeF(f.pointSizeF() * PORT_FONT_SCALE);
    return f;
}

static QFont bold(QFont font)
{
    font.setBold(true);
    return font;
}

static bool isBoard(const ArchElementPlace& place)
{
    return place.board();
}

// a chip of a board: the hardware, a timer
static double chipHeight()
{
    return QFontMetricsF(textFont()).height() + 2 * BOARD_PADDING;
}

static const Cyberiada::ArchElement* archElement(const ArchElementPlace& place)
{
    return static_cast<const Cyberiada::ArchElement*>(place.element);
}

// a link icon is as high as the title beside it
static double linkSide()
{
    return QFontMetricsF(titleFont()).height();
}

static bool symbolOnly(const ArchElementPlace& place)
{
    return place.symbolOnly();
}

static bool vertical(const QString& side)
{
    return side == "top" || side == "bottom";
}

static QString netText(const ArchNets* nets, int net)
{
    if (!nets || net < 0) return QString();
    QStringList members = nets->members(net);
    if (members.size() > TIP_MEMBERS) {
        members = members.mid(0, TIP_MEMBERS);
        members.append(QString::fromUtf8("…"));
    }
    return members.join(", ");
}

// a board pin: its number and capabilities; any port: its kind and net
static QString portTip(const ArchElementPlace& element, const ArchPortPlace& port, const ArchNets* nets)
{
    QString id = QString::fromStdString(element.element->get_id());
    QStringList lines;
    lines << id + "." + port.label() +
             (port.definition.title.isEmpty() ? QString() : QString::fromUtf8(TITLE_SEPARATOR) + port.definition.title);
    if (port.known) {
        QString kind = port.definition.kind;
        if (port.definition.number >= 0) kind += QString(" %1").arg(port.definition.number);
        if (!port.definition.voltage.isEmpty()) kind += " " + port.definition.voltage;
        if (!port.definition.capabilities.isEmpty()) kind += ": " + port.definition.capabilities.join(", ");
        lines << kind;
    }
    QString net = netText(nets, nets ? nets->portNet(id, port.name) : -1);
    if (!net.isEmpty()) lines << ArchItem::tr("net: %1").arg(net);
    return lines.join("\n");
}

/* -----------------------------------------------------------------------------
 * The base
 * ----------------------------------------------------------------------------- */

ArchItem::ArchItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent):
    CyberiadaSMEditorAbstractItem(model, element, parent)
{
    setFlag(ItemIsSelectable, true);
    setAcceptHoverEvents(true);
}

CyberiadaSMEditorScene* ArchItem::archScene() const
{
    return dynamic_cast<CyberiadaSMEditorScene*>(scene());
}

const ArchLayout* ArchItem::layout() const
{
    CyberiadaSMEditorScene* s = archScene();
    return s ? s->archLayout() : nullptr;
}

const ArchNets* ArchItem::nets() const
{
    CyberiadaSMEditorScene* s = archScene();
    return s ? s->archNets() : nullptr;
}

bool ArchItem::inHighlightedNet(int itemNet) const
{
    CyberiadaSMEditorScene* s = archScene();
    return s && itemNet >= 0 && s->archHighlightNet() == itemNet;
}

bool ArchItem::selectedItself() const
{
    if (!isSelected()) return false;
    CyberiadaSMEditorScene* s = archScene();
    return !s || s->archPartOf(QString::fromStdString(element->get_id())).isEmpty();
}

QColor ArchItem::lineColor() const
{
    if (selectedItself()) return SettingsManager::instance().getSelectionColor();
    if (runMarkColor().isValid()) return runMarkColor();
    if (Cyberiada::element_has_color(element)) {
        QColor color(QString::fromStdString(Cyberiada::element_get_color(element)));
        if (color.isValid()) return color;
    }
    return QColor(Qt::black);
}

void ArchItem::placeAt(const QPointF& scenePoint)
{
    setPos(parentItem() ? parentItem()->mapFromScene(scenePoint) : scenePoint);
}

void ArchItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    CyberiadaSMEditorScene* s = archScene();
    if (s && s->getCurrentTool() != ToolType::Select) {
        event->ignore();
        return;
    }
    // the selection only: no move, no resize in stage 3
    QGraphicsItem::mousePressEvent(event);
}

void ArchItem::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsItem::mouseMoveEvent(event);
}

void ArchItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsItem::mouseReleaseEvent(event);
}

void ArchItem::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    QGraphicsItem::hoverEnterEvent(event);
}

void ArchItem::hoverMoveEvent(QGraphicsSceneHoverEvent* event)
{
    applyZoneCursor(this, isSelected() ? dragZone(event->pos()) : 0);
    QGraphicsItem::hoverMoveEvent(event);
}

void ArchItem::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    QGraphicsItem::hoverLeaveEvent(event);
}

/* -----------------------------------------------------------------------------
 * Element
 * ----------------------------------------------------------------------------- */

ArchElementItem::ArchElementItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                                 const ArchElementPlace& place):
    ArchItem(model, element, parent), elementId(QString::fromStdString(element->get_id()))
{
    placeAt(place.scene);
    double m = PORT_RADIUS + WIRE_WIDTH;
    QRectF r(-place.size.width() / 2, -place.size.height() / 2, place.size.width(), place.size.height());
    border = r;
    bounds = r.adjusted(-m, -m, m, m);
    for (const ArchPortPlace& port : place.ports) {
        bounds |= ArchPortItem::portRect(port.pos, port.side, port.label(), ArchPortItem::style(place, port));
    }
    QRectF text = outside(place);
    if (!text.isNull()) bounds |= text;
    QString tip = place.title.isEmpty() ? elementId : elementId + QString::fromUtf8(TITLE_SEPARATOR) + place.title;
    const Cyberiada::ArchElement* arch = static_cast<const Cyberiada::ArchElement*>(element);
    tip += "\n" + QString::fromStdString(arch->get_element_type());
    if (place.known && !place.definition.file.isEmpty()) tip += " (" + place.definition.file + ")";
    setToolTip(tip);
}

const ArchElementPlace* ArchElementItem::place() const
{
    const ArchLayout* l = layout();
    return l ? l->element(elementId) : nullptr;
}

QRectF ArchElementItem::block() const
{
    const ArchElementPlace* p = place();
    if (!p) return QRectF();
    return QRectF(-p->size.width() / 2, -p->size.height() / 2, p->size.width(), p->size.height());
}

double ArchElementItem::titleBand()
{
    return QFontMetricsF(titleFont()).height() + 2 * TITLE_PADDING;
}

double ArchElementItem::symbolArea()
{
    return qMax(SYMBOL_READABLE, QFontMetricsF(titleFont()).height()) + 2 * SYMBOL_INSET;
}

ArchMetrics ArchElementItem::metrics()
{
    ArchMetrics m;
    m.titleBand = titleBand();
    m.portRow = QFontMetricsF(portFont()).height() + PORT_LABEL_GAP;
    m.symbolArea = symbolArea();
    m.titleWidth = [](const QString& text) {
        return QFontMetricsF(titleFont()).horizontalAdvance(text) + 2 * TITLE_PADDING;
    };
    m.linksWidth = linksWidth;
    m.portWidth = [](const QString& name) {
        return QFontMetricsF(portFont()).horizontalAdvance(name) + PORT_RADIUS + 2 * PORT_LABEL_GAP;
    };
    m.nameRoom = 2 * (QFontMetricsF(portFont()).height() + PORT_RADIUS + PORT_LABEL_GAP);
    m.outside = outside;
    m.board = boardMinimum;
    m.levelTitle = ArchLevelItem::titleSize;
    m.commentHeight = CyberiadaSMEditorCommentItem::textHeight;
    return m;
}

QRectF ArchElementItem::titleRect() const
{
    const ArchElementPlace* p = place();
    if (p && isBoard(*p)) {
        QRectF inner = boardInner();
        return QRectF(inner.left(), inner.top(), inner.width(), QFontMetricsF(titleFont()).height());
    }
    QRectF r = block();
    return QRectF(r.left(), r.top(), r.width(), qMin(r.height(), titleBand()));
}

QList<ArchLink> ArchElementItem::titleLinks(const ArchElementPlace& place)
{
    QList<ArchLink> result;
    if (place.element->get_type() != Cyberiada::elementArchElement || place.symbolOnly()) return result;
    const Cyberiada::ArchElement* arch = archElement(place);
    ArchLink link;
    if (!isBoard(place) && !arch->get_run().empty()) {
        link.kind = ArchLink::Program;
        link.file = QString::fromStdString(arch->get_run());
        result.append(link);
    }
    if (arch->has_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE)) {
        link.kind = ArchLink::Architecture;
        link.file = QString::fromStdString(arch->get_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE));
        link.reason = place.reference.reason();
        result.append(link);
    }
    return result;
}

double ArchElementItem::linksWidth(const ArchElementPlace& place)
{
    return titleLinks(place).size() * (linkSide() + LINK_GAP);
}

QList<ArchLink> ArchElementItem::links() const
{
    QList<ArchLink> result;
    const ArchElementPlace* p = place();
    if (!p) return result;
    const double side = linkSide();
    result = titleLinks(*p);
    QRectF band = titleRect();
    double x = band.right() - (isBoard(*p) ? 0 : TITLE_PADDING);
    for (int i = result.size() - 1; i >= 0; i--) {
        x -= side;
        result[i].icon = result[i].area = QRectF(x, band.center().y() - side / 2, side, side);
        x -= LINK_GAP;
    }
    QRectF run = runRect();
    if (!run.isNull()) {
        ArchLink link;
        link.kind = ArchLink::Program;
        link.file = QString::fromStdString(archElement(*p)->get_run());
        link.icon = QRectF(run.left() + BOARD_PADDING, run.center().y() - side / 2, side, side);
        link.area = run;
        result.prepend(link);
    }
    return result;
}

bool ArchElementItem::linkAt(const QPointF& pos, ArchLink* link) const
{
    for (const ArchLink& l : links()) {
        if (!l.area.contains(pos)) continue;
        *link = l;
        return true;
    }
    return false;
}

void ArchElementItem::paintLinkIcon(QPainter* painter, const ArchLink& link)
{
    // drawn from the SVG at any zoom and in the exports
    auto read = [](const char* name) {
        QFile file(name);
        return file.open(QIODevice::ReadOnly) ? expandSvgMarkers(file.readAll()) : QByteArray();
    };
    static QSvgRenderer program(read(PROGRAM_ICON));
    static QSvgRenderer architecture(read(ARCHITECTURE_ICON));
    double opacity = painter->opacity();
    if (!link.reason.isEmpty()) painter->setOpacity(opacity * LINK_DIMMED);
    (link.kind == ArchLink::Program ? program : architecture).render(painter, link.icon);
    painter->setOpacity(opacity);
}

QRectF ArchElementItem::contentRect(const ArchElementPlace& place)
{
    QRectF r(-place.size.width() / 2, -place.size.height() / 2, place.size.width(), place.size.height());
    double left = 0, right = 0;
    for (const ArchPortPlace& port : place.ports) {
        ArchPortStyle s = ArchPortItem::style(place, port);
        if (s.lead || vertical(port.side)) continue;
        QRectF label = ArchPortItem::portRect(port.pos, port.side, port.label(), s);
        if (port.side == "left") left = qMax(left, label.right() - r.left());
        else right = qMax(right, r.right() - label.left());
    }
    return r.adjusted(left, 0, -right, 0);
}

bool ArchElementItem::parametersInside(const ArchElementPlace& place, const QStringList& lines)
{
    QFontMetricsF fm(textFont());
    const QRectF content = contentRect(place);
    double room = content.width() - 2 * TITLE_PADDING;
    // left of the lead of a port on the top
    for (const ArchPortPlace& port : place.ports) {
        if (port.side == "top" && ArchPortItem::style(place, port).lead) {
            room = qMin(room, port.pos.x() - LABEL_GAP - content.left() - TITLE_PADDING);
        }
    }
    for (const QString& line : lines) {
        if (fm.horizontalAdvance(line) > room) return false;
    }
    double band = qMin(place.size.height(), titleBand());
    double symbol = place.symbol || !place.known ? symbolArea() : 0;
    return band + lines.size() * fm.height() + symbol <= place.size.height();
}

QStringList ArchElementItem::shownParameters(const ArchElementPlace& place, QList<bool>* defaults)
{
    QStringList lines;
    const ArchElementPlace* p = &place;
    if (!p->known) return lines;
    const Cyberiada::ArchElement* arch = static_cast<const Cyberiada::ArchElement*>(place.element);
    bool valueOnly = symbolOnly(*p);
    for (const ElementParameter& parameter : p->definition.parameters) {
        if (!parameter.show) continue;
        std::string name = parameter.name.toStdString();
        QString value;
        bool isDefault = false;
        if (arch->has_record(name)) {
            value = QString::fromStdString(arch->get_record(name));
        } else if (!parameter.defaultValue.isUndefined() && !parameter.defaultValue.isNull()) {
            value = parameter.defaultValue.toVariant().toString();
            if (!parameter.unit.isEmpty()) value += " " + parameter.unit;
            isDefault = true;
        } else {
            continue;
        }
        lines << (valueOnly ? value : parameter.name + " " + value);
        defaults->append(isDefault);
    }
    // the level of the whole diagram it refers to (EDIT-ARCH-20)
    if (place.system() && !place.reference.levelText().isEmpty()) {
        lines << place.reference.levelText();
        defaults->append(false);
    }
    return lines;
}

QRectF ArchElementItem::outside(const ArchElementPlace& place)
{
    QList<bool> defaults;
    QStringList lines = shownParameters(place, &defaults);
    if (lines.isEmpty() || isBoard(place)) return QRectF();
    QRectF r(-place.size.width() / 2, -place.size.height() / 2, place.size.width(), place.size.height());
    QFontMetricsF fm(textFont());
    if (symbolOnly(place)) {
        // beside the symbol
        return QRectF(r.right() + LABEL_GAP, r.center().y() - fm.height() / 2,
                      fm.horizontalAdvance(lines.join(" ")) + LABEL_GAP, fm.height());
    }
    if (parametersInside(place, lines)) return QRectF();
    double width = 0;
    for (const QString& line : lines) width = qMax(width, fm.horizontalAdvance(line));
    double height = LABEL_GAP + lines.size() * fm.height();
    // the wires leave a bottom of ports: the lines go above, past the wires of the top
    bool above = false;
    for (const ArchPortPlace& port : place.ports) above = above || port.side == "bottom";
    if (!above) return QRectF(r.left(), r.bottom(), width + TITLE_PADDING, height);
    double left = r.left();
    for (const ArchPortPlace& port : place.ports) {
        const double x = port.pos.x();
        if (port.side != "top" || x + PORT_RADIUS < left || x - PORT_RADIUS > left + width + TITLE_PADDING) continue;
        left = x + PORT_RADIUS;
    }
    return QRectF(left, r.top() - height, width + TITLE_PADDING, height);
}

bool ArchElementItem::portDrawn(const ArchPortPlace& port) const
{
    if (port.hidden) return false;
    const ArchElementPlace* p = place();
    if (!p || !isBoard(*p) || !SettingsManager::instance().getCompactPins()) return true;
    const ArchNets* n = nets();
    return !port.uses.isEmpty() || (n && n->wired(elementId, port.name));
}

QRectF ArchElementItem::boardInner() const
{
    const ArchElementPlace* p = place();
    QRectF r = block();
    if (!p) return r;
    return r.adjusted(boardLabelSpace(*p, "left") + BOARD_PADDING, boardLabelSpace(*p, "top") + BOARD_PADDING,
                      -boardLabelSpace(*p, "right") - BOARD_PADDING, -boardLabelSpace(*p, "bottom") - BOARD_PADDING);
}

double ArchElementItem::boardLabelSpace(const ArchElementPlace& place, const QString& side)
{
    // the pins of the headers and the ports of a side of their own
    QStringList names;
    for (const ElementHeader& header : place.definition.headers) {
        if (header.side == side) names << header.pins;
    }
    for (const ElementPort& port : place.definition.ports) {
        if (port.side == side) names << port.name;
    }
    for (const ArchPortPlace& port : place.ports) {
        if (port.side == side && !names.contains(port.name)) names << port.name;
    }
    if (names.isEmpty()) return 0;
    double width = 0;
    for (const QString& name : names) {
        const QString label = place.pinLabel(name);
        const bool used = label != place.definition.portLabel(name);
        width = qMax(width, QFontMetricsF(used ? bold(portFont()) : portFont()).horizontalAdvance(label));
    }
    return PORT_RADIUS + 2 * PORT_LABEL_GAP + width;
}

QSizeF ArchElementItem::boardMinimum(const ArchElementPlace& place)
{
    QFontMetricsF title(titleFont()), text(textFont());
    double width = title.horizontalAdvance(place.caption()) +
                   linksWidth(place);
    double height = title.height();
    for (const QList<ArchBoardBlock>& row : { hardwareBlocks(place), timerBlocks(place) }) {
        if (row.isEmpty()) continue;
        double blocks = -BOARD_GAP;
        for (const ArchBoardBlock& block : row) blocks += BOARD_GAP + blockSize(block).width();
        width = qMax(width, blocks);
        height += BOARD_GAP + chipHeight();
    }
    std::string run = archElement(place)->get_run();
    if (!run.empty()) {
        QSizeF size = runSize(QString::fromStdString(run));
        width = qMax(width, size.width());
        height += BOARD_GAP + size.height();
    }
    return QSizeF(width + 2 * BOARD_PADDING + boardLabelSpace(place, "left") + boardLabelSpace(place, "right"),
                  height + 2 * BOARD_PADDING + boardLabelSpace(place, "top") + boardLabelSpace(place, "bottom"));
}

// the title line, then the rows that have something
double ArchElementItem::rowTop(const ArchElementPlace& place, BoardRow row) const
{
    double y = boardInner().top() + QFontMetricsF(titleFont()).height() + BOARD_GAP;
    if (row > HardwareRow && !place.hardware.isEmpty()) y += chipHeight() + BOARD_GAP;
    if (row > TimerRow && !place.timers().isEmpty()) y += chipHeight() + BOARD_GAP;
    return y;
}

QList<ArchBoardBlock> ArchElementItem::hardwareBlocks(const ArchElementPlace& place)
{
    QList<ArchBoardBlock> row;
    for (const BoardHardware& hardware : place.hardware) {
        ArchBoardBlock block;
        block.kind = ArchBoardBlock::Hardware;
        block.id = hardware.id;
        block.used = hardware.used;
        block.adds = !hardware.id.isEmpty() && !hardware.used;
        block.text = hardware.used ? hardware.id : hardware.title;
        row << block;
    }
    return row;
}

QList<ArchBoardBlock> ArchElementItem::timerBlocks(const ArchElementPlace& place)
{
    QList<ArchBoardBlock> row;
    for (const BoardPart& part : place.timers()) {
        ArchBoardBlock block;
        block.kind = ArchBoardBlock::Timer;
        block.id = block.text = part.id;
        block.used = true;
        row << block;
    }
    return row;
}

// the clock of a timer or the + of one to add, the text; the room of the + stays without it
QSizeF ArchElementItem::blockSize(const ArchBoardBlock& block)
{
    const QFontMetricsF text(block.used ? bold(textFont()) : textFont());
    const double mark = block.kind == ArchBoardBlock::Timer ? text.height() + LINK_GAP
        : block.adds ? text.horizontalAdvance(ADD_MARK) : 0;
    return QSizeF(mark + text.horizontalAdvance(block.text) + 2 * BOARD_PADDING, chipHeight());
}

QRectF ArchElementItem::freeRect(const QSizeF& size, const QList<ArchBoardBlock>& blocks) const
{
    const ArchElementPlace* p = place();
    const QRectF inner = boardInner();
    QList<QRectF> rows;
    for (const ArchBoardBlock& block : blocks) {
        // the timers before the hardware: one more is beside them
        if (!rows.isEmpty() && rows.first().top() == block.rect.top()) rows.first() |= block.rect;
        else rows.prepend(block.rect);
    }
    const QRectF run = runRect();
    if (!run.isNull()) rows << run;
    for (const QRectF& row : rows) {
        const QRectF place(QPointF(row.right() + BOARD_GAP, row.center().y() - size.height() / 2), size);
        if (place.right() <= inner.right()) return place;
    }
    const double below = run.isNull() ? rowTop(*p, RunRow) : run.bottom() + BOARD_GAP;
    if (rows.isEmpty() || below + size.height() <= inner.bottom()) return QRectF(QPointF(inner.left(), below), size);
    return QRectF(QPointF(inner.right() - size.width(), rows.first().top()), size);
}

QList<ArchBoardBlock> ArchElementItem::boardBlocks() const
{
    const ArchElementPlace* p = place();
    if (!p || !isBoard(*p)) return QList<ArchBoardBlock>();
    const double left = boardInner().left();
    auto placed = [left](QList<ArchBoardBlock> row, double top) {
        QPointF at(left, top);
        for (ArchBoardBlock& block : row) {
            block.rect = QRectF(at, blockSize(block));
            at.rx() += block.rect.width() + BOARD_GAP;
        }
        return row;
    };
    QList<ArchBoardBlock> blocks = placed(hardwareBlocks(*p), rowTop(*p, HardwareRow)) +
        placed(timerBlocks(*p), rowTop(*p, TimerRow));
    const CyberiadaSMEditorScene* s = archScene();
    const QStringList types = s && s->archAddsParts() ? s->archPartTypes() : QStringList();
    if (!types.isEmpty()) {
        ArchBoardBlock block;
        block.kind = ArchBoardBlock::NewTimer;
        block.adds = true;
        block.text = types.size() == 1 ? types.first() : tr("part");
        block.rect = freeRect(blockSize(block), blocks);
        blocks << block;
    }
    return blocks;
}

ArchBoardBlock ArchElementItem::blockAt(const QPointF& pos) const
{
    const ArchElementPlace* p = place();
    if (!p || !isBoard(*p)) return ArchBoardBlock();
    // the + may lie over the end of a full row
    const QList<ArchBoardBlock> blocks = boardBlocks();
    for (int i = blocks.size() - 1; i >= 0; i--) {
        if (blocks[i].rect.contains(pos)) return blocks[i];
    }
    for (const ArchPortPlace& port : p->ports) {
        if (port.definition.number < 0 || !portDrawn(port)) continue;
        const QRectF rect = ArchPortItem::portRect(port.pos, port.side, port.label(), ArchPortItem::style(*p, port));
        if (!rect.contains(pos) && QLineF(port.pos, pos).length() > PORT_RADIUS * 2) continue;
        ArchBoardBlock pin;
        pin.used = !port.uses.isEmpty();
        pin.kind = pin.used ? ArchBoardBlock::Port : ArchBoardBlock::Pin;
        pin.id = pin.used ? port.uses.first() : port.name;
        pin.text = port.name;
        const CyberiadaSMEditorScene* s = archScene();
        pin.adds = !pin.used && s && s->archAddsPorts();
        pin.rect = rect;
        return pin;
    }
    return ArchBoardBlock();
}

// the program icon and the name of its file
QSizeF ArchElementItem::runSize(const QString& file)
{
    QFontMetricsF text(textFont());
    return QSizeF(linkSide() + LINK_GAP + text.horizontalAdvance(RUN_MARK + file) + 2 * BOARD_PADDING,
                  qMax(linkSide(), text.height()) + 2 * BOARD_PADDING);
}

QRectF ArchElementItem::runRect() const
{
    const ArchElementPlace* p = place();
    const Cyberiada::ArchElement* arch = static_cast<const Cyberiada::ArchElement*>(element);
    if (!p || !isBoard(*p) || arch->get_run().empty()) return QRectF();
    return QRectF(QPointF(boardInner().left(), rowTop(*p, RunRow)), runSize(QString::fromStdString(arch->get_run())));
}

QString ArchElementItem::fileAt(const QPointF& pos) const
{
    const Cyberiada::ArchElement* arch = static_cast<const Cyberiada::ArchElement*>(element);
    ArchLink link;
    if (linkAt(pos, &link)) return link.file;
    // the title band and a part of the board have gestures of their own
    if (titleRect().contains(pos) || blockAt(pos).kind != ArchBoardBlock::None) return QString();
    if (arch->has_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE)) {
        return QString::fromStdString(arch->get_record(CYBERIADA_ARCH_RECORD_ARCHITECTURE));
    }
    const ArchElementPlace* p = place();
    // a run outside a board: the element as a whole
    if (p && !isBoard(*p) && !arch->get_run().empty()) return QString::fromStdString(arch->get_run());
    return QString();
}

QPainterPath ArchElementItem::shape() const
{
    QPainterPath path;
    path.addRect(block().adjusted(-PORT_RADIUS, -PORT_RADIUS, PORT_RADIUS, PORT_RADIUS));
    return path;
}

QRectF ArchElementItem::symbolRect(const ArchElementPlace& place)
{
    QRectF area(-place.size.width() / 2, -place.size.height() / 2, place.size.width(), place.size.height());
    if (!symbolOnly(place)) {
        QList<bool> defaults;
        const QStringList lines = shownParameters(place, &defaults);
        double top = area.top() + qMin(area.height(), titleBand());
        if (parametersInside(place, lines)) top += lines.size() * QFontMetricsF(textFont()).height();
        const QRectF content = contentRect(place);
        area = QRectF(content.left(), top, content.width(), area.bottom() - top);
    }
    const double least = qMin(area.width(), area.height());
    double side = least;
    QPointF center = area.center();
    // power and ground fill their rect
    if (!symbolOnly(place)) {
        double names = 0, line = DBL_MAX;
        for (const ArchPortPlace& port : place.ports) {
            const ArchPortStyle s = ArchPortItem::style(place, port);
            if (!s.lead || vertical(port.side)) continue;
            const QRectF label = ArchPortItem::portRect(port.pos, port.side, port.label(), s);
            if (label.width() > 2 * PORT_RADIUS) names = qMax(names, label.width() - PORT_RADIUS + PORT_LABEL_GAP);
            if (qAbs(port.pos.y() - center.y()) < qAbs(line - center.y())) line = port.pos.y();
        }
        // the symbols leave the top and the bottom of their squares blank: a line this near to the
        // end of the area has room for a readable one, else the symbol is in the middle
        const double room = qMin(line - area.top(), area.bottom() - line);
        if (room >= SYMBOL_READABLE / 2 - SYMBOL_READABLE / SYMBOL_BLANK_PARTS - LABEL_GAP) {
            side = 2 * room;
            center.setY(line);
        }
        side = qMin(side, area.width() - 2 * names);
        side -= 2 * qMin(SYMBOL_INSET, side / SYMBOL_INSET_PARTS);
        side = qMin(qMax(side, SYMBOL_READABLE), least);
    }
    return QRectF(center.x() - side / 2, center.y() - side / 2, side, side);
}

void ArchElementItem::paintSymbol(QPainter* painter, const QColor& color) const
{
    const ArchElementPlace* p = place();
    if (!p) return;
    const QRectF square = symbolRect(*p);
    const double side = square.width();
    if (side <= 0) return;
    if (!p->known) {
        QFont f = titleFont();
        f.setPixelSize(qMax(FONT_SIZE_MIN, int(side * UNKNOWN_MARK_SCALE)));
        painter->setFont(f);
        painter->setPen(color);
        painter->drawText(square, Qt::AlignCenter, UNKNOWN_MARK);
        return;
    }
    if (p->symbol && p->symbol->isValid()) {
        if (p->mirrored) {
            // left to right about the square's centre
            painter->save();
            painter->translate(square.center());
            painter->scale(-1, 1);
            painter->translate(-square.center());
            p->symbol->render(painter, square);
            painter->restore();
        } else {
            p->symbol->render(painter, square);
        }
    }
    if (symbolOnly(*p) || isBoard(*p)) return;
    // one port on a side: a lead from the symbol's side middle to the port
    QHash<QString, int> count;
    for (const ArchPortPlace& port : p->ports) count[port.side]++;
    painter->setPen(QPen(color, 1));
    for (const ArchPortPlace& port : p->ports) {
        if (count.value(port.side) != 1 || port.hidden) continue;
        QPointF to = port.pos, from;
        if (port.side == "left") from = QPointF(square.left(), square.center().y());
        else if (port.side == "right") from = QPointF(square.right(), square.center().y());
        else if (port.side == "top") from = QPointF(square.center().x(), square.top());
        else from = QPointF(square.center().x(), square.bottom());
        QPolygonF lead;
        lead << from;
        if (vertical(port.side) && from.x() != to.x()) {
            double mid = (from.y() + to.y()) / 2;
            lead << QPointF(from.x(), mid) << QPointF(to.x(), mid);
        } else if (!vertical(port.side) && from.y() != to.y()) {
            double mid = (from.x() + to.x()) / 2;
            lead << QPointF(mid, from.y()) << QPointF(mid, to.y());
        }
        lead << to;
        painter->drawPolyline(lead);
    }
}

// the title line of a block that is no board; the lead of a port on the top breaks off at it
void ArchElementItem::paintTitle(QPainter* painter, const QRectF& band, const QColor& color) const
{
    const ArchElementPlace* p = place();
    if (!p || !showText()) return;
    QFontMetricsF fm(titleFont());
    const double room = band.width() - 2 * TITLE_PADDING - linksWidth(*p);
    // the id stays whole, the title goes first
    QString title = p->caption();
    if (fm.horizontalAdvance(title) > room) title = fm.elidedText(elementId, Qt::ElideRight, room);
    const QRectF line(band.left() + TITLE_PADDING, band.top() + TITLE_PADDING, room, band.height() - 2 * TITLE_PADDING);
    for (const ArchPortPlace& port : p->ports) {
        if (port.side != "top" || !ArchPortItem::style(*p, port).lead) continue;
        if (port.pos.x() > line.left() + fm.horizontalAdvance(title)) continue;
        painter->fillRect(QRectF(line.topLeft(), QSizeF(fm.horizontalAdvance(title), line.height())), Qt::white);
    }
    painter->setFont(titleFont());
    painter->setPen(QPen(color, 1));
    painter->drawText(line, Qt::AlignLeft | Qt::AlignVCenter, title);
}

void ArchElementItem::paintBoard(QPainter* painter, const QColor& color) const
{
    const ArchElementPlace* p = place();
    QRectF inner = boardInner();
    QFontMetricsF title(titleFont());
    if (showText()) {
        double room = inner.width() - linksWidth(*p);
        painter->setFont(titleFont());
        painter->setPen(color);
        QString text = p->caption();
        // the id stays whole, the title goes first
        if (title.horizontalAdvance(text) > room) text = title.elidedText(elementId, Qt::ElideRight, room);
        painter->drawText(QRectF(inner.left(), inner.top(), room, title.height()),
                          Qt::AlignLeft | Qt::AlignVCenter, text);
    }
    for (const ArchBoardBlock& block : boardBlocks()) paintBlock(painter, block, color);
    painter->setFont(textFont());
    QRectF run = runRect();
    if (!run.isNull()) {
        painter->setPen(QPen(color, 1));
        painter->setBrush(Qt::white);
        painter->drawRoundedRect(run, BOARD_PADDING, BOARD_PADDING);
        if (showText()) {
            painter->drawText(run.adjusted(BOARD_PADDING + linkSide() + LINK_GAP, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
                              RUN_MARK + QString::fromStdString(archElement(*p)->get_run()));
        }
    }
}

// gray until the system uses it, bold then; hardware no program sees is plain (EDIT-ARCH-33)
void ArchElementItem::paintBlock(QPainter* painter, const ArchBoardBlock& block, const QColor& color) const
{
    const CyberiadaSMEditorScene* s = archScene();
    const SettingsManager& settings = SettingsManager::instance();
    const bool selected = s && !block.id.isEmpty() && s->archPartOf(elementId) == block.id;
    const QColor line = selected ? settings.getSelectionColor() : block.adds ? DIMMED_COLOR : color;
    painter->setPen(QPen(line, selected ? settings.getSelectionBorderWidth() : 1));
    painter->setBrush(INTERNAL_FILL);
    QRectF text = block.rect;
    const QFont font = block.used ? bold(textFont()) : textFont();
    if (block.kind == ArchBoardBlock::Hardware) {
        painter->drawRect(block.rect);
    } else {
        painter->drawRoundedRect(block.rect, BOARD_PADDING, BOARD_PADDING);
    }
    const ArchElementPlace* p = place();
    const BoardPart* part = block.kind == ArchBoardBlock::Timer ? BoardPart::find(p->parts, block.id) : nullptr;
    if (part && part->kind == BoardPart::Timer) {
        const double side = QFontMetricsF(font).height();
        const QPointF centre(text.left() + BOARD_PADDING + side / 2, text.center().y());
        const double radius = (side - CLOCK_WIDTH) / 2;
        painter->setPen(QPen(line, CLOCK_WIDTH, Qt::SolidLine, Qt::RoundCap));
        painter->setBrush(Qt::white);
        painter->drawEllipse(centre, radius, radius);
        painter->drawLine(centre, centre - QPointF(0, radius * CLOCK_MINUTE));
        painter->drawLine(centre, centre + QPointF(radius * CLOCK_HOUR, 0));
        text.setLeft(text.left() + BOARD_PADDING + side + LINK_GAP);
        text.setRight(text.right() - BOARD_PADDING);
    }
    if (!showText()) return;
    painter->setFont(font);
    painter->setPen(line);
    // the + is of the editing, not of the drawing
    const bool mark = block.adds && s && s->archAddsParts();
    painter->drawText(text, Qt::AlignCenter, mark ? ADD_MARK + block.text : block.text);
}

void ArchElementItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    const ArchElementPlace* p = place();
    if (!p) return;
    QColor color = lineColor();
    QRectF r = block();
    SettingsManager& settings = SettingsManager::instance();
    QList<bool> defaults;
    QStringList parameters = shownParameters(*p, &defaults);
    if (symbolOnly(*p)) {
        paintSymbol(painter, color);
        if (showText() && !parameters.isEmpty()) {
            QFontMetricsF fm(textFont());
            painter->setFont(textFont());
            painter->setPen(defaults.value(0) ? DEFAULT_VALUE_COLOR : QColor(Qt::black));
            painter->drawText(QPointF(r.right() + LABEL_GAP, r.center().y() + fm.ascent() / 2 - fm.descent() / 2),
                              parameters.join(" "));
        }
        if (isSelected()) {
            painter->setPen(QPen(color, settings.getSelectionBorderWidth(), Qt::DashLine));
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(r);
        }
    } else {
        QPen border(color, selectedItself() ? settings.getSelectionBorderWidth() : 1,
                    p->known ? Qt::SolidLine : Qt::DashLine);
        painter->setPen(border);
        painter->setBrush(Qt::white);
        painter->drawRect(r);
        if (isBoard(*p)) {
            paintBoard(painter, color);
        } else {
            QRectF band = titleRect();
            painter->setPen(QPen(color, 1));
            painter->drawLine(band.bottomLeft(), band.bottomRight());
            QFontMetricsF fm(textFont());
            bool inside = parametersInside(*p, parameters);
            QRectF text = outside(*p);
            double y = inside ? band.bottom() : text.top() < r.top() ? text.top() : text.top() + LABEL_GAP;
            for (int i = 0; i < parameters.size(); i++) {
                QRectF content = inside ? contentRect(*p) : text;
                QRectF line(content.left() + TITLE_PADDING, y,
                            inside ? content.width() - 2 * TITLE_PADDING : bounds.width(), fm.height());
                if (showText()) {
                    painter->setFont(textFont());
                    painter->setPen(defaults.value(i) ? DEFAULT_VALUE_COLOR : QColor(Qt::black));
                    painter->drawText(line, Qt::AlignLeft | Qt::AlignVCenter,
                                      inside ? fm.elidedText(parameters[i], Qt::ElideRight, line.width()) : parameters[i]);
                }
                y += fm.height();
            }
            paintSymbol(painter, color);
            paintTitle(painter, band, color);
        }
        for (const ArchLink& link : links()) paintLinkIcon(painter, link);
    }
    // the virtual ports; the stored ones are items of their own
    const ArchNets* n = nets();
    for (const ArchPortPlace& port : p->ports) {
        if (port.port || !portDrawn(port)) continue;
        bool board = isBoard(*p);
        bool dimmed = board && port.uses.isEmpty() && !(n && n->wired(elementId, port.name));
        int net = n ? n->portNet(elementId, port.name) : -1;
        const bool marked = inHighlightedNet(net) || (board && pinSelected(port));
        QColor c = marked ? settings.getSelectionColor() : QColor(Qt::black);
        ArchPortItem::paintPort(painter, port.pos, port.side, port.label(), c, dimmed && !marked,
                                ArchPortItem::style(*p, port));
    }
    const CyberiadaSMEditorScene* s = archScene();
    if (s && s->checkMarked(elementId)) {
        // within the block: the selection keeps its border
        const double inset = CHECK_WIDTH / 2 + (selectedItself() ? settings.getSelectionBorderWidth() : 0);
        painter->setPen(QPen(CHECK_COLOR, CHECK_WIDTH));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(r.adjusted(inset, inset, -inset, -inset));
    }
}

bool ArchElementItem::pinSelected(const ArchPortPlace& port) const
{
    const CyberiadaSMEditorScene* s = archScene();
    const QString part = s ? s->archPartOf(elementId) : QString();
    return !part.isEmpty() && (port.uses.contains(part) || (port.uses.isEmpty() && port.name == part));
}

// the name, the title and the type of a block; a pin has the tip of a port
QString ArchElementItem::blockTip(const ArchBoardBlock& block) const
{
    const ArchElementPlace* p = place();
    if (block.kind == ArchBoardBlock::NewTimer) return tr("New timer");
    if (!p || (block.kind != ArchBoardBlock::Hardware && block.kind != ArchBoardBlock::Timer)) return QString();
    const BoardPart* part = BoardPart::find(p->parts, block.id);
    const BoardHardware* hardware = BoardHardware::find(p->hardware, block.id);
    const QString title = part && !part->title.isEmpty() ? part->title : hardware ? hardware->title : QString();
    if (block.id.isEmpty()) return QString();
    return (title.isEmpty() ? block.id : block.id + QString::fromUtf8(TITLE_SEPARATOR) + title) +
        "\n" + (part ? part->type : hardware ? hardware->type : QString());
}

void ArchElementItem::hoverMoveEvent(QGraphicsSceneHoverEvent* event)
{
    const ArchElementPlace* p = place();
    QString tip;
    if (p) {
        for (const ArchPortPlace& port : p->ports) {
            if (port.port || !portDrawn(port)) continue;
            if (QLineF(port.pos, event->pos()).length() <= PORT_RADIUS * 2) {
                tip = portTip(*p, port, nets());
                break;
            }
        }
    }
    // the hand over a link icon: a click opens its file
    CyberiadaSMEditorScene* s = archScene();
    ArchLink link;
    if (tip.isEmpty() && s && s->getCurrentTool() == ToolType::Select && linkAt(event->pos(), &link)) {
        tip = (link.kind == ArchLink::Program ? tr("Open the program %1") : tr("Open the architecture %1")).arg(link.file);
        if (!link.reason.isEmpty()) tip += "\n" + link.reason;
        setCursor(Qt::PointingHandCursor);
    } else {
        applyZoneCursor(this, isSelected() ? dragZone(event->pos()) : 0);
    }
    const ArchBoardBlock block = tip.isEmpty() || (p && isBoard(*p)) ? blockAt(event->pos()) : ArchBoardBlock();
    if (tip.isEmpty()) tip = blockTip(block);
    if (block.adds && s && s->archAddsParts() && !tip.isEmpty()) tip += "\n" + tr("Double click to add");
    // the element's own tip otherwise
    if (!tip.isEmpty()) setToolTip(tip);
    else if (p) {
        QString own = p->title.isEmpty() ? elementId : elementId + QString::fromUtf8(TITLE_SEPARATOR) + p->title;
        own += "\n" + QString::fromStdString(static_cast<const Cyberiada::ArchElement*>(element)->get_element_type());
        if (p->known && !p->definition.file.isEmpty()) own += " (" + p->definition.file + ")";
        if (p->system() && p->reference.state == ArchReference::None) own += "\n" + tr("no architecture file");
        setToolTip(own);
    }
    QGraphicsItem::hoverMoveEvent(event);
}

void ArchElementItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    QString file = fileAt(event->pos());
    CyberiadaSMEditorScene* s = archScene();
    if (!file.isEmpty() && s) {
        s->requestOpenFile(file);
        event->accept();
        return;
    }
    // the title band renames (EDIT-ARCH-13); the parts of a board are the scene's
    if (s && titleRect().contains(event->pos())) {
        s->requestArchRename(elementId);
        event->accept();
        return;
    }
    ArchItem::mouseDoubleClickEvent(event);
}

/* -----------------------------------------------------------------------------
 * Port
 * ----------------------------------------------------------------------------- */

ArchPortStyle ArchPortItem::style(const ArchElementPlace& owner, const ArchPortPlace& port)
{
    ArchPortStyle s;
    bool board = isBoard(owner);
    int onSide = 0;
    for (const ArchPortPlace& other : owner.ports) {
        if (other.side == port.side) onSide++;
    }
    s.rotated = board && vertical(port.side);
    s.used = !port.uses.isEmpty();
    s.lead = !board && onSide == 1;
    s.named = !symbolOnly(owner) && (owner.names || !s.lead || vertical(port.side));
    if (!board && !symbolOnly(owner)) {
        s.bandBottom = -owner.size.height() / 2 + qMin(owner.size.height(), ArchElementItem::titleBand());
        s.blockBottom = owner.size.height() / 2;
        if (!vertical(port.side)) s.maxWidth = owner.size.width() / 2 - PORT_RADIUS - PORT_LABEL_GAP;
    }
    return s;
}

// the name inside the element, beside the dot (a board's pins, a side of several ports), else
// off the lead of a device's lone port, under its title band, or none where it has no room
static QFont portFont(const ArchPortStyle& style)
{
    return style.used ? bold(portFont()) : portFont();
}

static QString portLabel(const QString& name, const ArchPortStyle& style)
{
    if (style.maxWidth == DBL_MAX) return name;
    return QFontMetricsF(portFont(style)).elidedText(name, Qt::ElideRight, style.maxWidth);
}

static QRectF portLabelRect(const QPointF& at, const QString& side, const QString& name, const ArchPortStyle& style)
{
    if (!style.named || name.isEmpty()) return QRectF();
    QFontMetricsF fm(portFont(style));
    double w = fm.horizontalAdvance(portLabel(name, style)), h = fm.height();
    double d = PORT_RADIUS + PORT_LABEL_GAP;
    bool rotated = style.rotated;
    if (style.lead) {
        if (side == "left" || side == "right") {
            // below the lead (the parameter lines are above), else above it under the band,
            // else the tooltip alone
            double x = side == "left" ? at.x() + d : at.x() - d - w;
            double y = at.y() + d;
            if (y + h > style.blockBottom) y = at.y() - d - h;
            if (y < style.bandBottom) return QRectF();
            return QRectF(x, y, w, h);
        }
        if (side == "top") return QRectF(at.x() + d, qMax(at.y() + d, style.bandBottom + LABEL_GAP), w, h);
        return QRectF(at.x() + d, at.y() - d - h, w, h);
    }
    if (side == "left") return QRectF(at.x() + d, at.y() - h / 2, w, h);
    if (side == "right") return QRectF(at.x() - d - w, at.y() - h / 2, w, h);
    if (side == "top") return rotated ? QRectF(at.x() - h / 2, at.y() + d, h, w) : QRectF(at.x() - w / 2, at.y() + d, w, h);
    return rotated ? QRectF(at.x() - h / 2, at.y() - d - w, h, w) : QRectF(at.x() - w / 2, at.y() - d - h, w, h);
}

QRectF ArchPortItem::portRect(const QPointF& at, const QString& side, const QString& name, const ArchPortStyle& style)
{
    QRectF dot(at.x() - PORT_RADIUS, at.y() - PORT_RADIUS, 2 * PORT_RADIUS, 2 * PORT_RADIUS);
    QRectF label = portLabelRect(at, side, name, style);
    return label.isNull() ? dot : dot | label;
}

void ArchPortItem::paintPort(QPainter* painter, const QPointF& at, const QString& side, const QString& name,
                             const QColor& color, bool dimmed, const ArchPortStyle& style)
{
    QColor c = dimmed ? DIMMED_COLOR : color;
    painter->setPen(QPen(c, 1));
    painter->setBrush(dimmed ? QBrush(Qt::white) : QBrush(c));
    painter->drawEllipse(at, PORT_RADIUS, PORT_RADIUS);
    QRectF label = portLabelRect(at, side, name, style);
    if (!showText() || label.isNull()) return;
    double w = style.rotated ? label.height() : label.width(), h = style.rotated ? label.width() : label.height();
    painter->setFont(portFont(style));
    painter->setPen(c);
    if (style.rotated) {
        painter->save();
        painter->translate(label.center());
        painter->rotate(-90);
        painter->drawText(QRectF(-w / 2, -h / 2, w, h), Qt::AlignCenter, name);
        painter->restore();
    } else {
        painter->drawText(label, Qt::AlignCenter, portLabel(name, style));
    }
}

ArchPortItem::ArchPortItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                           const ArchElementPlace& owner, const ArchPortPlace& port, const ArchNets* nets):
    ArchItem(model, element, parent),
    elementId(QString::fromStdString(owner.element->get_id())),
    portName(port.name)
{
    placeAt(owner.scene + port.pos);
    border = QRectF(-PORT_RADIUS, -PORT_RADIUS, 2 * PORT_RADIUS, 2 * PORT_RADIUS);
    bounds = portRect(QPointF(), port.side, port.label(), itemStyle(owner, port)).adjusted(-1, -1, 1, 1);
    setToolTip(portTip(owner, port, nets));
}

// the item's origin is the dot
ArchPortStyle ArchPortItem::itemStyle(const ArchElementPlace& owner, const ArchPortPlace& port)
{
    ArchPortStyle s = style(owner, port);
    if (s.bandBottom != -DBL_MAX) s.bandBottom -= port.pos.y();
    if (s.blockBottom != DBL_MAX) s.blockBottom -= port.pos.y();
    return s;
}

const ArchPortPlace* ArchPortItem::place() const
{
    const ArchLayout* l = layout();
    return l ? l->port(elementId, portName) : nullptr;
}

int ArchPortItem::net() const
{
    const ArchNets* n = nets();
    return n ? n->portNet(elementId, portName) : -1;
}

QPainterPath ArchPortItem::shape() const
{
    QPainterPath path;
    path.addEllipse(QPointF(), PORT_RADIUS * 2, PORT_RADIUS * 2);
    return path;
}

void ArchPortItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    const ArchPortPlace* p = place();
    const ArchLayout* l = layout();
    const ArchElementPlace* owner = l ? l->element(elementId) : nullptr;
    if (!p || !owner) return;
    bool board = isBoard(*owner);
    const bool used = !p->uses.isEmpty() || (nets() && nets()->wired(elementId, portName));
    if (board && SettingsManager::instance().getCompactPins() && !used) return;
    const QString part = archScene() ? archScene()->archPartOf(elementId) : QString();
    bool highlighted = inHighlightedNet(net()) || (!part.isEmpty() && p->uses.contains(part));
    bool dimmed = board && !highlighted && !used;
    QColor color = isSelected() || highlighted ? SettingsManager::instance().getSelectionColor() : lineColor();
    paintPort(painter, QPointF(), p->side, p->label(), color, dimmed, itemStyle(*owner, *p));
}

/* -----------------------------------------------------------------------------
 * Junction
 * ----------------------------------------------------------------------------- */

ArchJunctionItem::ArchJunctionItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                                   const QPointF& scenePoint):
    ArchItem(model, element, parent)
{
    placeAt(scenePoint);
    border = QRectF(-JUNCTION_RADIUS, -JUNCTION_RADIUS, 2 * JUNCTION_RADIUS, 2 * JUNCTION_RADIUS);
    double m = JUNCTION_RADIUS + 1;
    bounds = QRectF(-m, -m, 2 * m, 2 * m);
}

int ArchJunctionItem::net() const
{
    const ArchNets* n = nets();
    return n ? n->junctionNet(QString::fromStdString(element->get_id())) : -1;
}

void ArchJunctionItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    QColor color = isSelected() || inHighlightedNet(net()) ? SettingsManager::instance().getSelectionColor() : lineColor();
    painter->setPen(QPen(color, 1));
    painter->setBrush(color);
    painter->drawEllipse(QPointF(), JUNCTION_RADIUS, JUNCTION_RADIUS);
}

/* -----------------------------------------------------------------------------
 * Wire
 * ----------------------------------------------------------------------------- */

ArchWireItem::ArchWireItem(CyberiadaSMModel* model, Cyberiada::Element* element):
    ArchItem(model, element, nullptr)
{
}

const ArchWirePlace* ArchWireItem::place() const
{
    const ArchLayout* l = layout();
    return l ? l->wire(QString::fromStdString(element->get_id())) : nullptr;
}

int ArchWireItem::net() const
{
    const ArchNets* n = nets();
    return n ? n->connectionNet(QString::fromStdString(element->get_id())) : -1;
}

QPainterPath ArchWireItem::path() const
{
    QPainterPath path;
    const ArchWirePlace* p = place();
    if (p && !p->route.isEmpty()) path.addPolygon(p->route);
    return path;
}

QPointF ArchWireItem::labelPoint() const
{
    const ArchWirePlace* p = place();
    if (!p || p->route.size() < 2) return QPointF();
    const Cyberiada::Connection* c = static_cast<const Cyberiada::Connection*>(element);
    if (c->has_geometry_label_point()) {
        // relative to the source, as the polyline
        return p->route.first() + QPointF(c->get_label_point().x, c->get_label_point().y);
    }
    QLineF longest;
    for (int i = 1; i < p->route.size(); i++) {
        QLineF segment(p->route[i - 1], p->route[i]);
        if (segment.length() > longest.length()) longest = segment;
    }
    return longest.center();
}

QRectF ArchWireItem::labelRect() const
{
    const Cyberiada::Connection* c = static_cast<const Cyberiada::Connection*>(element);
    QString label = QString::fromStdString(c->get_label());
    if (label.isEmpty()) return QRectF();
    QFontMetricsF fm(FontManager::instance().font(fontRoleTransition));
    QSizeF size(fm.horizontalAdvance(label), fm.height());
    QPointF at = labelPoint();
    if (c->has_geometry_label_point()) return QRectF(at, size);
    // above the middle of the longest segment
    return QRectF(at.x() - size.width() / 2, at.y() - size.height() - LABEL_GAP, size.width(), size.height());
}

bool ArchWireItem::handlesShown() const
{
    const CyberiadaSMEditorScene* s = archScene();
    return isSelected() && s && !s->readOnly() && s->selectedItems().size() == 1;
}

bool ArchWireItem::handleAt(const QPointF& point, bool* source) const
{
    const ArchWirePlace* p = place();
    if (!handlesShown() || !p || p->route.size() < 2) return false;
    double first = QLineF(point, p->route.first()).length();
    double last = QLineF(point, p->route.last()).length();
    *source = first < last;
    return qMin(first, last) <= ARCH_PORT_HIT;
}

// the end moved along its segment off the port
static QPointF offPort(const QPointF& end, const QPointF& next)
{
    QLineF segment(end, next);
    double length = segment.length();
    return length > 0 ? segment.pointAt(qMin(ARCH_PORT_HIT / length, 0.5)) : end;
}

QPainterPath ArchWireItem::shape() const
{
    QPainterPathStroker stroker;
    stroker.setWidth(WIRE_HIT_WIDTH);
    QPainterPath line;
    const ArchWirePlace* p = place();
    if (p && p->route.size() > 1) {
        // a press on a port is the port's, not of the wires over it (EDIT-ARCH-24)
        const ArchLayout* l = layout();
        const Cyberiada::Connection* c = static_cast<const Cyberiada::Connection*>(element);
        QPolygonF route = p->route;
        int last = route.size() - 1;
        if (l->storedPort(QString::fromStdString(c->source_element_id()))) route[0] = offPort(route[0], route[1]);
        if (l->storedPort(QString::fromStdString(c->target_element_id()))) {
            route[last] = offPort(route[last], route[last - 1]);
        }
        line.addPolygon(route);
    }
    QPainterPath s = stroker.createStroke(line);
    QRectF label = labelRect();
    if (!label.isNull()) s.addRect(label);
    return s;
}

void ArchWireItem::updateBounds()
{
    const ArchWirePlace* p = place();
    if (!p || p->route.size() < 2) return;
    QRectF b = p->route.boundingRect().adjusted(-ARROW_SIZE, -ARROW_SIZE, ARROW_SIZE, ARROW_SIZE) | labelRect();
    if (b != bounds) {
        prepareGeometryChange();
        bounds = b;
    }
}

void ArchWireItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    const ArchWirePlace* p = place();
    if (!p || p->route.size() < 2) return;
    updateBounds();
    bool highlighted = isSelected() || inHighlightedNet(net());
    QColor color = highlighted ? SettingsManager::instance().getSelectionColor() : lineColor();
    QPen pen(color, WIRE_WIDTH, p->dataLink ? Qt::DashLine : Qt::SolidLine);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPolyline(p->route);
    painter->setBrush(color);
    for (const QPointF& branch : p->branches) painter->drawEllipse(branch, JUNCTION_RADIUS, JUNCTION_RADIUS);
    painter->setBrush(Qt::NoBrush);
    if (p->dataLink) {
        QLineF last(p->route[p->route.size() - 2], p->route.last());
        if (last.length() > 0) {
            double angle = qDegreesToRadians(last.angle());
            QPointF tip = last.p2();
            QPointF a = tip + QPointF(-ARROW_SIZE * qCos(angle - ARROW_HALF_ANGLE),
                                      ARROW_SIZE * qSin(angle - ARROW_HALF_ANGLE));
            QPointF b2 = tip + QPointF(-ARROW_SIZE * qCos(angle + ARROW_HALF_ANGLE),
                                       ARROW_SIZE * qSin(angle + ARROW_HALF_ANGLE));
            painter->setPen(QPen(color, WIRE_WIDTH));
            painter->setBrush(color);
            painter->drawPolygon(QPolygonF() << tip << a << b2);
        }
    }
    QRectF label = labelRect();
    if (!label.isNull() && showText()) {
        painter->setFont(FontManager::instance().font(fontRoleTransition));
        painter->setPen(color);
        painter->drawText(label, Qt::AlignCenter,
                          QString::fromStdString(static_cast<const Cyberiada::Connection*>(element)->get_label()));
    }
    if (handlesShown()) {
        painter->setPen(QPen(Qt::black, 0));
        painter->setBrush(HANDLE_COLOR);
        const QPointF half(HANDLE_HALF, HANDLE_HALF);
        for (const QPointF& end : { p->route.first(), p->route.last() }) painter->drawRect(QRectF(end - half, end + half));
    }
}

/* -----------------------------------------------------------------------------
 * Link
 * ----------------------------------------------------------------------------- */

ArchNetLinkItem::ArchNetLinkItem(const ArchNetLink& netLink, const ArchNets& netsOfArch): link(netLink)
{
    nets << netsOfArch.portNet(link.from.element, link.from.port) << netsOfArch.portNet(link.to.element, link.to.port);
    bounds = link.route.boundingRect().adjusted(-WIRE_HIT_WIDTH, -WIRE_HIT_WIDTH, WIRE_HIT_WIDTH, WIRE_HIT_WIDTH);
    QString tip = link.from.text() + QString::fromUtf8(" — ") + link.to.text();
    if (!link.through.isEmpty()) tip += "\n" + ArchItem::tr("through %1").arg(link.through.join(", "));
    setToolTip(tip);
}

QPainterPath ArchNetLinkItem::shape() const
{
    QPainterPathStroker stroker;
    stroker.setWidth(WIRE_HIT_WIDTH);
    QPainterPath line;
    if (link.route.size() > 1) line.addPolygon(link.route);
    return stroker.createStroke(line);
}

void ArchNetLinkItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    const CyberiadaSMEditorScene* s = dynamic_cast<CyberiadaSMEditorScene*>(scene());
    const bool highlighted = s && s->archHighlightNet() >= 0 && nets.contains(s->archHighlightNet());
    const QColor color = highlighted ? SettingsManager::instance().getSelectionColor() : QColor(Qt::black);
    painter->setPen(QPen(color, NET_LINK_WIDTH));
    painter->setBrush(Qt::NoBrush);
    painter->drawPolyline(link.route);
    painter->setBrush(color);
    for (const QPointF& branch : link.branches) painter->drawEllipse(branch, JUNCTION_RADIUS, JUNCTION_RADIUS);
}

/* -----------------------------------------------------------------------------
 * Level
 * ----------------------------------------------------------------------------- */

ArchLevelItem::ArchLevelItem(CyberiadaSMModel* model, Cyberiada::Element* element, QGraphicsItem* parent,
                             const ArchElementPlace& place):
    ArchItem(model, element, parent)
{
    placeAt(place.scene);
    border = QRectF(-place.size.width() / 2, -place.size.height() / 2, place.size.width(), place.size.height());
    bounds = border.adjusted(-1, -1, 1, 1);
}

QString ArchLevelItem::title() const
{
    return titleOf(element);
}

QSizeF ArchLevelItem::titleSize(const ArchElementPlace& place)
{
    QFontMetricsF fm(FontManager::instance().font(fontRoleComment));
    return QSizeF(fm.horizontalAdvance(titleOf(place.element)) + 2 * TITLE_PADDING, fm.height() + TITLE_PADDING);
}

QString ArchLevelItem::titleOf(const Cyberiada::Element* element)
{
    const Cyberiada::Level* level = static_cast<const Cyberiada::Level*>(element);
    QStringList parts;
    parts << QString::fromStdString(level->get_name());
    if (!level->get_level_kind().empty()) parts << QString::fromStdString(level->get_level_kind());
    if (!level->get_time().empty()) parts << QString::fromStdString(level->get_time());
    parts.removeAll(QString());
    return parts.join(QString::fromUtf8(TITLE_SEPARATOR));
}

void ArchLevelItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    // the title renames the level (EDIT-ARCH-13)
    QString id = QString::fromStdString(element->get_id());
    const ArchLayout* l = layout();
    const ArchElementPlace* place = l ? l->element(id) : nullptr;
    CyberiadaSMEditorScene* s = archScene();
    if (s && place && QRectF(bounds.topLeft(), titleSize(*place)).contains(event->pos())) {
        s->requestArchRename(id);
        event->accept();
        return;
    }
    ArchItem::mouseDoubleClickEvent(event);
}

QPainterPath ArchLevelItem::shape() const
{
    QPainterPath path;
    path.addRect(bounds);
    return path;
}

void ArchLevelItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    QRectF r = bounds.adjusted(1, 1, -1, -1);
    SettingsManager& settings = SettingsManager::instance();
    QColor border = isSelected() ? settings.getSelectionColor() : LEVEL_BORDER;
    painter->setPen(QPen(border, isSelected() ? settings.getSelectionBorderWidth() : 1));
    painter->setBrush(LEVEL_FILL);
    painter->drawRect(r);
    if (showText()) {
        QFont f = FontManager::instance().font(fontRoleComment);
        QFontMetricsF fm(f);
        painter->setFont(f);
        painter->setPen(QColor(Qt::black));
        painter->drawText(QRectF(r.left() + TITLE_PADDING, r.top() + TITLE_PADDING,
                                 r.width() - 2 * TITLE_PADDING, fm.height()),
                          Qt::AlignLeft | Qt::AlignVCenter, title());
    }
}
