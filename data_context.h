/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What the project says of a data description: the values, the programs, the completions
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

#ifndef DATA_CONTEXT_H
#define DATA_CONTEXT_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

#include "data_model.h"
#include "ontology_symbols.h"
#include "program_names.h"
#include "project_files.h"

class ProjectModel;

// a program that has a code name: the icon of the column Programs (EDIT-DATA-13)
struct DataProgram {
    Q_DECLARE_TR_FUNCTIONS(DataProgram)
public:
    QString file;
    // relative to the folder of the project
    QString label;
    QString name;
    // the component of the constants, the declaration or the text that prints the column
    QString element;
    // the value of a constant, the type of a variable
    QString now;
    // the value here of a constant out of sync
    QString wanted;
    bool    column = false;
    bool    outOfSync = false;

    // the line of the tooltip
    QString text() const;
};
typedef QList<DataProgram> DataPrograms;
Q_DECLARE_METATYPE(DataProgram)
Q_DECLARE_METATYPE(DataPrograms)

// A value, computed when the table is shown; no GUI
class DataContext {
public:
    // file: of the description, empty when it has none; outside a project only the own values
    static DataContext read(ProjectFiles files, const ProjectModel& project, const DataModel& model, const QString& file);

    // by the id of the quantity
    QHash<QString, ProjectFiles::Value> values;
    // by the code name, in the order of the programs of the project
    QHash<QString, DataPrograms>        programs;
    // R1.R: what a Value may take of the architectures
    QStringList                         parameters;
    // docs/ontology.md#scale
    QStringList                         headings;
    // record:<id> of the default store, record:<store>/<id> of the others
    QStringList                         records;
    // of the description, absolute
    QString                             file;
    // the names of the programs no description has (EDIT-DATA-17)
    QList<ProgramName>                  names;
    // the new symbols of the ontology a name may take
    QList<OntologyRow>                  added;

    // the ids of the records of a store, the newest last; the folder of the description, empty for
    // one without a file
    static QStringList recordsOf(const DataStore& store, const QString& folder);
};

#endif
