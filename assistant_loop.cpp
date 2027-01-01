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

#include "assistant_loop.h"

// the part of the context size, in percent, the warning comes at (EDIT-LLM-24)
#define ASSISTANT_LIMIT_WARN  90
#define PERCENT               100
// of the server log of a dialog, bytes
#define ASSISTANT_LOG_LIMIT   (32 * 1024 * 1024)

AssistantLoop::AssistantLoop(AssistantSource* source, QObject* parent):
    QObject(parent), m_source(source), m_tools(source), m_defaultLanguage("en")
{
    connect(&m_client, &LlmClient::textReceived, this, [this](const QString& text) {
        if (m_answering) return;
        m_dialog.messages.last().text += text;
        emit textAdded(text);
    });
    connect(&m_client, &LlmClient::finished, this, &AssistantLoop::replied);
}

void AssistantLoop::setDialog(const AssistantDialog& dialog)
{
    if (isRunning()) return;
    m_dialog = dialog;
    m_refusedBySize = false;
    m_logs.clear();
    for (AssistantMessage& m: m_dialog.messages) m.log = 0;
    emit changed();
}

void AssistantLoop::setProfile(const LlmProfile& profile)
{
    if (isRunning()) return;
    if (profile.url != this->profile().url || profile.model != this->profile().model) m_refusedBySize = false;
    m_client.setProfile(profile);
    m_dialog.profile = profile.name;
}

int AssistantLoop::addItem(const AssistantItem& item)
{
    const int key = m_dialog.addItem(item);
    emit changed();
    return key;
}

void AssistantLoop::removeItem(int key)
{
    m_dialog.removeItem(key);
    emit changed();
}

void AssistantLoop::replaceItem(const AssistantItem& item)
{
    AssistantItem* old = m_dialog.item(item.key);
    if (old) *old = item;
}

QString AssistantLoop::languageFor(const QString& message) const
{
    if (!m_dialog.language.isEmpty()) return m_dialog.language;
    if (!profile().instructions.isEmpty()) return profile().instructions;
    const QString language = AssistantContext::languageOf(message);
    return language.isEmpty() ? m_defaultLanguage : language;
}

AssistantLoop::Next AssistantLoop::next(const QString& message)
{
    Next n;
    AssistantMessage m;
    m.text = message;
    if (!m_dialog.makeBlocks(m_source, profile(), languageFor(message), &m.blocks, &n.error)) return n;
    n.blocks = m.blocks;
    for (const AssistantBlock& b: m.blocks) {
        if (!b.text.isEmpty() || !b.carries()) n.parts++;
    }
    m_dialog.setTools(m_source);
    n.tokens = AssistantContext::tokens(m_dialog.request(&m));
    return n;
}

LlmRequest AssistantLoop::nextRequest(const QString& message, QString* error)
{
    AssistantMessage m;
    m.text = message;
    if (!m_dialog.makeBlocks(m_source, profile(), languageFor(message), &m.blocks, error)) return LlmRequest();
    m_dialog.setTools(m_source);
    return m_dialog.request(&m);
}

bool AssistantLoop::ask(const QString& message, QString* error)
{
    if (isRunning()) {
        *error = tr("the last message is not answered yet");
        return false;
    }
    AssistantMessage m;
    m.text = message.trimmed();
    if (m.text.isEmpty()) {
        *error = tr("the message is empty");
        return false;
    }
    const QString language = languageFor(m.text);
    if (!m_dialog.makeBlocks(m_source, profile(), language, &m.blocks, error)) return false;
    m_tools.refresh(&m_dialog);
    m_dialog.setTools(m_source);
    const LlmRequest request = m_dialog.request(&m);
    const int size = AssistantContext::tokens(request);
    if (profile().contextSize > 0 && size > profile().contextSize) {
        m_refusedBySize = true;
        *error = tr("the request takes about %1 tokens, the model reads %2").arg(size).arg(profile().contextSize);
        emit changed();
        return false;
    }
    m_dialog.language = language;
    m_dialog.messages << m;
    m_dialog.time = QDateTime::currentDateTime();
    AssistantMessage answer;
    answer.kind = AssistantMessage::Answer;
    m_dialog.messages << answer;
    m_running = true;
    m_rounds = 1;
    m_client.send(request);
    emit changed();
    return true;
}

