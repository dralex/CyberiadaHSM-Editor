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

#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSslSocket>
#include <QUrl>
#include <QUuid>
#include <algorithm>

#include "llm_client.h"
#include "version.h"

#define CHAT_PATH                "/chat/completions"
#define MESSAGES_PATH            "/messages"
// the header the messages protocol requires
#define MESSAGES_VERSION_HEADER  "anthropic-version"
#define MESSAGES_VERSION         "2023-06-01"
// the field is mandatory there, so a profile without a limit sends this one
#define MESSAGES_TOKENS_DEFAULT  8192

#define SEND_ATTEMPTS            3
#define RETRY_PAUSE              2000
#define RETRY_AFTER_LIMIT        60
#define MS_PER_SECOND            1000
#define ERROR_TEXT_LIMIT         500

#define HTTP_OK                  200
#define HTTP_REDIRECT            300
#define HTTP_BAD_REQUEST         400
#define HTTP_NOT_FOUND           404
#define HTTP_TOO_LARGE           413
#define HTTP_UNPROCESSABLE       422
#define HTTP_TOO_MANY            429
#define HTTP_SERVER_ERROR        500

#define STREAM_DATA              "data:"
#define STREAM_END               "[DONE]"
#define KEY_MASK                 "***"

// a call in the text of a server without tools
#define TEXT_CALL                "```tool\n%1\n```"
#define TEXT_CALL_PATTERN        "```tool[ \\t]*\\n(.*?)\\n[ \\t]*```[ \\t]*\\n?"
#define TEXT_RESULT              "<result of=\"%1\">\n%2\n</result>"

namespace {

// the proxy of the system, none for a server on this computer
class SystemProxy: public QNetworkProxyFactory {
public:
    QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery& query) override
    {
        if (LlmClient::isLocal(query.url().toString())) {
            return QList<QNetworkProxy>() << QNetworkProxy(QNetworkProxy::NoProxy);
        }
        return systemProxyForQuery(query);
    }
};

// the text of a refusal: its message, else its beginning
QString refusalText(const QByteArray& body)
{
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    const QJsonValue error = o.value("error");
    QString text = error.isObject() ? error.toObject().value("message").toString() : error.toString();
    if (text.isEmpty()) text = o.value("message").toString();
    if (text.isEmpty()) text = QString::fromUtf8(body);
    return text.simplified().left(ERROR_TEXT_LIMIT);
}

// the servers have no common code of a request over the context of the model
bool tellsTooLong(const QString& text)
{
    static const char* const marks[] = {
        "context length", "context_length", "context window", "context size", "maximum context",
        "too long", "too many tokens"
    };
    return std::any_of(std::begin(marks), std::end(marks), [&text](const char* mark) {
        return text.contains(QLatin1String(mark), Qt::CaseInsensitive);
    });
}

void addHeaders(QString* text, const LlmExchange::Headers& headers)
{
    for (const QPair<QByteArray, QByteArray>& h: headers) {
        *text += QString("%1: %2\n").arg(QString::fromLatin1(h.first), QString::fromLatin1(h.second));
    }
}

} // namespace

QString LlmExchange::toText(const QList<LlmExchange>& list, bool times)
{
    auto seconds = [](qint64 ms) { return QString::number(double(ms) / MS_PER_SECOND, 'f', 1) + " s"; };
    QString text;
    for (int i = 0; i < list.size(); i++) {
        const LlmExchange& e = list.at(i);
        text += QString("%1===== request %2 =====\n").arg(i ? "\n" : "").arg(i + 1);
        if (times) text += e.time.toString("yyyy-MM-dd HH:mm:ss.zzz") + "\n";
        text += QString("POST %1\n").arg(e.url);
        addHeaders(&text, e.requestHeaders);
        // the same JSON, only indented
        text += "\n" + QString::fromUtf8(QJsonDocument::fromJson(e.request).toJson());
        text += QString("\n===== answer %1 =====\n").arg(i + 1);
        if (e.status) text += QString("HTTP %1 %2").arg(e.status).arg(e.reason).trimmed() + "\n";
        if (times && e.firstByte >= 0) text += QString("first bytes after %1\n").arg(seconds(e.firstByte));
        if (times && e.end >= 0) text += QString("ended after %1\n").arg(seconds(e.end));
        if (!e.note.isEmpty()) text += QString("(%1)\n").arg(e.note);
        addHeaders(&text, e.headers);
        if (!e.response.isEmpty()) text += "\n" + QString::fromUtf8(e.response);
        if (!text.endsWith('\n')) text += '\n';
    }
    return text;
}

