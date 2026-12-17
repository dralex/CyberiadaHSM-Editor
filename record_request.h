/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What Record Measurements asks for and what the project offers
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

#ifndef RECORD_REQUEST_H
#define RECORD_REQUEST_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

#include "plugin_values.h"
#include "repository_status.h"

struct RecordRequest {
    enum Source { sourceDevice = 0, sourceSimulator, sourceImport };

    // absolute
    QString      program;
    Source       source = sourceDevice;
    // the scenario, the file to import
    QString      file;
    // the parameters of the action asked for, the others have their stored values
    PluginValues values;
    // the revision of an import, empty: the one the file tells
    QString      build;
    // the name, empty for the first one
    QString      store;
    QString      note;
};

// a session action with `record`, or why there is none
struct RecordAction {
    QString                       plugin;
    QString                       action;
    QString                       reason;
    QList<const PluginParameter*> parameters;
    PluginValues                  values;
};

// for one program of the project
struct RecordOptions {
    // absolute, empty without one
    QString           architecture;
    QString           data;
    // of HEAD, empty before the first one
    QString           commit;
    // why the files do not tell what is recorded: not saved, not committed
    QStringList       problems;
    // relative to the work tree, those a commit takes; empty when it cannot help
    QStringList       files;
    QStringList       stores;
    QStringList       storeTitles;
    RecordAction      device;
    RecordAction      simulator;
    // the commits of the program, the newest first
    QVector<LogEntry> builds;
};

#endif
