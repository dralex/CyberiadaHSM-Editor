/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process plugin core test: descriptors, values, variables and the runner
 * (see docs/TESTING.md, L4)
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

#include <QtTest>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "cyberiadasm_model.h"
#include "llm_profiles.h"
#include "plugin_channel.h"
#include "plugin_conditions.h"
#include "plugin_descriptor.h"
#include "plugin_registry.h"
#include "plugin_runner.h"
#include "plugin_values.h"
#include "settings_manager.h"
#include "smeditor_window.h"

class TestPluginCore: public QObject {
    Q_OBJECT

private slots:
    void test_parse_defaults();
    void test_parse_rejections_data();
    void test_parse_rejections();
    void test_parse_warnings();
    void test_parse_session();
    void test_channel_lines();
    void test_default_folders();
    void test_config_data_home();
    void test_resolve_interpreter();
    void test_expand_arguments();
    void test_values();
    void test_machine_values();
    void test_settings_keys();
    void test_read_diagnostics();
    void test_read_open_list();
    void test_runner_cancel();
    void test_run_dir();
    void test_output_decoding();
    void test_selected_ids_order();
    void test_translation();
    void test_parse_conditions();
    void test_when_tokens_data();
    void test_when_tokens();
    void test_system_requirements();
    void test_plugin_references();
    void test_document_facts();
    void test_git_marker();
    void test_llm_block();
    void test_llm_profile_file();
    void test_llm_profiles_store();
    void test_llm_first_profile();

private:
    // a plugin entry running the helper with the operations of one log action
    PluginEntry helperEntry(const QStringList& operations, const QString& folder) const;
    PluginResult runToEnd(PluginRunner* run) const;
};

static PluginDescriptor parsed(const QByteArray& json, QString* error = nullptr)
{
    PluginDescriptor d;
    QString e;
    bool ok = PluginDescriptor::parse(json, "/plugins/x", &d, &e);
    if (error) *error = ok ? QString() : e;
    return d;
}

PluginEntry TestPluginCore::helperEntry(const QStringList& operations, const QString& folder) const
{
    QJsonArray argv;
    argv.append(QString(PLUGIN_HELPER));
    for (const QString& op: operations) argv.append(op);
    QJsonObject action;
    action.insert("id", "run");
    action.insert("label", "Run");
    action.insert("result", "log");
    action.insert("argv", argv);
    QJsonObject root;
    root.insert("api", 1);
    root.insert("id", "helper");
    root.insert("name", "Helper");
    root.insert("actions", QJsonArray() << action);
    PluginEntry entry;
    QString error;
    bool ok = PluginDescriptor::parse(QJsonDocument(root).toJson(), folder, &entry.descriptor, &error);
    if (!ok) qWarning() << error;
    entry.folder = folder;
    entry.status = PluginEntry::statusEnabled;
    return entry;
}

PluginResult TestPluginCore::runToEnd(PluginRunner* run) const
{
    QSignalSpy spy(run, &PluginRunner::finished);
    run->start();
    if (!run->isFinished()) spy.wait(20000);
    return run->result();
}

// the defaults the contract promises (docs/PLUGIN-API.md, plugin.json)
void TestPluginCore::test_parse_defaults()
{
    QString error;
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "parameters": [{"id": "b", "type": "bool"}, {"id": "e", "type": "enum", "choices": ["x", "y"]}],
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"]}]})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const PluginAction* a = d.action("a");
    QVERIFY(a);
    QCOMPARE(a->exitOk, QList<int>() << 0);
    QCOMPARE(a->timeout, PLUGIN_TIMEOUT_DEFAULT);
    QVERIFY(!a->cwdDocument && !a->save && !a->toolbar && !a->loadStrict && !a->loadReconstruct);
    QCOMPARE(d.parameter("b")->defaultValue, QString("false"));
    QCOMPARE(d.parameter("b")->label, QString("b"));
    QCOMPARE(d.parameter("e")->defaultValue, QString("x"));
    QCOMPARE(d.parameter("e")->scope, PluginParameter::scopeRun);
    QCOMPARE(d.actionParameters(*a).size(), 2);
    QVERIFY(!d.hasStoredParameters());

    // the open result is known (EDIT-PLUG-65)
    PluginDescriptor o = parsed(R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "a", "label": "A", "result": "open", "argv": ["run"]}]})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(o.action("a")->result, PluginAction::resultOpen);
    QVERIFY(o.warnings.isEmpty());
}

void TestPluginCore::test_parse_rejections_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<QString>("reason");
    const QByteArray action = R"({"id": "a", "label": "A", "result": "log", "argv": ["run"]})";
    QTest::newRow("no api") << QByteArray(R"({"id": "p", "name": "P", "actions": [)" + action + "]}")
                            << "the api is not given";
    QTest::newRow("no name") << QByteArray(R"({"api": 1, "id": "p", "actions": [)" + action + "]}")
                             << "the name is not given";
    QTest::newRow("machine not a string")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P",
                         "parameters": [{"id": "x", "type": "int", "machine": true}],
                         "actions": [)" + action + "]}")
        << "lists the machines but is not a string";
    QTest::newRow("unknown type")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "x", "type": "colour"}],
                         "actions": [)" + action + "]}")
        << "unknown type";
    QTest::newRow("unknown scope")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "x", "type": "string",
                         "scope": "forever"}], "actions": [)" + action + "]}")
        << "unknown scope";
    QTest::newRow("enum default")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "x", "type": "enum",
                         "choices": ["a"], "default": "b"}], "actions": [)" + action + "]}")
        << "is not a choice";
    QTest::newRow("secret export")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "k", "type": "secret"}],
                         "actions": [)" + action + "]}")
        << "no valid export variable";
    QTest::newRow("outdir type")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "x", "type": "string"}],
                         "actions": [{"id": "a", "label": "A", "result": "files", "outdir": "x",
                         "argv": ["run"]}]})")
        << "is not a dir or file parameter";
    QTest::newRow("condition")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "a", "label": "A",
                         "result": "log", "argv": ["run", {"if": "nope", "argv": ["-x"]}]}]})")
        << "names an unknown parameter 'nope'";
    QTest::newRow("timeout")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "a", "label": "A",
                         "result": "log", "timeout": -1, "argv": ["run"]}]})")
        << "non-negative integer";
    QTest::newRow("duplicate parameter")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "x", "type": "string"},
                         {"id": "x", "type": "int"}], "actions": [)" + action + "]}")
        << "is duplicated";
    QTest::newRow("secret in a condition")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "parameters": [{"id": "k", "type": "secret",
                         "export": "K"}], "actions": [{"id": "a", "label": "A", "result": "log",
                         "argv": ["run", {"if": "k", "argv": ["${param-file:k}"]}]}]})")
        << "is used in the argv";
    QTest::newRow("when type")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "a", "label": "A",
                         "result": "log", "when": "saved", "argv": ["run"]}]})")
        << "the field 'actions/a/when' is not a list";
    QTest::newRow("when item")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "a", "label": "A",
                         "result": "log", "when": ["saved", 1], "argv": ["run"]}]})")
        << "holds a value that is not a string";
    QTest::newRow("reason type")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "a", "label": "A",
                         "result": "log", "reason": 1, "argv": ["run"]}]})")
        << "the field 'actions/a/reason' is not a string";
    QTest::newRow("requires type")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "requires": ["tool"], "actions": [)" + action + "]}")
        << "the field 'requires' is not an object";
    QTest::newRow("requires list")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "a", "label": "A",
                         "result": "log", "requires": {"programs": "tool"}, "argv": ["run"]}]})")
        << "the field 'actions/a/requires.programs' is not a list";
    QTest::newRow("requires variable")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "requires": {"env": ["A-B"]},
                         "actions": [)" + action + "]}")
        << "the required variable 'A-B' is not a name";
    QTest::newRow("requires plugin")
        << QByteArray(R"({"api": 1, "id": "p", "name": "P", "requires": {"plugins": ["x>=one"]},
                         "actions": [)" + action + "]}")
        << "the required plugin 'x>=one' is neither";
}

