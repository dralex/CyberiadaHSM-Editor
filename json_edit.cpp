/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of a JSON text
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


#include "json_edit.h"

namespace {

const char* const SEPARATOR = ", ";
const char* const COLON = ": ";
// a step of the lines inside an object, where the text shows none
const char* const INDENT = "  ";

// the first code that is written as it is
const ushort CONTROL_END = 0x20;

int indexOf(const JsonNode& object, const QString& key)
{
    for (int i = 0; i < object.children.size(); i++) {
        if (object.children.at(i).key == key) return i;
    }
    return -1;
}

} // namespace

JsonEdit::JsonEdit(const QString& text): m_text(text), m_root(readJson(text))
{
}

const JsonNode* JsonEdit::node(const QStringList& path) const
{
    const JsonNode* found = &m_root;
    for (const QString& key : path) {
        found = found->kind == JsonNode::object ? found->member(key) : nullptr;
        if (!found) return nullptr;
    }
    return found;
}

QString JsonEdit::quoted(const QString& text)
{
    QString result = "\"";
    for (const QChar c : text) {
        if (c == '"' || c == '\\') result += QString("\\") + c;
        else if (c == '\n') result += "\\n";
        else if (c == '\t') result += "\\t";
        else if (c.unicode() < CONTROL_END) result += QString("\\u%1").arg(c.unicode(), 4, 16, QLatin1Char('0'));
        else result += c;
    }
    return result + '"';
}

void JsonEdit::replace(int begin, int end, const QString& text)
{
    if (m_text.midRef(begin, end - begin) == text) return;
    TextReplacement r;
    r.begin = begin;
    r.end = end;
    r.text = text;
    m_replacements << r;
    m_text.replace(begin, end - begin, text);
    m_root = readJson(m_text);
}

bool JsonEdit::onOwnLine(int position, QString* indent) const
{
    const int line = position > 0 ? m_text.lastIndexOf('\n', position - 1) : -1;
    // the first line has the brace of the root
    if (line < 0) return false;
    const QString before = m_text.mid(line + 1, position - line - 1);
    if (!before.trimmed().isEmpty()) return false;
    if (indent) *indent = before;
    return true;
}

bool JsonEdit::set(const QStringList& path, const QString& value)
{
    if (!isValid() || path.isEmpty()) return false;
    if (const JsonNode* found = node(path)) {
        replace(found->begin, found->end, value);
        return true;
    }
    const QStringList object = path.mid(0, path.size() - 1);
    if (!node(object) && !set(object, "{}")) return false;
    return insert(object, path.last(), value);
}

bool JsonEdit::insert(const QStringList& object, const QString& key, const QString& value)
{
    const JsonNode* parent = node(object);
    if (!parent || parent->kind != JsonNode::object) return false;
    QString indent;
    if (parent->children.isEmpty()) {
        QString line = quoted(key) + COLON + value;
        // the members of an object on a line of its own get lines of their own
        if (!object.isEmpty() && onOwnLine(parent->keyBegin, &indent)) {
            const JsonNode* outer = node(object.mid(0, object.size() - 1));
            QString outside;
            if (outer->keyEnd > 0) onOwnLine(outer->keyBegin, &outside);
            const QString step = indent.startsWith(outside) ? indent.mid(outside.size()) : QString();
            line = "\n" + indent + (step.isEmpty() ? QString(INDENT) : step) + line + "\n" + indent;
        }
        replace(parent->begin, parent->end, "{" + line + "}");
        return true;
    }
    const JsonNode& last = parent->children.last();
    QString separator = SEPARATOR;
    if (onOwnLine(last.keyBegin, &indent)) {
        separator = ",\n" + indent;
    } else if (parent->children.size() > 1) {
        const JsonNode& before = parent->children.at(parent->children.size() - 2);
        separator = m_text.mid(before.end, last.keyBegin - before.end);
    }
    const QString colon = m_text.mid(last.keyEnd, last.begin - last.keyEnd) == ":" ? ":" : COLON;
    replace(last.end, last.end, separator + quoted(key) + colon + value);
    return true;
}

bool JsonEdit::add(const QStringList& path, const Members& members)
{
    if (!isValid() || path.isEmpty() || node(path)) return false;
    QString separator = SEPARATOR, colon = COLON, begin, end;
    if (const JsonNode* parent = node(path.mid(0, path.size() - 1))) {
        // the last one tells the lines and the spaces
        for (const JsonNode& other : parent->children) {
            if (other.kind != JsonNode::object || other.children.isEmpty()) continue;
            const JsonNode& first = other.children.first();
            QString indent, closing;
            separator = SEPARATOR;
            begin.clear();
            end.clear();
            if (onOwnLine(first.keyBegin, &indent)) {
                begin = "\n" + indent;
                separator = "," + begin;
                if (onOwnLine(other.end - 1, &closing)) end = "\n" + closing;
            } else if (other.children.size() > 1 && other.children.at(1).keyBegin == first.end + 1) {
                separator = ",";
            }
            colon = m_text.mid(first.keyEnd, first.begin - first.keyEnd) == ":" ? ":" : COLON;
        }
    }
    QStringList lines;
    for (const QPair<QString, QString>& m : members) lines << quoted(m.first) + colon + m.second;
    return set(path, "{" + begin + lines.join(separator) + end + "}");
}

bool JsonEdit::remove(const QStringList& path)
{
    if (path.isEmpty() || !node(path)) return false;
    const JsonNode* parent = node(path.mid(0, path.size() - 1));
    const QList<JsonNode>& members = parent->children;
    const int i = indexOf(*parent, path.last());
    const JsonNode& removed = members.at(i);
    if (members.size() == 1) {
        replace(parent->begin, parent->end, "{}");
        return true;
    }
    // the next one takes the place, but not from its line to the end of another one
    const bool last = i == members.size() - 1;
    if (last || (i > 0 && !onOwnLine(removed.keyBegin, nullptr) && onOwnLine(members.at(i + 1).keyBegin, nullptr))) {
        replace(members.at(i - 1).end, removed.end, QString());
    } else {
        replace(removed.keyBegin, members.at(i + 1).keyBegin, QString());
    }
    return true;
}

bool JsonEdit::rename(const QStringList& path, const QString& key)
{
    const JsonNode* found = path.isEmpty() ? nullptr : node(path);
    if (!found) return false;
    const JsonNode* other = node(path.mid(0, path.size() - 1) << key);
    if (other && other != found) return false;
    replace(found->keyBegin, found->keyEnd, quoted(key));
    return true;
}

bool JsonEdit::moveFirst(const QStringList& path)
{
    if (path.isEmpty() || !node(path)) return false;
    const QList<JsonNode> members = node(path.mid(0, path.size() - 1))->children;
    const int moved = indexOf(*node(path.mid(0, path.size() - 1)), path.last());
    if (moved == 0) return true;
    auto member = [&](int i) { return m_text.mid(members.at(i).keyBegin, members.at(i).end - members.at(i).keyBegin); };
    // the members shift, what stands between them stays
    QString text = member(moved);
    for (int i = 0; i < moved; i++) {
        text += m_text.mid(members.at(i).end, members.at(i + 1).keyBegin - members.at(i).end) + member(i);
    }
    replace(members.first().keyBegin, members.at(moved).end, text);
    return true;
}
