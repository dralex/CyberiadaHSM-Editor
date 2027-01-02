/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A block diagram and the circuit implementing it: compared, synced, one made of
 * the other (docs/ARCH.md, The block diagram and the circuit)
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

#ifndef SCHEME_SYNC_H
#define SCHEME_SYNC_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPointF>
#include <QString>
#include <QStringList>

#include "arch_layout.h"
#include "arch_reference.h"
#include "execution_context.h"

class CyberiadaSMModel;

// No GUI: the two files compared, in the order of the block diagram, then of the circuit (ARCH-18)
class SchemePair {
public:
    struct Difference {
        enum Kind {
            notInCircuit,   // an element of the block diagram the circuit lacks
            otherType,
            otherPin,       // a port of a device on other pins in the circuit
            notInBlocks     // an element of the circuit but a circuit element the block diagram lacks
        };
        Kind        kind = notInCircuit;
        QString     id;
        QString     port;
        QString     blocks;
        QString     circuit;
        // sorted: of the circuit, of the block diagram, the parts the circuit passes to them
        QStringList circuitPins;
        QStringList blockPins;
        QStringList through;
    };

    SchemePair(const Cyberiada::Document* blocks, const QString& blocksFile, const Cyberiada::Document* circuit,
               const QString& circuitFile, const ArchMetrics& metrics = ArchMetrics());

    const QList<Difference>&      differences() const { return m_differences; }
    // the data links, element.port ── element.port, by the connection
    const QMap<QString, QString>& blockLinks() const { return m_blockLinks; }
    const QMap<QString, QString>& circuitLinks() const { return m_circuitLinks; }

    const ArchLayout&             blockLayout() const { return m_blockLayout; }
    const ArchLayout&             circuitLayout() const { return m_circuitLayout; }
    const BoardPins&              blockPins() const { return m_blockPins; }
    const BoardPins&              circuitPins() const { return m_circuitPins; }
    const QString&                blocksFile() const { return m_blocksFile; }
    const QString&                circuitFile() const { return m_circuitFile; }

    // the pins of the ports of a block diagram's device: a bus port gives each of its members its pin
    static QHash<QString, QStringList> linkedPins(const ArchElementPlace& place, const BoardPins& pins);
    // of an element of the circuit: its ports on pins, behind the parts in series too; a port the
    // block variant leaves out counts for its only port but a bus (the cathode of an LED for the
    // anode: the pin of the driver on either, ARCH-extension 3.4, 4.5)
    QHash<QString, QStringList>   circuitPinsOf(const ArchElementPlace& place) const;
    // the parts in series between the circuit ports of a block port and their pins
    QStringList                   through(const ArchElementPlace& place, const QString& port) const;
    // the circuit ports a block port stands for: itself and those it takes in
    static QStringList            circuitPorts(const ArchElementPlace& place, const QString& port);
    // the data links of the element: its port to element.port
    static QList<QPair<QString, QString>> linksOf(const QMap<QString, QString>& links, const QString& element);

private:
    Q_DISABLE_COPY(SchemePair)

    QString                       m_blocksFile;
    QString                       m_circuitFile;
    ArchImplemented               m_implemented;
    ArchLayout                    m_blockLayout;
    ArchLayout                    m_circuitLayout;
    ArchNets                      m_blockNets;
    ArchNets                      m_circuitNets;
    BoardPins                     m_blockPins;
    BoardPins                     m_circuitPins;
    QList<Difference>             m_differences;
    QMap<QString, QString>        m_blockLinks;
    QMap<QString, QString>        m_circuitLinks;
};

// a row of Sync Schemes... (EDIT-ARCH-41): a change of one file of the pair
struct SchemeRow {
    Q_DECLARE_TR_FUNCTIONS(SchemeRow)
public:
    enum Kind {
        newElement,
        renamedElement,
        typeChange,
        pinChange
    };
    Kind        kind = newElement;
    // absolute: the file changed and the other one
    QString     file;
    QString     other;
    // the one changed, its name
    QString     label;
    // in the file changed, of a new element the id it gets
    QString     element;
    // a pin change: the port of the block diagram
    QString     port;
    // empty for none
    QString     now;
    QString     next;
    // in words: the file, the parts in series
    QString     source;
    // why the row cannot be applied, empty when it can
    QString     problem;
    // a new element and a new type
    QString     type;
    // the new id of a rename, the new pin of a pin change (uno.D4)
    QString     target;
    // a new element: its ports to the ports of a board or of a data link (uno.D2), the records it
    // takes from the circuit (to the block diagram), its centre there
    QList<QPair<QString, QString>> links;
    NamedValues records;
    QPointF     centre;
    bool        board = false;
    // the row changes the block diagram; of a new element the circuit leaves it the records
    bool        toBlocks = false;
    // a pin is moved by hand: not ticked
    bool        ticked() const { return problem.isEmpty() && kind != pinChange; }
    // the column What: (new), (renamed), type, pin
    QString     whatText() const;
};

// No GUI: the rows over two documents as read or as edited in their tabs; applied file by file
class SchemeSync {
    Q_DECLARE_TR_FUNCTIONS(SchemeSync)
public:
    SchemeSync(const Cyberiada::Document* blocks, const QString& blocksFile, const Cyberiada::Document* circuit,
               const QString& circuitFile);

    // to the circuit, then to the block diagram
    const QList<SchemeRow>& rows() const { return m_rows; }

    // the files the rows change: of a new element of the block diagram the circuit too
    static QStringList      files(const QList<SchemeRow>& rows);
    // the rows that change the file, as one undo step of its model; what failed in problems
    static bool             apply(CyberiadaSMModel* model, const QString& file, const ArchMetrics& metrics,
                                  const QList<SchemeRow>& rows, QStringList* problems);

    // <name>-circuit.graphml, <name>-blocks.graphml beside the file, its -arch, -blocks or -circuit off
    static QString          defaultFile(const QString& file, ArchScheme scheme);
    // Create Circuit... (EDIT-ARCH-42): the empty model becomes the circuit of file implementing the block
    // diagram, every element of it added as Sync Schemes... adds it; what failed in problems
    static bool             createCircuit(CyberiadaSMModel* model, const ArchMetrics& metrics,
                                          const Cyberiada::Document* blocks, const QString& blocksFile,
                                          const QString& file, QString* error, QStringList* problems);
    // Create Block Diagram...: the empty model becomes the block diagram of file of the elements of
    // the circuit but its own ones, by the rows given back
    static bool             createBlockDiagram(CyberiadaSMModel* model, const ArchMetrics& metrics,
                                               const Cyberiada::Document* circuit, const QString& circuitFile,
                                               const QString& file, QList<SchemeRow>* rows, QString* error,
                                               QStringList* problems);
    // then the circuit implements it and leaves it the records of those rows, one undo step
    static bool             implementBy(CyberiadaSMModel* circuit, const ArchMetrics& metrics, const QString& circuitFile,
                                     const QString& file, const QList<SchemeRow>& rows, QStringList* problems);

private:
    void                    renames(const SchemePair& pair, QStringList* blocksOnly, QStringList* circuitOnly);
    void                    toCircuit(const SchemePair& pair, const QStringList& blocksOnly);
    void                    toBlocks(const SchemePair& pair, const QStringList& circuitOnly);

    QList<SchemeRow>        m_rows;
};

#endif
