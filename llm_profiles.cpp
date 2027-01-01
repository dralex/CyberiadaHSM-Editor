/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The profiles of the model servers and the choice of a plugin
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

#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSettings>
#include <cmath>
#include <cstring>

#include "llm_profiles.h"
#include "plugin_registry.h"
#include "settings_manager.h"

#define PROFILES_KEY         "models/profiles"
#define PROFILES_SIZE_KEY    PROFILES_KEY "/size"
#define DEFAULT_PROFILE_KEY  "models/default"
#define PLUGINS_KEY          "plugins"
#define PLUGIN_CHOICE_KEY    "model"

#define KEY_VARIABLE_PREFIX  "env:"
#define KEY_FILE_PREFIX      "file:"

#define TIMEOUT_DEFAULT      300
#define REQUESTS_DEFAULT     16

namespace {

QString choiceKey(const QString& plugin)
{
    return QString("%1/%2/%3").arg(PLUGINS_KEY, plugin, PLUGIN_CHOICE_KEY);
}

bool fail(QString* error, const QString& message)
{
    if (error) *error = message;
    return false;
}

} // namespace

LlmProfile::LlmProfile():
    protocol(protocols().first()), timeout(TIMEOUT_DEFAULT), requests(REQUESTS_DEFAULT)
{
}

const QStringList& LlmProfile::fieldNames()
{
    static const QStringList names = {
        "protocol", "url", "model", "key", "max_tokens", "timeout", "requests", "effort"
    };
    return names;
}

const QStringList& LlmProfile::protocols()
{
    static const QStringList names = { LLM_PROTOCOL_CHAT, LLM_PROTOCOL_MESSAGES };
    return names;
}

const QStringList& LlmProfile::instructionLanguages()
{
    static const QStringList names = { "en", "ru" };
    return names;
}

QString LlmProfile::field(const QString& name) const
{
    if (name == "protocol") return protocol;
    if (name == "url") return url;
    if (name == "model") return model;
    if (name == "key") return key;
    if (name == "max_tokens") return QString::number(maxTokens);
    if (name == "timeout") return QString::number(timeout);
    if (name == "requests") return QString::number(requests);
    if (name == "effort") return effort;
    return QString();
}

QJsonObject LlmProfile::request() const
{
    QJsonObject o;
    o.insert("profile", name);
    o.insert("protocol", protocol);
    o.insert("url", url);
    o.insert("model", model);
    o.insert("max_tokens", maxTokens);
    o.insert("timeout", timeout);
    o.insert("requests", requests);
    o.insert("effort", effort);
    o.insert("pictures", pictures);
    o.insert("context_size", contextSize);
    return o;
}

bool LlmProfile::isKeyReference(const QString& key)
{
    return (key.startsWith(KEY_VARIABLE_PREFIX) && key.size() > int(strlen(KEY_VARIABLE_PREFIX))) ||
        (key.startsWith(KEY_FILE_PREFIX) && key.size() > int(strlen(KEY_FILE_PREFIX)));
}

bool LlmProfile::readKey(const QString& reference, QString* key)
{
    if (!isKeyReference(reference)) return false;
    if (reference.startsWith(KEY_VARIABLE_PREFIX)) {
        const QByteArray name = reference.mid(int(strlen(KEY_VARIABLE_PREFIX))).toLocal8Bit();
        *key = qEnvironmentVariable(name.constData());
        return qEnvironmentVariableIsSet(name.constData());
    }
    QFile f(reference.mid(int(strlen(KEY_FILE_PREFIX))));
    if (!f.open(QIODevice::ReadOnly)) return false;
    *key = QString::fromUtf8(f.readLine()).trimmed();
    return true;
}

