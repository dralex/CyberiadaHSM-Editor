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


#include <cmath>
#include <climits>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSvgRenderer>

#include "element_library.h"
#include "cyberiada_constants.h"
#include "interface_language.h"
#include "json_text.h"
#include "settings_manager.h"
#include "si_units.h"

namespace {

const char* const SEVERITY_ERROR = "error";
const char* const SEVERITY_WARNING = "warning";
const char* const BOARD_KIND = "board";
// its ports are those of its architecture
const char* const PASSIVE_KIND = "passive";
const char* const SYSTEM_KIND = "system";
const char* const PIN_KIND = "pin";
const char* const VIRTUAL_KIND = "virtual";

const char* const KINDS[] = {"board", "device", "passive", "virtual", "system"};
const char* const PORT_KINDS[] = {"pin", "power", "ground", "usb", "serial", "any"};
// also the sides a port without one takes in turn
const char* const SIDES[] = {"left", "right", "top", "bottom"};
const char* const CAPABILITIES[] = {"digital", "analog", "pwm", "touch", "interrupt", "i2c-sda", "i2c-scl",
                                    "spi-mosi", "spi-miso", "spi-sck", "uart-rx", "uart-tx"};
const char* const ELEMENT_FIELDS[] = {"format", "element", "kind", "title", "description", "symbol",
                                      "ports", "parameters", "headers", "internal", "series"};
const char* const PORT_FIELDS[] = {"kind", "side", "title", "alias", "voltage", "number", "capabilities",
                                   "requires", "shared", "block"};
// the kinds of the ports a block diagram draws whatever they require: the data links, a boundary
const char* const BLOCK_KINDS[] = {"usb", "serial", "any"};
// between the name of a port and its alias
const char* const ALIAS_SEPARATOR = " / ";
const char* const PARAMETER_FIELDS[] = {"unit", "default", "required", "choices", "min", "max",
                                        "show", "title", "description"};
const char* const HEADER_FIELDS[] = {"name", "side", "pins"};
const char* const INTERNAL_FIELDS[] = {"title", "element", "ports", "parameters"};

template <size_t N>
bool listed(const char* const (&list)[N], const QString& value)
{
    for (const char* item: list) {
        if (value == QLatin1String(item)) return true;
    }
    return false;
}

// a JSON value as the message shows it
QString shown(const QJsonValue& value)
{
    if (value.isString()) return "'" + value.toString() + "'";
    if (value.isUndefined()) return "-";
    QJsonArray item;
    item.append(value);
    QString text = QString::fromUtf8(QJsonDocument(item).toJson(QJsonDocument::Compact));
    return text.mid(1, text.length() - 2);
}

// a scalar value compared with the choices
QString choiceText(const QJsonValue& value)
{
    if (value.isString()) return value.toString();
    if (value.isDouble()) return QString::number(value.toDouble());
    if (value.isBool()) return value.toBool() ? "true" : "false";
    return QString();
}

class Reader {
public:
    explicit Reader(ElementDefinition* definition): def(definition) {}

    void add(const char* rule, const char* severity, const QString& where, const QString& message,
             int line = 0)
    {
        def->findings.append(ElementFinding{rule, severity, line,
                                            where.isEmpty() ? message : where + ": " + message});
    }

    // a string field; false (and a finding) when it is there of another type
    bool string(const QJsonObject& object, const QString& key, const QString& where, QString* value)
    {
        if (!object.contains(key)) return false;
        QJsonValue v = object.value(key);
        if (!v.isString()) {
            add("element-value", SEVERITY_ERROR, where + key, QCoreApplication::translate("ElementLibrary", "not a string"));
            return false;
        }
        *value = v.toString();
        return true;
    }

    bool boolean(const QJsonObject& object, const QString& key, const QString& where, bool* value)
    {
        if (!object.contains(key)) return false;
        QJsonValue v = object.value(key);
        if (!v.isBool()) {
            add("element-value", SEVERITY_ERROR, where + key, QCoreApplication::translate("ElementLibrary", "not true or false"));
            return false;
        }
        *value = v.toBool();
        return true;
    }

    bool number(const QJsonObject& object, const QString& key, const QString& where, double* value)
    {
        if (!object.contains(key)) return false;
        QJsonValue v = object.value(key);
        if (!v.isDouble()) {
            add("element-value", SEVERITY_ERROR, where + key, QCoreApplication::translate("ElementLibrary", "not a number"));
            return false;
        }
        *value = v.toDouble();
        return true;
    }

