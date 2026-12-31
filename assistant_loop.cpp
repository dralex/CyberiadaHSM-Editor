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
    QObject(parent), m_source(source), m_defaultLanguage("en")
{
    connect(&m_client, &LlmClient::textReceived, this, [this](const QString& text) {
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
    n.tokens = AssistantContext::tokens(m_dialog.request(&m));
    return n;
}

LlmRequest AssistantLoop::nextRequest(const QString& message, QString* error)
{
    AssistantMessage m;
    m.text = message;
    if (!m_dialog.makeBlocks(m_source, profile(), languageFor(message), &m.blocks, error)) return LlmRequest();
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
    m_client.send(request);
    emit changed();
    return true;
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

void AssistantLoop::replied(const LlmReply& reply)
{
    AssistantMessage& last = m_dialog.messages.last();
    last.error = reply.error;
    last.stopped = reply.state == LlmReply::Stopped;
    last.truncated = reply.truncated;
    keepLog(&last);
    // a stopped answer was paid for, but its count comes at the end only
    if (reply.requests && !reply.inputTokens && (reply.state != LlmReply::Failed || !reply.text.isEmpty())) {
        m_dialog.uncounted++;
    }
    m_dialog.requests += reply.requests;
    m_dialog.inputTokens += reply.inputTokens;
    m_dialog.outputTokens += reply.outputTokens;
    if (reply.tooLong) m_refusedBySize = true;
    // a part of a summary is of no use
    if (last.kind == AssistantMessage::Summary && (last.stopped || last.truncated)) {
        last.error = last.stopped ? tr("stopped") : tr("the summary is longer than the answer may be");
    }
    emit changed();
    emit finished();
}
