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

#ifndef LLM_USAGE_H
#define LLM_USAGE_H

#include <QCoreApplication>
#include <QDate>
#include <QList>
#include <QString>

// the asker of the rows of the assistant; the others are the ids of the plugins
#define LLM_USAGE_ASSISTANT  "assistant"

struct LlmSpent {
    qint64 requests = 0;
    qint64 input = 0;            // the part of the cache included
    qint64 cached = 0;
    qint64 output = 0;
    qint64 uncounted = 0;        // the requests whose tokens the server did not tell

    void add(const LlmSpent& other);
    bool isEmpty() const { return !requests && !input && !output; }
};

struct LlmUsageRow {
    QDate    day;
    QString  server;
    QString  model;
    QString  source;
    LlmSpent spent;
};

// what the models were asked, summed by day, server, model and asker in the user data folder (EDIT-LLM-30)
class LlmUsage {
    Q_DECLARE_TR_FUNCTIONS(LlmUsage)

public:
    static QString            file();
    // nothing in the batch mode; false when the file cannot be read or written
    static bool               add(const QList<LlmUsageRow>& rows);
    // the rows from the day on, all of them for a null one
    static bool               list(const QDate& from, QList<LlmUsageRow>* rows);
    static bool               hasRows();
    static bool               reset();
    // the server of an address, as the statistics name it
    static QString            serverOf(const QString& url);
    // the usage file of a plugin (EDIT-PLUG-73): an object or an array; the address and the model left out
    // are the given ones
    static bool               readReport(const QByteArray& json, const QString& url, const QString& model,
                                         const QString& source, QList<LlmUsageRow>* rows);
};

#endif