LlmClient::LlmClient(QObject* parent):
    QObject(parent), m_network(new QNetworkAccessManager(this)), m_retryPause(RETRY_PAUSE)
{
    qRegisterMetaType<LlmReply>();
    m_network->setProxyFactory(new SystemProxy());
    m_timeout.setSingleShot(true);
    m_pause.setSingleShot(true);
    connect(&m_pause, &QTimer::timeout, this, &LlmClient::post);
    connect(&m_timeout, &QTimer::timeout, this, [this]() {
        fail(tr("no answer from the server in %1 s").arg(m_profile.timeout));
    });
}

LlmClient::~LlmClient()
{
    if (m_answer) m_answer->disconnect(this);
}

void LlmClient::setProfile(const LlmProfile& profile)
{
    // the dialect found for a server is of that server
    if (serverOf(profile) != serverOf(m_profile)) {
        m_completionTokens = m_noStreamOptions = m_noTools = false;
        m_replayed = 0;
    }
    m_profile = profile;
}

bool LlmClient::isLocal(const QString& url)
{
    const QString host = QUrl(url).host();
    return host == "localhost" || host.endsWith(".localhost") || QHostAddress(host).isLoopback();
}

bool LlmClient::supportsTls(QString* reason)
{
    if (QSslSocket::supportsSsl()) return true;
    if (reason) {
        *reason = tr("HTTPS is not available: Qt was built for %1, which is not found")
            .arg(QSslSocket::sslLibraryBuildVersionString());
    }
    return false;
}

void LlmClient::send(const LlmRequest& request)
{
    if (m_running) return;
    m_running = true;
    m_request = request;
    m_reply = LlmReply();
    m_log.clear();
    m_attempt = 0;
    // the caller is told of an error as of an answer, after the return
    m_pause.start(0);
}

void LlmClient::stop()
{
    if (m_running) finish(LlmReply::Stopped);
}

void LlmClient::post()
{
    m_line.clear();
    m_whole.clear();
    m_problem.clear();
    m_calls.clear();
    m_thoughts.clear();
    m_streamed = m_ended = false;
    if (m_profile.protocol == LLM_PROTOCOL_REPLAY) {
        replay();
        return;
    }
    QUrl url(m_profile.url);
    if (!url.isValid() || url.host().isEmpty()) {
        fail(tr("the address of the server is not valid: %1").arg(m_profile.url));
        return;
    }
    QString reason;
    if (url.scheme() == "https" && !supportsTls(&reason)) {
        fail(reason);
        return;
    }
    m_key.clear();
    if (!m_profile.key.isEmpty() && (!LlmProfile::readKey(m_profile.key, &m_key) || m_key.isEmpty())) {
        fail(tr("the key %1 cannot be read").arg(LlmProfile::isKeyReference(m_profile.key) ? m_profile.key : QString()));
        return;
    }
    QString path = url.path();
    while (path.endsWith('/')) path.chop(1);
    url.setPath(path + (isChat() ? CHAT_PATH : MESSAGES_PATH));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setHeader(QNetworkRequest::UserAgentHeader, CYBERIADA_APP_NAME);
    if (isChat()) {
        if (!m_key.isEmpty()) request.setRawHeader("Authorization", "Bearer " + m_key.toUtf8());
    } else {
        request.setRawHeader(MESSAGES_VERSION_HEADER, MESSAGES_VERSION);
        if (!m_key.isEmpty()) request.setRawHeader("x-api-key", m_key.toUtf8());
    }
    LlmExchange::Headers headers;
    for (const QByteArray& name: request.rawHeaderList()) headers << qMakePair(name, request.rawHeader(name));
    openExchange(url.toString(), headers);
    m_reply.requests++;
    m_answer = m_network->post(request, QJsonDocument(body()).toJson(QJsonDocument::Compact));
    connect(m_answer, &QNetworkReply::readyRead, this, &LlmClient::read);
    connect(m_answer, &QNetworkReply::finished, this, &LlmClient::replied);
    m_timeout.start(m_profile.timeout * MS_PER_SECOND);
}