bool AssistantLoop::canAskAgain() const
{
    if (isRunning() || m_dialog.messages.size() < 2) return false;
    const AssistantMessage& last = m_dialog.messages.last();
    return last.kind == AssistantMessage::Answer && (last.stopped || !last.error.isEmpty());
}

bool AssistantLoop::askAgain(QString* error)
{
    if (!canAskAgain()) {
        *error = tr("the last message is answered");
        return false;
    }
    // the documents may have changed: the message is made anew
    const AssistantDialog before = m_dialog;
    m_dialog.messages.removeLast();
    // after calls: their results stand, the edits among them are made
    if (m_dialog.messages.last().kind == AssistantMessage::Answer) {
        m_rounds = 0;
        goOn();
        return true;
    }
    const QString text = m_dialog.messages.takeLast().text;
    if (ask(text, error)) return true;
    m_dialog = before;
    return false;
}

bool AssistantLoop::summarize(QString* error)
{
    if (isRunning()) {
        *error = tr("the last message is not answered yet");
        return false;
    }
    const int until = m_dialog.summaryLimit();
    if (!until) {
        *error = tr("the dialog is too short to summarize");
        return false;
    }
    // one that was not used gives way to the new one
    if (m_dialog.messages.last().kind == AssistantMessage::Summary && !m_dialog.messages.last().used) {
        m_dialog.messages.removeLast();
    }
    const LlmRequest request = m_dialog.summaryRequest(until);
    AssistantMessage m;
    m.kind = AssistantMessage::Summary;
    m.until = until;
    m_dialog.messages << m;
    m_running = true;
    m_client.send(request);
    emit changed();
    return true;
}

void AssistantLoop::setMode(AssistantDialog::Mode mode)
{
    if (isRunning() || m_dialog.mode == mode) return;
    m_dialog.mode = mode;
    emit changed();
}

void AssistantLoop::setProject(const QString& folder)
{
    if (isRunning()) return;
    m_dialog.project = folder;
    emit changed();
}

static AssistantCall* proposal(AssistantDialog* dialog, int message, int call)
{
    if (message < 0 || message >= dialog->messages.size()) return nullptr;
    QList<AssistantCall>& calls = dialog->messages[message].calls;
    return call >= 0 && call < calls.size() && calls.at(call).state == AssistantCall::Proposed ? &calls[call] : nullptr;
}

static AssistantCall* startable(AssistantDialog* dialog, int message, int call)
{
    if (message < 0 || message >= dialog->messages.size()) return nullptr;
    QList<AssistantCall>& calls = dialog->messages[message].calls;
    return call >= 0 && call < calls.size() && calls.at(call).canStart() ? &calls[call] : nullptr;
}

int AssistantLoop::startCard(int message, int call, QString* error)
{
    AssistantCall* c = isRunning() ? nullptr : startable(&m_dialog, message, call);
    if (!c) {
        *error = tr("there is no run to start");
        return 0;
    }
    c->state = AssistantCall::Started;
    c->text.clear();
    c->run = ++m_lastRun;
    const int run = c->run;
    emit changed();
    return run;
}

AssistantCall* AssistantLoop::card(int run)
{
    for (AssistantMessage& m: m_dialog.messages) {
        for (AssistantCall& c: m.calls) {
            if (c.run == run && c.state == AssistantCall::Started) return &c;
        }
    }
    return nullptr;
}

void AssistantLoop::endCard(int run, bool ok, const QString& text)
{
    AssistantCall* c = card(run);
    if (!c) return;
    c->state = ok ? AssistantCall::Done : AssistantCall::Failed;
    c->text = text;
    c->question.clear();
    emit changed();
}