// a descriptor breaking a rule is rejected with the reason (EDIT-PLUG-2)
void TestPluginCore::test_parse_rejections()
{
    QFETCH(QByteArray, json);
    QFETCH(QString, reason);
    QString error;
    parsed(json, &error);
    QVERIFY2(error.contains(reason), qPrintable(error));
}

// the unknown fields are listed, the plugin stays usable (EDIT-PLUG-3)
void TestPluginCore::test_parse_warnings()
{
    QString error;
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P", "colour": "red",
        "session": {"version": 1, "actions": []},
        "parameters": [{"id": "x", "type": "string", "hint": "h"}],
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"],
                     "load": {"strict": true, "fast": true}}]})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(d.warnings, QStringList() << "unknown field 'colour'" << "unknown field 'parameters/x/hint'"
                                       << "unknown field 'actions/a/load/fast'");
}

// the session actions follow the one-shot ones and hide those they replace; a
// broken session block costs only the session actions (EDIT-PLUG-36)
void TestPluginCore::test_parse_session()
{
    QString error;
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "run", "label": "Run", "result": "log", "argv": ["x"]},
                    {"id": "check", "label": "Check", "result": "log", "argv": ["x"]}],
        "session": {"version": 1, "actions": [{"id": "step", "label": "Step", "argv": ["x"],
                                               "replaces": ["run"]}]}})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(d.sessionVersion, 1);
    QCOMPARE(d.actions.size(), 3);
    QVERIFY(d.action("run")->hidden);
    QVERIFY(!d.action("check")->hidden);
    const PluginAction* step = d.action("step");
    QVERIFY(step && step->session);
    QCOMPARE(step->result, PluginAction::resultLog);
    QCOMPARE(step->timeout, 0);
    QVERIFY(d.warnings.isEmpty());

    // a source of the recordings (EDIT-PLUG-68)
    d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "run", "label": "Run", "result": "log", "argv": ["x"]}],
        "session": {"version": 2, "actions": [
            {"id": "a", "label": "A", "argv": ["x"], "record": "device"},
            {"id": "b", "label": "B", "argv": ["x"], "record": "simulator"},
            {"id": "c", "label": "C", "argv": ["x"], "record": "radio"}]}})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(d.sessionVersion, 2);
    QCOMPARE(d.action("a")->record, QString(RECORD_DEVICE));
    QCOMPARE(d.action("b")->record, QString(RECORD_SIMULATOR));
    QVERIFY(d.action("c")->record.isEmpty());
    QCOMPARE(d.warnings, QStringList() << "unknown source 'session/actions/c/record/radio'");

    // the edits need the context and the version 3 (EDIT-PLUG-71)
    const char* edits = R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "run", "label": "Run", "result": "log", "argv": ["x"], "context": true}],
        "session": {"version": %1, "actions": [{"id": "a", "label": "A", "argv": ["x"], "context": %2, "edits": true}]}})";
    d = parsed(QString(edits).arg("3", "true").toUtf8(), &error);
    QCOMPARE(d.sessionVersion, SESSION_PROTOCOL_CONTEXT);
    QVERIFY(d.action("run")->context && d.action("a")->context && d.action("a")->edits);
    QCOMPARE(parsed(QString(edits).arg("2", "true").toUtf8(), &error).sessionVersion, 0);
    QCOMPARE(parsed(QString(edits).arg("3", "false").toUtf8(), &error).sessionVersion, 0);

    // a tool of a model reads only (EDIT-PLUG-72)
    const char* tool = R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "run", "label": "Run", "result": "%1", "argv": ["x"], "tool": "Runs it."%2}]})";
    QCOMPARE(parsed(QString(tool).arg("log", "").toUtf8(), &error).action("run")->tool, QString("Runs it."));
    QVERIFY(parsed(QString(tool).arg("diagnostics", "").toUtf8(), &error).action("run"));
    // the user starts it, or the model: not both (EDIT-PLUG-74)
    parsed(QString(tool).arg("log", ", \"hand_over\": \"Runs it.\"").toUtf8(), &error);
    QVERIFY2(error.contains("both tool and hand_over"), qPrintable(error));
    const char* card = R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "run", "label": "Run", "result": "diff", "argv": ["x"], "hand_over": "Runs it."}]})";
    QCOMPARE(parsed(card, &error).action("run")->handOver, QString("Runs it."));
    for (const char* bad: { "document", "machines", "files" }) {
        parsed(QString(tool).arg(bad, "").toUtf8(), &error);
        QVERIFY2(error.contains("the tool 'run'"), qPrintable(error));
    }
    parsed(QString(tool).arg("log", ", \"save\": true").toUtf8(), &error);
    QVERIFY2(error.contains("the tool 'run'"), qPrintable(error));

    // each broken block keeps the plugin with its one-shot actions
    const char* const broken[][2] = {
        { R"({"version": 4, "actions": []})", "the session version 4 is not supported" },
        { R"({"version": 0, "actions": []})", "the session version 0 is not supported" },
        { R"({"actions": []})", "the session version is not given" },
        { R"({"version": 1, "actions": [{"id": "s", "label": "S", "argv": ["x"], "replaces": ["nope"]}]})",
          "replaces an unknown action 'nope'" },
        { R"({"version": 1, "actions": [{"id": "run", "label": "S", "argv": ["x"]}]})",
          "the action 'run' is duplicated" },
        { R"({"version": 1, "actions": [{"id": "s", "label": "S", "argv": ["x"], "result": "replace"}]})",
          "cannot have the result 'replace'" },
        { R"({"version": 1, "actions": [{"id": "s", "label": "S", "argv": ["x"], "result": "open"}]})",
          "cannot have the result 'open'" },
    };
    for (const auto& b: broken) {
        QByteArray json = QByteArray(R"({"api": 1, "id": "p", "name": "P", "actions": [{"id": "run",
            "label": "Run", "result": "log", "argv": ["x"]}], "session": )") + b[0] + "}";
        PluginDescriptor k = parsed(json, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(k.actions.size(), 1);
        QVERIFY(!k.actions.first().hidden);
        QCOMPARE(k.sessionVersion, 0);
        QCOMPARE(k.warnings.size(), 1);
        QVERIFY2(k.warnings.first().contains(b[1]), qPrintable(k.warnings.first()));
    }
    // the one-shot actions stay required, for the editors before the sessions
    parsed(R"({"api": 1, "id": "p", "name": "P", "actions": [],
        "session": {"version": 1, "actions": [{"id": "s", "label": "S", "argv": ["x"]}]}})", &error);
    QVERIFY(error.contains("the plugin has no actions"));
}