void LlmClient::openExchange(const QString& url, const LlmExchange::Headers& headers)
{
    LlmExchange e;
    e.time = QDateTime::currentDateTime();
    e.url = url;
    e.requestHeaders = headers;
    e.request = QJsonDocument(body(true)).toJson(QJsonDocument::Compact);
    m_log << e;
    m_clock.start();
    updateExchange();
}

// what is known of the answer so far, the key masked wherever it stands
void LlmClient::updateExchange()
{
    if (m_log.isEmpty()) return;
    LlmExchange& e = m_log.last();
    if (m_answer) {
        e.status = m_answer->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        e.reason = m_answer->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        e.headers = m_answer->rawHeaderPairs();
    }
    if (m_key.isEmpty()) return;
    const QByteArray key = m_key.toUtf8();
    e.request.replace(key, KEY_MASK);
    e.response.replace(key, KEY_MASK);
    for (QPair<QByteArray, QByteArray>& h: e.requestHeaders) h.second.replace(key, KEY_MASK);
    for (QPair<QByteArray, QByteArray>& h: e.headers) h.second.replace(key, KEY_MASK);
}

QList<LlmExchange> LlmClient::log()
{
    if (m_running) updateExchange();
    return m_log;
}

LlmRequest LlmClient::withoutTools(const LlmRequest& request)
{
    LlmRequest r;
    r.system = request.system + "\n\n" + request.toolNote;
    QMap<QString, QString> names;
    for (const LlmMessage& m: request.messages) {
        LlmMessage t = m;
        t.calls.clear();
        QStringList parts;
        if (!m.text.isEmpty()) parts << m.text;
        for (const LlmCall& c: m.calls) {
            QJsonObject call;
            names.insert(c.id, c.name);
            call.insert("tool", c.name);
            call.insert("arguments", QJsonDocument::fromJson(c.arguments.toUtf8()).object());
            parts << QString(TEXT_CALL).arg(QString::fromUtf8(QJsonDocument(call).toJson(QJsonDocument::Compact)));
        }
        t.text = parts.join("\n\n");
        if (m.role == LLM_ROLE_TOOL) {
            t.role = LLM_ROLE_USER;
            t.text = QString(TEXT_RESULT).arg(names.value(m.callId), m.text);
        }
        r.messages << t;
    }
    return r;
}

QJsonArray LlmClient::tools() const
{
    QJsonArray list;
    for (const LlmTool& t: m_request.tools) {
        QJsonObject o, tool;
        o.insert("name", t.name);
        o.insert("description", t.description);
        o.insert(isChat() ? "parameters" : "input_schema", t.parameters);
        if (isChat()) {
            tool.insert("type", "function");
            tool.insert("function", o);
        }
        list.append(isChat() ? tool : o);
    }
    return list;
}

