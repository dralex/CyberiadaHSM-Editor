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


#include <algorithm>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include "platform_catalog.h"
#include "cyberiada_constants.h"
#include "element_library.h"
#include "json_text.h"

namespace {

// the sections of the modules and of the drivers
const char* const SECTION_MODULES = "components";
const char* const SECTION_DRIVERS = "drivers";

// the digits a number of a description keeps as text
const int NUMBER_PRECISION = 15;
// a name of `names` that ends a prefix or starts a suffix
const QChar NAME_PATTERN('*');

// a default or a listed value as the diagrams write it
QString valueText(const QJsonValue& value)
{
    if (value.isString()) return value.toString();
    if (value.isDouble()) return QString::number(value.toDouble(), 'g', NUMBER_PRECISION);
    if (value.isBool()) return value.toBool() ? "1" : "0";
    return QString();
}

QStringList strings(const QJsonValue& value)
{
    QStringList list;
    for (const QJsonValue& item : value.toArray()) {
        if (item.isString()) list << item.toString();
    }
    return list;
}

// a file read as a JSON object; false with the finding
class Source {
public:
    explicit Source(const QString& path): file(path) {}

    bool read(QList<PlatformFinding>* findings)
    {
        QFile f(file);
        PlatformFinding finding;
        finding.file = file;
        if (!f.open(QIODevice::ReadOnly)) {
            finding.message = QCoreApplication::translate("PlatformCatalog", "cannot read the file: %1").arg(f.errorString());
            findings->append(finding);
            return false;
        }
        text = QString::fromUtf8(f.readAll());
        JsonCheck check = checkJson(text);
        QJsonDocument doc = check.ok ? QJsonDocument::fromJson(text.toUtf8()) : QJsonDocument();
        if (doc.isObject()) {
            object = doc.object();
            return true;
        }
        finding.line = check.ok ? 0 : check.line;
        finding.column = check.ok ? 0 : check.column;
        finding.message = check.ok ? QCoreApplication::translate("PlatformCatalog", "not a JSON object") : check.message;
        findings->append(finding);
        return false;
    }

    // the keys of the object at the path in the order of the file
    QStringList keys(const QStringList& path) const { return jsonObjectKeys(text, path); }

