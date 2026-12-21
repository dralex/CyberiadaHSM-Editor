/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Element Library: the definitions on the search path (docs/ELEMENTS.md)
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

#ifndef ELEMENT_LIBRARY_H
#define ELEMENT_LIBRARY_H

#include <QJsonValue>
#include <QList>
#include <QMap>
#include <QPair>
#include <QSet>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

class QSvgRenderer;

// a folder of the search path; the origin names it in the dumps
struct ElementFolder {
    QString origin;
    QString path;
};

// a finding of a definition (ELEMENTS.md, Reading a definition)
struct ElementFinding {
    QString rule;
    QString severity;
    // from 1; 0 is the file as a whole
    int line;
    QString message;
};

struct ElementPort {
    QString name;
    QString kind;
    // as written, else the side of the order; empty for a board pin
    QString side;
    QString title;
    // the other marking of the port, drawn after its name: A4 / SDA
    QString alias;
    QString voltage;
    // a board pin: the number the programs use; -1 for none
    int number = -1;
    QStringList capabilities;
    QString requires;
    bool shared = false;
    // drawn on the block of a block diagram though it has no requires (ELEMENTS.md, Presentation)
    bool block = false;
    // a bus port of a block diagram: the ports it stands for in the order of the capabilities
    QStringList members;

    // the name as drawn: with the alias, else alone
    QString label() const;
};

struct ElementParameter {
    QString name;
    QString unit;
    // undefined when there is none (a default QJsonValue is null)
    QJsonValue defaultValue = QJsonValue(QJsonValue::Undefined);
    bool required = false;
    QStringList choices;
    bool hasMin = false;
    double min = 0;
    bool hasMax = false;
    double max = 0;
    bool show = false;
    QString title;
    QString description;
};

struct ElementHeader {
    QString name;
    QString side;
    QStringList pins;
};

struct ElementInternal {
    QString name;
    QString title;
    QString element;
    QStringList ports;
    QList<QPair<QString, QJsonValue>> parameters;
};

struct ElementDefinition {
    QString id;
    // absolute
    QString file;
    ElementFolder folder;
    // false: the file is broken, the id is an unknown type (ARCH-9)
    bool readable = false;
    QString kind;
    QString title;
    QString description;
    // the SVG as written and its absolute path; empty when there is none or it is broken
    QString symbol;
    QString symbolFile;
    // in the order of the file
    QList<ElementPort> ports;
    QList<ElementParameter> parameters;
    QList<ElementHeader> headers;
    QList<ElementInternal> internal;
    // the two ports of a passive part the signal passes between (a resistor), else empty
    QStringList series;
    QList<ElementFinding> findings;

    const ElementPort* port(const QString& name) const;
    const ElementParameter* parameter(const QString& name) const;
    // the label of a port of the definition, else the name itself
    QString portLabel(const QString& name) const;
    // of the circuit, under the devices and the ports: a passive element of electrical ports alone,
    // a supply (docs/ARCH.md, The block diagram and the circuit)
    bool circuit() const;
    // as a block diagram draws it (ELEMENTS.md, Presentation): a device its ports with requires or
    // block, of data or of any kind, those of a bus as one bus port; a board its numbered pins, its
    // data ports and its bus ports after the pins of their header; a circuit element and a system as
    // they are
    ElementDefinition blockDiagram() const;
    // the port of the block variant a port is drawn as: itself, the bus port it is a member of, else
    // the only port of no bus it is folded into (the cathode of an LED into the anode); empty for none
    QString blockPort(const QString& name) const;
};

// a bus a block diagram draws as one port: its name, the kind of the port, the capabilities of
// its pins in their order
struct ElementBus {
    QString name;
    QString kind;
    QStringList capabilities;
};
const QList<ElementBus>& elementBuses();

// a definition file on the search path
struct ElementFile {
    ElementFolder folder;
    QString file;
};

class ElementLibrary {
public:
    static ElementLibrary& instance();

    // the project root (projectRoot()); a change drops the cache
    void setProjectFolder(const QString& root);
    QString projectFolder() const { return project; }
    // --element-path: these folders replace all but the project's
    void setCustomPath(const QStringList& dirs);
    // the interface language of the texts; the source language translates nothing
    void setLanguage(const QString& code);

    QList<ElementFolder> searchPath() const;
    // the first definition of the id on the path, read once; nullptr when no file has it;
    // valid until rescan() or a change of the path
    const ElementDefinition* definition(const QString& id);
    // the ids of every definition file on the path, sorted
    QStringList ids() const;
    // the files of the id the first one hides
    QList<ElementFile> shadowed(const QString& id) const;
    // the text in the interface language through i18n/<code>.json of the definition's folder
    QString text(const ElementDefinition& definition, const QString& english) const;
    // the symbol of the definition; nullptr when there is none
    QSvgRenderer* symbol(const ElementDefinition& definition);
    // read the files again on the next use
    void rescan();
    // changes with every rescan: what was read with the definitions is out of date
    int state() const { return scans; }

    // a definition read from the file, outside the cache (the tests, the checks)
    static ElementDefinition read(const ElementFolder& folder, const QString& file);

private:
    ElementLibrary() = default;
    QList<ElementFile> files(const QString& id) const;
    // the translations of the folder in the language, read once
    const QMap<QString, QString>& translations(const QString& folder, QList<ElementFinding>* findings);

    int scans = 0;
    QString project;
    QStringList customPath;
    QString language;
    QMap<QString, ElementDefinition> cache;
    QSet<QString> missing;
    QMap<QString, QMap<QString, QString>> folderTexts;
    QMap<QString, ElementFinding> folderFindings;
    QMap<QString, QSharedPointer<QSvgRenderer>> symbols;
};

// the library read for another project while it lives
class ProjectLibraryScope {
public:
    explicit ProjectLibraryScope(const QString& root): before(ElementLibrary::instance().projectFolder())
        { ElementLibrary::instance().setProjectFolder(root); }
    ~ProjectLibraryScope() { ElementLibrary::instance().setProjectFolder(before); }
    ProjectLibraryScope(const ProjectLibraryScope&) = delete;
    ProjectLibraryScope& operator=(const ProjectLibraryScope&) = delete;

private:
    QString before;
};

#endif
