/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of an architecture (docs/ARCH.md, Editing)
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

#ifndef ARCH_EDIT_H
#define ARCH_EDIT_H

#include <functional>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QPolygonF>
#include <QSizeF>
#include <QString>

#include "arch_layout.h"
#include "execution_context.h"

class CyberiadaSMModel;
struct PlatformDescription;

// an end of a new wire: a port of an element, a junction, or a point on a drawn wire
struct ArchWireEnd {
    QString element;
    QString port;
    QString junction;
    QPointF point;
    bool atPoint = false;
    // <id>.<port>, <junction> or <x>,<y>
    static bool parse(const QString& text, ArchWireEnd* end);
};

// each edit is checked first, a refusal leaving the document as it was with the reason in
// error; then it is one undo step around a model reset. The points are absolute; a centre
// given to move is relative to the parent, as the Qt geometry of the document
class ArchEditor {
public:
    ArchEditor(CyberiadaSMModel* model, const ArchMetrics& metrics);

    // at null: under the drawn items; created: the id made; architecture: the file of a system;
    // grid: the step of the grid it is brought on (onGrid), 0 for none
    bool newElement(const QString& type, const QString& id, const QPointF* at, QString* error,
                    QString* created = nullptr, const QString& architecture = QString(),
                    double grid = 0);
    // a timer, a port on the pin of its values or, without an id, a built-in component of the board,
    // the block grown to show it (EDIT-ARCH-32..34); platform: of a document whose file does not tell it
    bool newPart(const QString& board, const BoardPart& part, QString* error,
                 const PlatformDescription* platform = nullptr);
    // <board>.<id> names a part a board uses; rename, title, parameter and delete take it too
    bool partOf(const QString& path, QString* board, QString* id) const;
    // why no port of the driver may be on the pin of the board, empty when one may; except: the port
    // that moves there
    static QString pinProblem(const Cyberiada::Document* document, const PlatformDescription& platform,
                              const QString& board, const PlatformComponent& driver, const QString& pin,
                              const QString& except = QString());
    // why there is no place for one more port of the driver, empty when there is
    static QString limitProblem(const QList<BoardPart>& parts, const PlatformDescription& platform,
                                const PlatformComponent& driver, const QString& except = QString());
    // why no timer or port may get the name, empty when one may
    static QString partProblem(const Cyberiada::Document* document, const PlatformDescription& platform,
                               const QString& id);
    // the board the timer or the port of the name is on, empty for none
    static QString partBoard(const Cyberiada::Document* document, const QString& id);
    bool renameElement(const QString& id, const QString& newId, QString* error);
    // the stored ports of the elements by their new names, one undo step: the document they are
    // of has renamed them
    bool renamePorts(const QStringList& elements, const QHash<QString, QString>& names, QString* error);
    bool setTitle(const QString& id, const QString& title, QString* error);
    // an empty value or the default removes the record; a level takes its kind (level) and time
    bool setParameter(const QString& id, const QString& name, const QString& value, QString* error);
    bool setRun(const QString& id, const QString& file, QString* error);
    // an absolute file is stored relative to the document; empty removes the reference
    bool setArchitecture(const QString& id, const QString& file, QString* error);
    // level or time of the whole diagram, in the metainformation; empty removes it
    bool setMark(const QString& name, const QString& value, QString* error);
    // the block diagram a circuit implements (EDIT-ARCH-39), stored relative to it; empty removes it
    bool setImplements(const QString& file, QString* error);
    // another type of the library, every wired port in it; the stored ports it has not and no wire
    // holds dropped (Sync Schemes..., EDIT-ARCH-41)
    bool setType(const QString& id, const QString& type, QString* error);
    // the records as they are but type/, in place or appended: what a block diagram takes over
    bool setRecords(const QString& id, const NamedValues& records, QString* error);
    // every record but type/: what an implementing circuit leaves to its block diagram
    bool removeRecords(const QString& id, QString* error);
    // why the records of the element (of the board of <board>.<part>) are not of this document: a
    // implementing circuit draws them from its block diagram (EDIT-ARCH-39); empty when they are
    QString ownedProblem(const QString& id) const;
    // an element, a level, a junction or a comment; size null: kept; grid: the step of the grid
    // the place is on, kept though a grown neighbour pushes the item (EDIT-ARCH-23); 0 for none
    bool move(const QString& id, const QPointF& center, const QSizeF* size, QString* error, double grid = 0);
    // pos relative to the element's centre: the nearest point of its border
    bool movePort(const QString& element, const QString& port, const QPointF& pos, QString* error);
    // a drag dropped: the element, junction, comment or level centred at the absolute point; an
    // element, a junction or a comment dropped into a level band becomes its child, out of the
    // bands the root's; grid as of move
    bool drop(const QString& id, const QPointF& point, QString* error, double grid = 0);
    // the drawn rect changed, relative to the parent's centre: no smaller than it is drawn at, the
    // top left corner kept; the bends of the wires and the content of a level keep their places
    // (EDIT-ARCH-28)
    bool resize(const QString& id, const QRectF& rect, QString* error);
    // store every block's drawn (fitted) geometry, so a hand-authored file keeps its sizes
    // on reopen without refitting from the host fonts (EDIT-ARCH-31)
    bool bakeGeometry(QString* error);
    // a segment of the drawn route moved across itself by the offset (ArchLayout::movedSegment), the
    // route stored with its ends placed
    bool moveSegment(const QString& wire, int segment, const QPointF& offset, QString* error);
    // via: the absolute bends; none: routed
    bool newWire(const ArchWireEnd& from, const ArchWireEnd& to, const QPolygonF& via, QString* error);
    // the source or the target of the wire moved to the end by the rules of a new wire; the wire is
    // routed again (EDIT-ARCH-24)
    bool rewire(const QString& wire, bool source, const ArchWireEnd& end, QString* error);
    // the stored bends and the label places of the wires dropped: they are routed (EDIT-ARCH-29)
    bool routeAgain(const QStringList& wires, QString* error);
    bool newJunction(const QPointF& at, QString* error, QString* created = nullptr);
    // the centre of the block nearest to the given one with its top left corner on the grid of the
    // step; of a power or ground symbol, with its port there (EDIT-ARCH-23)
    static QPointF onGrid(const ArchElementPlace& place, const QPointF& center, double grid);
    // an informal comment centred at the absolute point, the child of the level there; grid: its
    // corner brought on it, 0 for none
    bool newComment(const QPointF& at, const QString& body, QString* error, QString* created = nullptr,
                    double grid = 0);
    bool newLevel(const QString& kind, const QString& time, double top, double height, const QString& name,
                  QString* error, QString* created = nullptr);
    bool remove(const QString& id, QString* error);
    // the junction of two wires removed, the two joined into one; of fewer or more it is refused
    bool joinWires(const QString& junction, QString* error, QString* joined = nullptr);