    QString     file;
    QString     text;
    QJsonObject object;
};

QList<PlatformParameter> readParameters(const Source& source, const QJsonObject& owner, const QStringList& path)
{
    QList<PlatformParameter> list;
    const QJsonObject all = owner.value("parameters").toObject();
    for (const QString& name : source.keys(path + QStringList("parameters"))) {
        const QJsonObject o = all.value(name).toObject();
        PlatformParameter p;
        p.name = name;
        const QJsonValue type = o.value("type");
        if (type.isArray()) {
            for (const QJsonValue& choice : type.toArray()) p.choices << valueText(choice);
        } else {
            p.type = type.toString();
        }
        p.hasDefault = o.contains("default");
        p.defaultValue = valueText(o.value("default"));
        p.optional = o.value("optional").toBool();
        const QJsonValue port = o.value("port");
        for (const QJsonValue& one : port.isArray() ? port.toArray() : QJsonArray{ port }) {
            if (!one.toString().isEmpty()) p.ports << one.toString();
        }
        for (const QJsonValue& row : o.value("wiring").toArray()) {
            const QJsonObject r = row.toObject();
            PlatformWiring w;
            w.value = valueText(r.value("value"));
            w.pin = r.value("pin").toString();
            w.power = r.value("power").toString();
            w.ground = r.value("ground").toString();
            // a row without a condition would always hold
            if (!w.value.isEmpty() && !(w.pin + w.power + w.ground).isEmpty()) p.wiring << w;
        }
        p.shared = o.value("shared").toBool();
        p.capability = o.value("capability").toString();
        p.description = o.value("description").toString();
        list << p;
    }
    return list;
}

QList<PlatformComponent> readComponents(const Source& source, const QString& section, const QString& events,
                                        bool project)
{
    QList<PlatformComponent> list;
    const QJsonObject all = source.object.value(section).toObject();
    for (const QString& name : source.keys(QStringList(section))) {
        const QJsonObject o = all.value(name).toObject();
        const QStringList path = QStringList() << section << name;
        PlatformComponent c;
        c.name = name;
        c.project = project;
        c.inputEvents = o.value("inputEvents").toBool();
        c.software = o.value("software").toBool();
        c.limit = o.value("limit").toInt();
        c.limitGroup = o.value("limitGroup").toString(name);
        c.settings = strings(o.value("settings"));
        c.description = o.value("description").toString();
        c.parameters = readParameters(source, o, path);
        const QJsonObject raised = o.value(events).toObject();
        for (const QString& event : source.keys(path + QStringList(events))) {
            const QJsonObject e = raised.value(event).toObject();
            c.events << PlatformEvent{event, e.value("description").toString(), valueText(e.value("pin"))};
        }
        const QJsonObject methods = o.value("methods").toObject();
        for (const QString& method : source.keys(path + QStringList("methods"))) {
            const QJsonObject m = methods.value(method).toObject();
            PlatformMethod entry;
            entry.name = method;
            // a driver's methods are of its instances
            entry.object = section == SECTION_MODULES && m.contains("call");
            entry.returns = m.value("returns").toString();
            entry.description = m.value("description").toString();
            for (const QJsonValue& argument : m.value("parameters").toArray()) {
                const QJsonObject a = argument.toObject();
                entry.parameters << (a.value("type").toString() + " " + a.value("name").toString()).trimmed();
            }
            c.methods << entry;
        }
        list << c;
    }
    return list;
}

// one of the same name replaces the platform's, the others follow it
void addProject(QList<PlatformComponent>* to, const QList<PlatformComponent>& components)
{
    for (const PlatformComponent& c : components) {
        auto same = std::find_if(to->begin(), to->end(),
                                 [&c](const PlatformComponent& p) { return p.name == c.name; });
        if (same == to->end()) to->append(c);
        else *same = c;
    }
}

const PlatformComponent* named(const QList<PlatformComponent>& list, const QString& name)
{
    for (const PlatformComponent& c : list) {
        if (c.name == name) return &c;
    }
    return nullptr;
}

} // namespace

const PlatformParameter* PlatformComponent::parameter(const QString& parameter) const
{
    for (const PlatformParameter& p : parameters) {
        if (p.name == parameter) return &p;
    }
    return nullptr;
}

const PlatformParameter* PlatformComponent::pin() const
{
    for (const PlatformParameter& p : parameters) {
        if (software && !p.capability.isEmpty()) return &p;
    }
    return nullptr;
}

bool PlatformComponent::raises(const QString& event) const
{
    return std::any_of(events.begin(), events.end(), [&event](const PlatformEvent& e) { return e.name == event; });
}

const PlatformComponent* PlatformDescription::module(const QString& name) const
{
    return named(modules, name);
}

QString PlatformDescription::limitedTypes(const PlatformComponent& driver) const
{
    QStringList types;
    for (const PlatformComponent& d : drivers) {
        if (d.limitGroup == driver.limitGroup) types << d.name;
    }
    return types.join("', '");
}

const PlatformComponent* PlatformDescription::driver(const QString& type) const
{
    return named(drivers, type);
}

const PlatformInstance* PlatformDescription::instance(const QString& name) const
{
    for (const PlatformInstance& i : instances) {
        if (i.id == name) return &i;
    }
    return nullptr;
}

const PlatformComponent* PlatformDescription::component(const QString& id) const
{
    // a module of the name of an instance comes first, as in hsmc
    if (const PlatformComponent* found = module(id)) return found;
    const PlatformInstance* builtin = instance(id);
    return builtin ? driver(builtin->type) : nullptr;
}

