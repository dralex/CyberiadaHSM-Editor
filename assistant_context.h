/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The context of a dialog with a language model: its items and their texts (docs/ASSISTANT.md)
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

#ifndef ASSISTANT_CONTEXT_H
#define ASSISTANT_CONTEXT_H

#include <QCoreApplication>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include "llm_client.h"

namespace Cyberiada { class LocalDocument; }

// something the user gave to the model (EDIT-LLM-5)
struct AssistantItem {
    // a file or a tab, a selection in one, a finding of the diagnostics, an earlier dialog
    enum Kind { File, Selection, Finding, Dialog };

    int               key = 0;      // unique in the dialog
    Kind              kind = File;
    QString           title;
    QString           path;         // empty for a tab that has no file
    QPointer<QObject> tab;          // the tab of such a document
    QStringList       elements;     // the ids of a selection in a diagram
    QString           text;         // of a selection in a text, a finding, a dialog: as it was added
    bool              removed = false;   // taken out; the same one added again keeps its key
};

// what is sent of an item
struct AssistantContent {
    QString           kind;         // the word of the instructions: diagram, text ...
    QString           text;
    LlmPicture        picture;
};

// the current contents of the items: the open tabs first, then the files
class AssistantSource {
public:
    virtual ~AssistantSource() {}
    // the item may be updated: its tab was saved to a file, the file was renamed
    virtual bool read(AssistantItem* item, AssistantContent* content, QString* error) = 0;
};

class AssistantContext {
    Q_DECLARE_TR_FUNCTIONS(AssistantContext)

public:
    // CyberiadaML-Text, of an architecture its CGML without the geometry; the view state of the
    // editor is left out (EDIT-LLM-11)
    static bool    encode(const Cyberiada::LocalDocument& document, AssistantContent* content, QString* error);
    // the references of the elements, one a line; those no longer in the document are left out
    static QString references(const Cyberiada::LocalDocument& document, const QStringList& ids);
    // a file that is not open: a diagram, a picture or a text in UTF-8
    static bool    readFile(const QString& path, AssistantContent* content, QString* error);
    static bool    isPicture(const QString& path);
    // the patterns of the files that can be added
    static QString pictureFilePatterns();
    // the text of a request: the item between its marks
    static QString wrap(const QString& title, const AssistantContent& content);

    // the part of the instructions sent with each request, the request of a summary (EDIT-LLM-23/24)
    static QString instructions(const QString& language);
    static QString summaryRequest(const QString& language);
    // en or ru by the words of the message, empty when they do not tell
    static QString languageOf(const QString& message);

    // the whole request as it is read by a person (EDIT-LLM-10)
    static QString requestText(const LlmRequest& request);

    // an estimate, by the size in UTF-8
    static int     tokens(const QString& text);
    static int     tokens(const LlmRequest& request);
};

#endif
