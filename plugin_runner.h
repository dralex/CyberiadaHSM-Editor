/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Plugin Runner: one run of a plugin action (docs/PLUGINS.md, The run)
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

#ifndef PLUGIN_RUNNER_H
#define PLUGIN_RUNNER_H

#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPair>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <string>

#include "llm_usage.h"
#include "plugin_registry.h"
#include "plugin_values.h"

class QTemporaryDir;
class QTextDecoder;
class PluginSession;

// an item of the context, a file of the run dir (docs/PLUGIN-API.md, The model and the context)
struct PluginContextFile {
    // its role, name and path; the runner adds the files
    QJsonObject entry;
    QByteArray data;
    QString suffix;
    // of a state machine diagram: in CyberiadaML-Text
    QString text;
};

// what the window hands to a run: the document as it is now
struct PluginRunContext {
    std::string input;
    // empty for an untitled document
    QString documentPath;
    // the saved format: cyberiada, yed-ostranna, yed-berloga or lapki
    QString documentFormat;
    bool modified = false;
    QList<QPair<QString, QString> > meta;
    QStringList selection;
    // a text tab: the input is the text in UTF-8, the files take the mode's extension
    // (".md"); a diagram is input.graphml (EDIT-PLUG-57)
    bool text = false;
    QString extension;
    // the llm block of request.json, empty without a model profile (EDIT-LLM-21)
    QJsonObject llm;
    // the context block, empty for an action without one (EDIT-PLUG-70)
    QJsonObject documents;
    QList<PluginContextFile> files;
};

struct PluginDiagnostic {
    // error, warning or info
    QString severity;
    QString message;
    QString rule;
    QString element;
    int line = 0;
    // from 1 in the line; 0 without one (EDIT-MD-8)
    int column = 0;
    // false when the document has no such element (set by the window)
    bool linked = true;
    // absolute, of a finding of another file than the document's (EDIT-PROJ-6); a plugin gives none
    QString file;
    // the name a fix of the finding takes (EDIT-PROJ-19); a plugin gives none
    QString subject;
};

// what became of a metainformation key the action declares (EDIT-PLUG-34)
struct PluginMetaNote {
    enum Kind {
        metaSet = 0,
        metaKept,
        metaSkipped,
        // a line of the constants of the data, written or left in a read-only program (EDIT-PROJ-19)
        constantWritten,
        constantSkipped
    };

    Kind kind = metaSet;
    QString key;
    // set: the declared value; kept: the present one; a constant: its literal
    QString value;
    // kept: the declared value; a constant: its source, k = 4.883 mV
    QString declared;
};

struct PluginFileChange {
    // relative to the outdir
    QString path;
    bool isNew = true;
};

// a document the plugin lists in ${open} (EDIT-PLUG-65)
struct PluginOpenFile {
    // absolute and clean: a relative line taken against the outdir
    QString path;
    // set by the window: its tab, -1 when it did not open, and why
    int tab = -1;
    QString error;
};

struct PluginResult {
    enum State {
        stateDone = 0,
        stateFailed,
        stateCancelled
    };

    State state = stateFailed;
    bool started = false;
    // -1 when the plugin never exited normally
    int exitCode = -1;
    QString error;
    QString stdoutText;
    QStringList stderrTail;
    // the declared metainformation, filled by the window before the run
    QList<PluginMetaNote> metaNotes;
    // replace, new-document: the output re-encoded as Cyberiada 1.0, or the text in
    // UTF-8; diff: the base as written, empty for an empty document
    std::string document;
    QList<PluginDiagnostic> diagnostics;
    QList<PluginFileChange> files;
    QList<PluginOpenFile> openFiles;
    // what the plugin says it asked of the models (EDIT-PLUG-73)
    QList<LlmUsageRow> usage;
    // the directories a dump prints by name, never as paths (EDIT-PLUG-28)
    QString runDir;
    QString pluginDir;
    QString documentDir;
    // the outdir of the files, absolute: a listed file opens on a click
    QString outdir;
    // set by the window when the result is applied
    bool changed = false;
    int tab = -1;
};

// the argv after the variables: the arguments and the files to write
struct PluginExpansion {
    QStringList arguments;
    // run dir file name -> value, for ${param-file:x}
    QMap<QString, QString> parameterFiles;
    bool usesRequest = false;
};

class PluginRunner: public QObject {
    Q_OBJECT
public:
    PluginRunner(const PluginEntry& plugin, const QString& actionId, const PluginValues& values,
                 const PluginRunContext& context, QObject* parent = nullptr);
    ~PluginRunner();