    // by the sorted keys: the findings keep one order
    template <size_t N>
    void unknownFields(const QJsonObject& object, const char* const (&fields)[N], const QString& where)
    {
        for (const QString& key: object.keys()) {
            if (!listed(fields, key)) {
                add("element-field", SEVERITY_WARNING, where + key, QCoreApplication::translate("ElementLibrary", "unknown field"));
            }
        }
    }

    // a list of strings; the items of another type are findings
    QStringList strings(const QJsonObject& object, const QString& key, const QString& where)
    {
        QStringList result;
        if (!object.contains(key)) return result;
        QJsonValue v = object.value(key);
        if (!v.isArray()) {
            add("element-value", SEVERITY_ERROR, where + key, QCoreApplication::translate("ElementLibrary", "not a list"));
            return result;
        }
        for (const QJsonValue& item: v.toArray()) {
            if (item.isString()) {
                result.append(item.toString());
            } else {
                add("element-value", SEVERITY_ERROR, where + key,
                    QCoreApplication::translate("ElementLibrary", "%1 is not a string").arg(shown(item)));
            }
        }
        return result;
    }

    ElementDefinition* def;
};

} // namespace

QString ElementPort::label() const
{
    return alias.isEmpty() ? name : name + ALIAS_SEPARATOR + alias;
}

bool ElementDefinition::circuit() const
{
    if (ports.isEmpty()) return false;
    auto supply = [](const ElementPort& port) { return port.kind == PORT_KIND_POWER || port.kind == PORT_KIND_GROUND; };
    if (kind == VIRTUAL_KIND) return std::all_of(ports.begin(), ports.end(), supply);
    return kind == PASSIVE_KIND && std::all_of(ports.begin(), ports.end(), [&supply](const ElementPort& port) {
        return port.kind == PIN_KIND || supply(port);
    });
}

const QList<ElementBus>& elementBuses()
{
    static const QList<ElementBus> buses = {
        {"I2C", "i2c", {"i2c-sda", "i2c-scl"}},
        {"SPI", "spi", {"spi-mosi", "spi-miso", "spi-sck"}},
        {"UART", "uart", {"uart-rx", "uart-tx"}},
    };
    return buses;
}

ElementDefinition ElementDefinition::blockDiagram() const
{
    if (!readable || kind == SYSTEM_KIND || circuit()) return *this;
    ElementDefinition drawn = *this;
    if (kind == BOARD_KIND) {
        drawn.ports.clear();
        QStringList kept;
        for (const ElementPort& p: ports) {
            if (p.number < 0 && !listed(BLOCK_KINDS, p.kind)) continue;
            drawn.ports.append(p);
            kept.append(p.name);
        }
        for (ElementHeader& header: drawn.headers) {
            QStringList pins;
            for (const QString& pin: header.pins) {
                if (kept.contains(pin)) pins.append(pin);
            }
            header.pins = pins;
        }
        for (const ElementBus& bus: elementBuses()) {
            QStringList members;
            for (const QString& capability: bus.capabilities) {
                for (const ElementPort& p: drawn.ports) {
                    if (!p.capabilities.contains(capability)) continue;
                    members.append(p.name);
                    break;
                }
            }
            if (members.size() != bus.capabilities.size()) continue;
            ElementPort port;
            port.name = bus.name;
            port.kind = bus.kind;
            port.shared = true;
            port.members = members;
            port.capabilities = bus.capabilities;
            for (ElementHeader& header: drawn.headers) {
                if (!header.pins.contains(members.first())) continue;
                header.pins.append(bus.name);
                port.side = header.side;
                break;
            }
            drawn.ports.append(port);
        }
        QList<ElementHeader> headers;
        for (const ElementHeader& header: drawn.headers) {
            if (!header.pins.isEmpty()) headers.append(header);
        }
        drawn.headers = headers;
        return drawn;
    }
    QList<ElementPort> shown;
    for (const ElementPort& p: ports) {
        if (!p.requires.isEmpty() || p.block || listed(BLOCK_KINDS, p.kind)) shown.append(p);
    }
    for (const ElementBus& bus: elementBuses()) {
        QStringList members;
        int first = -1;
        for (const QString& capability: bus.capabilities) {
            for (int i = 0; i < shown.size(); i++) {
                if (shown.at(i).requires != capability) continue;
                members.append(shown.at(i).name);
                if (first < 0 || i < first) first = i;
                break;
            }
        }
        if (members.size() != bus.capabilities.size()) continue;
        ElementPort port;
        port.name = bus.name;
        port.kind = bus.kind;
        port.side = shown.at(first).side;
        port.shared = true;
        port.members = members;
        port.capabilities = bus.capabilities;
        QList<ElementPort> folded;
        for (int i = 0; i < shown.size(); i++) {
            if (i == first) folded.append(port);
            if (!members.contains(shown.at(i).name)) folded.append(shown.at(i));
        }
        shown = folded;
    }
    drawn.ports = shown;
    return drawn;
}

