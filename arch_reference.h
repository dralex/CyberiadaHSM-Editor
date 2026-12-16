/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The architectures an architecture refers to (docs/ARCH.md, Sub-architectures)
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

#ifndef ARCH_REFERENCE_H
#define ARCH_REFERENCE_H

#include <QHash>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include "element_library.h"

// an architecture/ of an element as it was found on the disk
struct ArchReference {
    enum State {
        // no architecture/
        None,
        Read,
        // the holding document has no file yet: nothing to be relative to
        Unsaved,
        Missing,
        Unreadable,
        // a document of another kind
        Foreign,
        // it leads back to itself or to the holding document
        Cycle
    };
    State state = None;
    // absolute
    QString file;
    // the document's name and the level of the whole diagram
    QString name;
    QString level;
    QString time;
    // its boundary elements, in the order of the file: the id, the kind of the inner net,
    // the side by the half of the diagram
    QList<ElementPort> ports;
    // the files it was read from, the nested ones too, with their states on the disk
    QHash<QString, QString> files;

    // the files are as they were read
    bool current() const;
    // why it was not read, in the interface language; empty when it was, or there is none
    QString reason() const;
    // the state's name in the dumps
    QString stateName() const;
    // "scenario · 10 ms", empty for none
    QString levelText() const;
};

// the boundary elements of the saved document that now have another id (old to new), by the
// renames made since it was opened; one deleted or ambiguous is left out
QHash<QString, QString> renamedBoundaries(const Cyberiada::Document* saved, const Cyberiada::Document* now,
                                          const QList<QPair<QString, QString>>& renames);

// the elements of the document of the file base that stand for the file (architecture/) and store
// a port under an old name of the renames, the new one not stored
QStringList renamedPortHolders(const Cyberiada::Document* document, const QString& base, const QString& file,
                               const QHash<QString, QString>& names);

// the documents as saved, read once and again when one of their files changes
class ArchReferences {
public:
    static ArchReferences& instance();

    // base: the file holding the reference, empty when it has none; file: as written
    ArchReference reference(const QString& base, const QString& file);

private:
    ArchReferences() = default;
    ArchReference read(const QString& path);

    QHash<QString, ArchReference> cache;
    // the definitions the kinds were read with
    int libraryState = -1;
    // the files being read now, the outer one first
    QStringList chain;
};

#endif
