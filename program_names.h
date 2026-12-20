/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The names of the programs that no data description has (docs/DATA.md)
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

#ifndef PROGRAM_NAMES_H
#define PROGRAM_NAMES_H

#include <QCoreApplication>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include "ontology_symbols.h"
#include "project_files.h"

class DataEdit;

// a program that has the name
struct ProgramNamePlace {
    QString file;
    // relative to the folder of the project
    QString label;
    QString element;
};

// a name of the programs with what is proposed for it
struct ProgramName {
    Q_DECLARE_TR_FUNCTIONS(ProgramName)
public:
    enum Source { constantLine, variable, column, undeclared };
    enum Proposal { existing, ontology, fresh };

    QString  name;
    Source   source = constantLine;
    // constant, variable or column
    QString  role;
    // a type of DataType, empty for a column
    QString  type;
    // of a line of the constants
    QString  literal;
    // empty: the one of the quantity
    QString  unit;
    double   scale = 1;
    // an id of the description, of a new symbol of the ontology or a new one
    QString  quantity;
    Proposal proposal = fresh;
    QList<ProgramNamePlace> places;
    // the texts of the quantities the cell offers, the proposed one first
    QStringList choices;

    // the text of a choice of the quantity: k, T (ontology), new SAMPLE
    static QString choiceText(const QString& id, Proposal proposal);
};

// No GUI: computed over files already read
class ProgramNames {
    Q_DECLARE_TR_FUNCTIONS(ProgramNames)
public:
    // description: the file of the data description the proposals are of, one of files.dataFiles();
    // added: the new quantities of the ontology (OntologyRow::added)
    ProgramNames(const ProjectFiles& files, const QString& description, const QList<OntologyRow>& added);

    // in the order of the programs and of their documents
    const QList<ProgramName>& names() const { return m_names; }
    const ProgramName*        name(const QString& name) const;
    // the quantities the cell offers, the proposed one first, as their texts
    QStringList               choices(const ProgramName& name) const;

    // the names of the code of a machine that nothing declares (PROG-6): the components, the modules,
    // the built-ins, the names of the platform and the code names of the data aside
    static QStringList lost(const ProgramCode& code, const PlatformDescription& platform, const QSet<QString>& data);
    // the names the files of the Init Scripts of the program, the file, declare
    static QSet<QString> scriptNames(const ProgramCode& code, const QString& file, const ProjectFiles& files);
    // the code names of the data descriptions
    static QSet<QString> dataNames(const QList<ProjectDataFile>& descriptions);
    // the type of a literal of C: 10U unsigned, 4883L long, 4.88f float; empty for another text
    static QString     literalType(const QString& literal);
    // the unit and the scale of the parts of a name after its first: SAMPLE_MS ms, DIV_X1000 x1000
    static void        unitOf(const QString& name, QString* unit, double* scale);
    // the name bound by a choice of the cell (a text of choices(), an id, new:<id>, empty for the one
    // proposed) as one change of the description, the file; false with the reason in edit.error()
    static bool        describe(DataEdit& edit, const ProgramName& name, const QString& choice,
                                const QList<OntologyRow>& added, const QString& description);

private:
    void               add(const ProgramName& name, const ProjectProgram& program, const QString& element);
    void               propose(ProgramName* name) const;

    DataModel          model;
    QList<OntologyRow> m_added;
    QList<ProgramName> m_names;
};

#endif