QString ElementDefinition::blockPort(const QString& name) const
{
    const ElementDefinition block = blockDiagram();
    QString sole;
    int plain = 0;
    for (const ElementPort& p: block.ports) {
        if (p.name == name || p.members.contains(name)) return p.name;
        if (p.members.isEmpty()) {
            sole = p.name;
            plain++;
        }
    }
    return plain == 1 && port(name) ? sole : QString();
}

const ElementPort* ElementDefinition::port(const QString& name) const
{
    for (const ElementPort& p: ports) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

QString ElementDefinition::portLabel(const QString& name) const
{
    const ElementPort* p = port(name);
    return p ? p->label() : name;
}

const ElementParameter* ElementDefinition::parameter(const QString& name) const
{
    for (const ElementParameter& p: parameters) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

ElementLibrary& ElementLibrary::instance()
{
    static ElementLibrary library;
    return library;
}

void ElementLibrary::setProjectFolder(const QString& root)
{
    QString folder = root.isEmpty() ? QString() : QDir(root).absolutePath();
    if (folder == project) return;
    project = folder;
    rescan();
}

void ElementLibrary::setCustomPath(const QStringList& dirs)
{
    if (dirs == customPath) return;
    customPath = dirs;
    rescan();
}

void ElementLibrary::setLanguage(const QString& code)
{
    if (code == language) return;
    language = code;
    rescan();
}

QList<ElementFolder> ElementLibrary::searchPath() const
{
    QList<ElementFolder> folders;
    if (!project.isEmpty()) {
        folders.append(ElementFolder{"project", QDir(project).filePath(ELEMENT_FOLDER)});
    }
    int n = 1;
    if (!customPath.isEmpty()) {
        for (const QString& dir: customPath) {
            folders.append(ElementFolder{QString("element-path %1").arg(n++), QDir(dir).absolutePath()});
        }
        return folders;
    }
    const QString variable = QString::fromLocal8Bit(qgetenv(ELEMENT_PATH_VARIABLE));
    // split without the flag: Qt 5.12 has no Qt::SkipEmptyParts, 5.15 deprecates the other
    for (const QString& dir: variable.split(QDir::listSeparator())) {
        if (!dir.isEmpty()) folders.append(ElementFolder{QString("env %1").arg(n++), QDir(dir).absolutePath()});
    }
    const QString user = SettingsManager::userDataFolder();
    if (!user.isEmpty()) folders.append(ElementFolder{"user", QDir(user).filePath(ELEMENT_FOLDER)});
    // a Debian install has the share dir above bin; the Windows zip next to the exe
    const QString appDir = QCoreApplication::applicationDirPath();
    folders.append(ElementFolder{"system", QDir(appDir + "/../" ELEMENT_SYSTEM_FOLDER).absolutePath()});
    folders.append(ElementFolder{"system", QDir(appDir + "/" ELEMENT_SYSTEM_FOLDER).absolutePath()});
    return folders;
}

QList<ElementFile> ElementLibrary::files(const QString& id) const
{
    QList<ElementFile> result;
    // an id names a file of the folder, never a path
    if (id.isEmpty() || id.startsWith('.') || id.contains('/') || id.contains('\\')) return result;
    for (const ElementFolder& folder: searchPath()) {
        QString file = QDir(folder.path).filePath(id + ".json");
        if (QFileInfo(file).isFile()) result.append(ElementFile{folder, QFileInfo(file).absoluteFilePath()});
    }
    return result;
}

const ElementDefinition* ElementLibrary::definition(const QString& id)
{
    auto it = cache.find(id);
    if (it != cache.end()) return &it.value();
    if (missing.contains(id)) return nullptr;
    QList<ElementFile> found = files(id);
    if (found.isEmpty()) {
        missing.insert(id);
        return nullptr;
    }
    ElementDefinition definition = read(found.first().folder, found.first().file);
    translations(definition.folder.path, &definition.findings);
    return &cache.insert(id, definition).value();
}

QStringList ElementLibrary::ids() const
{
    QSet<QString> found;
    for (const ElementFolder& folder: searchPath()) {
        const QStringList entries = QDir(folder.path).entryList(QStringList() << "*.json", QDir::Files);
        for (const QString& entry: entries) found.insert(QFileInfo(entry).completeBaseName());
    }
    QStringList result = found.values();
    result.sort();
    return result;
}

QList<ElementFile> ElementLibrary::shadowed(const QString& id) const
{
    return files(id).mid(1);
}

const QMap<QString, QString>& ElementLibrary::translations(const QString& folder,
                                                           QList<ElementFinding>* findings)
{
    static const QMap<QString, QString> none;
    if (language.isEmpty() || language == UI_LANGUAGE_SOURCE) return none;
    if (!folderTexts.contains(folder)) {
        QMap<QString, QString> texts;
        const QString name = QString(ELEMENT_I18N_FOLDER) + "/" + language + ".json";
        QFile file(QDir(folder).filePath(name));
        if (file.exists()) {
            QJsonParseError error = {0, QJsonParseError::NoError};
            QJsonDocument doc;
            if (file.open(QIODevice::ReadOnly)) doc = QJsonDocument::fromJson(file.readAll(), &error);
            bool ok = file.isOpen() && error.error == QJsonParseError::NoError && doc.isObject();
            const QJsonObject object = doc.object();
            for (auto i = object.begin(); ok && i != object.end(); ++i) {
                ok = i.value().isString();
                texts.insert(i.key(), i.value().toString());
            }
            if (!ok) {
                texts.clear();
                folderFindings.insert(folder, ElementFinding{"element-i18n", SEVERITY_WARNING, 0,
                                                             name + ": " + QCoreApplication::translate("ElementLibrary", "not an object of strings")});
            }
        }
        folderTexts.insert(folder, texts);
    }
    if (findings && folderFindings.contains(folder)) findings->append(folderFindings.value(folder));
    return folderTexts[folder];
}

QString ElementLibrary::text(const ElementDefinition& definition, const QString& english) const
{
    return folderTexts.value(definition.folder.path).value(english, english);
}

QSvgRenderer* ElementLibrary::symbol(const ElementDefinition& definition)
{
    if (definition.symbolFile.isEmpty()) return nullptr;
    QSharedPointer<QSvgRenderer>& renderer = symbols[definition.symbolFile];
    if (renderer.isNull()) renderer.reset(new QSvgRenderer(definition.symbolFile));
    return renderer->isValid() ? renderer.data() : nullptr;
}

void ElementLibrary::rescan()
{
    scans++;
    cache.clear();
    missing.clear();
    folderTexts.clear();
    folderFindings.clear();
    symbols.clear();
}

ElementDefinition ElementLibrary::read(const ElementFolder& folder, const QString& file)
{
    ElementDefinition def;
    const QFileInfo info(file);
    def.id = info.completeBaseName();
    def.file = info.absoluteFilePath();
    def.folder = folder;

    QFile source(file);
    QString text;
    if (source.open(QIODevice::ReadOnly)) text = QString::fromUtf8(source.readAll());
    Reader r(&def);
    if (!source.isOpen()) {
        r.add("element-json", SEVERITY_ERROR, QString(), QCoreApplication::translate("ElementLibrary", "cannot be read: %1").arg(source.errorString()));
        return def;
    }
    const JsonCheck check = checkJson(text);
    if (!check.ok) {
        r.add("element-json", SEVERITY_ERROR, QString(),
              QCoreApplication::translate("ElementLibrary", "%1 (column %2)").arg(check.message).arg(check.column), check.line);
        return def;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (!doc.isObject()) {
        r.add("element-json", SEVERITY_ERROR, QString(), QCoreApplication::translate("ElementLibrary", "not a JSON object"));
        return def;
    }
    const QJsonObject root = doc.object();

    // the fields without which the file is no definition
    const QJsonValue format = root.value("format");
    if (format != QJsonValue(ELEMENT_FORMAT)) {
        r.add("element-format", SEVERITY_ERROR, QString(), format.isUndefined() ?
              QCoreApplication::translate("ElementLibrary", "no format") : QCoreApplication::translate("ElementLibrary", "the format %1 is not %2").arg(shown(format), ELEMENT_FORMAT));
        return def;
    }
    const QJsonValue element = root.value("element");
    if (element != QJsonValue(def.id)) {
        r.add("element-id", SEVERITY_ERROR, QString(), element.isUndefined() ?
              QCoreApplication::translate("ElementLibrary", "no element id") : QCoreApplication::translate("ElementLibrary", "the id %1 is not the file name '%2'").arg(shown(element), def.id));
        return def;
    }
    const QJsonValue kind = root.value("kind");
    if (!kind.isString() || !listed(KINDS, kind.toString())) {
        r.add("element-kind", SEVERITY_ERROR, QString(), QCoreApplication::translate("ElementLibrary", "the kind %1 is not board, device, passive, virtual or system")
              .arg(shown(kind)));
        return def;
    }
    if (!root.value("ports").isObject() && !(kind == QJsonValue(SYSTEM_KIND) && !root.contains("ports"))) {
        r.add("element-ports", SEVERITY_ERROR, QString(), root.contains("ports") ?
              QCoreApplication::translate("ElementLibrary", "the ports are not an object") : QCoreApplication::translate("ElementLibrary", "no ports"));
        return def;
    }
    def.kind = kind.toString();
    def.readable = true;
    const bool board = def.kind == BOARD_KIND;

    r.unknownFields(root, ELEMENT_FIELDS, QString());
    r.string(root, "title", QString(), &def.title);
    r.string(root, "description", QString(), &def.description);
    QString symbol;
    if (r.string(root, "symbol", QString(), &symbol)) {
        const QString path = info.absoluteDir().filePath(symbol);
        if (QFileInfo(path).isFile() && QSvgRenderer(path).isValid()) {
            def.symbol = symbol;
            def.symbolFile = QFileInfo(path).absoluteFilePath();
        } else {
            r.add("element-symbol", SEVERITY_WARNING, "symbol", QCoreApplication::translate("ElementLibrary", "%1 is missing or not an SVG").arg(shown(symbol)));
        }
    }

    // the ports, a side of the order for a port without one
    const QJsonObject ports = root.value("ports").toObject();
    const int sides = int(sizeof(SIDES) / sizeof(SIDES[0]));
    int place = 0;
    for (const QString& name: jsonObjectKeys(text, QStringList() << "ports")) {
        const int index = place++;
        const QString where = "ports." + name + ".";
        if (def.port(name)) continue;
        const QJsonValue value = ports.value(name);
        if (!value.isObject()) {
            r.add("element-value", SEVERITY_ERROR, "ports." + name, QCoreApplication::translate("ElementLibrary", "not an object"));
            continue;
        }
        const QJsonObject p = value.toObject();
        r.unknownFields(p, PORT_FIELDS, where);
        ElementPort port;
        port.name = name;
        const QJsonValue portKind = p.value("kind");
        if (!portKind.isString() || !listed(PORT_KINDS, portKind.toString())) {
            r.add("element-port-kind", SEVERITY_ERROR, where + "kind", QCoreApplication::translate("ElementLibrary", "%1 is not a port kind").arg(shown(portKind)));
            continue;
        }
        port.kind = portKind.toString();
        QString side;
        if (r.string(p, "side", where, &side)) {
            if (listed(SIDES, side)) {
                port.side = side;
            } else {
                r.add("element-side", SEVERITY_WARNING, where + "side", QCoreApplication::translate("ElementLibrary", "%1 is not a side").arg(shown(side)));
            }
        }
        if (port.side.isEmpty() && !board) port.side = SIDES[index % sides];
        r.string(p, "title", where, &port.title);
        r.string(p, "alias", where, &port.alias);
        r.string(p, "voltage", where, &port.voltage);
        if (p.contains("number")) {
            const QJsonValue number = p.value("number");
            const double n = number.toDouble(-1);
            if (number.isDouble() && n >= 0 && n <= INT_MAX && n == std::floor(n)) {
                port.number = int(n);
            } else {
                r.add("element-number", SEVERITY_ERROR, where + "number",
                      QCoreApplication::translate("ElementLibrary", "%1 is not a non-negative integer").arg(shown(number)));
            }
        }
        for (const QString& capability: r.strings(p, "capabilities", where)) {
            if (listed(CAPABILITIES, capability)) {
                port.capabilities.append(capability);
            } else {
                r.add("element-capability", SEVERITY_ERROR, where + "capabilities",
                      QCoreApplication::translate("ElementLibrary", "%1 is not a capability").arg(shown(capability)));
            }
        }
        QString requires;
        if (r.string(p, "requires", where, &requires)) {
            if (listed(CAPABILITIES, requires)) {
                port.requires = requires;
            } else {
                r.add("element-capability", SEVERITY_ERROR, where + "requires",
                      QCoreApplication::translate("ElementLibrary", "%1 is not a capability").arg(shown(requires)));
            }
        }
        r.boolean(p, "shared", where, &port.shared);
        r.boolean(p, "block", where, &port.block);
        def.ports.append(port);
    }

    // the parameters
    if (root.contains("parameters") && !root.value("parameters").isObject()) {
        r.add("element-value", SEVERITY_ERROR, "parameters", QCoreApplication::translate("ElementLibrary", "not an object"));
    }
    const QJsonObject parameters = root.value("parameters").toObject();
    for (const QString& name: jsonObjectKeys(text, QStringList() << "parameters")) {
        const QString where = "parameters." + name + ".";
        if (def.parameter(name)) continue;
        const QJsonValue value = parameters.value(name);
        if (!value.isObject()) {
            r.add("element-value", SEVERITY_ERROR, "parameters." + name, QCoreApplication::translate("ElementLibrary", "not an object"));
            continue;
        }
        const QJsonObject p = value.toObject();
        r.unknownFields(p, PARAMETER_FIELDS, where);
        ElementParameter parameter;
        parameter.name = name;
        if (r.string(p, "unit", where, &parameter.unit) &&
            (parameter.unit == UNIT_ONE || !SiUnit::read(parameter.unit).isValid())) {
            r.add("element-unit", SEVERITY_WARNING, where + "unit", QCoreApplication::translate("ElementLibrary", "%1 is not a unit").arg(shown(parameter.unit)));
        }
        r.boolean(p, "required", where, &parameter.required);
        r.boolean(p, "show", where, &parameter.show);
        r.string(p, "title", where, &parameter.title);
        r.string(p, "description", where, &parameter.description);
        parameter.hasMin = r.number(p, "min", where, &parameter.min);
        parameter.hasMax = r.number(p, "max", where, &parameter.max);
        if (p.contains("choices") && !p.value("choices").isArray()) {
            r.add("element-value", SEVERITY_ERROR, where + "choices", QCoreApplication::translate("ElementLibrary", "not a list"));
        }
        for (const QJsonValue& choice: p.value("choices").toArray()) {
            if (choiceText(choice).isEmpty()) {
                r.add("element-value", SEVERITY_ERROR, where + "choices", QCoreApplication::translate("ElementLibrary", "%1 is not a value").arg(shown(choice)));
            } else {
                parameter.choices.append(choiceText(choice));
            }
        }
        if (p.contains("default")) {
            const QJsonValue v = p.value("default");
            if (choiceText(v).isEmpty()) {
                r.add("element-value", SEVERITY_ERROR, where + "default", QCoreApplication::translate("ElementLibrary", "%1 is not a value").arg(shown(v)));
            } else if (!parameter.choices.isEmpty() && !parameter.choices.contains(choiceText(v))) {
                r.add("element-default", SEVERITY_ERROR, where + "default", QCoreApplication::translate("ElementLibrary", "%1 is not a choice").arg(shown(v)));
            } else if (v.isDouble() && ((parameter.hasMin && v.toDouble() < parameter.min) ||
                                        (parameter.hasMax && v.toDouble() > parameter.max))) {
                r.add("element-default", SEVERITY_ERROR, where + "default", QCoreApplication::translate("ElementLibrary", "%1 is out of the range").arg(shown(v)));
            } else {
                parameter.defaultValue = v;
            }
        }
        def.parameters.append(parameter);
    }

    // the signal passes a part in series: a resistor
    if (root.contains("series")) {
        const QStringList series = r.strings(root, "series", QString());
        const ElementPort* first = def.port(series.value(0));
        const ElementPort* last = def.port(series.value(1));
        if (def.kind != PASSIVE_KIND) {
            r.add("element-field", SEVERITY_WARNING, "series", QCoreApplication::translate("ElementLibrary", "outside a passive part"));
        } else if (series.size() != 2 || first == last || !first || !last || first->kind != PIN_KIND || last->kind != PIN_KIND) {
            r.add("element-series", SEVERITY_ERROR, "series", QCoreApplication::translate("ElementLibrary", "not two ports of the kind pin"));
        } else {
            def.series = series;
        }
    }

    // the layout and the hardware of a board
    for (const char* field: {"headers", "internal"}) {
        if (root.contains(field) && !board) {
            r.add("element-field", SEVERITY_WARNING, field, QCoreApplication::translate("ElementLibrary", "outside a board"));
        }
    }
    if (board && root.contains("headers")) {
        const QJsonValue headers = root.value("headers");
        if (!headers.isArray()) r.add("element-value", SEVERITY_ERROR, "headers", QCoreApplication::translate("ElementLibrary", "not a list"));
        QSet<QString> placed;
        int n = 0;
        for (const QJsonValue& value: headers.toArray()) {
            const QString where = QString("headers[%1].").arg(n++);
            if (!value.isObject()) {
                r.add("element-value", SEVERITY_ERROR, where.left(where.length() - 1), QCoreApplication::translate("ElementLibrary", "not an object"));
                continue;
            }
            const QJsonObject h = value.toObject();
            r.unknownFields(h, HEADER_FIELDS, where);
            ElementHeader header;
            r.string(h, "name", where, &header.name);
            QString side;
            if (r.string(h, "side", where, &side)) {
                if (listed(SIDES, side)) {
                    header.side = side;
                } else {
                    r.add("element-side", SEVERITY_WARNING, where + "side", QCoreApplication::translate("ElementLibrary", "%1 is not a side").arg(shown(side)));
                }
            }
            for (const QString& pin: r.strings(h, "pins", where)) {
                if (!def.port(pin)) {
                    r.add("element-header", SEVERITY_ERROR, where + "pins", QCoreApplication::translate("ElementLibrary", "%1 is not a port").arg(shown(pin)));
                } else if (placed.contains(pin)) {
                    r.add("element-header", SEVERITY_ERROR, where + "pins", QCoreApplication::translate("ElementLibrary", "%1 is in two headers").arg(shown(pin)));
                } else {
                    placed.insert(pin);
                    header.pins.append(pin);
                }
            }
            def.headers.append(header);
        }
    }
    if (board && root.contains("internal")) {
        if (!root.value("internal").isObject()) r.add("element-value", SEVERITY_ERROR, "internal", QCoreApplication::translate("ElementLibrary", "not an object"));
        const QJsonObject internal = root.value("internal").toObject();
        for (const QString& name: jsonObjectKeys(text, QStringList() << "internal")) {
            const QString where = "internal." + name + ".";
            const QJsonValue value = internal.value(name);
            if (!value.isObject()) {
                r.add("element-value", SEVERITY_ERROR, "internal." + name, QCoreApplication::translate("ElementLibrary", "not an object"));
                continue;
            }
            const QJsonObject i = value.toObject();
            r.unknownFields(i, INTERNAL_FIELDS, where);
            ElementInternal hardware;
            hardware.name = name;
            r.string(i, "title", where, &hardware.title);
            r.string(i, "element", where, &hardware.element);
            for (const QString& pin: r.strings(i, "ports", where)) {
                if (def.port(pin)) {
                    hardware.ports.append(pin);
                } else {
                    r.add("element-internal", SEVERITY_ERROR, where + "ports", QCoreApplication::translate("ElementLibrary", "%1 is not a port").arg(shown(pin)));
                }
            }
            if (i.contains("parameters") && !i.value("parameters").isObject()) {
                r.add("element-value", SEVERITY_ERROR, where + "parameters", QCoreApplication::translate("ElementLibrary", "not an object"));
            }
            const QJsonObject values = i.value("parameters").toObject();
            for (const QString& key: jsonObjectKeys(text, QStringList() << "internal" << name << "parameters")) {
                hardware.parameters.append(qMakePair(key, values.value(key)));
            }
            def.internal.append(hardware);
        }
    }
    return def;
}