// one object per line: a message by its kind, any other line is text (EDIT-PLUG-38)
void TestPluginCore::test_channel_lines()
{
    PluginChannel channel;
    QStringList seen;
    connect(&channel, &PluginChannel::text, [&seen](const QString& line) { seen << "text " + line; });
    connect(&channel, &PluginChannel::notificationReceived, [&seen](const QString& method, const QJsonValue& p) {
        seen << "notification " + method + (p.isArray() ? " array" : "");
    });
    connect(&channel, &PluginChannel::requestReceived,
            [&seen](const QJsonValue& id, const QString& method, const QJsonValue&) {
                seen << QString("request %1 %2").arg(id.toInt()).arg(method);
            });
    connect(&channel, &PluginChannel::replyReceived, [&seen](int id, const QJsonValue&, const QJsonObject& e) {
        seen << QString("reply %1%2").arg(id).arg(e.isEmpty() ? "" : " error");
    });
    QList<QByteArray> sent;
    connect(&channel, &PluginChannel::send, [&sent](const QByteArray& line, const QJsonObject&) { sent << line; });
    channel.receive("hello from print()");
    channel.receive(R"({"jsonrpc":"2.0","method":"state","params":{"status":"paused"}})");
    channel.receive(R"({"jsonrpc":"2.0","method":"diagnostics","params":[]})");
    channel.receive(R"({"jsonrpc":"2.0","id":7,"method":"ask","params":{"text":"?"}})");
    channel.receive(R"({"jsonrpc":"2.0","id":1,"result":{}})");
    channel.receive(R"({"jsonrpc":"2.0","id":2,"error":{"code":-32602,"message":"bad"}})");
    channel.receive("{ not json");
    QCOMPARE(seen, QStringList() << "text hello from print()" << "notification state"
                                 << "notification diagnostics array" << "request 7 ask" << "reply 1"
                                 << "reply 2 error" << "text { not json");
    QCOMPARE(channel.request("initialize"), 1);
    QCOMPARE(channel.request("save"), 2);
    channel.notify("control");
    QCOMPARE(sent.size(), 3);
    QVERIFY(sent.first().endsWith('\n'));
    QCOMPARE(sent.first().count('\n'), 1);
}

// the default search path: the variable's folders, the user, the system (EDIT-PLUG-1)
void TestPluginCore::test_default_folders()
{
    QString variable = QString("/a") + QDir::listSeparator() + QDir::listSeparator() + "/b";
    // a rooted path: Windows gives the drive of the root to both sides
    const QString opt = QDir::rootPath() + "opt/editor/";
    QList<PluginFolder> folders = PluginRegistry::defaultFolders(opt + "bin", variable, "/home/u/plugins");
    QStringList origins;
    for (const PluginFolder& f: folders) origins << f.origin;
    QCOMPARE(origins, QStringList() << "env 1" << "env 2" << "user" << "system" << "system");
    QCOMPARE(folders.at(3).path, QDir(opt + PLUGIN_SYSTEM_FOLDER).absolutePath());
    QCOMPARE(folders.at(4).path, QDir(opt + "bin/" PLUGIN_SYSTEM_FOLDER).absolutePath());
}

// a separate configuration, the same on every system (EDIT-UI-7): the preferences in an
// ini file under CYBERIADA_PRO_CONFIG_HOME, the user plugins under CYBERIADA_PRO_DATA_HOME
void TestPluginCore::test_config_data_home()
{
    const QString config = qEnvironmentVariable(CONFIG_HOME_VARIABLE);
    if (config.isEmpty()) QSKIP("run by ctest, which sets " CONFIG_HOME_VARIABLE);
    QCOMPARE(QSettings::defaultFormat(), QSettings::IniFormat);
    const QString file = QDir::cleanPath(QSettings().fileName());
    QVERIFY2(file.startsWith(QDir::cleanPath(config) + "/") && file.endsWith(".ini"), qPrintable(file));

    QTemporaryDir data;
    QVERIFY(data.isValid());
    const QByteArray kept = qgetenv(DATA_HOME_VARIABLE);
    qputenv(DATA_HOME_VARIABLE, data.path().toUtf8());
    PluginRegistry::instance().setSearchPath(QStringList());
    QString user;
    for (const PluginFolder& f: PluginRegistry::instance().searchPath()) {
        if (f.origin == "user") user = f.path;
    }
    qputenv(DATA_HOME_VARIABLE, kept);
    QVERIFY2(user.startsWith(QDir(data.path()).absolutePath() + "/") && user.endsWith("/plugins"),
             qPrintable(user));
}

// the Preferences path first, then PATH (EDIT-PLUG-4)
void TestPluginCore::test_resolve_interpreter()
{
    QString program;
    QStringList arguments;
    QMap<QString, QString> prefs;
    prefs.insert("helper", PLUGIN_HELPER);
    QVERIFY(PluginRegistry::resolveInterpreter("helper", prefs, &program, &arguments));
    QCOMPARE(QFileInfo(program).canonicalFilePath(), QFileInfo(PLUGIN_HELPER).canonicalFilePath());
    QVERIFY(arguments.isEmpty());
    // a configured path that is not a program wins over PATH and fails
    prefs.insert("sh", "/nonexistent/sh");
    QVERIFY(!PluginRegistry::resolveInterpreter("sh", prefs, &program, &arguments));
    QVERIFY(!PluginRegistry::resolveInterpreter("no-such-interpreter", QMap<QString, QString>(),
                                                &program, &arguments));
}

// the variables in one pass, the conditional elements (EDIT-PLUG-8)
void TestPluginCore::test_expand_arguments()
{
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "parameters": [{"id": "flag", "type": "bool"}, {"id": "text", "type": "text"},
                       {"id": "key", "type": "secret", "export": "K"}],
        "actions": [{"id": "a", "label": "A", "result": "log",
                     "argv": ["${input}", "$HOME", "${param:text}", "${param-file:text}",
                              "${meta:platform}", "${meta:absent}",
                              {"if": "flag", "argv": ["--on"]}, {"if": "text", "argv": ["--text"]}]},
                    {"id": "unknown", "label": "U", "result": "log", "argv": ["${nope}"]},
                    {"id": "open", "label": "O", "result": "log", "argv": ["${input"]}]})");
    QMap<QString, QString> variables;
    variables.insert("input", "/run/input.graphml");
    variables.insert("rundir", "/run");
    QList<QPair<QString, QString> > meta;
    meta.append(qMakePair(QString("platform"), QString("ArduinoUno")));
    PluginValues values;
    values.insert("flag", "false");
    // a value holding a variable stays as it is
    values.insert("text", "${input}");
    values.insert("key", "env:K");
    PluginExpansion out;
    QString error;
    QVERIFY2(PluginRunner::expandArguments(d, *d.action("a"), values, variables, meta, &out, &error),
             qPrintable(error));
    QCOMPARE(out.arguments, QStringList() << "/run/input.graphml" << "$HOME" << "${input}"
                                          << "/run/param-text.txt" << "ArduinoUno" << "" << "--text");
    QCOMPARE(out.parameterFiles.value("param-text.txt"), QString("${input}"));
    QVERIFY(!out.usesRequest);

    values.insert("flag", "true");
    QVERIFY(PluginRunner::expandArguments(d, *d.action("a"), values, variables, meta, &out, &error));
    QVERIFY(out.arguments.contains("--on"));

    QVERIFY(!PluginRunner::expandArguments(d, *d.action("unknown"), values, variables, meta, &out, &error));
    QVERIFY(error.contains("${nope}"));
    QVERIFY(!PluginRunner::expandArguments(d, *d.action("open"), values, variables, meta, &out, &error));
    QVERIFY(error.contains("not closed"));
}