QJsonArray LlmClient::messages(bool forLog) const
{
    QJsonArray list, calls;
    QString role;
    QJsonArray parts;
    QJsonValue thinking;
    auto close = [&]() {
        if (parts.isEmpty() && calls.isEmpty()) return;
        QJsonObject o;
        o.insert("role", role);
        // a single text goes as a string: every server reads it
        const QJsonObject only = parts.isEmpty() ? QJsonObject() : parts.first().toObject();
        if (parts.isEmpty()) o.insert("content", QJsonValue());
        else o.insert("content", parts.size() == 1 && only.contains("text") ? only.value("text") : QJsonValue(parts));
        if (!calls.isEmpty()) o.insert("tool_calls", calls);
        if (isChat() && thinking.isString()) o.insert("reasoning_content", thinking);
        list.append(o);
        parts = calls = QJsonArray();
        thinking = QJsonValue();
    };
    const LlmRequest request = m_noTools ? withoutTools(m_request) : m_request;
    for (const LlmMessage& m: request.messages) {
        if (m.role == LLM_ROLE_TOOL) {
            QJsonObject result;
            if (isChat()) {
                close();
                role.clear();
                result.insert("role", LLM_ROLE_TOOL);
                result.insert("tool_call_id", m.callId);
                result.insert("content", m.text);
                list.append(result);
                continue;
            }
            // the answers to the calls begin the next message of the user
            if (role != LLM_ROLE_USER) close();
            role = LLM_ROLE_USER;
            result.insert("type", "tool_result");
            result.insert("tool_use_id", m.callId);
            result.insert("content", m.text);
            if (m.failed) result.insert("is_error", true);
            parts.append(result);
            continue;
        }
        if (m.text.isEmpty() && m.pictures.isEmpty() && m.calls.isEmpty()) continue;
        // the roles alternate: a message after a failed one joins it
        if (m.role != role) close();
        role = m.role;
        const bool own = !m_noTools && m.server == serverOf(m_profile);
        if (own && isChat()) thinking = m.thinking;
        if (own && !isChat()) {
            for (const QJsonValue& t: m.thinking.toArray()) parts.append(t);
        }
        for (const LlmPicture& p: m.pictures) {
            const QString data = forLog ? QString("<%1 bytes>").arg(p.data.size()) : QString::fromLatin1(p.data.toBase64());
            QJsonObject part, source;
            if (isChat()) {
                source.insert("url", QString("data:%1;base64,%2").arg(p.type, data));
                part.insert("type", "image_url");
                part.insert("image_url", source);
            } else {
                source.insert("type", "base64");
                source.insert("media_type", p.type);
                source.insert("data", data);
                part.insert("type", "image");
                part.insert("source", source);
            }
            parts.append(part);
        }
        if (!m.text.isEmpty()) {
            QJsonObject text = parts.isEmpty() ? QJsonObject() : parts.last().toObject();
            if (text.contains("text")) {
                text.insert("text", text.value("text").toString() + "\n\n" + m.text);
                parts.replace(parts.size() - 1, text);
            } else {
                text = QJsonObject();
                text.insert("type", "text");
                text.insert("text", m.text);
                parts.append(text);
            }
        }
        for (const LlmCall& c: m.calls) {
            QJsonObject call;
            // what is not an object is refused by every server: the answer to the call tells the problem
            const QJsonObject arguments = QJsonDocument::fromJson(c.arguments.toUtf8()).object();
            call.insert("id", c.id);
            if (isChat()) {
                QJsonObject function;
                function.insert("name", c.name);
                function.insert("arguments", QString::fromUtf8(QJsonDocument(arguments).toJson(QJsonDocument::Compact)));
                call.insert("type", "function");
                call.insert("function", function);
                calls.append(call);
            } else {
                call.insert("type", "tool_use");
                call.insert("name", c.name);
                call.insert("input", arguments);
                parts.append(call);
            }
        }
    }
    close();
    return list;
}

