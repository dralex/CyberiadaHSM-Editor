/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The checks of the architectures, the programs and the project (docs/ARCH.md, Checks)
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

#ifndef PROJECT_CHECKS_H
#define PROJECT_CHECKS_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

#include "ontology_symbols.h"
#include "platform_catalog.h"
#include "program_events.h"
#include "project_files.h"
#include "sync_engine.h"

class ArchLayout;
class ArchNets;
class ProjectModel;
struct CodeLanguage;
struct ArchElementPlace;

struct CheckFinding {
    QString rule;
    // error, warning or info
    QString severity;
    // absolute; empty for a document not saved yet
    QString file;
    // the id of an element, a port or a connection of the document; empty for none
    QString element;
    // from 1; 0 without a place in a text
    int     line = 0;
    int     column = 0;
    QString message;
    // the name a fix takes: of DATA-11 and PROG-6
    QString subject;

    // what an element is outlined for
    bool    serious() const { return severity != "info"; }
};

// No GUI: the findings over documents already read, and over the files of a project. An object
// is one check: the files it reads and the definitions it reports are kept till its end
class ProjectChecks {
    Q_DECLARE_TR_FUNCTIONS(ProjectChecks)
public:
    explicit ProjectChecks(const ProjectFiles& files = ProjectFiles());

    // file: of the document, empty when it has none
    QList<CheckFinding> checkArchitecture(const Cyberiada::Document* document, const QString& file);
    // a state machine document, an automaton by its own rules (EXT-FA); a program of the project
    // is compared with the architectures that run it and the data descriptions too
    QList<CheckFinding> checkProgram(const Cyberiada::Document* document, const QString& file,
                                     const ProjectModel& project);
    // a data description and the programs that differ from it; the project may be invalid
    QList<CheckFinding> checkData(const QString& text, const QString& file, const ProjectModel& project);
    // CYBERIADA.md, its architectures, programs and data descriptions and the programs the
    // architectures run, each file once
    QList<CheckFinding> checkProject(const ProjectModel& project);

    // what is wrong with an event nothing raises, empty for a right one
    static QString      eventProblem(const ProgramEvents& events, const QString& event);

private:
    void                report(const QString& rule, const char* severity, const QString& element,
                               const QString& message);
    // a finding of another file: the other one of a pair of schemes
    void                reportIn(const QString& in, const QString& rule, const char* severity,
                                 const QString& element, const QString& message);
    // the drivers and the events are checked with it; else the reason is a finding
    bool                described(const PlatformDescription& platform, const Cyberiada::Document* document);
    void                architecture(const Cyberiada::Document* document);
    void                program(const Cyberiada::Document* document);
    void                element(const ArchElementPlace& place);
    void                parameters(const ArchElementPlace& place);
    void                reference(const ArchElementPlace& place);
    void                run(const ArchElementPlace& place, const QString& platform);
    void                connections(const Cyberiada::Document* document, const ArchLayout& layout,
                                    const ArchNets& nets);
    void                netKinds(const ArchLayout& layout, const ArchNets& nets, const QSet<int>& reported);
    void                junctions(const Cyberiada::Document* document, const ArchLayout& layout);
    // the stored bends that take a wire through a block
    void                wires(const ArchLayout& layout);
    // the built-ins, the timers and the ports of the boards
    void                boardParts(const PlatformDescription& platform, const ArchLayout& layout, const ArchNets& nets);
    void                boardPorts(const PlatformDescription& platform, const ArchLayout& layout, const ArchNets& nets,
                                   const ArchElementPlace& place);
    void                boardSettings(const PlatformDescription& platform, const ArchElementPlace& place);
    void                drivenElements(const PlatformDescription& platform, const ArchLayout& layout,
                                       const ArchNets& nets);
    // ARCH-17 and ARCH-18: the scheme, implements/ and the pair (docs/ARCH.md, The block diagram and
    // the circuit)
    void                schemes(const Cyberiada::Document* document, const ArchLayout& layout);
    // ARCH-18 of a block diagram and the circuit implementing it, as edited, each pair once
    void                pair(const Cyberiada::Document* blocks, const QString& blocksFile,
                             const Cyberiada::Document* circuit, const QString& circuitFile);
    void                events(const PlatformDescription& platform, const Cyberiada::StateMachine* machine);
    // PROG-6 of a program of C
    void                names(const PlatformDescription& platform, const Cyberiada::StateMachine* machine,
                              const CodeLanguage* language);
    void                aliases(const ProgramEvents& events, const Cyberiada::StateMachine* machine, bool described);

    // the entries of the project and what the sync would change in its programs
    void                readProject(const ProjectModel& project);
    // PROG-4, DATA-10
    void                synced(const QString& program, bool architectures = true);

    // project_checks_data.cpp: the rules of the data
    void                reportAt(const char* rule, const char* severity, const DataModel& model, int position,
                                 const QString& message);
    // the findings in the text of one description; others: compared with it for the names
    void                data(const ProjectDataFile& description, const QList<ProjectDataFile>& others);
    void                dataNames(const ProjectDataFile& description, const QList<ProjectDataFile>& others);
    void                dataQuantity(const ProjectDataFile& description, const DataQuantity& quantity);
    // a source record:[<store>/]<id>
    void                dataRecord(const ProjectDataFile& description, const DataQuantity& quantity);
    void                dataConstant(const ProjectDataFile& description, const DataCode& code, const DataQuantity& quantity);
    void                dataVariable(const ProjectDataFile& description, const DataCode& code, const DataQuantity& quantity);
    bool                dataFits(const ProjectDataFile& description, const DataCode& code, double value);
    // DATA-20
    void                dataCalibration(const ProjectDataFile& description, const DataQuantity& q);
    void                dataOntology(const ProjectDataFile& description, const DataQuantity& quantity);
    // DATA-17 and 19 of one description
    void                dataPages(const ProjectDataFile& description);
    // DATA-16: the symbols without a quantity in any of them
    void                dataSymbols(const QList<ProjectDataFile>& descriptions);
    // DATA-11 in the program
    void                programData(const QString& path);

    // the pages are read through the files of this object
    Q_DISABLE_COPY(ProjectChecks)

    ProjectFiles        files;
    QList<CheckFinding> findings;
    // the file being checked
    QString             file;
    // the definitions and the descriptions told of
    QSet<QString>       told;
    // the programs of run/ met
    QStringList         programs;
    // the circuits whose pair was compared
    QSet<QString>       pairs;

    QList<SyncRow>      syncRows;
    QList<SyncExtra>    syncExtras;
    OntologySymbols     ontology;
    // the ids of the records by the description and the store
    QHash<QString, QStringList> recordIds;
};

#endif
