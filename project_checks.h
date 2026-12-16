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

#include "platform_catalog.h"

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

    explicit ProjectChecks(const OpenDocuments& tabs = OpenDocuments());

    // a diagram or an architecture of the disk; null when it cannot be read
    static QSharedPointer<Cyberiada::LocalDocument> readDocument(const QString& file);

    // file: of the document, empty when it has none
    QList<CheckFinding> checkArchitecture(const Cyberiada::Document* document, const QString& file);
    // a state machine document, an automaton by its own rules (EXT-FA)
    QList<CheckFinding> checkProgram(const Cyberiada::Document* document, const QString& file);
    // CYBERIADA.md, its architectures and programs and the programs the architectures run, each
    // file once
    QList<CheckFinding> checkProject(const ProjectModel& project);

private:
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

    OpenDocuments       tabs;
    QList<CheckFinding> findings;
    // the file being checked
    QString             file;
    QHash<QString, QSharedPointer<Cyberiada::LocalDocument>> files;
    QHash<QString, QString> failed;
    // the definitions and the descriptions told of
    QSet<QString>       told;
    // the programs of run/ met
    QStringList         programs;
};

#endif