bool PlatformDescription::givesName(const QString& name) const
{
    for (const QString& n : names) {
        if (n == name || (n.endsWith(NAME_PATTERN) && name.startsWith(n.left(n.size() - 1))) ||
            (n.startsWith(NAME_PATTERN) && name.endsWith(n.mid(1)))) return true;
    }
    return false;
}

bool PlatformDescription::onBoard(const QString& id) const
{
    return std::any_of(builtins.begin(), builtins.end(),
                       [&id](const QPair<QString, QString>& b) { return b.second == id; });
}

int PlatformDescription::pinNumber(const ElementDefinition& definition, const QString& pin) const
{
    const ElementPort* port = definition.port(pin);
    const int number = port ? port->number : -1;
    return number < 0 || definition.id != board ? number : pins.value(pin, number);
}

QString PlatformDescription::pinOf(const ElementDefinition& definition, int number) const
{
    for (const ElementPort& port : definition.ports) {
        if (number >= 0 && pinNumber(definition, port.name) == number) return port.name;
    }
    return QString();
}

PlatformCatalog& PlatformCatalog::instance()
{
    static PlatformCatalog catalog;
    return catalog;
}

void PlatformCatalog::setCustomPath(const QStringList& dirs)
{
    if (dirs == customPath) return;
    customPath = dirs;
    rescan();
}

void PlatformCatalog::setPluginPath(const QList<PlatformFolder>& folders)
{
    pluginPath = folders;
    // a scan of the plugins reads their files again
    rescan();
}

QList<PlatformFolder> PlatformCatalog::searchPath() const
{
    QList<PlatformFolder> folders;
    int n = 1;
    if (!customPath.isEmpty()) {
        for (const QString& dir : customPath) {
            folders << PlatformFolder{QString("platform-path %1").arg(n++), QDir(dir).absolutePath()};
        }
        return folders;
    }
    const QString variable = QString::fromLocal8Bit(qgetenv(PLATFORM_PATH_VARIABLE));
    // split without the flag, as the element library
    for (const QString& dir : variable.split(QDir::listSeparator())) {
        if (!dir.isEmpty()) folders << PlatformFolder{QString("env %1").arg(n++), QDir(dir).absolutePath()};
    }
    return folders + pluginPath;
}

QStringList PlatformCatalog::ids() const
{
    QSet<QString> found;
    for (const PlatformFolder& folder : searchPath()) {
        const QDir dir(folder.path);
        for (const QString& id : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (QFileInfo(dir.filePath(id + "/" PLATFORM_FILE)).isFile()) found.insert(id);
        }
    }
    QStringList result = found.values();
    result.sort();
    return result;
}

const PlatformDescription* PlatformCatalog::description(const QString& id)
{
    // an id names a folder, never a path
    if (id.isEmpty() || id.startsWith('.') || id.contains('/') || id.contains('\\')) return nullptr;
    auto it = cache.find(id);
    if (it != cache.end()) return it.value().file.isEmpty() ? nullptr : &it.value();
    PlatformDescription found;
    for (const PlatformFolder& folder : searchPath()) {
        const QFileInfo file(QDir(folder.path).filePath(id + "/" PLATFORM_FILE));
        if (!file.isFile()) continue;
        found = read(folder, file.absoluteFilePath());
        if (found.readable && found.id != id) {
            found.readable = false;
            PlatformFinding finding;
            finding.file = found.file;
            finding.message = QCoreApplication::translate("PlatformCatalog", "the platform '%1' in the folder '%2'").arg(found.id, id);
            found.findings << finding;
        }
        found.id = id;
        break;
    }
    const PlatformDescription& kept = cache.insert(id, found).value();
    return kept.file.isEmpty() ? nullptr : &kept;
}

const PlatformDescription* PlatformCatalog::platform(const QString& id)
{
    const PlatformDescription* d = description(id);
    return d && d->readable ? d : nullptr;
}

