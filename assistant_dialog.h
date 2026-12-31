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

struct AssistantMessage {
    enum Kind { User, Answer, Summary };

    Kind                  kind = User;
    QString               text;
    QList<AssistantBlock> blocks;            // of the user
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
    AssistantDialog();

    QString                       id;
    QDateTime                     time;      // of the last message
    QString                       profile;   // the name
    QString                       language;  // of the instructions, fixed by the first message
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

    // the blocks of the next message; false with the reason when an item cannot be read
    bool                          makeBlocks(AssistantSource* source, const LlmProfile& profile,
                                             const QString& language, QList<AssistantBlock>* blocks,
                                             QString* error);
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

    QJsonObject                   toJson() const;
    static bool                   fromJson(const QJsonObject& json, AssistantDialog* dialog);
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

// the dialogs kept in a folder, a file each (EDIT-LLM-4)
class AssistantStore {
public:
    struct Entry {
        QString   id;
        QString   title;
        QDateTime time;
    };

    // an empty folder keeps nothing: the batch mode
    explicit AssistantStore(const QString& folder): m_folder(folder) {}

    QList<Entry>  list() const;      // the last one first
    bool          load(const QString& id, AssistantDialog* dialog) const;
    bool          save(const AssistantDialog& dialog) const;
    bool          remove(const QString& id) const;

private:
    QString       path(const QString& id) const;

    QString       m_folder;
};

#endif
