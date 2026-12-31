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

#ifndef PLUGIN_CONTEXT_H
#define PLUGIN_CONTEXT_H

#include <QJsonValue>
#include <QList>
#include <QObject>

#include "assistant_tools.h"
#include "plugin_runner.h"

class PluginSession;

// what the user gives to a run (docs/PLUGIN-API.md, The model and the context)
struct PluginContextChoice {
    QList<AssistantItem>  items;
    // the folder of CYBERIADA.md, empty for a constructed context
    QString               project;
    // of a session with edits
    AssistantDialog::Mode mode = AssistantDialog::Review;
};

// the context of one run: its files for request.json, the answers to context/* and document/* of a
// session. The tools are those of the assistant, over a dialog without messages of a user
class PluginContext : public QObject {
    Q_OBJECT

public:
    PluginContext(AssistantSource* source, const PluginContextChoice& choice, QObject* parent = nullptr);

    // the block of request.json without the files, which the runner puts into the run dir
    QJsonObject block() const;
    bool        files(QList<PluginContextFile>* list, QString* error);
    // the requests of the session are answered here; its edits when edits is set (EDIT-PLUG-71)
    void        attach(PluginSession* session, bool edits);

    // the document of an open proposal and what it would be
    bool        preview(const QJsonValue& id, AssistantDocument* document, DocumentEdit* edit, QString* error);

signals:
    // a line for the output tab: what an edit changes
    void        logged(const QString& text);

private slots:
    void        slotRequest(const QJsonValue& id, const QString& method, const QJsonObject& params);
    void        slotDecided(const QJsonValue& id, bool accepted);

private:
    struct Proposal {
        QJsonValue id;
        int        call;
    };

    QJsonObject list() const;
    void        edit(const QJsonValue& id, const QString& name, const QJsonObject& params);
    void        replyApplied(const QJsonValue& id, const AssistantCall& call);
    QString     roleOf(const AssistantItem& item, const QString& kind) const;
    // the name of the document the path or the name is of, itself when there is none
    QString     nameOf(const QString& path) const;
    QList<AssistantCall>& calls() { return m_dialog.messages.first().calls; }

    AssistantSource*      m_source;
    AssistantTools        m_tools;
    AssistantDialog       m_dialog;
    PluginSession*        m_session = nullptr;
    bool                  m_edits = false;
    QList<Proposal>       m_open;
};

#endif