// the defaults, the checks and the batch values (EDIT-PLUG-11, EDIT-PLUG-27)
void TestPluginCore::test_values()
{
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "parameters": [{"id": "dir", "type": "dir", "default": "${document_dir}/out", "required": true},
                       {"id": "n", "type": "int", "default": 2, "min": 1, "max": 5},
                       {"id": "s", "type": "secret", "export": "S"},
                       {"id": "t", "type": "text"}],
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"]}]})");
    const PluginAction& a = *d.action("a");
    // a rooted path: Windows gives the drive of the root to both sides
    PluginDocumentPaths doc = pluginDocumentPaths(QDir::rootPath() + "work/light.graphml");
    QCOMPARE(doc.name, QString("light"));
    QCOMPARE(pluginDefaultValue(*d.parameter("dir"), doc), QDir(QDir::rootPath() + "work").absolutePath() + "/out");
    // an untitled document has no directory: such a default is empty
    QCOMPARE(pluginDefaultValue(*d.parameter("dir"), PluginDocumentPaths()), QString());

    QString error;
    QVERIFY(pluginCheckValue(*d.parameter("n"), "5", &error));
    QVERIFY(!pluginCheckValue(*d.parameter("n"), "6", &error));
    QVERIFY(!pluginCheckValue(*d.parameter("n"), "two", &error));
    QVERIFY(pluginCheckValue(*d.parameter("s"), "env:KEY", &error));
    QVERIFY(!pluginCheckValue(*d.parameter("s"), "the key itself", &error));
    // the message never shows a secret value
    QVERIFY(!error.contains("the key itself"));

    QTemporaryDir tmp;
    QFile f(tmp.filePath("value.txt"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("line 1\nline 2\n");
    f.close();
    PluginValues values;
    QVERIFY2(pluginParseValues(d, a, QStringList() << "t=@" + f.fileName() << "n=3", doc, &values, &error),
             qPrintable(error));
    QCOMPARE(values.value("t"), QString("line 1\nline 2"));
    QCOMPARE(values.value("n"), QString("3"));
    QVERIFY(pluginParseValues(d, a, QStringList() << "t=@@x", doc, &values, &error));
    QCOMPARE(values.value("t"), QString("@x"));
    QVERIFY(!pluginParseValues(d, a, QStringList() << "nope=1", doc, &values, &error));
    // the required directory has no default for an untitled document
    QVERIFY(!pluginParseValues(d, a, QStringList(), PluginDocumentPaths(), &values, &error));
    QVERIFY(error.contains("'dir'"));

    QString key = pluginDocumentKey("/work/light.graphml");
    QCOMPARE(key.size(), 40);
    QCOMPARE(key, pluginDocumentKey("/work/../work/light.graphml"));
}

// the settings keys of docs/PLUGINS.md (EDIT-PLUG-11)
void TestPluginCore::test_settings_keys()
{
    SettingsManager& sm = SettingsManager::instance();
    sm.setPluginValue("core-test", "enabled", "a value");
    sm.setPluginDocumentValue("core-test", "0123", "dir", "/out");
    sm.setInterpreterPath("python3", "/usr/bin/python3");
    QSettings s;
    QCOMPARE(s.value("plugins/core-test/values/enabled").toString(), QString("a value"));
    QCOMPARE(s.value("plugins/core-test/documents/0123/dir").toString(), QString("/out"));
    QCOMPARE(s.value("plugin-interpreters/python3").toString(), QString("/usr/bin/python3"));
    // a parameter named enabled does not touch the plugin switch
    QVERIFY(sm.getPluginEnabled("core-test"));
    bool found = false;
    QCOMPARE(sm.getPluginValue("core-test", "enabled", &found), QString("a value"));
    QVERIFY(found);
    sm.getPluginValue("core-test", "absent", &found);
    QVERIFY(!found);
    QCOMPARE(sm.getInterpreterPaths().value("python3"), QString("/usr/bin/python3"));
    sm.setInterpreterPath("python3", QString());
    QVERIFY(!sm.getInterpreterPaths().contains("python3"));
    s.remove("plugins/core-test");
}

// the diagnostics file (docs/PLUGIN-API.md, EDIT-PLUG-15)
void TestPluginCore::test_read_diagnostics()
{
    QList<PluginDiagnostic> list;
    QString error;
    QVERIFY(PluginRunner::readDiagnostics(R"([{"severity": 1, "message": "a\nb"},
        {"severity": 4, "message": "m", "line": 3}, {"severity": "warning", "message": "w", "extra": 1}])",
        &list, &error));
    QCOMPARE(list.size(), 3);
    QCOMPARE(list.at(0).severity, QString("error"));
    QCOMPARE(list.at(0).message, QString("a b"));
    QCOMPARE(list.at(1).severity, QString("info"));
    QCOMPARE(list.at(1).line, 3);
    QVERIFY(!PluginRunner::readDiagnostics(R"({"severity": "error"})", &list, &error));
    QVERIFY(!PluginRunner::readDiagnostics(R"([{"severity": "fatal", "message": "m"}])", &list, &error));
    QVERIFY(!PluginRunner::readDiagnostics(R"([{"severity": "error"}])", &list, &error));
    QVERIFY(!PluginRunner::readDiagnostics(R"([{"severity": 5, "message": "m"}])", &list, &error));
}

// the ${open} list: UTF-8, a path a line, against the outdir (EDIT-PLUG-65)
void TestPluginCore::test_read_open_list()
{
    QList<PluginOpenFile> list;
    QString error;
    const QString base = QDir::cleanPath(QDir::tempPath() + "/out");
    const QString absolute = QDir::cleanPath(QDir::tempPath() + "/other/b.md");
    QByteArray text = "\xEF\xBB\xBF\n  a.graphml \r\n\n" + absolute.toUtf8() + "\r\nsub/../a.graphml\nd/c.graphml";
    QVERIFY2(PluginRunner::readOpenList(text, base, &list, &error), qPrintable(error));
    QCOMPARE(list.size(), 3);
    QCOMPARE(list.at(0).path, base + "/a.graphml");
    QCOMPARE(list.at(1).path, absolute);
    QCOMPARE(list.at(2).path, base + "/d/c.graphml");
    QCOMPARE(list.at(0).tab, -1);
    QVERIFY(PluginRunner::readOpenList(QByteArray(), base, &list, &error));
    QVERIFY(list.isEmpty());
    QVERIFY(PluginRunner::readOpenList(QByteArray("\n \r\n"), base, &list, &error));
    QVERIFY(list.isEmpty());
    QVERIFY(!PluginRunner::readOpenList(QByteArray("a\xFF.graphml\n"), base, &list, &error));
    QVERIFY(error.contains("UTF-8"));
#ifdef Q_OS_WIN
    QVERIFY(PluginRunner::readOpenList(QByteArray("d\\c.graphml\nD/C.GRAPHML"), base, &list, &error));
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.at(0).path, base + "/d/c.graphml");
#endif
}