    // a readable board of the library, or none (an empty type); the reason in error, else
    static bool isBoard(const QString& type, QString* error);
    // the empty document becomes an architecture of the platform with the board on it when one is
    // given, its id in boardId (EDIT-ARCH-1)
    static bool newDocument(CyberiadaSMModel* model, const ArchMetrics& metrics, const QString& name,
                            const QString& platform, const QString& board, QString* boardId, QString* error,
                            ArchScheme scheme = ArchScheme::Circuit);
    // the first free <type><n> (button1)
    QString proposedId(const QString& type) const;
    // of a port: the name of its pin (d9), else the first free one of it
    QString proposedPortId(const QString& pin) const;
    static bool formalName(const QString& id);
    // the wire whose drawn route passes the point within the reach, and the point on it
    static QString wireAt(const ArchLayout& layout, const QPointF& point, QPointF* on = nullptr);
    // what may be wired to what (ARCH-10): port kinds or "junction"; an unknown kind passes
    static bool wirable(const QString& a, const QString& b, const QString& voltageA = QString(),
                        const QString& voltageB = QString());
    // a number of the unit with an SI prefix (22 kOhm): the value in the unit and the text
    static bool quantity(const QString& text, const QString& unit, double* value, QString* normalized);
    // a value for a parameter of a definition (ARCH-9)
    enum ParameterFit { valueFits = 0, valueNotListed, valueNoNumber, valueOutOfRange };
    // normalized: the number with its prefix; isDefault: the value is the one of the definition
    static ParameterFit parameterFit(const ElementParameter& parameter, const QString& text,
                                     QString* normalized = nullptr, bool* isDefault = nullptr);
    // "1..8", an open end left out
    static QString rangeText(const ElementParameter& parameter);
    // a record of the element that is no parameter: type, name, run...
    static bool reservedRecord(const QString& name);

private:
    struct End {
        QString id;
        QString kind;
        QString voltage;
        QPointF point;
        // a port: the element and its name
        Cyberiada::ArchElement* element = nullptr;
        QString port;
    };
    // a comment link by ids: rebound after the elements are copied or removed
    struct SubjectRef {
        QString comment;
        int index;
        QString target;
    };