QJsonObject LlmClient::body(bool forLog) const
{
    QJsonObject o;
    QJsonArray list = messages(forLog);
    const QString system = m_noTools ? withoutTools(m_request).system : m_request.system;
    o.insert("model", m_profile.model);
    o.insert("stream", true);
    if (isChat()) {
        QJsonObject first, usage;
        first.insert("role", "system");
        first.insert("content", system);
        if (!system.isEmpty()) list.prepend(first);
        usage.insert("include_usage", true);
        if (!m_noStreamOptions) o.insert("stream_options", usage);
        if (m_profile.maxTokens > 0) {
            o.insert(m_completionTokens ? "max_completion_tokens" : "max_tokens", m_profile.maxTokens);
        }
        if (!m_profile.effort.isEmpty()) o.insert("reasoning_effort", m_profile.effort);
    } else {
        if (!system.isEmpty()) o.insert("system", system);
        o.insert("max_tokens", m_profile.maxTokens > 0 ? m_profile.maxTokens : MESSAGES_TOKENS_DEFAULT);
        if (!m_profile.effort.isEmpty()) {
            QJsonObject output;
            output.insert("effort", m_profile.effort);
            o.insert("output_config", output);
        }
    }
    o.insert("messages", list);
    if (!m_noTools && !m_request.tools.isEmpty()) o.insert("tools", tools());
    return o;
}

void LlmClient::read()
{
    m_timeout.start(m_profile.timeout * MS_PER_SECOND);
    const int status = m_answer->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray bytes = m_answer->readAll();
    LlmExchange& exchange = m_log.last();
    if (exchange.firstByte < 0) exchange.firstByte = m_clock.elapsed();
    exchange.response += bytes;
    if (status < HTTP_OK || status >= HTTP_REDIRECT) {
        m_whole += bytes;
        return;
    }
    m_line += bytes;
    int end;
    // a slot of the text may stop the request
    while (m_running && (end = m_line.indexOf('\n')) >= 0) {
        const QByteArray line = m_line.left(end).trimmed();
        m_line.remove(0, end + 1);
        readLine(line);
    }
}

void LlmClient::readLine(const QByteArray& line)
{
    if (!line.startsWith(STREAM_DATA)) {
        // the names of the events and the comments of a stream, or an answer in one piece
        if (!m_streamed) m_whole += line + '\n';
        return;
    }
    m_streamed = true;
    const QByteArray data = line.mid(int(sizeof(STREAM_DATA) - 1)).trimmed();
    if (data == STREAM_END) {
        m_ended = true;
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isObject()) readEvent(doc.object());
    else if (!data.isEmpty()) m_problem = tr("the answer of the server cannot be read");
}

void LlmClient::readEvent(const QJsonObject& event)
{
    if (event.contains("error") && !event.value("error").isNull()) {
        m_problem = refusalText(QJsonDocument(event).toJson(QJsonDocument::Compact));
        return;
    }
    if (isChat()) {
        readUsage(event.value("usage").toObject());
        const QJsonObject choice = event.value("choices").toArray().first().toObject();
        const QString reason = choice.value("finish_reason").toString();
        if (!reason.isEmpty()) {
            m_ended = true;
            m_reply.truncated = reason == "length";
        }
        const QJsonObject delta = choice.value("delta").toObject();
        addThinking(delta);
        addText(delta.value("content").toString());
        const QJsonArray calls = delta.value("tool_calls").toArray();
        for (const QJsonValue& v: calls) {
            const QJsonObject call = v.toObject(), function = call.value("function").toObject();
            addCall(call.value("index"), call.value("id").toString(), function.value("name").toString(),
                    function.value("arguments").toString());
        }
        return;
    }
    const QString type = event.value("type").toString();
    const QJsonObject delta = event.value("delta").toObject();
    if (type == "message_start") {
        readUsage(event.value("message").toObject().value("usage").toObject());
    } else if (type == "content_block_start") {
        const QJsonObject block = event.value("content_block").toObject();
        const QString kind = block.value("type").toString();
        if (kind == "tool_use") addCall(event.value("index"), block.value("id").toString(), block.value("name").toString(), QString());
        else if (kind.contains("thinking")) m_thoughts.insert(event.value("index").toInt(), block);
        else addText(block.value("text").toString());
    } else if (type == "content_block_delta") {
        addText(delta.value("text").toString());
        addThinking(event);
        if (delta.contains("partial_json")) {
            addCall(event.value("index"), QString(), QString(), delta.value("partial_json").toString());
        }
    } else if (type == "message_delta") {
        readUsage(event.value("usage").toObject());
        m_reply.truncated = delta.value("stop_reason").toString() == "max_tokens";
    } else if (type == "message_stop") {
        m_ended = true;
    }
}

