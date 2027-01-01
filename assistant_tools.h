/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The tools a language model calls (docs/ASSISTANT.md, The tools)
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

#ifndef ASSISTANT_TOOLS_H
#define ASSISTANT_TOOLS_H

#include "assistant_dialog.h"

class ProgramInterface;

// one table of the tools for the dialog, the plugins and MCP. They reach the documents of the
// source only; none runs a program, uses git or the network, deletes or saves a file;
// a new one is a tab until the user saves it
class AssistantTools {
    Q_DECLARE_TR_FUNCTIONS(AssistantTools)

public:
    explicit AssistantTools(AssistantSource* source): m_source(source) {}

    // of a mode and a context: no edit in Ask, no list outside a project (EDIT-LLM-19)
    static QList<LlmTool> tools(AssistantDialog::Mode mode, bool project);
    // the call answered: its state and its text; an edit waits in Review and is applied in Direct
    // A plugin is Running after it: done tells its end
    void                  run(AssistantDialog* dialog, AssistantCall* call,
                              const std::function<void(bool ok, const QString& text)>& done = nullptr);
    // a proposal applied to the document as it is; false with the reason, outdated when the document
    // was changed since (EDIT-LLM-18)
    bool                  apply(AssistantDialog* dialog, AssistantCall* call, QString* error);
    // the document of a proposal and what it would be, for the diff
    bool                  preview(const AssistantDialog& dialog, const AssistantCall& call, AssistantDocument* document,
                                  DocumentEdit* edit, QString* error);
    // whether the open proposals are of the current documents; true when one has changed
    bool                  refresh(AssistantDialog* dialog);

    // the events and the methods, a line each
    static QString        text(const ProgramInterface& interface);

    // the item or the file of the project of the name the model knows it by
    bool                  find(const AssistantDialog& dialog, const QString& name, AssistantItem* item, QString* error);

private:
    bool                  target(const AssistantDialog& dialog, const AssistantCall& call, AssistantDocument* document,
                                 AssistantItem* item, QString* error);
    bool                  open(const AssistantDialog& dialog, const AssistantCall& call, QString* error);
    void                  edit(AssistantDialog* dialog, AssistantCall* call, const QJsonObject& arguments);
    void                  create(AssistantDialog* dialog, AssistantCall* call, const QJsonObject& arguments);
    // the file of the name in the folder of the project or of the first document; false with the reason
    bool                  newFile(const AssistantDialog& dialog, const QString& name, QString* path, QString* error);
    bool                  newText(const AssistantCall& call, AssistantDocument* document, DocumentEdit* edit, QString* error);
    bool                  finishNew(AssistantDialog* dialog, AssistantCall* call, const DocumentEdit& edit, QString* error);
    void                  propose(AssistantDialog* dialog, AssistantCall* call);
    bool                  finish(const AssistantItem& item, AssistantCall* call, const DocumentEdit& edit, QString* error);

    AssistantSource*      m_source;
};

#endif