PlatformDescription PlatformCatalog::forFile(const QString& id, const QString& file)
{
    const PlatformDescription* found = description(id);
    if (!found) return PlatformDescription();
    PlatformDescription result = *found;
    if (!result.readable || file.isEmpty()) return result;
    // the project of hsmc: the folder of the diagram, or its parent when it has no hal
    QDir folder = QFileInfo(file).absoluteDir();
    if (!QFileInfo(folder.filePath(PLATFORM_HAL_FOLDER)).isDir() && !folder.cdUp()) return result;
    const QFileInfo hal(folder.filePath(PLATFORM_HAL_FOLDER "/" + id + ".json"));
    if (!hal.isFile()) return result;
    // asked by every layout of an architecture
    const auto known = projects.constFind(hal.absoluteFilePath());
    if (known != projects.constEnd() && known->modified == hal.lastModified() && known->size == hal.size()) {
        return known->description;
    }
    Source source(hal.absoluteFilePath());
    if (!source.read(&result.findings)) return result;
    const QString platform = source.object.value("platform").toString(id);
    if (platform != id) {
        PlatformFinding finding;
        finding.file = source.file;
        finding.message = QCoreApplication::translate("PlatformCatalog", "the HAL of the platform '%1', not '%2'").arg(platform, id);
        result.findings << finding;
        return result;
    }
    result.hal = source.file;
    addProject(&result.modules, readComponents(source, SECTION_MODULES, "signals", true));
    addProject(&result.drivers, readComponents(source, SECTION_DRIVERS, "events", true));
    Project& kept = projects[hal.absoluteFilePath()];
    kept.modified = hal.lastModified();
    kept.size = hal.size();
    kept.description = result;
    return result;
}

void PlatformCatalog::rescan()
{
    cache.clear();
    projects.clear();
}

PlatformDescription PlatformCatalog::read(const PlatformFolder& folder, const QString& file)
{
    PlatformDescription d;
    d.folder = folder;
    d.file = file;
    Source source(file);
    if (!source.read(&d.findings)) return d;
    const QJsonObject& root = source.object;
    d.id = root.value("id").toString();
    if (d.id.isEmpty()) {
        PlatformFinding finding;
        finding.file = file;
        finding.message = QCoreApplication::translate("PlatformCatalog", "no id");
        d.findings << finding;
        return d;
    }
    d.readable = true;
    d.language = root.value("language").toString();
    d.description = root.value("description").toString();
    d.inputEvents = root.value("inputEvents").toBool();
    const QJsonObject board = root.value("board").toObject();
    d.board = board.value("element").toString();
    const QJsonObject builtins = board.value("builtins").toObject();
    for (const QString& name : source.keys(QStringList() << "board" << "builtins")) {
        d.builtins << qMakePair(name, builtins.value(name).toString());
    }
    const QJsonObject pins = board.value("pins").toObject();
    for (auto i = pins.begin(); i != pins.end(); ++i) {
        if (i.value().isDouble()) d.pins.insert(i.key(), i.value().toInt());
    }
    d.modules = readComponents(source, SECTION_MODULES, "signals", false);
    d.drivers = readComponents(source, SECTION_DRIVERS, "events", false);
    const QJsonObject instances = root.value("instances").toObject();
    for (const QString& id : source.keys(QStringList("instances"))) {
        const QJsonObject o = instances.value(id).toObject();
        PlatformInstance instance;
        instance.id = id;
        for (const QString& key : source.keys(QStringList() << "instances" << id)) {
            if (key == "type") instance.type = o.value(key).toString();
            else instance.values << qMakePair(key, valueText(o.value(key)));
        }
        d.instances << instance;
    }
    const QJsonObject types = root.value("types").toObject();
    for (auto i = types.begin(); i != types.end(); ++i) {
        if (i.value().isDouble()) d.types.insert(i.key(), i.value().toInt());
    }
    d.ignore = root.contains("ignore") ? strings(root.value("ignore")) : QStringList(PLATFORM_IGNORE_DEFAULT);
    d.names = strings(root.value("names"));
    return d;
}
