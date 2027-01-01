/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The use of the models: the requests and the tokens (docs/ASSISTANT.md)
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QUrl>

#include "llm_usage.h"
#include "settings_manager.h"

#define USAGE_FILE       "usage.json"
#define USAGE_LOCK       USAGE_FILE ".lock"
#define USAGE_VERSION    1
#define LOCK_WAIT_MS     2000

namespace {

// a count of JSON: no fraction matters, a negative or a missing one is 0
qint64 count(const QJsonObject& o, const char* name)
{
    const double value = o.value(name).toDouble();
    return value > 0 ? qint64(value) : 0;
}

bool read(QList<LlmUsageRow>* rows)
{
    QFile f(LlmUsage::file());
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (o.value("version").toInt() != USAGE_VERSION) return false;
    const QJsonArray list = o.value("rows").toArray();
    for (const QJsonValue& v: list) {
        const QJsonObject row = v.toObject();
        LlmUsageRow r;
        r.day = QDate::fromString(row.value("day").toString(), Qt::ISODate);
        r.server = row.value("server").toString();
        r.model = row.value("model").toString();
        r.source = row.value("source").toString();
        r.spent.requests = count(row, "requests");
        r.spent.input = count(row, "input_tokens");
        r.spent.cached = count(row, "cached_tokens");
        r.spent.output = count(row, "output_tokens");
        r.spent.uncounted = count(row, "uncounted");
        rows->append(r);
    }
    return true;
}

bool write(const QList<LlmUsageRow>& rows)
{
    QJsonArray list;
    for (const LlmUsageRow& r: rows) {
        QJsonObject row;
        row.insert("day", r.day.toString(Qt::ISODate));
        row.insert("server", r.server);
        row.insert("model", r.model);
        row.insert("source", r.source);
        row.insert("requests", r.spent.requests);
        row.insert("input_tokens", r.spent.input);
        row.insert("cached_tokens", r.spent.cached);
        row.insert("output_tokens", r.spent.output);
        row.insert("uncounted", r.spent.uncounted);
        list.append(row);
    }
    QJsonObject o;
    o.insert("version", USAGE_VERSION);
    o.insert("rows", list);
    QSaveFile f(LlmUsage::file());
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    return f.commit();
}

} // namespace

void LlmSpent::add(const LlmSpent& other)
{
    requests += other.requests;
    input += other.input;
    cached += other.cached;
    output += other.output;
    uncounted += other.uncounted;
}

QString LlmUsage::file()
{
    return QDir(SettingsManager::userDataFolder()).filePath(USAGE_FILE);
}

bool LlmUsage::add(const QList<LlmUsageRow>& added)
{
    if (added.isEmpty() || qApp->property("batchMode").toBool()) return true;
    const QDir folder(SettingsManager::userDataFolder());
    if (!folder.mkpath(".")) return false;
    // another editor may count at the same time
    QLockFile lock(folder.filePath(USAGE_LOCK));
    QList<LlmUsageRow> rows;
    if (!lock.tryLock(LOCK_WAIT_MS) || !read(&rows)) return false;
    for (const LlmUsageRow& a: added) {
        bool found = false;
        // the rows of today are the last ones
        for (int i = rows.size() - 1; i >= 0 && !found; i--) {
            LlmUsageRow& r = rows[i];
            if (r.day != a.day || r.server != a.server || r.model != a.model || r.source != a.source) continue;
            r.spent.add(a.spent);
            found = true;
        }
        if (!found) rows.append(a);
    }
    return write(rows);
}

bool LlmUsage::list(const QDate& from, QList<LlmUsageRow>* rows)
{
    QList<LlmUsageRow> all;
    rows->clear();
    if (!read(&all)) return false;
    for (const LlmUsageRow& r: all) {
        if (from.isNull() || r.day >= from) rows->append(r);
    }
    return true;
}

bool LlmUsage::hasRows()
{
    return QFile::exists(file());
}

bool LlmUsage::reset()
{
    return !QFile::exists(file()) || QFile::remove(file());
}

QString LlmUsage::serverOf(const QString& url)
{
    const QUrl address(url);
    if (address.host().isEmpty()) return QFileInfo(url).fileName();
    return address.port() < 0 ? address.host() : QString("%1:%2").arg(address.host()).arg(address.port());
}

bool LlmUsage::readReport(const QByteArray& json, const QString& url, const QString& model,
                          const QString& source, QList<LlmUsageRow>* rows)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    const QJsonArray list = document.isObject() ? QJsonArray() << document.object() : document.array();
    if (document.isNull()) return false;
    for (const QJsonValue& v: list) {
        if (!v.isObject()) return false;
        const QJsonObject o = v.toObject();
        LlmUsageRow r;
        r.day = QDate::currentDate();
        r.server = serverOf(o.value("url").toString(url));
        r.model = o.value("model").toString(model);
        r.source = source;
        r.spent.requests = count(o, "requests");
        r.spent.input = count(o, "input_tokens");
        r.spent.cached = qMin(count(o, "cached_tokens"), r.spent.input);
        r.spent.output = count(o, "output_tokens");
        r.spent.uncounted = count(o, "uncounted");
        if (!r.spent.isEmpty()) rows->append(r);
    }
    return true;
}
