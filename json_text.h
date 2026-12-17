/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The JSON texts: the strict check of a text tab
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

#ifndef CYBERIADA_JSON_TEXT
#define CYBERIADA_JSON_TEXT

#include <QList>
#include <QString>
#include <QStringList>

// the first error of a JSON text (EDIT-MODE-26, docs/MODES.md, JSON)
struct JsonCheck {
    // a valid, an empty or a blank text
    bool    ok = true;
    // the underlined token: [position, position + length) of the text
    int     position = 0;
    int     length = 0;
    // from 1; the column counts the characters
    int     line = 0;
    int     column = 0;
    QString message;
};

// the text read as strict JSON (RFC 8259): one value, no comment, no trailing comma
JsonCheck checkJson(const QString& text);
// the keys of the object at the path of keys from the root object, in the order of the
// text (QJsonObject sorts them); empty when there is none; the text is valid JSON
QStringList jsonObjectKeys(const QString& text, const QStringList& path);

// a value with its place, [begin, end) of the text
struct JsonNode {
    enum Kind { none, null, boolean, number, string, array, object };

    Kind            kind = none;
    int             begin = 0;
    int             end = 0;
    // a string unescaped, another scalar as written
    QString         text;
    // of a member: its key, the place of the key with its quotes
    QString         key;
    int             keyBegin = 0;
    int             keyEnd = 0;
    // the members or the items in the order of the text; a key may come twice
    QList<JsonNode> children;

    bool            isNull() const { return kind == none || kind == null; }
    // the first member of the key, nullptr without one
    const JsonNode* member(const QString& name) const;
};

// the value of a valid JSON text; none for another one or for one nested deeper than
// JSON_DEPTH_MAX
JsonNode readJson(const QString& text);

#endif