// a server that does not stream answers in one piece
void LlmClient::readWhole(const QByteArray& body)
{
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    readUsage(o.value("usage").toObject());
    if (isChat()) {
        const QJsonObject choice = o.value("choices").toArray().first().toObject();
        m_ended = choice.contains("message");
        m_reply.truncated = choice.value("finish_reason").toString() == "length";
        const QJsonObject message = choice.value("message").toObject();
        addThinking(message);
        addText(message.value("content").toString());
        const QJsonArray calls = message.value("tool_calls").toArray();
        for (int i = 0; i < calls.size(); i++) {
            const QJsonObject call = calls.at(i).toObject(), function = call.value("function").toObject();
            addCall(i, call.value("id").toString(), function.value("name").toString(), function.value("arguments").toString());
        }
        return;
    }
    m_ended = o.value("content").isArray();
    m_reply.truncated = o.value("stop_reason").toString() == "max_tokens";
    const QJsonArray content = o.value("content").toArray();
    for (int i = 0; i < content.size(); i++) {
        const QJsonObject part = content.at(i).toObject();
        const QString kind = part.value("type").toString();
        if (kind.contains("thinking")) m_thoughts.insert(i, part);
        else if (kind == "tool_use") {
            addCall(i, part.value("id").toString(), part.value("name").toString(),
                    QString::fromUtf8(QJsonDocument(part.value("input").toObject()).toJson(QJsonDocument::Compact)));
        } else addText(part.value("text").toString());
    }
}

void LlmClient::addCall(const QJsonValue& index, const QString& id, const QString& name, const QString& arguments)
{
    // a server that leaves the index out sends each call whole or its parts one after another
    int i = index.toInt(-1);
    if (i < 0) i = m_calls.isEmpty() ? 0 : m_calls.lastKey() + (id.isEmpty() && name.isEmpty() ? 0 : 1);
    LlmCall& c = m_calls[i];
    if (!id.isEmpty()) c.id = id;
    if (!name.isEmpty()) c.name = name;
    c.arguments += arguments;
}

void LlmClient::addThinking(const QJsonObject& event)
{
    if (isChat()) {
        const QString text = event.value("reasoning_content").toString();
        if (!text.isEmpty()) m_reply.thinking = m_reply.thinking.toString() + text;
        return;
    }
    const QJsonObject delta = event.value("delta").toObject();
    if (!m_thoughts.contains(event.value("index").toInt())) return;
    QJsonObject& block = m_thoughts[event.value("index").toInt()];
    for (const char* const field: {"thinking", "signature"}) {
        const QLatin1String name(field);
        if (delta.contains(name)) block.insert(name, block.value(name).toString() + delta.value(name).toString());
    }
}

