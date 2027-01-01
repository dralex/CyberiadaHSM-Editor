/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Plugin Context: the documents and the edits a run of a plugin has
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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

#include "cyberiada_constants.h"
#include "plugin_context.h"
#include "plugin_session.h"

#define KIND_CONSTRUCTED "constructed"
#define KIND_PROJECT     "project"

PluginContext::PluginContext(AssistantSource* source, const PluginContextChoice& choice, QObject* parent):
    QObject(parent), m_source(source), m_tools(source, false)
{
    m_dialog.mode = choice.mode;
    m_dialog.project = choice.project;
    for (const AssistantItem& i: choice.items) m_dialog.addItem(i);
    // the calls of the plugin are kept in one answer
    m_dialog.messages << AssistantMessage();
}

QJsonObject PluginContext::block() const
{
    QJsonObject o;
    o.insert("kind", m_dialog.project.isEmpty() ? KIND_CONSTRUCTED : KIND_PROJECT);
    o.insert("project", m_dialog.project);
    return o;
}

QString PluginContext::roleOf(const AssistantItem& item, const QString& kind) const
{
    if (item.kind == AssistantItem::File && !m_dialog.project.isEmpty()) {
        const QList<AssistantFile> files = m_source->files(m_dialog.project);
        for (const AssistantFile& f: files) {
            if (f.path == item.path) return f.role;
        }
    }
    if (kind == "diagram") return "program";
    return kind == "text" ? QString("file") : kind;
}

bool PluginContext::files(QList<PluginContextFile>* list, QString* error)
{
    const QList<AssistantItem> context = m_dialog.context();
    for (AssistantItem i: context) {
        // the list of a project is asked by context/list, its folder is in the block
        if (i.kind == AssistantItem::Project) continue;
        PluginContextFile file;
        AssistantContent content;
        if (!m_source->read(&i, &content, error)) return false;
        file.suffix = QFileInfo(i.path).suffix();
        if (content.isDocument()) {
            // the document with the edits not saved
            AssistantDocument document;
            if (!m_source->document(i, &document, error)) return false;
            file.data = QByteArray(document.buffer.data(), int(document.buffer.size()));
            if (content.kind == "diagram") file.text = content.text;
            if (content.kind != "text") file.suffix = "graphml";
        } else if (content.kind == "picture") {
            file.data = content.picture.data;
        } else {
            file.data = content.text.toUtf8();
            file.suffix = content.kind == "dialog" ? "md" : "txt";
        }
        if (file.suffix.isEmpty()) file.suffix = "txt";
        file.entry.insert("role", roleOf(i, content.kind));
        file.entry.insert("name", i.kind == AssistantItem::File ? m_dialog.nameOf(i) : i.title);
        file.entry.insert("path", i.path);
        *list << file;
    }
    return true;
}

void PluginContext::attach(PluginSession* session, bool edits)
{
    m_session = session;
    m_edits = edits;
    session->serveDocuments(edits);
    connect(session, &PluginSession::documentRequested, this, &PluginContext::slotRequest);
    connect(session, &PluginSession::proposalDecided, this, &PluginContext::slotDecided);
}

QString PluginContext::nameOf(const QString& path) const
{
    const QList<AssistantItem> context = m_dialog.context();
    const QString file = QDir::cleanPath(path);
    for (const AssistantItem& i: context) {
        if (i.kind == AssistantItem::File && !i.path.isEmpty() && i.path == file) return m_dialog.nameOf(i);
    }
    if (!m_dialog.project.isEmpty()) {
        const QList<AssistantFile> files = m_source->files(m_dialog.project);
        for (const AssistantFile& f: files) {
            if (f.path == file) return f.name;
        }
    }
    return path;
}

QJsonObject PluginContext::list() const
{
    QJsonObject o = block();
    QJsonArray items, files;
    const QList<AssistantItem> context = m_dialog.context();
    for (AssistantItem i: context) {
        AssistantContent content;
        QString error;
        if (i.kind == AssistantItem::Project || !m_source->read(&i, &content, &error)) continue;
        QJsonObject item;
        item.insert("role", roleOf(i, content.kind));
        item.insert("name", i.kind == AssistantItem::File ? m_dialog.nameOf(i) : i.title);
        item.insert("path", i.path);
        items << item;
    }
    o.insert("items", items);
    if (!m_dialog.project.isEmpty()) {
        const QList<AssistantFile> project = m_source->files(m_dialog.project);
        for (const AssistantFile& f: project) {
            QJsonObject file;
            file.insert("role", f.role);
            file.insert("name", f.name);
            file.insert("path", f.path);
            file.insert("description", f.description);
            files << file;
        }
        o.insert("files", files);
    }
    return o;
}

