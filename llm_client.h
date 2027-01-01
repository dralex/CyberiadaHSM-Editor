/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The client of the model servers (docs/ASSISTANT.md)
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

#ifndef LLM_CLIENT_H
#define LLM_CLIENT_H

#include <QByteArray>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QTimer>

#include "llm_profiles.h"

class QNetworkAccessManager;
class QNetworkReply;

#define LLM_ROLE_USER       "user"
#define LLM_ROLE_ASSISTANT  "assistant"
#define LLM_ROLE_TOOL       "tool"

struct LlmPicture {
    QString    type;             // image/png
    QByteArray data;
};

// what the model may call: the schema of its arguments
struct LlmTool {
    QString     name;
    QString     description;
    QJsonObject parameters;
    // the user starts it: a call makes a card (EDIT-LLM-38); not sent
    bool        handedOver = false;
};

struct LlmCall {
    QString     id;
    QString     name;
    QString     arguments;       // a JSON object as the model wrote it, not checked
};

struct LlmMessage {
    QString           role;
    QString           text;
    QList<LlmPicture> pictures;
    // of the assistant; each has an answer, a message of the role tool with its id
    QList<LlmCall>    calls;
    QString           callId;
    bool              failed = false;    // the call of this answer
    // what the model thought before its calls, as its server wrote it: some servers want it back.
    // Sent to that server only
    QJsonValue        thinking;
    QString           server;
};

struct LlmRequest {
    QString           system;
    QList<LlmTool>    tools;
    // how to write a call in the text, for a server that takes no tools
    QString           toolNote;
    QList<LlmMessage> messages;
};

struct LlmReply {
    enum State { Done, Stopped, Failed };

    State   state = Done;
    QString text;                // what came, of a stopped and a failed request too
    QList<LlmCall> calls;        // of an answer that came whole
    QJsonValue     thinking;
    QString error;
    bool    tooLong = false;     // the server refused the request by its size
    bool    truncated = false;   // the answer reached its limit of tokens
    int     requests = 0;        // the repeated ones counted
    int     inputTokens = 0;     // as the server tells, 0 when it does not
    int     cachedTokens = 0;    // of the input, read from the cache of the server
    int     outputTokens = 0;

    // an answer was made, but its tokens are not known: a stopped one tells them at its end only
    bool    isUncounted() const { return requests && !inputTokens && (state != Failed || !text.isEmpty()); }
};

// one HTTP request and its answer as they went, for the server log (EDIT-LLM-26). The key is
// masked and the data of a picture is told by its size
struct LlmExchange {
    typedef QList<QPair<QByteArray, QByteArray>> Headers;

    QDateTime  time;
    QString    url;
    Headers    requestHeaders;
    QByteArray request;          // the body
    int        status = 0;       // 0: no answer came
    QString    reason;
    Headers    headers;
    QByteArray response;         // the bytes as they came, a stream too
    qint64     firstByte = -1;   // ms after the start
    qint64     end = -1;
    QString    note;             // why it ended without a whole answer

    int            size() const { return request.size() + response.size(); }
    // the exchanges as one text; without the times for a comparison
    static QString toText(const QList<LlmExchange>& list, bool times = true);
};

// one request to the server of a profile at a time (EDIT-LLM-12/13): the answer comes as a
// stream, 429 and 5xx are repeated with a growing pause. The key is read for each request and
// is in no message (EDIT-LLM-2)
class LlmClient: public QObject {
Q_OBJECT
public:
    explicit LlmClient(QObject* parent = nullptr);
    ~LlmClient();

    void               setProfile(const LlmProfile& profile);
    const LlmProfile&  profile() const { return m_profile; }
    // ends with finished(), always after the return
    void               send(const LlmRequest& request);
    // what came is kept; finished() is emitted before the return
    void               stop();
    bool               isRunning() const { return m_running; }
    // of the last send, the repeated requests too; what came so far while it runs
    QList<LlmExchange> log();
    // the first pause before a repeated request, ms
    void               setRetryPause(int pause) { m_retryPause = pause; }

    // the server and the model a thinking belongs to
    static QString     serverOf(const LlmProfile& profile) { return profile.url + " " + profile.model; }

    // a server on this computer: no permission is asked and no proxy is used (EDIT-LLM-3)
    static bool        isLocal(const QString& url);
    // a request over HTTPS can be sent; the reason when it cannot
    static bool        supportsTls(QString* reason = nullptr);

signals:
    void               textReceived(const QString& text);
    void               finished(const LlmReply& reply);

private:
    void               post();
    void               replay();
    void               read();
    void               readLine(const QByteArray& line);
    void               readEvent(const QJsonObject& event);
    void               readWhole(const QByteArray& body);
    void               readUsage(const QJsonObject& usage);
    void               addText(const QString& text);
    // a part of the call of the index in the stream
    void               addCall(const QJsonValue& index, const QString& id, const QString& name, const QString& arguments);
    void               addThinking(const QJsonObject& event);
    // the calls written in the text of the answer taken out of it
    void               readTextCalls();
    void               replied();
    void               fail(const QString& error);
    void               finish(LlmReply::State state);
    // the same request in the dialect the refusal asks for; false when it tells of none
    bool               adapt(const QString& refusal);
    // for the log the data of the pictures is left out
    QJsonObject        body(bool forLog = false) const;
    QJsonArray         messages(bool forLog) const;
    QJsonArray         tools() const;
    // the calls and their answers as plain text: the request for a server without tools
    static LlmRequest  withoutTools(const LlmRequest& request);
    void               openExchange(const QString& url, const LlmExchange::Headers& headers);
    void               updateExchange();
    bool               isChat() const { return m_profile.protocol == LLM_PROTOCOL_CHAT; }

    LlmProfile             m_profile;
    LlmRequest             m_request;
    LlmReply               m_reply;
    QList<LlmExchange>     m_log;
    QElapsedTimer          m_clock;      // of the last exchange
    QNetworkAccessManager* m_network;
    QNetworkReply*         m_answer = nullptr;
    QTimer                 m_timeout;
    QTimer                 m_pause;
    QString                m_key;
    QByteArray             m_line;       // the end of the stream without its line break
    QByteArray             m_whole;      // an answer that is no stream
    QString                m_problem;    // an error told inside the stream
    QMap<int, LlmCall>     m_calls;      // of the stream, by the index
    QMap<int, QJsonObject> m_thoughts;
    int                    m_retryPause;
    int                    m_attempt = 0;
    int                    m_replayed = 0;
    bool                   m_running = false;
    bool                   m_streamed = false;
    bool                   m_ended = false;
    bool                   m_completionTokens = false;
    bool                   m_noStreamOptions = false;
    bool                   m_noTools = false;
};

Q_DECLARE_METATYPE(LlmReply)

#endif
