/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The profiles of the model servers and the choice of a plugin (docs/ASSISTANT.md)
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

#ifndef LLM_PROFILES_H
#define LLM_PROFILES_H

#include <QByteArray>
#include <QCoreApplication>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

struct PluginEntry;

#define LLM_PROTOCOL_CHAT      "chat-completions"
#define LLM_PROTOCOL_MESSAGES  "messages"
// the answers of a JSON file named by the url (docs/TESTING.md)
#define LLM_PROTOCOL_REPLAY    "replay"

// a model server and the limits of one request (EDIT-LLM-1)
struct LlmProfile {
    QString name;
    QString protocol;
    QString url;
    QString model;
    // env:NAME or file:PATH, never the key itself; empty for a local server
    QString key;
    int maxTokens = 0;           // 0: the default of the server
    int timeout = 0;             // seconds
    int requests = 0;            // of one message of the user
    QString effort;
    bool pictures = false;
    int contextSize = 0;         // tokens; 0: not known
    // the language of the instructions of the assistant (EDIT-LLM-23): en or ru, empty: by the message
    QString instructions;
    // of a million tokens read, of them from the cache of the server, and written; 0: not told (EDIT-LLM-30)
    double priceInput = 0;
    double priceCached = 0;
    double priceOutput = 0;

    LlmProfile();

    bool hasPrices() const { return priceInput > 0 || priceOutput > 0; }

    // the value of a field as text; the fields an llm block may name are fieldNames()
    QString field(const QString& name) const;
    // the llm block of request.json: everything but the key (EDIT-LLM-2)
    QJsonObject request() const;

    static const QStringList& fieldNames();
    static const QStringList& protocols();
    static const QStringList& instructionLanguages();
    static bool isKeyReference(const QString& key);
    // the key of a reference, read when it is used; false when it cannot be read
    static bool readKey(const QString& reference, QString* key);
    // the profile of --llm-profile; false with the reason
    static bool parse(const QByteArray& json, LlmProfile* out, QString* error);
};

// the stored profiles; the batch mode has the given one or none (EDIT-LLM-22)
class LlmProfiles {
    Q_DECLARE_TR_FUNCTIONS(LlmProfiles)

public:
    static LlmProfiles& instance();

    // in place of the stored profiles; without a profile there is none
    void              useOnly(const LlmProfile* profile);

    QList<LlmProfile> list() const;
    QString           defaultName() const;
    // the names are completed and made unique; renamed: the old name -> the new one,
    // followed by the choices of the plugins
    void              store(QList<LlmProfile> profiles, const QString& defaultName,
                            const QMap<QString, QString>& renamed = QMap<QString, QString>());
    static void       completeNames(QList<LlmProfile>* profiles);

    // the choice of a plugin: a name, empty for the default
    QString           choice(const QString& plugin) const;
    void              setChoice(const QString& plugin, const QString& name);
    // the profile of the plugin; false without profiles
    bool              forPlugin(const QString& plugin, LlmProfile* out) const;

    // the first profile, from the values of a plugin with an llm block (EDIT-LLM-25)
    void              makeFirst(const QList<PluginEntry>& plugins);

private:
    LlmProfiles() {}

    bool              fixed = false;
    QList<LlmProfile> given;
};

#endif
