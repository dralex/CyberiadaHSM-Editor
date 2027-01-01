/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A dialog with a language model: the messages, the blocks, the summary, the file (docs/ASSISTANT.md)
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

#ifndef ASSISTANT_DIALOG_H
#define ASSISTANT_DIALOG_H

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include "assistant_context.h"

// a part of a request (EDIT-LLM-9): the instructions or an item. An unchanged part is not sent
// twice: its block names the older one that has the text
struct AssistantBlock {
    enum State { New, Changed, Same };

    int        item = 0;         // the key of the item, 0: the instructions
    State      state = New;
    QString    title;
    QString    text;             // exactly as it is sent, empty for Same
    LlmPicture picture;

    bool       carries() const { return state != Same; }
};

#define ASSISTANT_TOOL_EDIT "edit"
#define ASSISTANT_TOOL_READ "read"
#define ASSISTANT_TOOL_CREATE "create"

// a call of a tool in an answer, a block of the dialog too
struct AssistantCall {
    enum State {
        Done, Failed,
        // of an edit (EDIT-LLM-19): it waits for the user, or the user or another edit decided
        Proposed, Applied, Rejected, Replaced,
        // a plugin that has not ended (EDIT-PLUG-72)
        Running,
        // an edit of a draft that a later one goes on from (EDIT-LLM-31)
        Joined,
        // a run handed over (EDIT-LLM-38): it waits for the user, or the user started it
        Offered, Started
    };

    QString    id;
    QString    name;
    QString    arguments;        // JSON as the model wrote it
    State      state = Failed;
    QString    title;            // of the block: the document and the operations
    QString    text;             // the answer; of an edit without what became of it
    int        item = 0;         // the document: an item, or a file of the project
    QString    path;
    // of an edit: the one of the document it is of, and the one it made; of a proposal that of its draft
    QString    revision;
    QString    result;
    QStringList earlier;         // of a proposal: the arguments of the edits its draft began with
    bool       fresh = false;    // the draft makes the document
    bool       whole = false;    // it laid out the whole diagram
    int        problems = 0;     // the findings of Check the draft has and the document has not
    bool       outdated = false; // a proposal, by the document as it is now
    bool       card = false;     // a run handed over, in any state
    int        run = 0;          // of a started card, its number; not kept
    QString    question;         // the open one of its session; not kept

    static QString stateName(State state);
    // it changes a document or makes one: a proposal in Review
    bool       isEdit() const { return name == ASSISTANT_TOOL_EDIT || name == ASSISTANT_TOOL_CREATE; }
    bool       isOpen() const { return state == Proposed && !outdated; }
    // one that failed may be started again
    bool       canStart() const { return card && (state == Offered || state == Failed); }
    // the answer exactly as it is sent
    QString    sentText() const;
};

struct AssistantMessage {
    enum Kind { User, Answer, Summary };

    Kind                  kind = User;
    QString               text;
    QList<AssistantBlock> blocks;            // of the user
    // of an answer; the answers of one message follow each other
    QList<AssistantCall>  calls;
    QJsonValue            thinking;          // for its server only, see LlmMessage
    QString               server;
    QString               error;             // of an answer: why it failed
    bool                  stopped = false;   // by the user: the text is what came
    bool                  truncated = false;
    // of a summary: it stands for the messages before this number once it is used (EDIT-LLM-24)
    int                   until = 0;
    bool                  used = false;
    // the server log of an answer or a summary (AssistantLoop::serverLog), 0 without one; not kept
    int                   log = 0;
};

class AssistantDialog {
public:
    enum Mode { Ask, Review, Direct };

    AssistantDialog();

    // ask, review, direct
    static QStringList            modeNames();

