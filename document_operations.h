/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of a document asked for by a language model (docs/ASSISTANT.md, The edits)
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

#ifndef DOCUMENT_OPERATIONS_H
#define DOCUMENT_OPERATIONS_H

#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <string>

// a document changed by the operations: they were applied to a copy
struct DocumentEdit {
    std::string buffer;          // the changed document, as the undo keeps it
    QString     before;          // the text the model reads, before and after
    QString     after;
    QStringList elements;        // the ids made or changed
    QStringList warnings;        // the constraints of the standard it broke

    bool        changes() const { return before != after; }
    // the lines that differ, "- old" and "+ new"
    QString     lines() const;
    // of the text the model reads (EDIT-LLM-18)
    static QString revision(const QString& text);
};

// No GUI state: a diagram goes through the edits of the model the canvas and the batch verbs use, so
// its rules refuse what they refuse a user (EDIT-LLM-16); an architecture through ArchEditor
class DocumentOperations {
public:
    // kind: diagram, architecture or text, as the item is named to the model; file: of the document,
    // empty for none. All the operations or none (EDIT-LLM-14): the reason names the first failed one
    static bool apply(const QString& kind, const std::string& buffer, const QString& file,
                      const QJsonArray& operations, DocumentEdit* edit, QString* error);
    // "3 operations: new-transition, rename"
    static QString title(const QJsonArray& operations);
    // up to three of the names near to the one not found
    static QStringList nearest(const QString& name, const QStringList& names);
};

#endif