// Cancel terminates the process (EDIT-PLUG-20)
void TestPluginCore::test_runner_cancel()
{
    QTemporaryDir folder;
    PluginEntry entry = helperEntry(QStringList() << "sleep" << "20000", folder.path());
    PluginRunner run(entry, "run", PluginValues(), PluginRunContext());
    QSignalSpy spy(&run, &PluginRunner::finished);
    QElapsedTimer clock;
    clock.start();
    run.start();
    QTRY_VERIFY(run.result().started);
    QTest::qWait(200);
    run.cancel();
    QVERIFY(spy.wait(PLUGIN_KILL_GRACE_MS * 2));
    QCOMPARE(run.result().state, PluginResult::stateCancelled);
    QVERIFY(clock.elapsed() < 20000);
}

// a fresh run dir, removed after the run unless kept (EDIT-PLUG-26)
void TestPluginCore::test_run_dir()
{
    QTemporaryDir folder;
    PluginEntry entry = helperEntry(QStringList() << "print" << "x", folder.path());
    PluginRunner first(entry, "run", PluginValues(), PluginRunContext());
    PluginResult r = runToEnd(&first);
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY(!r.runDir.isEmpty());
    QVERIFY(!QDir(r.runDir).exists());

    qputenv(PLUGIN_KEEP_VARIABLE, "1");
    PluginRunner kept(entry, "run", PluginValues(), PluginRunContext());
    r = runToEnd(&kept);
    qunsetenv(PLUGIN_KEEP_VARIABLE);
    QVERIFY(QFile::exists(QDir(r.runDir).filePath("input.graphml")));
    QDir(r.runDir).removeRecursively();
}

// UTF-8 output and the cap (EDIT-PLUG-17)
void TestPluginCore::test_output_decoding()
{
    QTemporaryDir folder;
    PluginEntry entry = helperEntry(QStringList() << "print" << QString::fromUtf8("Светофор"), folder.path());
    PluginRunner text(entry, "run", PluginValues(), PluginRunContext());
    PluginResult r = runToEnd(&text);
    QCOMPARE(r.stdoutText, QString::fromUtf8("Светофор\n"));

    // about 1.4 MiB: past the cap
    entry = helperEntry(QStringList() << "spam" << "150000", folder.path());
    PluginRunner flood(entry, "run", PluginValues(), PluginRunContext());
    r = runToEnd(&flood);
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY(r.stdoutText.contains("[the output is cut at the limit]"));
    QVERIFY(r.stdoutText.size() < PLUGIN_OUTPUT_CAP * 2);

    // the \r\n of a Windows program as \n, a pair split between two chunks too
    bool cr = false;
    QCOMPARE(PluginRunner::lineFeeds("a\r\nb\r", &cr), QString("a\nb"));
    QVERIFY(cr);
    QCOMPARE(PluginRunner::lineFeeds("\nc\r\n", &cr), QString("\nc\n"));
    QVERIFY(!cr);
}

// ${selection} follows the document order, not the selection order (EDIT-PLUG-9);
// the window keeps one selected element, a bare scene holds several
void TestPluginCore::test_selected_ids_order()
{
    CyberiadaSMModel model(nullptr);
    CyberiadaSMEditorScene scene(&model);
    QVERIFY(model.loadDocument("diagrams/geometry.graphml"));
    scene.loadScene();
    scene.clearSelection();
    scene.getMap().value("node-0-1")->setSelected(true);
    scene.getMap().value("node-0-0-2")->setSelected(true);
    QCOMPARE(scene.selectedIds(), QStringList() << "node-0-0-2" << "node-0-1");
}

// the texts from i18n/<lang>.json, the values kept, the language in defaults (EDIT-UI-4/PLUG-33)
void TestPluginCore::test_translation()
{
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkdir("i18n"));
    QFile ru(dir.filePath("i18n/ru.json"));
    QVERIFY(ru.open(QIODevice::WriteOnly));
    ru.write(u8"{\"Plugin\": \"Плагин\", \"Go\": \"Пуск\", \"Mode\": \"Режим\", \"fast\": \"быстро\", "
             u8"\"Lang\": 1}");
    ru.close();
    QFile de(dir.filePath("i18n/de.json"));
    QVERIFY(de.open(QIODevice::WriteOnly));
    de.write("[1, 2]");
    de.close();
    QString error;
    PluginDescriptor d;
    QVERIFY(PluginDescriptor::parse(R"({"api": 1, "id": "p", "name": "Plugin",
        "parameters": [{"id": "mode", "type": "enum", "label": "Mode", "choices": ["fast", "slow"]},
                       {"id": "lang", "type": "string", "label": "Lang", "default": "${language}"}],
        "actions": [{"id": "go", "label": "Go", "description": "Goes", "result": "log", "argv": ["run"]}]})",
        dir.path(), &d, &error));
    PluginDescriptor english = d;
    d.translate("ru");
    QCOMPARE(d.name, QString::fromUtf8("Плагин"));
    QCOMPARE(d.actions.first().label, QString::fromUtf8("Пуск"));
    // no translation, or a non-string one: the source text stays
    QCOMPARE(d.actions.first().description, QString("Goes"));
    QCOMPARE(d.parameter("lang")->label, QString("Lang"));
    QCOMPARE(d.parameter("mode")->choiceLabels, QStringList() << QString::fromUtf8("быстро") << "slow");
    QCOMPARE(d.parameter("mode")->choices, QStringList() << "fast" << "slow");
    QVERIFY(d.warnings.isEmpty());
    // no file for the language: nothing changes; a broken one is a warning
    PluginDescriptor french = english;
    french.translate("fr");
    QCOMPARE(french.name, QString("Plugin"));
    PluginDescriptor german = english;
    german.translate("de");
    QCOMPARE(german.name, QString("Plugin"));
    QCOMPARE(german.warnings.size(), 1);

    PluginRegistry::instance().setLanguage("ru");
    QCOMPARE(pluginDefaultValue(*english.parameter("lang"), PluginDocumentPaths()), QString("ru"));
    PluginRegistry::instance().setLanguage(QString());
    QCOMPARE(pluginDefaultValue(*english.parameter("lang"), PluginDocumentPaths()), QString("en"));
}