void AssistantLoop::setQuestion(int run, const QString& question)
{
    AssistantCall* c = card(run);
    if (!c || c->question == question) return;
    c->question = question;
    emit changed();
}

bool AssistantLoop::proposeAnswer(const QString& question, QString* error)
{
    if (isRunning()) {
        *error = tr("the last message is not answered yet");
        return false;
    }
    m_dialog.setTools(m_source);
    m_running = true;
    m_answering = true;
    m_client.send(m_dialog.answerRequest(question));
    emit changed();
    return true;
}

bool AssistantLoop::applyEdit(int message, int call, QString* error)
{
    AssistantCall* c = isRunning() ? nullptr : proposal(&m_dialog, message, call);
    if (!c) {
        *error = tr("there is no proposal to apply");
        return false;
    }
    AssistantCall applied = *c;
    const bool done = m_tools.apply(&m_dialog, &applied, error);
    m_dialog.messages[message].calls[call] = applied;
    m_tools.refresh(&m_dialog);
    emit changed();
    return done;
}

void AssistantLoop::rejectEdit(int message, int call)
{
    AssistantCall* c = isRunning() ? nullptr : proposal(&m_dialog, message, call);
    if (!c && !isRunning()) c = startable(&m_dialog, message, call);
    if (!c) return;
    c->state = AssistantCall::Rejected;
    emit changed();
}

bool AssistantLoop::previewEdit(int message, int call, AssistantDocument* document, DocumentEdit* edit, QString* error)
{
    const AssistantCall* c = proposal(&m_dialog, message, call);
    if (!c) *error = tr("there is no proposal to show");
    return c && m_tools.preview(m_dialog, *c, document, edit, error);
}

void AssistantLoop::refreshEdits()
{
    if (!isRunning() && m_tools.refresh(&m_dialog)) emit changed();
}

void AssistantLoop::useSummary(int message, bool use)
{
    if (isRunning() || m_dialog.messages.value(message).kind != AssistantMessage::Summary) return;
    m_dialog.messages[message].used = use;
    m_refusedBySize = false;
    emit changed();
}

void AssistantLoop::editSummary(int message, const QString& text)
{
    if (isRunning() || m_dialog.messages.value(message).kind != AssistantMessage::Summary) return;
    m_dialog.messages[message].text = text;
    emit changed();
}

void AssistantLoop::removeSummary(int message)
{
    if (isRunning() || m_dialog.messages.value(message).kind != AssistantMessage::Summary) return;
    m_dialog.messages.removeAt(message);
    // the summaries after it count the messages by their numbers
    for (AssistantMessage& m: m_dialog.messages) {
        if (m.kind == AssistantMessage::Summary && m.until > message) m.until--;
    }
    emit changed();
}

bool AssistantLoop::isNearLimit(int tokens) const
{
    const int size = profile().contextSize;
    return m_refusedBySize || (size > 0 && tokens >= qint64(size) * ASSISTANT_LIMIT_WARN / PERCENT);
}

QString AssistantLoop::serverLog(int log, bool times)
{
    if (log) return LlmExchange::toText(m_logs.value(log), times);
    QList<LlmExchange> list;
    for (const QList<LlmExchange>& l: m_logs) list << l;
    if (isRunning()) list << m_client.log();
    return LlmExchange::toText(list, times);
}

void AssistantLoop::keepLog(AssistantMessage* message)
{
    const QList<LlmExchange> log = m_client.log();
    if (log.isEmpty()) return;
    message->log = ++m_lastLog;
    m_logs.insert(m_lastLog, log);
    qint64 size = 0;
    for (const QList<LlmExchange>& l: m_logs) {
        for (const LlmExchange& e: l) size += e.size();
    }
    while (size > ASSISTANT_LOG_LIMIT && m_logs.size() > 1) {
        const int oldest = m_logs.firstKey();
        for (const LlmExchange& e: m_logs.take(oldest)) size -= e.size();
        for (AssistantMessage& m: m_dialog.messages) {
            if (m.log == oldest) m.log = 0;
        }
    }
}

