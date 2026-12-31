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

#ifndef MCP_SERVER_H
#define MCP_SERVER_H

#include <QThread>

#include "assistant_tools.h"
#include "plugin_channel.h"

// the documents of a server and where an edit goes: without a user it is written to the file
class McpDocuments {
public:
    virtual ~McpDocuments() {}
    // the end of an edit, made or refused: nothing stays open, the file is the document
    virtual bool finish(const QString& path, bool save, QString* error) = 0;
};

// the Model Context Protocol, https://modelcontextprotocol.io/specification: the revision without a
// handshake, each request with its version, and those that begin with initialize
class McpServer: public QObject {
Q_OBJECT
public:
    // the items and the project of the dialog are the scope; its mode Direct allows the edits
    McpServer(AssistantSource* source, McpDocuments* documents, const AssistantDialog& dialog, QObject* parent = nullptr);

    // a line of stdin
    void            receive(const QString& line);

signals:
    void            send(const QByteArray& line);

private:
    void            request(const QJsonValue& id, const QString& method, const QJsonObject& params);
    void            call(const QJsonValue& id, const QJsonObject& params, bool modern);
    void            reply(const QJsonValue& id, QJsonObject result, bool modern);
    QJsonObject     serverInfo() const;
    QString         instructions() const;

    AssistantTools  m_tools;
    McpDocuments*   m_documents;
    AssistantDialog m_dialog;
    PluginChannel   m_channel;
    bool            m_legacy = false;    // initialize was sent
};

// reads the lines of stdin; Windows has no notifier for a pipe
class StdinReader: public QThread {
Q_OBJECT
signals:
    void            lineRead(const QString& line);

protected:
    void            run() override;
};

#endif