// requires, when and reason on the descriptor and the actions; the unknown are
// warnings and stay in the descriptor (EDIT-PLUG-50..53)
void TestPluginCore::test_parse_conditions()
{
    QString error;
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "requires": {"programs": ["tool"], "env": ["TOKEN"], "plugins": ["q", "r>=1.2"], "licence": []},
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"],
                     "requires": {"programs": ["${plugin_dir}/bin/x"]},
                     "when": ["saved", "!fa", "meta:platform=Uno", "later"], "reason": "Save it"}]})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(d.requirements.programs, QStringList() << "tool");
    QCOMPARE(d.requirements.env, QStringList() << "TOKEN");
    QCOMPARE(d.requirements.plugins, QStringList() << "q" << "r>=1.2");
    QCOMPARE(d.requirements.unknown, QStringList() << "licence");
    const PluginAction* a = d.action("a");
    QVERIFY(a);
    QCOMPARE(a->requirements.programs, QStringList() << "${plugin_dir}/bin/x");
    QCOMPARE(a->when, QStringList() << "saved" << "!fa" << "meta:platform=Uno" << "later");
    QCOMPARE(a->reason, QString("Save it"));
    QCOMPARE(d.warnings, QStringList() << "unknown field 'requires/licence'"
                                       << "unknown condition 'actions/a/when/later'");
    // the session actions take them too
    d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"]}],
        "session": {"version": 1, "actions": [{"id": "s", "label": "S", "argv": ["run"],
                                               "when": ["sm"], "reason": "Draw a machine"}]}})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(d.action("s")->when, QStringList() << "sm");
    QCOMPARE(d.action("s")->reason, QString("Draw a machine"));
    QVERIFY(d.warnings.isEmpty());
}

void TestPluginCore::test_when_tokens_data()
{
    QTest::addColumn<QStringList>("tokens");
    QTest::addColumn<QString>("reason");
    QTest::addColumn<bool>("fill");
    QTest::addColumn<QString>("expected");
    QTest::newRow("empty") << QStringList() << QString() << false << QString();
    QTest::newRow("file") << QStringList{"file"} << QString() << false << QString();
    QTest::newRow("not file") << QStringList{"!file"} << QString() << false << "the document has a file";
    QTest::newRow("saved") << QStringList{"saved"} << QString() << false << "the document is not saved";
    QTest::newRow("not saved") << QStringList{"!saved"} << QString() << false << QString();
    QTest::newRow("selection") << QStringList{"selection"} << QString() << false << "nothing is selected";
    QTest::newRow("sm") << QStringList{"sm"} << QString() << false << QString();
    QTest::newRow("not sm") << QStringList{"!sm"} << QString() << false << "the document has a state machine";
    QTest::newRow("initial") << QStringList{"initial"} << QString() << false
                             << "a state machine has no initial state";
    QTest::newRow("fa") << QStringList{"fa"} << QString() << false << QString();
    QTest::newRow("not fa") << QStringList{"!fa"} << QString() << false << "the diagram is a finite automaton";
    QTest::newRow("fa-valid") << QStringList{"fa-valid"} << QString() << false
                              << "the automaton breaks EXT-FA: CGML-FA-1 a fault";
    QTest::newRow("not fa-valid") << QStringList{"!fa-valid"} << QString() << false << QString();
    QTest::newRow("meta key") << QStringList{"meta:name"} << QString() << false << QString();
    QTest::newRow("meta absent") << QStringList{"meta:platform"} << QString() << false
                                 << "the metainformation has no 'platform'";
    QTest::newRow("meta value") << QStringList{"meta:name=Lift"} << QString() << false << QString();
    QTest::newRow("meta other") << QStringList{"meta:name=Door"} << QString() << false
                                << "'name' is 'Lift', not 'Door'";
    QTest::newRow("not meta value") << QStringList{"!meta:name=Lift"} << QString() << false << "'name' is 'Lift'";
    // the platform language under any of its names; a key the action fills (EDIT-PLUG-34)
    QTest::newRow("language alias") << QStringList{"meta:platformLanguage=python3"} << QString() << true
                                    << QString();
    QTest::newRow("no fill") << QStringList{"meta:platformLanguage=Python"} << QString() << false
                             << "the metainformation has no 'platformLanguage'";
    // the first failing token; the plugin's reason replaces it
    QTest::newRow("first") << QStringList{"sm", "saved", "selection"} << QString() << false
                           << "the document is not saved";
    QTest::newRow("reason") << QStringList{"sm", "saved"} << "Save the diagram" << false << "Save the diagram";
    QTest::newRow("unknown") << QStringList{"saved", "later"} << "Save the diagram" << false
                             << "the condition 'later' needs a newer editor";
    QTest::newRow("empty key") << QStringList{"meta:=x"} << QString() << false
                               << "the condition 'meta:=x' needs a newer editor";
    // a .git directory above the file (EDIT-PLUG-55)
    QTest::newRow("git") << QStringList{"git"} << QString() << false << QString();
    QTest::newRow("not git") << QStringList{"!git"} << QString() << false << "the document is in a git repository";
}

// the tokens over the facts of a document (EDIT-PLUG-52/53)
void TestPluginCore::test_when_tokens()
{
    QFETCH(QStringList, tokens);
    QFETCH(QString, reason);
    QFETCH(bool, fill);
    QFETCH(QString, expected);
    PluginDocumentFacts facts;
    facts.file = true;
    facts.machines = 1;
    facts.fa = true;
    facts.faFinding = "CGML-FA-1 a fault";
    facts.meta.insert("name", "Lift");
    facts.git = true;
    QList<QPair<QString, QString> > fills;
    if (fill) fills.append(qMakePair(QString("platformLanguage"), QString("Python")));
    QCOMPARE(PluginConditions::check(tokens, reason, facts, fills), expected);
}

// the programs and the variables (EDIT-PLUG-50); an unknown key never holds (EDIT-PLUG-53)
void TestPluginCore::test_system_requirements()
{
    QFileInfo helper(PLUGIN_HELPER);
    QVERIFY(helper.exists());
    QString dir = helper.absolutePath();
    PluginRequirements r;
    QCOMPARE(PluginConditions::checkSystem(r, dir, {}), QString());
    r.programs = QStringList() << helper.absoluteFilePath() << "${plugin_dir}/" + helper.completeBaseName();
    QCOMPARE(PluginConditions::checkSystem(r, dir, {}), QString());
    r.programs << "${plugin_dir}/no-such-tool";
    QCOMPARE(PluginConditions::checkSystem(r, dir, {}),
             QString("the program '${plugin_dir}/no-such-tool' is not found"));
    r.programs = QStringList() << "no-such-tool-on-path";
    QCOMPARE(PluginConditions::checkSystem(r, dir, {}), QString("the program 'no-such-tool-on-path' is not found"));

    PluginRequirements e;
    e.env = QStringList() << "CYB_CONDITION_TEST";
    qunsetenv("CYB_CONDITION_TEST");
    QCOMPARE(PluginConditions::checkSystem(e, dir, {}),
             QString("the environment variable 'CYB_CONDITION_TEST' is not set"));
    // the descriptor's env is what the run gets
    QCOMPARE(PluginConditions::checkSystem(e, dir, {qMakePair(QString("CYB_CONDITION_TEST"), QString("1"))}),
             QString());
    qputenv("CYB_CONDITION_TEST", "1");
    QCOMPARE(PluginConditions::checkSystem(e, dir, {}), QString());
    QVERIFY(!PluginConditions::checkSystem(e, dir, {qMakePair(QString("CYB_CONDITION_TEST"), QString())})
             .isEmpty());
    qunsetenv("CYB_CONDITION_TEST");

    PluginRequirements u;
    u.unknown = QStringList() << "licence";
    QCOMPARE(PluginConditions::checkSystem(u, dir, {}), QString("the requirement 'licence' needs a newer editor"));
}