void AssistantLoop::count(const LlmReply& reply)
{
    if (reply.isUncounted()) m_dialog.uncounted++;
    emit replyCame(reply);
    m_dialog.requests += reply.requests;
    m_dialog.inputTokens += reply.inputTokens;
    m_dialog.outputTokens += reply.outputTokens;
}

void AssistantLoop::replied(const LlmReply& reply)
{
    if (m_answering) {
        m_answering = false;
        count(reply);
        QString error = reply.error;
        if (reply.state == LlmReply::Stopped) error = tr("stopped");
        else if (error.isEmpty() && reply.text.trimmed().isEmpty()) error = tr("the model proposed no answer");
        end();
        emit answerCame(error.isEmpty() ? reply.text.trimmed() : QString(), error);
        return;
    }
    AssistantMessage& last = m_dialog.messages.last();
    last.error = reply.error;
    last.stopped = reply.state == LlmReply::Stopped;
    last.truncated = reply.truncated;
    keepLog(&last);
    count(reply);
    if (reply.tooLong) m_refusedBySize = true;
    if (last.kind == AssistantMessage::Answer && !reply.calls.isEmpty()) {
        // without the calls a server without tools has in it
        last.text = reply.text;
        last.thinking = reply.thinking;
        last.server = LlmClient::serverOf(profile());
        for (const LlmCall& c: reply.calls) {
            AssistantCall call;
            call.id = c.id;
            call.name = c.name;
            call.arguments = c.arguments;
            last.calls << call;
        }
        runCalls(0);
        return;
    }
    // a part of a summary is of no use
    if (last.kind == AssistantMessage::Summary && (last.stopped || last.truncated)) {
        last.error = last.stopped ? tr("stopped") : tr("the summary is longer than the answer may be");
    }
    end();
}

void AssistantLoop::runCalls(int first)
{
    const int number = m_dialog.messages.size() - 1;
    for (int i = first; i < m_dialog.messages.at(number).calls.size(); i++) {
        AssistantCall call = m_dialog.messages.at(number).calls.at(i);
        m_tools.run(&m_dialog, &call, [this, i](bool ok, const QString& text) { endCall(i, ok, text); });
        m_dialog.messages[number].calls[i] = call;
        // the next one after its end: a document has one run at a time
        if (call.state == AssistantCall::Running) {
            m_waiting = true;
            emit changed();
            return;
        }
    }
    goOn();
}

void AssistantLoop::goOn()
{
    AssistantMessage answer;
    answer.kind = AssistantMessage::Answer;
    m_dialog.setTools(m_source);
    const LlmRequest request = m_dialog.request();
    const int size = AssistantContext::tokens(request);
    if (m_rounds >= profile().requests) {
        answer.error = tr("the message reached its limit of %n request(s)", nullptr, profile().requests);
    } else if (profile().contextSize > 0 && size > profile().contextSize) {
        m_refusedBySize = true;
        answer.error = tr("the request takes about %1 tokens, the model reads %2").arg(size).arg(profile().contextSize);
    }
    m_dialog.messages << answer;
    if (!answer.error.isEmpty()) {
        end();
        return;
    }
    m_running = true;
    m_rounds++;
    m_client.send(request);
    emit changed();
}

void AssistantLoop::endCall(int call, bool ok, const QString& text)
{
    AssistantCall& c = m_dialog.messages.last().calls[call];
    c.state = ok ? AssistantCall::Done : AssistantCall::Failed;
    c.text = text;
    m_waiting = false;
    if (!m_stopped) {
        runCalls(call + 1);
        return;
    }
    m_stopped = false;
    AssistantMessage answer;
    answer.kind = AssistantMessage::Answer;
    answer.stopped = true;
    m_dialog.messages << answer;
    end();
}

void AssistantLoop::stop()
{
    if (!m_waiting) {
        m_client.stop();
        return;
    }
    m_stopped = true;
    m_source->stopPlugins();
}

void AssistantLoop::end()
{
    m_running = false;
    emit changed();
    emit finished();
}