void PluginContext::slotRequest(const QJsonValue& id, const QString& method, const QJsonObject& params)
{
    if (method == "context/list") {
        m_session->reply(id, list());
        return;
    }
    const QString name = nameOf(params.value("path").toString());
    if (method == "document/edit" && m_edits) {
        edit(id, name, params);
        return;
    }
    AssistantItem item;
    AssistantDocument document;
    QJsonObject result;
    QString error;
    if (!m_tools.find(m_dialog, name, &item, &error)) {
        m_session->replyError(id, JSONRPC_INVALID_PARAMS, error);
        return;
    }
    if (method == "context/read") {
        if (m_source->document(item, &document, &error)) {
            if (document.content.isDocument()) {
                result.insert("kind", document.content.kind);
                result.insert("text", document.content.text);
                result.insert("revision", document.revision());
            } else {
                error = "a picture has no text, its file is in request.json";
            }
        }
    } else if (method == "document/check") {
        result.insert("findings", m_source->findings(item, &error));
    } else if (method == "document/interface") {
        result.insert("text", m_source->programInterface(item, nullptr, &error));
    } else {
        m_session->replyError(id, JSONRPC_METHOD_NOT_FOUND, QString("unknown method %1").arg(method));
        return;
    }
    if (error.isEmpty()) m_session->reply(id, result);
    else m_session->replyError(id, JSONRPC_SERVER_ERROR, error);
}

void PluginContext::edit(const QJsonValue& id, const QString& name, const QJsonObject& params)
{
    QJsonObject arguments = params;
    arguments.remove("path");
    arguments.insert("document", name);
    AssistantCall call;
    call.name = ASSISTANT_TOOL_EDIT;
    call.arguments = QString::fromUtf8(QJsonDocument(arguments).toJson(QJsonDocument::Compact));
    m_tools.run(&m_dialog, &call);
    if (call.state == AssistantCall::Failed) {
        m_session->replyError(id, JSONRPC_SERVER_ERROR, call.text);
        return;
    }
    emit logged(call.title + "\n" + call.text);
    calls() << call;
    if (call.state == AssistantCall::Applied) {
        replyApplied(id, call);
        return;
    }
    // the proposals this one took the place of
    for (int i = m_open.size() - 1; i >= 0; i--) {
        if (calls().at(m_open.at(i).call).state != AssistantCall::Replaced) continue;
        const QJsonValue old = m_open.takeAt(i).id;
        m_session->withdraw(old);
        m_session->replyError(old, JSONRPC_REFUSED, "a later edit of the document took its place");
    }
    Proposal proposal;
    proposal.id = id;
    proposal.call = calls().size() - 1;
    m_open << proposal;
    m_session->propose(id, call.title);
}

void PluginContext::replyApplied(const QJsonValue& id, const AssistantCall& call)
{
    QJsonObject result;
    result.insert("revision", call.result);
    result.insert("text", call.text);
    m_session->reply(id, result);
}

void PluginContext::slotDecided(const QJsonValue& id, bool accepted)
{
    for (int i = 0; i < m_open.size(); i++) {
        if (m_open.at(i).id != id) continue;
        AssistantCall& call = calls()[m_open.takeAt(i).call];
        QString error;
        if (!accepted) {
            call.state = AssistantCall::Rejected;
            m_session->replyError(id, JSONRPC_REFUSED, "the user rejected the edit");
        } else if (m_tools.apply(&m_dialog, &call, &error)) {
            replyApplied(id, call);
        } else {
            call.state = AssistantCall::Failed;
            emit logged(error);
            m_session->replyError(id, JSONRPC_SERVER_ERROR, error);
        }
        return;
    }
}

bool PluginContext::preview(const QJsonValue& id, AssistantDocument* document, DocumentEdit* edit, QString* error)
{
    for (const Proposal& p: m_open) {
        if (p.id == id) return m_tools.preview(m_dialog, calls().at(p.call), document, edit, error);
    }
    *error = tr("there is no proposal to show");
    return false;
}