bool LlmProfile::parse(const QByteArray& json, LlmProfile* out, QString* error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        return fail(error, LlmProfiles::tr("the model profile is not a JSON object"));
    }
    LlmProfile p;
    const QMap<QString, QString*> texts = {
        {"name", &p.name}, {"protocol", &p.protocol}, {"url", &p.url}, {"model", &p.model},
        {"key", &p.key}, {"effort", &p.effort}, {"instructions", &p.instructions}
    };
    const QMap<QString, int*> numbers = {
        {"max_tokens", &p.maxTokens}, {"timeout", &p.timeout}, {"requests", &p.requests},
        {"context_size", &p.contextSize}
    };
    const QJsonObject o = doc.object();
    for (const QString& key: o.keys()) {
        const QJsonValue v = o.value(key);
        bool ok = true;
        if (texts.contains(key)) {
            ok = v.isString();
            *texts.value(key) = v.toString();
        } else if (numbers.contains(key)) {
            const double number = v.toDouble(-1);
            ok = number >= 0 && std::floor(number) == number && number == v.toInt(-1);
            *numbers.value(key) = v.toInt();
        } else if (key == "pictures") {
            ok = v.isBool();
            p.pictures = v.toBool();
        } else {
            return fail(error, LlmProfiles::tr("the model profile has an unknown field '%1'").arg(key));
        }
        if (!ok) return fail(error, LlmProfiles::tr("the field '%1' of the model profile is not valid").arg(key));
    }
    if (p.url.isEmpty() || p.model.isEmpty()) return fail(error, LlmProfiles::tr("the model profile has no url or no model"));
    // the answers of a file are for the tests: no such profile is made in the Preferences (EDIT-LLM-22)
    if (!protocols().contains(p.protocol) && p.protocol != LLM_PROTOCOL_REPLAY) return fail(error, LlmProfiles::tr("the protocol '%1' is unknown").arg(p.protocol));
    if (!p.instructions.isEmpty() && !instructionLanguages().contains(p.instructions)) {
        return fail(error, LlmProfiles::tr("the field '%1' of the model profile is not valid").arg("instructions"));
    }
    // the value may be a key pasted by mistake, so it is not repeated (EDIT-LLM-2)
    if (!p.key.isEmpty() && !isKeyReference(p.key)) {
        return fail(error, LlmProfiles::tr("the key of the model profile is not env:NAME or file:PATH"));
    }
    if (p.name.isEmpty()) p.name = p.model;
    *out = p;
    return true;
}

LlmProfiles& LlmProfiles::instance()
{
    static LlmProfiles profiles;
    return profiles;
}

void LlmProfiles::useOnly(const LlmProfile* profile)
{
    fixed = true;
    given.clear();
    if (profile) given.append(*profile);
}

QList<LlmProfile> LlmProfiles::list() const
{
    if (fixed) return given;
    QList<LlmProfile> profiles;
    QSettings s;
    const int count = s.beginReadArray(PROFILES_KEY);
    for (int i = 0; i < count; i++) {
        s.setArrayIndex(i);
        LlmProfile p;
        p.name = s.value("name").toString();
        p.protocol = s.value("protocol", p.protocol).toString();
        p.url = s.value("url").toString();
        p.model = s.value("model").toString();
        p.key = s.value("key").toString();
        p.maxTokens = s.value("max_tokens", p.maxTokens).toInt();
        p.timeout = s.value("timeout", p.timeout).toInt();
        p.requests = s.value("requests", p.requests).toInt();
        p.effort = s.value("effort").toString();
        p.pictures = s.value("pictures", p.pictures).toBool();
        p.contextSize = s.value("context_size", p.contextSize).toInt();
        p.instructions = s.value("instructions").toString();
        p.priceInput = s.value("price_input").toDouble();
        p.priceCached = s.value("price_cached").toDouble();
        p.priceOutput = s.value("price_output").toDouble();
        profiles.append(p);
    }
    s.endArray();
    return profiles;
}

QString LlmProfiles::defaultName() const
{
    const QList<LlmProfile> profiles = list();
    if (profiles.isEmpty()) return QString();
    const QString name = fixed ? QString() : QSettings().value(DEFAULT_PROFILE_KEY).toString();
    for (const LlmProfile& p: profiles) {
        if (p.name == name) return name;
    }
    return profiles.first().name;
}

