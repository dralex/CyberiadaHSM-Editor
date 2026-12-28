/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The platform descriptions and the project HAL (docs/ARCH.md, PlatformCatalog)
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


#ifndef PLATFORM_CATALOG_H
#define PLATFORM_CATALOG_H

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>

struct ElementDefinition;

// a folder of the search path, a folder per platform in it; the origin names it in the dumps
struct PlatformFolder {
    QString origin;
    QString path;

    bool operator==(const PlatformFolder& f) const { return origin == f.origin && path == f.path; }
};

// why a file is not used: the rule platform-json
struct PlatformFinding {
    QString file;
    // from 1; 0 is the file as a whole
    int     line = 0;
    int     column = 0;
    QString message;
};

// a wiring of a part that gives a value: the port of each condition, empty for none of the kind
struct PlatformWiring {
    QString value;
    // the port on a pin of the board, on a supply, on the ground
    QString pin;
    QString power;
    QString ground;
};

struct PlatformParameter {
    QString     name;
    // the C type; empty when the values are listed
    QString     type;
    QStringList choices;
    bool        hasDefault = false;
    QString     defaultValue;
    bool        optional = false;
    // of a driver: the ports of the element whose board pin gives the value, the first wired one
    QStringList ports;
    // of a driver: the values the wiring gives, the first row that holds
    QList<PlatformWiring> wiring;
    // of a driver: several instances may have one value
    bool        shared = false;
    // of a software driver: the value is a board pin with the capability
    QString     capability;
    QString     description;

    bool required() const { return !hasDefault && !optional; }
};

struct PlatformEvent {
    QString name;
    QString description;
    // the number of the pin the event is of, never raised while the pin is a port; empty for none
    QString pin;
};

struct PlatformMethod {
    QString     name;
    // a module's with a call: of its object (clock.now()); else a C function by its name
    bool        object = false;
    QString     returns;
    // "int value"
    QStringList parameters;
    QString     description;

    // "analog_read()", "print(int row, const char * text)"
    QString signature() const { return name + "(" + parameters.join(", ") + ")"; }
};

// a module (a component of the HAL) or a driver of a part type
struct PlatformComponent {
    QString                  name;
    // of the project HAL
    bool                     project = false;
    // dispatches the events typed in by their names, those of events/ of its declaration
    bool                     inputEvents = false;
    // a driver of no element: its instances are parts of the board (a timer)
    bool                     software = false;
    // the instances at most, 0 for any number, those of the drivers of one group (its own name
    // without one) counted together; the module settings all of them share
    int                      limit = 0;
    QString                  limitGroup;
    QStringList              settings;
    QString                  description;
    // in the order of the file
    QList<PlatformParameter> parameters;
    QList<PlatformEvent>     events;
    QList<PlatformMethod>    methods;

    const PlatformParameter* parameter(const QString& name) const;
    // the board pin of a port of the board (digital-in), nullptr for a timer and for an element
    const PlatformParameter* pin() const;
    bool raises(const QString& event) const;
};

// a built-in instance of the board: led13
struct PlatformInstance {
    QString                        id;
    QString                        type;
    QList<QPair<QString, QString>> values;
};

// what the editor reads of a platform.json; a value
struct PlatformDescription {
    QString                        id;
    QString                        language;
    QString                        description;
    // absolute
    QString                        file;
    PlatformFolder                 folder;
    // false: the file is broken, the platform has no description
    bool                           readable = false;
    // the console: any event comes by its name
    bool                           inputEvents = false;
    // the element type of the board, empty for none; its internal hardware to the modules
    QString                        board;
    QList<QPair<QString, QString>> builtins;
    // the numbers of the HAL that differ from those of the board element
    QMap<QString, int>             pins;
    QList<PlatformComponent>       modules;
    QList<PlatformComponent>       drivers;
    QList<PlatformInstance>        instances;
    // the bits of the types of C: int, long
    QMap<QString, int>             types;
    // the lines of .gitignore
    QStringList                    ignore;
    // the identifiers of the HAL the code may use: names, prefix*, *suffix
    QStringList                    names;
    // the file of the project HAL added, absolute; empty for none
    QString                        hal;
    QList<PlatformFinding>         findings;

    // of one file and one project HAL
    bool sameAs(const PlatformDescription& other) const
    {
        return id == other.id && readable == other.readable && file == other.file && hal == other.hal;
    }
    const PlatformComponent* module(const QString& name) const;
    // the drivers counted together against the limit of one: "pwm-out', 'servo-out"
    QString limitedTypes(const PlatformComponent& driver) const;
    const PlatformComponent* driver(const QString& type) const;
    const PlatformInstance*  instance(const QString& id) const;
    // a module or the driver of a built-in instance, nullptr for another name
    const PlatformComponent* component(const QString& id) const;
    // the hardware of the board gives the component
    bool onBoard(const QString& id) const;
    // the HAL gives the identifier: one of names
    bool givesName(const QString& name) const;
    // the pin of the board of the number the programs use; empty for none
    QString pinOf(const ElementDefinition& board, int number) const;
    // the number of a pin, -1 for none
    int pinNumber(const ElementDefinition& board, const QString& pin) const;
};

class PlatformCatalog {
public:
    static PlatformCatalog& instance();

    // --platform-path: these folders replace the others
    void setCustomPath(const QStringList& dirs);
    // the folders the plugins switched on bring (EDIT-PLUG-67)
    void setPluginPath(const QList<PlatformFolder>& folders);

    QList<PlatformFolder> searchPath() const;
    // the ids of the platforms on the path, sorted
    QStringList ids() const;
    // the first description of the id on the path, read once, a broken one with its finding;
    // nullptr when no folder has it; valid until rescan() or a change of the path
    const PlatformDescription* description(const QString& id);
    // the readable one
    const PlatformDescription* platform(const QString& id);
    // with the modules and the drivers of hal/<id>.json of the folder of the file or of its
    // parent; not readable when the platform is not
    PlatformDescription forFile(const QString& id, const QString& file);
    // read the files again on the next use
    void rescan();

    // a description read from the file, outside the cache (the tests)
    static PlatformDescription read(const PlatformFolder& folder, const QString& file);

private:
    PlatformCatalog() = default;

    QStringList                        customPath;
    QList<PlatformFolder>              pluginPath;
    QMap<QString, PlatformDescription> cache;
    // the descriptions with a project HAL, by its file, while the file stays as it was
    struct Project {
        QDateTime           modified;
        qint64              size = 0;
        PlatformDescription description;
    };
    QHash<QString, Project>            projects;
};

#endif
