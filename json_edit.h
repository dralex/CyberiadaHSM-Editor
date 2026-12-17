/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of a JSON text (docs/ARCH.md, DataModel)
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

#ifndef JSON_EDIT_H
#define JSON_EDIT_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include "json_text.h"

// [begin, end) of a text replaced
struct TextReplacement {
    int     begin = 0;
    int     end = 0;
    QString text;
};

// The members of the objects of a JSON text changed, the rest of the text as written. A member is
// named by the keys from the root. A call that cannot be done returns false and changes nothing
class JsonEdit {
public:
    // the keys and the values, these as JSON
    typedef QList<QPair<QString, QString>> Members;

    explicit JsonEdit(const QString& text);

    // the text is an object of JSON
    bool                          isValid() const { return m_root.kind == JsonNode::object; }
    const QString&                text() const { return m_text; }
    const JsonNode&               root() const { return m_root; }
    // nullptr for no member
    const JsonNode*               node(const QStringList& path) const;

    // another value; without the member a new one after the last of its object, written as its
    // neighbours; the missing objects of the path are made
    bool                          set(const QStringList& path, const QString& value);
    // a new member that is an object, written as the objects beside it
    bool                          add(const QStringList& path, const Members& members);
    // with its comma, and with its line when it stands there alone
    bool                          remove(const QStringList& path);
    bool                          rename(const QStringList& path, const QString& key);
    // before the other members of its object
    bool                          moveFirst(const QStringList& path);

    // what was replaced, each in the text the ones before it left
    const QList<TextReplacement>& replacements() const { return m_replacements; }

    static QString                quoted(const QString& text);

private:
    void                          replace(int begin, int end, const QString& text);
    // the spaces before the position when its line has nothing else there
    bool                          onOwnLine(int position, QString* indent) const;
    bool                          insert(const QStringList& object, const QString& key, const QString& value);

    QString                       m_text;
    JsonNode                      m_root;
    QList<TextReplacement>        m_replacements;
};

#endif