    const PluginEntry&   plugin() const { return entry; }
    const PluginAction&  action() const;
    const PluginValues&  values() const { return runValues; }
    const PluginResult&  result() const { return res; }
    // what the run started from: a diff result compares its output with the input
    const PluginRunContext& runContext() const { return context; }
    // the window completes the result when it applies it
    PluginResult*        mutableResult() { return &res; }
    bool                 isFinished() const { return finishedFlag; }
    qint64               elapsedMs() const;

    // stages the run dir and starts the process; a staging failure finishes at once
    void                 start();
    // terminate, then kill after the grace period (EDIT-PLUG-20)
    void                 cancel();
    // kill at once and wait: the document or the editor is closing; a session
    // first gets its shutdown and the grace (EDIT-PLUG-45)
    void                 abort();

    // the session of a session action, else nullptr (docs/PLUGINS.md, Level 2)
    PluginSession*       session() const { return sessionObject; }
    // the session's side of the process: a message line to stdin, a text line of
    // stdout, a failed session, stdin closed after shutdown with the grace to exit
    void                 write(const QByteArray& line);
    void                 textLine(const QString& line);
    void                 failSession(const QString& error);
    void                 endInput();

    // the variables of the argv (EDIT-PLUG-8): the fixed ones by name, plus
    // param:x, param-file:x and meta:k; false with the reason
    static bool          expandArguments(const PluginDescriptor& plugin, const PluginAction& action,
                                         const PluginValues& values,
                                         const QMap<QString, QString>& variables,
                                         const QList<QPair<QString, QString> >& meta,
                                         PluginExpansion* out, QString* error);
    // the diagnostics file (docs/PLUGIN-API.md); false when it is malformed
    static bool          readDiagnostics(const QByteArray& json, QList<PluginDiagnostic>* out,
                                         QString* error);
    // the ${open} list against base (EDIT-PLUG-65); false when it is not UTF-8
    static bool          readOpenList(const QByteArray& bytes, const QString& base,
                                      QList<PluginOpenFile>* out, QString* error);
    // the \r\n line ends of a chunk of output as \n; a \r closing the chunk waits in
    // pendingCr for the next one, which may start with its \n
    static QString       lineFeeds(QString text, bool* pendingCr);

signals:
    void                 output(const QString& text, bool isError);
    void                 finished();

private slots:
    void                 slotStdout();
    void                 slotStderr();
    void                 slotFinished(int exitCode, QProcess::ExitStatus status);
    void                 slotError(QProcess::ProcessError error);
    void                 slotTimeout();
    void                 slotKill();
    void                 slotStarted();

private:
    bool                 stage(QString* error);
    void                 readUsage();
    bool                 resolveProgram(const QStringList& arguments, QString* program,
                                        QStringList* programArguments, QString* error) const;
    bool                 prepareEnvironment(QProcessEnvironment* env, QString* error) const;
    bool                 prepareOutdir(QString* error);
    void                 writeRequest(const QString& path) const;
    QString              decode(const QByteArray& bytes, QTextDecoder** decoder);
    void                 validate();
    // the output decodes; the re-encoded document when asked; false: the run failed
    bool                 checkDocument(const std::string& buffer, bool machines, std::string* encoded);
    QString              inputPath() const;
    QString              outputPath() const;
    void                 finish(PluginResult::State state, const QString& error = QString());
    QMap<QString, QPair<qint64, qint64> > listOutdir() const;

    PluginEntry          entry;
    QString              actionId;
    PluginValues         runValues;
    PluginRunContext     context;
    PluginResult         res;

    QTemporaryDir*       runDir = nullptr;
    QString              runPath;
    QString              outdir;
    QString              workDir;
    QMap<QString, QPair<qint64, qint64> > outdirBefore;
    QProcess*            process = nullptr;
    QTimer               timeoutTimer;
    QTimer               killTimer;
    QElapsedTimer        clock;
    QTextDecoder*        stdoutDecoder = nullptr;
    QTextDecoder*        stderrDecoder = nullptr;
    bool                 stdoutCr = false;
    bool                 stderrCr = false;
    QString              stderrText;
    qint64               outputBytes = 0;
    bool                 capped = false;
    bool                 timedOut = false;
    bool                 cancelled = false;
    bool                 finishedFlag = false;
    PluginSession*       sessionObject = nullptr;
    // the stdout of a session up to its next line end
    QString              lineBuffer;
    QString              failure;
    QTimer               graceTimer;
};

#endif
