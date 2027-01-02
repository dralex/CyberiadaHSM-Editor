/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The files of a project as edited, read for the checks and the sync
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

#ifndef PROJECT_FILES_H
#define PROJECT_FILES_H

#include <functional>

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QMap>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

#include "data_model.h"
#include "platform_catalog.h"
#include "program_code.h"

class ProjectModel;

// a data description of the project
struct ProjectDataFile {
    QString   file;
    // relative to the folder of the project
    QString   label;
    DataModel model;
};

// a program: an entry or one that an architecture runs
struct ProjectProgram {
    QString            file;
    QString            label;
    // the described one, empty without a description
    QString            platform;
    // the bits of the types of C
    QMap<QString, int> types;
    // of the platform, not readable without one
    PlatformDescription description;
    bool               inC = false;
    // in the order of the document
    QList<ProgramCode> machines;

    bool uses(const QString& name) const;
};

// The documents, the texts and the entries of a project: a file open in a tab as edited there, the
// others of the disk, each read once. No GUI; an object lives for one check or one sync
class ProjectFiles {
    Q_DECLARE_TR_FUNCTIONS(ProjectFiles)
public:
    // the document of the file as edited in its tab, nullptr when no tab has it
    typedef std::function<const Cyberiada::Document*(const QString& file)> OpenDocuments;
    // the text of the file as edited in its tab, a null string when no tab has it
    typedef std::function<QString(const QString& file)> OpenTexts;

    // the value of a quantity, its own or of the architecture
    struct Value {
        bool    known = false;
        double  number = 0;
        // why the architecture gives none: DATA-3, DATA-4
        QString rule;
        QString message;
    };

    explicit ProjectFiles(const OpenDocuments& tabs = OpenDocuments(), const OpenTexts& texts = OpenTexts());

    // a diagram or an architecture of the disk; null when it cannot be read
    static QSharedPointer<Cyberiada::LocalDocument> readDocument(const QString& file);
    // the same of its bytes
    static QSharedPointer<Cyberiada::LocalDocument> decodeDocument(const QByteArray& bytes);
    // an absolute clean path; empty for an empty one
    static QString             clean(const QString& file);
    // a path written in a file: relative to its folder
    static QString             beside(const QString& file, const QString& path);

    const Cyberiada::Document* document(const QString& file, QString* error);
    // the block diagram implements/ of a circuit names, absolute; empty for none, for a block diagram and
    // for a file not saved yet (docs/ARCH.md, The block diagram and the circuit)
    static QString             implementedFile(const Cyberiada::Document* document, const QString& file);
    // the circuits whose implements/ names the block diagram, as edited: of the architecture entries of
    // its project, else the diagrams of its folder
    QStringList                implementingCircuits(const QString& blockDiagram);
    // empty for a file that cannot be read
    QString                    text(const QString& file) const;

    // the entries of the project; nothing for an invalid one
    void                       read(const ProjectModel& project);
    // its data descriptions, architectures and ontology pages alone: enough for value()
    void                       readData(const ProjectModel& project);
    // the programs an architecture runs alone, outside a project too; file: its own
    void                       readRuns(const Cyberiada::Document* architecture, const QString& file);
    // one more program; an automaton has no code
    void                       addProgram(const Cyberiada::Document* document, const QString& file);
    void                       clear();
    bool                       isValid() const { return valid; }
    const QStringList&         architectures() const { return m_architectures; }
    // the pages of the ontology
    const QStringList&         ontologies() const { return m_ontologies; }
    const QList<ProjectProgram>& programs() const { return m_programs; }
    const QList<ProjectDataFile>& dataFiles() const { return m_dataFiles; }
    const ProjectProgram*      program(const QString& file) const;
    // relative to the folder of the project
    QString                    label(const QString& file) const;
    // the data compared with the programs: one description instead of all
    void                       setData(const ProjectDataFile& description);

    // a quantity of the description: its value, else `from` the architecture
    Value                      value(const QString& description, const DataQuantity& quantity);

private:
    OpenDocuments              tabs;
    OpenTexts                  texts;
    QHash<QString, QSharedPointer<Cyberiada::LocalDocument>> files;
    QHash<QString, QString>    failed;

    bool                       valid = false;
    QString                    folder;
    QStringList                m_architectures;
    QStringList                m_ontologies;
    QList<ProjectProgram>      m_programs;
    QList<ProjectDataFile>     m_dataFiles;
};

#endif
