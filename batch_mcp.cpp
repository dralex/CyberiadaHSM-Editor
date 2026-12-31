/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The MCP mode: the editor without a window as a server of tools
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
#include <QFileInfo>
#include <cstdio>
#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#define dup _dup
#define dup2 _dup2
#define fdopen _fdopen
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "batch_driver.h"
#include "batch_mcp.h"
#include "main.h"
#include "cyberiada_constants.h"
#include "mcp_server.h"
#include "plugin_context.h"
#include "smeditor_window.h"

namespace {

class WindowDocuments: public McpDocuments {
public:
    explicit WindowDocuments(CyberiadaSMEditorWindow* window): m_window(window) {}
    bool finish(const QString& path, bool save, QString* error) override
    {
        return m_window->closeEdited(path, save, error);
    }

private:
    CyberiadaSMEditorWindow* m_window;
};

} // namespace

int runMcpMode(CyberiadaSMEditorApplication& app, const QStringList& files, bool edits)
{
    // the messages have the stream alone: a print of anything else goes to stderr
    const int stream = dup(fileno(stdout));
    dup2(fileno(stderr), fileno(stdout));
#ifdef Q_OS_WIN
    // a line ends with LF alone
    _setmode(stream, _O_BINARY);
#endif
    FILE* out = fdopen(stream, "wb");
    if (!out) return batchInternalError;
    app.setProperty("keepView", true);
    CyberiadaSMEditorWindow window;
    PluginContextChoice choice;
    QString error;
    QStringList paths = files;
    for (int i = 0; i < paths.size(); i++) {
        if (QFileInfo(paths.at(i)).isDir()) paths[i] = QDir(paths.at(i)).filePath(PROJECT_FILE);
    }
    if (paths.isEmpty() || !window.setPluginContext(paths, "direct", &error)) {
        fprintf(stderr, "%s\n", paths.isEmpty() ? "--mcp needs the documents or the CYBERIADA.md of a project" : qPrintable(error));
        return batchUsageError;
    }
    AssistantDialog dialog;
    dialog.mode = edits ? AssistantDialog::Direct : AssistantDialog::Ask;
    for (const QString& path: paths) {
        if (QFileInfo(path).fileName() == PROJECT_FILE) dialog.project = QFileInfo(path).absolutePath();
    }
    const QList<AssistantItem> items = window.contextItems();
    for (const AssistantItem& i: items) dialog.addItem(i);

    WindowDocuments documents(&window);
    McpServer server(window.assistantSource(), &documents, dialog);
    StdinReader reader;
    QObject::connect(&reader, &StdinReader::lineRead, &server, &McpServer::receive);
    QObject::connect(&reader, &QThread::finished, &app, &QCoreApplication::quit);
    QObject::connect(&server, &McpServer::send, &app, [out](const QByteArray& line) {
        fwrite(line.constData(), 1, size_t(line.size()), out);
        fflush(out);
    });
    reader.start();
    app.exec();
    reader.wait();
    fclose(out);
    return batchOK;
}
