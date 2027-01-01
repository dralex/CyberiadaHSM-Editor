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
#include <QJsonArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <functional>

#include "document_operations.h"
#include "llm_client.h"

namespace Cyberiada { class LocalDocument; }

// something the user gave to the model (EDIT-LLM-5)
struct AssistantItem {
    // a file or a tab, a selection in one, a finding of the diagnostics, an earlier dialog, the list
    // of the files of the project whose CYBERIADA.md is the path
    enum Kind { File, Selection, Finding, Dialog, Project };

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

    // a document the model may edit: its text is sent with a revision (EDIT-LLM-18)
    bool              isDocument() const { return kind == "diagram" || kind == "architecture" || kind == "text"; }
};

// a document of the context as it is now
struct AssistantDocument {
    AssistantContent content;
    std::string      buffer;         // the document itself
    QString          file;           // empty without one
    QString          locked;         // why it cannot be edited

    QString          revision() const { return DocumentEdit::revision(content.text); }
};

// a file of a project (EDIT-LLM-6)
struct AssistantFile {
    QString path;
    QString name;                    // relative to the project
    QString role;
    QString description;
};

// the current contents of the items: the open tabs first, then the files
class AssistantSource {
public:
    virtual ~AssistantSource() {}
    // the item may be updated: its tab was saved to a file, the file was renamed
    virtual bool read(AssistantItem* item, AssistantContent* content, QString* error) = 0;

    // for the tools (EDIT-LLM-14..20); a source without documents to edit has none
    virtual bool document(const AssistantItem&, AssistantDocument*, QString* error) { return none(error); }
    // before an edit is made: the document in a tab, opened when it is not
    virtual bool open(const AssistantItem&, QString*) { return true; }
    // one undo step of the name in the tab of the document
    virtual bool apply(const AssistantItem&, const DocumentEdit&, const QString&, QString* error) { return none(error); }
    // a new document in a tab of a file that is not there yet: the user saves it (EDIT-LLM-28, 34)
    virtual bool create(const QString&, const DocumentEdit&, const QString&, QString* error) { return none(error); }
    virtual bool isOpen(const QString&) { return false; }
    // the findings of Check, of the document or of what an edit would make of it
    virtual QStringList check(const AssistantItem&, const std::string*, QString* error) { none(error); return QStringList(); }
    // the same as in the diagnostics file of a plugin (docs/PLUGIN-API.md)
    virtual QJsonArray findings(const AssistantItem&, QString* error) { none(error); return QJsonArray(); }
    // a diagram with a platform: without one the tool is not offered (EDIT-LLM-37)
    virtual bool hasInterface(const AssistantItem&) { return true; }
    virtual QString programInterface(const AssistantItem&, const std::string*, QString* error) { none(error); return QString(); }
    // the actions of the plugins the user allowed (EDIT-PLUG-72); one started tells its end later
    virtual QList<LlmTool> pluginTools() { return QList<LlmTool>(); }
    virtual bool startPlugin(const QString&, const AssistantItem&, const QJsonObject&,
                             const std::function<void(bool ok, const QString& text)>&, QString* error) { return none(error); }
    virtual void stopPlugins() {}
    // the values of a run handed over (EDIT-LLM-39): the user may correct them before it starts
    virtual bool checkPlugin(const QString&, const QJsonObject&, QString* error) { return none(error); }
    // of the project whose CYBERIADA.md is in the folder: nothing else of the disk is in its scope
    virtual QList<AssistantFile> files(const QString&) { return QList<AssistantFile>(); }

private:
    static bool none(QString* error) { *error = "not available here"; return false; }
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

    // the files, a line each under their role
    static QString fileList(const QList<AssistantFile>& files);

    // the part of the instructions sent with each request, those of the mode and the context, the
    // request of a summary (EDIT-LLM-23/24)
    static QString instructions(const QString& language, bool edits, bool project);
    // for another program that calls the tools by the MCP server
    static QString serverInstructions(bool edits, bool project);
    // of the tool edit, for its description there
    static QString operations();
    // for the answer to the question of a plugin (EDIT-LLM-41)
    static QString answerRequest(const QString& language);
    // how to write a call for a server without tools
    static QString toolNote(const QString& language);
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