void TestPluginCore::test_plugin_references()
{
    QString id, version;
    QVERIFY(PluginConditions::parsePluginReference("cgml-checker", &id, &version));
    QCOMPARE(id, QString("cgml-checker"));
    QVERIFY(version.isEmpty());
    QVERIFY(PluginConditions::parsePluginReference("hsm-to-python >= 0.4.1", &id, &version));
    QCOMPARE(id, QString("hsm-to-python"));
    QCOMPARE(version, QString("0.4.1"));
    QVERIFY(!PluginConditions::parsePluginReference("x>=", nullptr, nullptr));
    QVERIFY(!PluginConditions::parsePluginReference("x>=1.b", nullptr, nullptr));
    QVERIFY(!PluginConditions::parsePluginReference("Bad Id", nullptr, nullptr));
}

// the content facts from the library: the machines, the initial states, EXT-FA, the
// metainformation (EDIT-PLUG-52)
void TestPluginCore::test_document_facts()
{
    PluginDocumentFacts facts;
    PluginConditions::readDocument(nullptr, &facts);
    QCOMPARE(facts.machines, 0);
    QVERIFY(!facts.initial && !facts.fa);

    CyberiadaSMModel hierarchy(this);
    QVERIFY(hierarchy.loadDocument("diagrams/hierarchy.graphml"));
    PluginConditions::readDocument(hierarchy.rootDocument(), &facts);
    QCOMPARE(facts.machines, 1);
    QVERIFY(!facts.initial);
    QVERIFY(!facts.fa);
    QCOMPARE(facts.meta.value("standardVersion"), QString("1.0"));

    CyberiadaSMModel valid(this);
    QVERIFY(valid.loadDocument("diagrams/fa-turnstile.graphml"));
    PluginConditions::readDocument(valid.rootDocument(), &facts);
    QVERIFY(facts.initial);
    QVERIFY(facts.fa);
    QVERIFY2(facts.faFinding.isEmpty(), qPrintable(facts.faFinding));
    QCOMPARE(facts.meta.value("name"), QString("Turnstile"));

    CyberiadaSMModel invalid(this);
    QVERIFY(invalid.loadDocument("diagrams/fa-empty-event.graphml"));
    PluginConditions::readDocument(invalid.rootDocument(), &facts);
    QVERIFY(facts.fa);
    QVERIFY(!facts.faFinding.isEmpty());
}

// the machines a machine parameter lists, its default and a stale stored value (EDIT-PLUG-66)
void TestPluginCore::test_machine_values()
{
    PluginDescriptor d = parsed(R"({"api": 1, "id": "p", "name": "P",
        "parameters": [{"id": "main", "type": "string", "scope": "document", "machine": true},
                       {"id": "s", "type": "string", "default": "kept"}],
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"]}]})");
    const PluginParameter& main = *d.parameter("main");
    QVERIFY(main.machine);
    QVERIFY(!d.parameter("s")->machine);

    PluginDocumentFacts facts;
    CyberiadaSMModel two(this);
    QVERIFY(two.loadDocument("diagrams/two-sm-bordered.graphml"));
    PluginConditions::readDocument(two.rootDocument(), &facts);
    QCOMPARE(facts.machineNames, QStringList() << "Orchestrator" << "Worker");
    QCOMPARE(facts.machineIds, QStringList() << "M" << "W");
    QCOMPARE(facts.currentMachine, QString("Orchestrator"));
    // a shared or an empty name is listed by the id
    CyberiadaSMModel shared(this);
    QVERIFY(shared.loadDocument("diagrams/machines-shared.graphml"));
    PluginConditions::readDocument(shared.rootDocument(), &facts);
    QCOMPARE(facts.machineNames, QStringList() << "A" << "B" << "C" << "Other");
    PluginConditions::readDocument(nullptr, &facts);
    QVERIFY(facts.machineNames.isEmpty() && facts.currentMachine.isEmpty());

    PluginDocumentPaths doc = pluginDocumentPaths(QDir::rootPath() + "work/two.graphml");
    doc.machines = QStringList() << "Orchestrator" << "Worker";
    doc.machine = "Worker";
    QCOMPARE(pluginDefaultValue(main, doc), QString("Worker"));
    QCOMPARE(pluginDefaultValue(*d.parameter("s"), doc), QString("kept"));
    QCOMPARE(pluginMachineValue(main, "Orchestrator", doc), QString("Orchestrator"));
    QCOMPARE(pluginMachineValue(main, "Gone", doc), QString("Worker"));
    QCOMPARE(pluginMachineValue(main, QString(), doc), QString("Worker"));
    QCOMPARE(pluginMachineValue(*d.parameter("s"), "Gone", doc), QString("Gone"));
    // the batch values: the current machine, a given one as is
    PluginValues values;
    QString error;
    QVERIFY(pluginParseValues(d, *d.action("a"), QStringList(), doc, &values, &error));
    QCOMPARE(values.value("main"), QString("Worker"));
    QVERIFY(pluginParseValues(d, *d.action("a"), QStringList() << "main=Elsewhere", doc, &values, &error));
    QCOMPARE(values.value("main"), QString("Elsewhere"));
}

// a .git directory in the directory of the file or above it, the links resolved;
// a .git file does not count (EDIT-PLUG-55)
void TestPluginCore::test_git_marker()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QDir root(tmp.path());
    QVERIFY(root.mkpath("a/b"));
    QString doc = root.filePath("a/b/doc.graphml");
    if (PluginConditions::readGit(doc)) {
        QSKIP("the temporary directory is inside a git work tree");
    }
    QVERIFY(!PluginConditions::readGit(QString()));
    QVERIFY(root.mkpath("a/.git"));
    QVERIFY(PluginConditions::readGit(doc));
    QVERIFY(PluginConditions::readGit(root.filePath("a/doc.graphml")));
    QVERIFY(QDir(root.filePath("a/.git")).removeRecursively());
    QFile link(root.filePath("a/.git"));
    QVERIFY(link.open(QIODevice::WriteOnly));
    link.write("gitdir: elsewhere\n");
    link.close();
    QVERIFY(!PluginConditions::readGit(doc));
#ifdef Q_OS_UNIX
    // a link to a directory of a work tree is in the work tree
    QVERIFY(QFile::remove(root.filePath("a/.git")));
    QVERIFY(root.mkpath("repo/.git"));
    QVERIFY(root.mkpath("repo/inner"));
    QVERIFY(QFile::link(root.filePath("repo/inner"), root.filePath("linked")));
    QVERIFY(PluginConditions::readGit(root.filePath("linked/doc.graphml")));
#endif
    PluginDocumentFacts facts;
    QCOMPARE(PluginConditions::check(QStringList{"git"}, QString(), facts, {}), QString("the document has no file"));
    facts.file = true;
    QCOMPARE(PluginConditions::check(QStringList{"git"}, QString(), facts, {}),
             QString("the document is not in a git repository"));
}

