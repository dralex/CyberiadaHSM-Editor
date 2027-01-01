/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The MCP server: the tools of the assistant for other programs over stdin and stdout
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <iostream>
#include <string>

#include "cyberiada_constants.h"
#include "mcp_server.h"
#include "version.h"

#define MCP_VERSION             "2026-07-28"
#define MCP_META                "_meta"
#define MCP_PREFIX              "io.modelcontextprotocol/"
#define MCP_UNSUPPORTED_VERSION (-32022)
// the tools and the instructions do not change while the server runs
#define MCP_TTL_MS              3600000

namespace {

// with initialize, the latest first
QStringList legacyVersions()
{
    return QStringList() << "2025-11-25" << "2025-06-18" << "2024-11-05";
}

// a client may not pass the instructions to its model: a description is enough to call the tool
QString description(const LlmTool& tool)
{
    if (tool.name == ASSISTANT_TOOL_READ) {
        return tool.description + " A state machine diagram comes as CyberiadaML-Text: a line is an element, the indent is the nesting.";
    }
    if (tool.name == ASSISTANT_TOOL_CREATE) return tool.description + " Its file is written at once.";
    if (tool.name != ASSISTANT_TOOL_EDIT) return tool.description;
    return "Changes a document by a list of operations and writes its file at once. Give the revision of the last `read`. "
        "The operations are applied in the order, all or none.\n\n" + AssistantContext::operations();
}

} // namespace

McpServer::McpServer(AssistantSource* source, McpDocuments* documents, const AssistantDialog& dialog, QObject* parent):
    QObject(parent), m_tools(source), m_documents(documents), m_dialog(dialog)
{
    connect(&m_channel, &PluginChannel::send, this, [this](const QByteArray& line, const QJsonObject&) { emit send(line); });
    connect(&m_channel, &PluginChannel::requestReceived, this,
            [this](const QJsonValue& id, const QString& method, const QJsonValue& params) {
                request(id, method, params.toObject());
            });
    // a notification needs nothing: a call is answered before the next line is read
    connect(&m_channel, &PluginChannel::text, this, [this](const QString& line) {
        if (line.trimmed().isEmpty()) return;
        QJsonParseError error;
        QJsonDocument::fromJson(line.toUtf8(), &error);
        const bool parsed = error.error == QJsonParseError::NoError;
        m_channel.replyError(QJsonValue(), parsed ? JSONRPC_INVALID_REQUEST : JSONRPC_PARSE_ERROR,
                             parsed ? QString("not a request") : error.errorString());
    });
}

void McpServer::receive(const QString& line)
{
    m_channel.receive(line);
}

QJsonObject McpServer::serverInfo() const
{
    QJsonObject info;
    info.insert("name", CYBERIADA_PACKAGE);
    info.insert("title", CYBERIADA_APP_NAME);
    info.insert("version", CYBERIADA_VERSION);
    return info;
}

QString McpServer::instructions() const
{
    QString text = AssistantContext::serverInstructions(m_dialog.mode == AssistantDialog::Direct, !m_dialog.project.isEmpty());
    QStringList names;
    const QList<AssistantItem> context = m_dialog.context();
    for (const AssistantItem& i: context) {
        if (i.kind == AssistantItem::File) names << m_dialog.nameOf(i);
    }
    text += "\n\nThe documents: " + names.join(", ") + (m_dialog.project.isEmpty() ? "." : "; `list` gives the others.");
    return text;
}

void McpServer::reply(const QJsonValue& id, QJsonObject result, bool modern)
{
    if (modern) {
        QJsonObject meta;
        meta.insert(MCP_PREFIX "serverInfo", serverInfo());
        result.insert("resultType", "complete");
        result.insert(MCP_META, meta);
    }
    m_channel.reply(id, result);
}