    Cyberiada::Document* document() const;
    Cyberiada::Architecture* architecture() const;
    Cyberiada::Element* find(const QString& id) const;
    // an element, a timer or another node has the name
    bool taken(const QString& id) const;
    Cyberiada::ArchElement* archElement(const QString& id, QString* error) const;
    PlatformDescription platform() const;
    // the parts of a board as its platform tells them
    QList<BoardPart> partsOf(const Cyberiada::ArchElement* board) const;
    bool setPartParameter(const QString& board, const BoardPart& part, const QString& name, const QString& value,
                          QString* error);
    bool editable(QString* error) const;
    // the file of an architecture/ as it is stored: relative to the document
    bool referencePath(const QString& file, QString* path, QString* error) const;
    bool change(const QString& text, const std::function<bool()>& edit, QString* error);
    // the ends of the wires by the new port ids
    void renameEnds(const QHash<QString, QString>& ends);
    // the level whose drawn band holds the point, else the root, and its centre
    Cyberiada::ElementCollection* parentAt(const ArchLayout& layout, const QPointF& point, QPointF* origin) const;
    // the drawn rect of the element and the points of its stored ports written; pinning a
    // port of a mirrored element stores all of its ports where drawn, so it stays mirrored
    void storeDrawn(const ArchLayout& layout, Cyberiada::ArchElement* element, bool pinning = false) const;
    // the port node of the element, made at no point when virtual
    Cyberiada::Port* storedPort(Cyberiada::ArchElement* element, const QString& name) const;
    // a port end of a wire with stored bends gets its drawn point: the bends are relative to
    // it, and a file keeps the bends of an edge only between placed ends
    void pinPort(const ArchLayout& layout, const QString& end) const;
    // the item of the rect drawn at the new one, its ports, its content and the bends of its wires
    // after it; in an edit
    void resizeTo(const ArchLayout& before, Cyberiada::Element* element, const QRectF& from, const QRectF& to) const;
    // a board no smaller than its texts need, its top left corner kept; in an edit
    void growToTexts(const ArchLayout& before, Cyberiada::ArchElement* board) const;
    // the stored ports of a block resized from its drawn size
    void resizePorts(const ArchLayout& layout, Cyberiada::ArchElement* element, const QSizeF& to) const;
    // the stored bends of the wires of a resized block where they were drawn
    void keepBends(const ArchLayout& before, const Cyberiada::ArchElement* element) const;
    // the content of a level that keeps its place while the centre moves by the offset
    void holdContent(const ArchLayout& before, Cyberiada::Level* level, const QPointF& offset,
                     const QString& except = QString()) const;
    // the band of a resized item grown to hold it, to the right and down alone
    void growBand(const ArchLayout& before, Cyberiada::Element* child) const;
    // the connection broken at the point: it ends at a new junction, a second one goes on
    Cyberiada::Junction* splitWire(const ArchLayout& layout, const QString& wire, const QPointF& point) const;
    // the stored ports of no point and no comment link left without a wire removed; links: as
    // captured before the edit
    void dropLoosePorts(const QStringList& ports, const QList<SubjectRef>& links) const;
    QList<SubjectRef> captureSubjects() const;
    void rebindSubjects(const QList<SubjectRef>& refs) const;
    // a copy under the new parent at the centre relative to it; the original freed
    void reparent(Cyberiada::Element* element, Cyberiada::ElementCollection* parent, const QPointF& center) const;
    // without: the wire whose end is moved, not a part of the nets
    bool resolve(const ArchLayout& layout, const ArchWireEnd& end, End* resolved, QString* error,
                 const QString& without = QString()) const;
    // the two ends may be wired; without: as above
    bool joinable(const End& a, const End& b, QString* error, const QString& without = QString()) const;
    // the node a wire ends on, made when it is not stored: a port, or a junction on a wire
    Cyberiada::Element* endElement(const ArchWireEnd& end, const End& resolved) const;
    QList<Cyberiada::Connection*> connectionsAt(const QString& end) const;
    // the moved item is drawn on the grid of the step: when a neighbour grown to its texts pushes
    // it, the other ones are stored as they were drawn before; pushed off a text, it goes on to the
    // next line
    void keepOnGrid(const ArchLayout& before, const QString& moved, double grid) const;
    // the elements, the levels and the comments as drawn, but one
    void storePlaces(const ArchLayout& layout, const QString& except, bool comments = true) const;

    CyberiadaSMModel* model;
    ArchMetrics metrics;
};

#endif