void LlmClient::readTextCalls()
{
    static const QRegularExpression pattern(TEXT_CALL_PATTERN, QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator i = pattern.globalMatch(m_reply.text);
    while (i.hasNext()) {
        const QString text = i.next().captured(1);
        const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
        LlmCall call;
        call.name = o.value("tool").toString();
        // what cannot be read goes as it is: the answer to the call tells the problem
        call.arguments = o.isEmpty() ? text : QString::fromUtf8(QJsonDocument(o.value("arguments").toObject())
                                                                .toJson(QJsonDocument::Compact));
        m_reply.calls << call;
    }
    m_reply.text = m_reply.text.remove(pattern).trimmed();
}

void LlmClient::readUsage(const QJsonObject& usage)
{
    if (usage.isEmpty()) return;
    if (isChat()) {
        m_reply.inputTokens = usage.value("prompt_tokens").toInt(m_reply.inputTokens);
        m_reply.outputTokens = usage.value("completion_tokens").toInt(m_reply.outputTokens);
        // the two names the servers have for it
        m_reply.cachedTokens = usage.value("prompt_tokens_details").toObject().value("cached_tokens")
            .toInt(usage.value("prompt_cache_hit_tokens").toInt(m_reply.cachedTokens));
        return;
    }
    // the parts read from a cache are told apart
    if (usage.contains("input_tokens")) {
        m_reply.inputTokens = usage.value("input_tokens").toInt() +
            usage.value("cache_creation_input_tokens").toInt() + usage.value("cache_read_input_tokens").toInt();
        m_reply.cachedTokens = usage.value("cache_read_input_tokens").toInt();
    }
    m_reply.outputTokens = usage.value("output_tokens").toInt(m_reply.outputTokens);
}

void LlmClient::addText(const QString& text)
{
    if (text.isEmpty()) return;
    m_reply.text += text;
    emit textReceived(text);
}

bool LlmClient::adapt(const QString& refusal)
{
    if (!m_noTools && !m_request.tools.isEmpty() && refusal.contains("tool", Qt::CaseInsensitive) &&
        !tellsTooLong(refusal)) {
        m_noTools = true;
        return true;
    }
    if (!isChat()) return false;
    if (!m_completionTokens && m_profile.maxTokens > 0 && refusal.contains("max_completion_tokens")) {
        m_completionTokens = true;
        return true;
    }
    if (!m_noStreamOptions && refusal.contains("stream_options")) {
        m_noStreamOptions = true;
        return true;
    }
    return false;
}

void LlmClient::replied()
{
    if (m_answer->bytesAvailable()) read();
    if (!m_running) return;
    m_log.last().end = m_clock.elapsed();
    updateExchange();
    const int status = m_answer->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (!status) {
        fail(tr("no connection to the server: %1").arg(m_answer->errorString()));
        return;
    }
    if (status < HTTP_OK || status >= HTTP_REDIRECT) {
        const QString text = refusalText(m_whole);
        const bool asked = status == HTTP_BAD_REQUEST || status == HTTP_UNPROCESSABLE;
        // a gateway without a model that takes tools tells it as not found
        if ((asked || status == HTTP_NOT_FOUND) && adapt(QString::fromUtf8(m_whole))) {
            m_answer->deleteLater();
            m_answer = nullptr;
            post();
            return;
        }
        if ((status == HTTP_TOO_MANY || status >= HTTP_SERVER_ERROR) && ++m_attempt < SEND_ATTEMPTS) {
            bool ok = false;
            const double after = m_answer->rawHeader("Retry-After").toDouble(&ok);
            const int pause = ok && after >= 0 ? int(qMin(after, double(RETRY_AFTER_LIMIT)) * MS_PER_SECOND)
                                               : m_retryPause << (m_attempt - 1);
            m_answer->deleteLater();
            m_answer = nullptr;
            m_timeout.stop();
            m_pause.start(pause);
            return;
        }
        m_reply.tooLong = status == HTTP_TOO_LARGE || (asked && tellsTooLong(QString::fromUtf8(m_whole)));
        fail(tr("the server refused the request (%1): %2").arg(status).arg(text));
        return;
    }
    if (!m_line.isEmpty()) {
        const QByteArray last = m_line.trimmed();
        m_line.clear();
        readLine(last);
    }
    if (m_running && !m_streamed) readWhole(m_whole);
    if (!m_running) return;
    if (!m_problem.isEmpty()) {
        m_reply.tooLong = tellsTooLong(m_problem);
        fail(m_problem);
    } else if (m_answer->error() != QNetworkReply::NoError) {
        fail(tr("the connection was lost: %1").arg(m_answer->errorString()));
    } else if (!m_ended) {
        fail(m_streamed ? tr("the answer of the server ended early") : tr("the answer of the server cannot be read"));
    } else {
        finish(LlmReply::Done);
    }
}

// the answers of the file one after another, for the tests (docs/TESTING.md): a text or an object
// with text, calls, error, too_long, truncated, input, output; a call is {"name", "arguments"}
void LlmClient::replay()
{
    QFile file(m_profile.url);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(tr("the file of the answers cannot be read: %1").arg(m_profile.url));
        return;
    }
    const QJsonArray answers = QJsonDocument::fromJson(file.readAll()).array();
    if (m_replayed >= answers.size()) {
        fail(tr("the file of the answers has no more of them"));
        return;
    }
    const QJsonValue answer = answers.at(m_replayed++);
    const QJsonObject o = answer.toObject();
    openExchange(m_profile.url, LlmExchange::Headers());
    m_log.last().response = answer.isString() ? answer.toString().toUtf8() : QJsonDocument(o).toJson(QJsonDocument::Compact);
    m_reply.requests++;
    m_reply.inputTokens = o.value("input").toInt();
    m_reply.cachedTokens = o.value("cached").toInt();
    m_reply.outputTokens = o.value("output").toInt();
    m_reply.tooLong = o.value("too_long").toBool();
    m_reply.truncated = o.value("truncated").toBool();
    addText(answer.isString() ? answer.toString() : o.value("text").toString());
    if (!m_running) return;
    const QJsonArray calls = o.value("calls").toArray();
    for (int i = 0; i < calls.size(); i++) {
        const QJsonObject call = calls.at(i).toObject();
        addCall(i, QString(), call.value("name").toString(),
                QString::fromUtf8(QJsonDocument(call.value("arguments").toObject()).toJson(QJsonDocument::Compact)));
    }
    if (o.contains("error")) fail(o.value("error").toString());
    else finish(LlmReply::Done);
}