#include "l4_runner.h"
L4_TEST_MAIN("plugin-core", TestPluginCore)
static LlmProfile profile(const QString& name, const QString& model)
{
    LlmProfile p;
    p.name = name;
    p.model = model;
    p.url = "http://localhost/v1";
    return p;
}

// the llm block names parameters, the key a secret one; an unknown field warns (EDIT-LLM-21)
void TestPluginCore::test_llm_block()
{
    const QByteArray start = R"({"api": 1, "id": "p", "name": "P", "parameters": [
        {"id": "m", "type": "string"}, {"id": "k", "type": "secret", "export": "K"}],
        "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"]},
                    {"id": "b", "label": "B", "result": "log", "argv": ["run"], "llm": false},
                    {"id": "c", "label": "C", "result": "log", "argv": ["run"], "parameters": []}], "llm": )";
    QString error;
    PluginDescriptor d = parsed(start + R"({"model": "m", "key": "k", "seed": "m"}})", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(d.llm.value("model"), QString("m"));
    QCOMPARE(d.llm.size(), 2);
    QCOMPARE(d.warnings, QStringList() << "unknown field 'llm/seed'");
    QVERIFY(d.usesProfile(*d.action("a")));
    QVERIFY(!d.usesProfile(*d.action("b")));
    QVERIFY(d.actionParameters(*d.action("b")).isEmpty());
    QVERIFY(!d.usesProfile(*d.action("c")));
    parsed(start + R"({"model": "x"}})", &error);
    QCOMPARE(error, QString("the llm field 'model' names no parameter"));
    parsed(start + R"({"model": "k"}})", &error);
    QCOMPARE(error, QString("the llm field 'model' does not fit the parameter 'k'"));
    parsed(start + R"({"key": "m"}})", &error);
    QCOMPARE(error, QString("the llm field 'key' does not fit the parameter 'm'"));
}

// the file of --llm-profile; a key in place of its reference is refused, not repeated
void TestPluginCore::test_llm_profile_file()
{
    LlmProfile p;
    QString error;
    QVERIFY(LlmProfile::parse(R"({"url": "u", "model": "m", "timeout": 5})", &p, &error));
    QCOMPARE(p.name, QString("m"));
    QCOMPARE(p.protocol, QString("chat-completions"));
    QCOMPARE(p.timeout, 5);
    QVERIFY(!p.request().contains("key"));
    QCOMPARE(p.contextSize, 0);
    QVERIFY(LlmProfile::parse(R"({"url": "u", "model": "m", "context_size": 65536, "instructions": "ru"})", &p, &error));
    QCOMPARE(p.request().value("context_size").toInt(), 65536);
    QCOMPARE(p.instructions, QString("ru"));
    const char* const broken[] = {
        "[]", R"({"model": "m"})", R"({"url": "u"})", R"({"url": "u", "model": "m", "colour": 1})",
        R"({"url": "u", "model": "m", "timeout": -1})", R"({"url": "u", "model": "m", "timeout": 1.5})",
        R"({"url": "u", "model": "m", "protocol": "soap"})", R"({"url": "u", "model": "m", "instructions": "xx"})", R"({"url": "u", "model": "m", "key": "s3cr3t"})"
    };
    for (const char* json: broken) {
        error.clear();
        QVERIFY2(!LlmProfile::parse(json, &p, &error), json);
        QVERIFY(!error.isEmpty() && !error.contains("s3cr3t"));
    }
}

// the names, the default and the choices of the plugins (EDIT-LLM-1/21)
void TestPluginCore::test_llm_profiles_store()
{
    QSettings().remove("models");
    LlmProfiles& profiles = LlmProfiles::instance();
    LlmProfile found;
    QVERIFY(!profiles.forPlugin("p", &found));
    LlmProfile a = profile("a", "one");
    a.key = "s3cr3t";
    a.effort = "high";
    a.pictures = true;
    a.contextSize = 65536;
    a.instructions = "ru";
    profiles.store(QList<LlmProfile>() << a << profile("a", "two") << profile("", "three"), "a 2");
    const QList<LlmProfile> list = profiles.list();
    QCOMPARE(list.size(), 3);
    QCOMPARE(list.at(1).name, QString("a 2"));
    QCOMPARE(list.at(2).name, QString("three"));
    QCOMPARE(list.first().effort, QString("high"));
    QVERIFY(list.first().pictures);
    QCOMPARE(list.first().contextSize, 65536);
    QCOMPARE(list.first().instructions, QString("ru"));
    QCOMPARE(list.at(1).contextSize, 0);
    // a key is never stored, only a reference to it (EDIT-LLM-2)
    QVERIFY(list.first().key.isEmpty());
    // the default until one is chosen
    QVERIFY(profiles.forPlugin("p", &found));
    QCOMPARE(found.model, QString("two"));
    profiles.setChoice("p", "three");
    QVERIFY(profiles.forPlugin("p", &found));
    QCOMPARE(found.model, QString("three"));
    // a renamed profile stays chosen, a deleted one gives way to the default
    profiles.store(QList<LlmProfile>() << profile("a", "one") << profile("local", "three"), "a", {{"three", "local"}});
    QCOMPARE(profiles.choice("p"), QString("local"));
    profiles.store(QList<LlmProfile>() << profile("a", "one"), "a");
    QVERIFY(profiles.forPlugin("p", &found));
    QCOMPARE(found.model, QString("one"));
    profiles.setChoice("p", QString());
    QSettings().remove("models");
}

// the first profile comes from a plugin with a server, the values of the user first, and
// is made once (EDIT-LLM-25)
void TestPluginCore::test_llm_first_profile()
{
    QSettings().remove("models");
    auto entry = [](const QString& id, const QString& url) {
        PluginEntry e;
        e.descriptor = parsed(QString(R"({"api": 1, "id": "%1", "name": "P", "parameters": [
            {"id": "m", "type": "string", "scope": "persistent", "default": "m-%1"},
            {"id": "u", "type": "string", "scope": "persistent", "default": "%2"}],
            "llm": {"model": "m", "url": "u"},
            "actions": [{"id": "a", "label": "A", "result": "log", "argv": ["run"]}]})").arg(id, url).toUtf8());
        e.status = PluginEntry::statusEnabled;
        return e;
    };
    LlmProfiles& profiles = LlmProfiles::instance();
    profiles.makeFirst(QList<PluginEntry>() << entry("none", ""));
    QVERIFY(profiles.list().isEmpty());
    SettingsManager::instance().setPluginValue("mine", "m", "my-model");
    profiles.makeFirst(QList<PluginEntry>() << entry("none", "") << entry("first", "http://a") << entry("mine", "http://b"));
    QCOMPARE(profiles.list().size(), 1);
    QCOMPARE(profiles.list().first().name, QString("my-model"));
    QCOMPARE(profiles.list().first().url, QString("http://b"));
    // the list emptied by the user stays empty
    profiles.store(QList<LlmProfile>(), QString());
    profiles.makeFirst(QList<PluginEntry>() << entry("first", "http://a"));
    QVERIFY(profiles.list().isEmpty());
    QSettings().remove("models");
    QSettings().remove("plugins/mine");
}

#include "l4-plugin-core.moc"
