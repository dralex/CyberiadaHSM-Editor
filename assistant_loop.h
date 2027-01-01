/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The course of a dialog with a language model: a message, its request, the answer (docs/ASSISTANT.md)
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

#ifndef ASSISTANT_LOOP_H
#define ASSISTANT_LOOP_H

#include <QMap>
#include <QObject>

#include "assistant_dialog.h"
#include "assistant_tools.h"

// sends the messages of one dialog, one request at a time, and writes the answers into it; the
// tools an answer calls are run and their results sent, up to the limit of the profile (EDIT-LLM-12);
// the documents are read when a message is sent (EDIT-LLM-8)
class AssistantLoop: public QObject {
Q_OBJECT
public:
    // what the next message would send (EDIT-LLM-9)
    struct Next {
        QList<AssistantBlock> blocks;
        int                   parts = 0;     // with a text in the request
        int                   tokens = 0;    // of the whole request, an estimate
        QString               error;         // an item that cannot be read
    };

    AssistantLoop(AssistantSource* source, QObject* parent = nullptr);

    const AssistantDialog& dialog() const { return m_dialog; }
    // another dialog; not while a request runs
    void                   setDialog(const AssistantDialog& dialog);
    // where the dialog is kept (EDIT-LLM-29)
    void                   setFile(const QString& file) { m_dialog.file = file; }
    void                   setProfile(const LlmProfile& profile);
    const LlmProfile&      profile() const { return m_client.profile(); }
    LlmClient*             client() { return &m_client; }
    // the language of the instructions of a message that does not tell one
    void                   setDefaultLanguage(const QString& language) { m_defaultLanguage = language; }

    int                    addItem(const AssistantItem& item);
    void                   removeItem(int key);
    // the same item under its key: its tab became a file
    void                   replaceItem(const AssistantItem& item);

    Next                   next(const QString& message = QString());
    LlmRequest             nextRequest(const QString& message, QString* error);

    // the answer comes with changed() and finished(); false with the reason when nothing is sent
    bool                   ask(const QString& message, QString* error);
    // the last message once more, after a failure or a stop; after calls the dialog goes on from them
    bool                   canAskAgain() const;
    bool                   askAgain(QString* error);
    // the plugins it runs too
    void                   stop();
    bool                   isRunning() const { return m_running || m_client.isRunning(); }

    // not while a request runs
    void                   setMode(AssistantDialog::Mode mode);
    // the folder of CYBERIADA.md: the project is the scope from now on (EDIT-LLM-7)
    void                   setProject(const QString& folder);
    // a proposal of an answer (EDIT-LLM-19)
    bool                   applyEdit(int message, int call, QString* error);
    void                   rejectEdit(int message, int call);
    bool                   previewEdit(int message, int call, AssistantDocument* document, DocumentEdit* edit, QString* error);
    // the cards of the runs handed over (EDIT-LLM-38..40): the number of the run started, 0 with the reason;
    // its end and its question come by the number, those of a dialog left meanwhile are dropped
    int                    startCard(int message, int call, QString* error);
    void                   endCard(int run, bool ok, const QString& text);
    void                   setQuestion(int run, const QString& question);
    // the answer to the question of a plugin: answerCame() tells it, the dialog stays as it is (EDIT-LLM-41)
    bool                   proposeAnswer(const QString& question, QString* error);
    // the documents were edited: the open proposals may be outdated
    void                   refreshEdits();

    // the HTTP requests and answers of one answer, 0: of the whole dialog, the running one too
    // (EDIT-LLM-26); in memory only, the oldest dropped over a limit
    QString                serverLog(int log = 0, bool times = true);

    // the summary of the older messages (EDIT-LLM-24): made, then used, edited or thrown away
    bool                   summarize(QString* error);
    void                   useSummary(int message, bool use);
    void                   editSummary(int message, const QString& text);
    void                   removeSummary(int message);
    // the request is near the size the model reads, or was refused by it
    bool                   isNearLimit(int tokens) const;

signals:
    // the messages, the blocks or the context
    void                   changed();
    // the text of the last answer grew
    void                   textAdded(const QString& text);
    void                   finished();
    // each answer of the server, for the use of the model (EDIT-LLM-30)
    void                   replyCame(const LlmReply& reply);
    void                   answerCame(const QString& text, const QString& error);

private:
    QString                languageFor(const QString& message) const;
    void                   replied(const LlmReply& reply);
    // the next request of the message with the results of the calls
    void                   goOn();
    void                   end();
    // the calls of the last answer from this one
    void                   runCalls(int first);
    void                   endCall(int call, bool ok, const QString& text);
    void                   keepLog(AssistantMessage* message);
    void                   count(const LlmReply& reply);
    AssistantCall*         card(int run);

    AssistantSource*       m_source;
    AssistantDialog        m_dialog;
    LlmClient              m_client;
    AssistantTools         m_tools;
    bool                   m_running = false;
    bool                   m_answering = false; // the request is of proposeAnswer()
    int                    m_lastRun = 0;
    bool                   m_waiting = false;   // a plugin runs
    bool                   m_stopped = false;   // while it ran
    int                    m_rounds = 0;        // the requests of the message
    QString                m_defaultLanguage;
    bool                   m_refusedBySize = false;
    QMap<int, QList<LlmExchange>> m_logs;   // by the number of the send
    int                    m_lastLog = 0;
};

#endif
