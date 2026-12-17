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

#include <functional>

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QSet>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

#include "cyberiadamlpp.h"

#include "data_model.h"
#include "markdown_importer.h"
#include "markdown_tools.h"
#include "platform_catalog.h"
#include "program_code.h"

class ArchLayout;
class ArchNets;
class ProjectModel;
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

    // what an element is outlined for
    bool    serious() const { return severity != "info"; }
};

// No GUI: the findings over documents already read, and over the files of a project. An object
// is one check: the files it reads and the definitions it reports are kept till its end
class ProjectChecks {
    Q_DECLARE_TR_FUNCTIONS(ProjectChecks)
public:
    // the document of the file as edited in its tab, nullptr when no tab has it
    typedef std::function<const Cyberiada::Document*(const QString& file)> OpenDocuments;
    // the text of the file as edited in its tab, a null string when no tab has it
    typedef std::function<QString(const QString& file)> OpenTexts;

    explicit ProjectChecks(const OpenDocuments& tabs = OpenDocuments(), const OpenTexts& texts = OpenTexts());

    // a diagram or an architecture of the disk; null when it cannot be read
    static QSharedPointer<Cyberiada::LocalDocument> readDocument(const QString& file);

    // file: of the document, empty when it has none
    QList<CheckFinding> checkArchitecture(const Cyberiada::Document* document, const QString& file);
    // a state machine document, an automaton by its own rules (EXT-FA); a program of the project
    // is compared with its data descriptions too
    QList<CheckFinding> checkProgram(const Cyberiada::Document* document, const QString& file,
                                     const ProjectModel& project);
    // a data description and the programs that differ from it; the project may be invalid
    QList<CheckFinding> checkData(const QString& text, const QString& file, const ProjectModel& project);
    // CYBERIADA.md, its architectures, programs and data descriptions and the programs the
    // architectures run, each file once
    QList<CheckFinding> checkProject(const ProjectModel& project);

private:
    struct DataFile {
        QString   file;
        // relative to the folder of the project
        QString   label;
        DataModel model;
    };
    struct ProgramFile {
        QString            file;
        QString            platform;
        // the bits of the types of C
        QMap<QString, int> types;
        bool               inC = false;
        QList<ProgramCode> machines;

        bool uses(const QString& name) const;
    };
    struct TextFile {
        bool                       read = false;
        QString                    text;
        QList<MarkdownHeading>     headings;
        QVector<MarkdownMathRange> formulas;
    };
    // the value of a quantity, its own or of the architecture
    struct Value {
        bool    known = false;
        double  number = 0;
        // why the architecture gives none: DATA-3, DATA-4
        QString rule;
        QString message;
    };

    void                report(const QString& rule, const char* severity, const QString& element,
                               const QString& message);
    const Cyberiada::Document* document(const QString& file, QString* error);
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
    void                boardSettings(const PlatformDescription& platform, const ArchElementPlace& place);
    void                drivenElements(const PlatformDescription& platform, const ArchLayout& layout,
                                       const ArchNets& nets);
    void                events(const PlatformDescription& platform, const Cyberiada::StateMachine* machine);

    // project_checks_data.cpp: what the rules of the data need of the project
    void                readProject(const ProjectModel& project);
    QString             fileText(const QString& path) const;
    void                reportAt(const char* rule, const char* severity, const DataModel& model, int position,
                                 const QString& message);
    // the findings in the text of one description; others: compared with it for the names
    void                data(const DataFile& description, const QList<DataFile>& others);
    void                dataNames(const DataFile& description, const QList<DataFile>& others);
    void                dataQuantity(const DataFile& description, const DataQuantity& quantity);
    void                dataConstant(const DataFile& description, const DataCode& code, const DataQuantity& quantity);
    void                dataVariable(const DataFile& description, const DataCode& code, const DataQuantity& quantity);
    bool                dataFits(const DataFile& description, const DataCode& code, double value);
    void                dataOntology(const DataFile& description, const DataQuantity& quantity);
    // DATA-10, DATA-11 in the program
    void                programData(const QString& path);
    Value               valueOf(const DataFile& description, const DataQuantity& quantity);

    OpenDocuments       tabs;
    OpenTexts           texts;
    QList<CheckFinding> findings;
    // the file being checked
    QString             file;
    QHash<QString, QSharedPointer<Cyberiada::LocalDocument>> files;
    QHash<QString, QString> failed;
    // the definitions and the descriptions told of
    QSet<QString>       told;
    // the programs of run/ met
    QStringList         programs;

    // read by readProject()
    bool                inProject = false;
    QStringList         architectures;
    QList<ProgramFile>  programFiles;
    QList<DataFile>     dataFiles;
    QHash<QString, TextFile> textFiles;
};

#endif