void LlmClient::fail(const QString& error)
{
    m_reply.error = error;
    // a server may repeat the key in its refusal
    if (!m_key.isEmpty()) m_reply.error.replace(m_key, KEY_MASK);
    finish(LlmReply::Failed);
}

void LlmClient::finish(LlmReply::State state)
{
    m_timeout.stop();
    m_pause.stop();
    if (!m_log.isEmpty()) {
        updateExchange();
        if (m_log.last().end < 0) m_log.last().end = m_clock.elapsed();
        m_log.last().note = state == LlmReply::Stopped ? tr("stopped by the user") : m_reply.error;
    }
    m_key.clear();
    if (m_answer) {
        QNetworkReply* answer = m_answer;
        m_answer = nullptr;
        answer->disconnect(this);
        answer->abort();
        answer->deleteLater();
    }
    m_running = false;
    m_reply.state = state;
    if (state == LlmReply::Done) {
        for (const LlmCall& c: m_calls) m_reply.calls << c;
        if (m_noTools && !m_request.tools.isEmpty()) readTextCalls();
        for (int i = 0; i < m_reply.calls.size(); i++) {
            // a server that names no call: unique in the dialog
            if (m_reply.calls.at(i).id.isEmpty()) m_reply.calls[i].id = "call_" + QUuid::createUuid().toString(QUuid::Id128);
        }
        QJsonArray thoughts;
        for (const QJsonObject& t: m_thoughts) thoughts.append(t);
        if (!thoughts.isEmpty()) m_reply.thinking = thoughts;
    }
    emit finished(m_reply);
}
