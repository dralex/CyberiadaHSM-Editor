/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Plugin Descriptor (plugin.json, docs/PLUGIN-API.md)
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

#ifndef PLUGIN_DESCRIPTOR_H
#define PLUGIN_DESCRIPTOR_H

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>

#include "cyberiada_constants.h"
#include "plugin_conditions.h"

struct PluginParameter {
    enum Type {
        typeString = 0,
        typeText,
        typeInt,
        typeDouble,
        typeBool,
        typeEnum,
        typeFile,
        typeDir,
        typeSecret
    };
    enum Scope {
        scopeRun = 0,
        scopePersistent,
        scopeDocument
    };

    QString id;
    Type type = typeString;
    QString label;
    QString description;
    // the default as text: a bool is true/false, a number its decimal form
    QString defaultValue;
    Scope scope = scopeRun;
    bool required = false;

    // the type options
    QString language;            // text: the highlighting rules
    bool hasMin = false;         // int, double
    bool hasMax = false;
    double min = 0.0;
    double max = 0.0;
    QStringList choices;         // enum: the values
    QStringList choiceLabels;    // enum: the shown labels, translated
    QString filter;              // file
    bool saveFile = false;       // file: choose a new file
    bool create = false;         // dir: make a missing directory
    QString exportName;          // secret: the variable of the child process
    bool machine = false;        // string: the state machines of the document

    bool isStored() const { return scope != scopeRun; }
};

// an argv element: a plain string, or the strings added when a parameter is
// true or not empty
struct PluginArgument {
    QString text;
    QString condition;
    QStringList arguments;

    bool isConditional() const { return !condition.isEmpty(); }
};

// the sources of the recordings (EDIT-PLUG-68)
extern const char* const RECORD_DEVICE;
extern const char* const RECORD_SIMULATOR;

struct PluginAction {
    enum Result {
        resultReplace = 0,
        resultNewDocument,
        resultDiagnostics,
        resultFiles,
        resultLog,
        resultDiff,
        // the documents the plugin lists in ${open} (EDIT-PLUG-65)
        resultOpen,
        // a result this editor does not know: the action needs a newer one (EDIT-PLUG-59)
        resultUnknown
    };

    QString id;
    QString label;
    QString description;
    QString icon;
    Result result = resultLog;
    // the result as the descriptor names it
    QString resultText;
    // the mode ids of the tabs the action works in (EDIT-PLUG-56)
    QStringList modes;
    QList<PluginArgument> argv;
    QList<int> exitOk;
    int timeout = PLUGIN_TIMEOUT_DEFAULT;
    // the parameters the action uses; all of them without the list
    bool hasParameterList = false;
    QStringList parameters;
    QString outdir;
    bool loadStrict = false;
    bool loadReconstruct = false;
    bool save = false;
    bool cwdDocument = false;
    bool toolbar = false;
    // the metainformation the action fills in before its run (EDIT-PLUG-34)
    QList<QPair<QString, QString> > meta;
    // a session action of the session block (docs/PLUGINS.md, Level 2)
    bool session = false;
    // a session action: the one-shot actions it supersedes (EDIT-PLUG-36)
    QStringList replaces;
    // a session action: the source of the recordings it is, RECORD_DEVICE or RECORD_SIMULATOR, empty
    // for none (EDIT-PLUG-68)
    QString record;
    // a one-shot action a session action replaces: not in the menu or the toolbar
    bool hidden = false;
    // false for an action that asks no model: it has no parameter of the llm block
    // (EDIT-LLM-21)
    bool llm = true;
    // the user gives it documents (EDIT-PLUG-70); a session of protocol 3 with edits changes them
    // through the editor (EDIT-PLUG-71)
    bool context = false;
    bool edits = false;
    // what the action tells a model, which may run it then (EDIT-PLUG-72); empty: not a tool
    QString tool;
    // the same of an action the model only prepares: the user starts it (EDIT-PLUG-74)
    QString handOver;
    // the conditions of the action (EDIT-PLUG-50..54); reason replaces the reason of a
    // failing when token
    PluginRequirements requirements;
    QStringList when;
    QString reason;

    bool changesDocument() const { return result == resultReplace; }
    // the result name of the dumps: the descriptor's own for an unknown one
    QString resultId() const;
    // the modes of an action without modes
    static QStringList defaultModes();
    // save and cwd: document need the document file to be current
    bool needsSavedDocument() const { return save || cwdDocument; }
};

struct PluginDescriptor {
    int api = 0;
    QString id;
    QString name;
    QString version;
    QString description;
    QString icon;
    QString interpreter;
    // the plugin directory, absolute
    QString dir;
    QList<QPair<QString, QString> > env;
    // the system the whole plugin needs (EDIT-PLUG-50/51)
    PluginRequirements requirements;
    QList<PluginParameter> parameters;
    // the language files, relative to the plugin directory (EDIT-PLUG-60)
    QStringList languages;
    // the folders of platform descriptions, relative to it (EDIT-PLUG-67)
    QStringList platforms;
    // the parameters a model profile fills: the field of the profile -> the parameter
    // (EDIT-LLM-21)
    QMap<QString, QString> llm;
    // the one-shot actions, then the session actions
    QList<PluginAction> actions;
    // the session.version of the session actions kept, 0 without them
    int sessionVersion = 0;
    // the unknown fields, ignored within the major (EDIT-PLUG-3)
    QStringList warnings;

    const PluginAction* action(const QString& actionId) const;
    const PluginParameter* parameter(const QString& parameterId) const;
    QList<const PluginParameter*> actionParameters(const PluginAction& action) const;
    // the action has a parameter the profile fills
    bool usesProfile(const PluginAction& action) const;
    // a plugin with stored parameters gets a Settings... entry
    bool hasStoredParameters() const;
    // the absolute path of an icon given relative to the plugin directory
    QString iconPath(const QString& icon) const;
    // the texts in the language from i18n/<language>.json, keyed by the source text;
    // a text without a translation stays (EDIT-UI-4)
    void translate(const QString& language);

    // false with the reason when the descriptor breaks a rule of the contract
    static bool parse(const QByteArray& json, const QString& dir,
                      PluginDescriptor* out, QString* error);
    static QString resultName(PluginAction::Result result);
    static QString typeName(PluginParameter::Type type);
    // the id of a plugin, an action or a parameter
    static bool validId(const QString& id);
};

#endif