void McpServer::request(const QJsonValue& id, const QString& method, const QJsonObject& params)
{
    QJsonObject capabilities;
    capabilities.insert("tools", QJsonObject());
    if (method == "initialize") {
        m_legacy = true;
        const QString asked = params.value("protocolVersion").toString();
        QJsonObject result;
        result.insert("protocolVersion", legacyVersions().contains(asked) ? asked : legacyVersions().first());
        result.insert("capabilities", capabilities);
        result.insert("serverInfo", serverInfo());
        result.insert("instructions", instructions());
        reply(id, result, false);
        return;
    }
    const QJsonObject meta = params.value(MCP_META).toObject();
    const bool modern = meta.contains(MCP_PREFIX "protocolVersion");
    if (modern) {
        const QString asked = meta.value(MCP_PREFIX "protocolVersion").toString();
        if (asked != MCP_VERSION) {
            QJsonObject data;
            data.insert("supported", QJsonArray() << MCP_VERSION);
            data.insert("requested", asked);
            m_channel.replyError(id, MCP_UNSUPPORTED_VERSION, "Unsupported protocol version", data);
            return;
        }
        if (!meta.value(MCP_PREFIX "clientCapabilities").isObject()) {
            m_channel.replyError(id, JSONRPC_INVALID_PARAMS, "no " MCP_PREFIX "clientCapabilities in _meta");
            return;
        }
    } else if (!m_legacy) {
        m_channel.replyError(id, JSONRPC_INVALID_PARAMS, "no " MCP_PREFIX "protocolVersion in _meta and no initialize before");
        return;
    }
    if (method == "tools/list") {
        QJsonArray list;
        const QList<LlmTool> tools = AssistantTools::tools(m_dialog.mode, !m_dialog.project.isEmpty());
        for (const LlmTool& t: tools) {
            QJsonObject tool;
            tool.insert("name", t.name);
            tool.insert("description", description(t));
            tool.insert("inputSchema", t.parameters);
            QJsonObject hints;
            hints.insert("readOnlyHint", t.name != ASSISTANT_TOOL_EDIT && t.name != ASSISTANT_TOOL_CREATE);
            hints.insert("openWorldHint", false);
            tool.insert("annotations", hints);
            list << tool;
        }
        QJsonObject result;
        result.insert("tools", list);
        if (modern) {
            result.insert("ttlMs", MCP_TTL_MS);
            result.insert("cacheScope", "private");
        }
        reply(id, result, modern);
    } else if (method == "tools/call") {
        call(id, params, modern);
    } else if (method == "server/discover" && modern) {
        QJsonObject result;
        result.insert("supportedVersions", QJsonArray() << MCP_VERSION);
        result.insert("capabilities", capabilities);
        result.insert("instructions", instructions());
        result.insert("ttlMs", MCP_TTL_MS);
        result.insert("cacheScope", "private");
        reply(id, result, true);
    } else if (method == "ping" && !modern) {
        reply(id, QJsonObject(), false);
    } else {
        m_channel.replyError(id, JSONRPC_METHOD_NOT_FOUND, QString("unknown method %1").arg(method));
    }
}

void McpServer::call(const QJsonValue& id, const QJsonObject& params, bool modern)
{
    AssistantCall c;
    c.name = params.value("name").toString();
    c.arguments = QString::fromUtf8(QJsonDocument(params.value("arguments").toObject()).toJson(QJsonDocument::Compact));
    bool known = false;
    const QList<LlmTool> tools = AssistantTools::tools(m_dialog.mode, !m_dialog.project.isEmpty());
    for (const LlmTool& t: tools) known = known || t.name == c.name;
    if (!known) {
        m_channel.replyError(id, JSONRPC_INVALID_PARAMS, QString("Unknown tool: %1").arg(c.name));
        return;
    }
    m_tools.run(&m_dialog, &c);
    QString text = c.sentText(), error;
    bool failed = c.state == AssistantCall::Failed;
    if (c.isEdit() && !m_documents->finish(c.path, c.state == AssistantCall::Applied, &error)) {
        failed = true;
        text = "The edit is not saved: " + error;
    }
    QJsonObject part, result;
    part.insert("type", "text");
    part.insert("text", text);
    result.insert("content", QJsonArray() << part);
    result.insert("isError", failed);
    reply(id, result, modern);
}

void StdinReader::run()
{
    std::string line;
    while (std::getline(std::cin, line)) emit lineRead(QString::fromStdString(line));
}