void LlmProfiles::completeNames(QList<LlmProfile>* profiles)
{
    QStringList used;
    for (LlmProfile& p: *profiles) {
        p.name = p.name.trimmed();
        if (p.name.isEmpty()) p.name = p.model.trimmed();
        if (p.name.isEmpty()) p.name = LlmProfiles::tr("model");
        const QString base = p.name;
        for (int n = 2; used.contains(p.name); n++) p.name = QString("%1 %2").arg(base).arg(n);
        used.append(p.name);
    }
}

void LlmProfiles::store(QList<LlmProfile> profiles, const QString& defaultName,
                        const QMap<QString, QString>& renamed)
{
    if (fixed) return;
    completeNames(&profiles);
    QSettings s;
    s.remove(PROFILES_KEY);
    // the size is written for an empty list too: the first profile is made once
    s.beginWriteArray(PROFILES_KEY, profiles.size());
    for (int i = 0; i < profiles.size(); i++) {
        const LlmProfile& p = profiles.at(i);
        s.setArrayIndex(i);
        s.setValue("name", p.name);
        s.setValue("protocol", p.protocol);
        s.setValue("url", p.url);
        s.setValue("model", p.model);
        s.setValue("key", LlmProfile::isKeyReference(p.key) ? p.key : QString());
        s.setValue("max_tokens", p.maxTokens);
        s.setValue("timeout", p.timeout);
        s.setValue("requests", p.requests);
        s.setValue("effort", p.effort);
        s.setValue("pictures", p.pictures);
        s.setValue("context_size", p.contextSize);
        s.setValue("instructions", p.instructions);
        s.setValue("price_input", p.priceInput);
        s.setValue("price_cached", p.priceCached);
        s.setValue("price_output", p.priceOutput);
    }
    s.endArray();
    s.setValue(DEFAULT_PROFILE_KEY, defaultName);
    s.beginGroup(PLUGINS_KEY);
    const QStringList plugins = s.childGroups();
    s.endGroup();
    for (const QString& plugin: plugins) {
        const QString chosen = choice(plugin);
        if (renamed.contains(chosen)) setChoice(plugin, renamed.value(chosen));
    }
}

QString LlmProfiles::choice(const QString& plugin) const
{
    return fixed ? QString() : QSettings().value(choiceKey(plugin)).toString();
}

void LlmProfiles::setChoice(const QString& plugin, const QString& name)
{
    if (fixed) return;
    if (name.isEmpty()) QSettings().remove(choiceKey(plugin));
    else QSettings().setValue(choiceKey(plugin), name);
}

bool LlmProfiles::forPlugin(const QString& plugin, LlmProfile* out) const
{
    const QList<LlmProfile> profiles = list();
    if (profiles.isEmpty()) return false;
    const QStringList names = QStringList() << choice(plugin) << defaultName();
    for (const QString& name: names) {
        for (const LlmProfile& p: profiles) {
            if (name.isEmpty() || p.name != name) continue;
            *out = p;
            return true;
        }
    }
    *out = profiles.first();
    return true;
}

void LlmProfiles::makeFirst(const QList<PluginEntry>& plugins)
{
    if (fixed || QSettings().contains(PROFILES_SIZE_KEY)) return;
    LlmProfile first;
    bool found = false;
    for (const PluginEntry& entry: plugins) {
        if (entry.status == PluginEntry::statusShadowed) continue;
        const QMap<QString, QString>& fields = entry.descriptor.llm;
        LlmProfile p;
        bool set = false;
        auto value = [&](const char* field) {
            const PluginParameter* parameter = entry.descriptor.parameter(fields.value(field));
            if (!parameter) return QString();
            bool stored = false;
            const QString text = SettingsManager::instance().getPluginValue(entry.descriptor.id, parameter->id,
                                                                            &stored);
            set = set || stored;
            return stored ? text : parameter->defaultValue;
        };
        p.url = value("url");
        p.model = value("model");
        p.key = value("key");
        const QString protocol = value("protocol");
        if (LlmProfile::protocols().contains(protocol)) p.protocol = protocol;
        if (p.url.isEmpty() || p.model.isEmpty()) continue;
        if (!found || set) {
            first = p;
            found = true;
        }
        if (set) break;
    }
    if (found) store(QList<LlmProfile>() << first, QString());
}