    QString                       id;
    QString                       file;      // it is kept in, empty at first
    QString                       owner;     // who kept it: SettingsManager::getDialogOwner()
    QDateTime                     time;      // of the last message
    QString                       profile;   // the name
    QString                       language;  // of the instructions, fixed by the first message
    Mode                          mode = Review;
    QString                       project;   // the folder of CYBERIADA.md, empty for a constructed context
    QList<LlmTool>                pluginTools;   // as they are now, not kept
    bool                          platform = true;   // the same: a document has an interface to ask for
    QList<AssistantItem>          items;
    QList<AssistantMessage>       messages;
    int                           requests = 0;
    int                           inputTokens = 0;
    int                           outputTokens = 0;
    int                           uncounted = 0;   // requests whose tokens the server did not tell

    // the beginning of the first message
    QString                       title() const;
    bool                          isEmpty() const { return messages.isEmpty(); }

    // the context; the same file, selection of a document or tab is one item, brought up to date.
    // An item taken out keeps its blocks, which are sent no more
    int                           addItem(const AssistantItem& item);
    void                          removeItem(int key);
    AssistantItem*                item(int key);
    const AssistantItem*          item(int key) const;
    QList<AssistantItem>          context() const;
    // the name the model knows the item by: of a project the path in it; no two have one
    QString                       nameOf(const AssistantItem& item) const;

    // the blocks of the next message; false with the reason when an item cannot be read
    bool                          makeBlocks(AssistantSource* source, const LlmProfile& profile,
                                             const QString& language, QList<AssistantBlock>* blocks,
                                             QString* error);
    // what the next request offers besides the tools of the mode
    void                          setTools(AssistantSource* source);
    // the request with the next message, or without one
    LlmRequest                    request(const AssistantMessage* next = nullptr) const;

    // the summary in use, -1 without one; the messages before its until are not sent
    int                           summaryInUse() const;
    int                           firstSent() const;
    // the number of messages a summary would stand for: all but the last ones of the user;
    // 0 when there is nothing to summarize
    int                           summaryLimit() const;
    LlmRequest                    summaryRequest(int until) const;
    bool                          isSent(int message) const { return message >= firstSent(); }
    // whether the text of the block is in the next request: next are its blocks
    bool                          isSent(int message, int block,
                                         const QList<AssistantBlock>* next = nullptr) const;
    // the text a block shows, of an unchanged one that of the older block
    const AssistantBlock&         shownBlock(int message, int block) const;

    // the last proposal the user may apply; false without one
    bool                          openCall(int* message, int* call, AssistantCall::State state = AssistantCall::Proposed) const;
    // the request of an answer to the question of a plugin: the dialog goes before it (EDIT-LLM-41)
    LlmRequest                    answerRequest(const QString& question) const;

    // the files go by their paths from the base when they are in it, else and without one by the whole paths
    QJsonObject                   toJson(const QString& base = QString()) const;
    static bool                   fromJson(const QJsonObject& json, AssistantDialog* dialog, const QString& base = QString());
    // a dialog another user kept: only the files of the base are its items, and it edits nothing by itself;
    // the titles of the items taken out
    QStringList                   limitTo(const QString& base);
    QString                       toMarkdown() const;
    // the messages for another dialog, without the texts of the items
    QString                       toText() const;

private:
    // the last block with a text of the item among the messages from first
    const AssistantBlock*         lastBlock(int item, int first, int* message = nullptr) const;
    QString                       messageText(int message, const QList<AssistantBlock>& blocks,
                                              const QString& text, const QList<AssistantBlock>* next,
                                              QList<LlmPicture>* pictures) const;
};

// the dialogs kept in folders, a file each (EDIT-LLM-4, 29)
class AssistantStore {
public:
    struct Entry {
        QString     file;
        QString     title;
        QDateTime   time;
        QStringList paths;     // the project and the files of its items
    };

    // the folder of the dialogs beside the documents of a folder
    static QString      beside(const QString& folder);
    // the other way round; empty for the user data folder
    static QString      baseOf(const QString& file);

    static QList<Entry> list(const QStringList& folders);      // the last one first
    static bool         load(const QString& file, AssistantDialog* dialog);
    // to the file of the dialog, a new one in the folder when it has none
    static bool         save(AssistantDialog* dialog, const QString& folder);
    static bool         remove(const QString& file);
};

#endif
