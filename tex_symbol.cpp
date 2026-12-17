/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The symbols of the quantities in the TeX of the formulas (docs/DATA.md, Checks)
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

#include <QStringList>
#include <QVector>

#include "tex_symbol.h"

namespace {

const QChar  COMMAND = '\\';
const char* const SUBSCRIPT = "_";
const char* const GROUP_OPEN = "{";
const char* const GROUP_CLOSE = "}";
// the groups of words, not of symbols
const char* const WORD_COMMANDS[] = { "\\text", "\\textrm", "\\textit", "\\textbf", "\\mathrm", "\\mathsf",
                                      "\\mathtt", "\\operatorname" };
// a group of one token: { x }
const int SMALL_GROUP = 3;

bool isWordCommand(const QString& token)
{
    return std::any_of(std::begin(WORD_COMMANDS), std::end(WORD_COMMANDS),
                       [&token](const char* command) { return token == command; });
}

// the commands and the single characters without the spaces
QStringList tokens(const QString& tex)
{
    QStringList list;
    for (int i = 0; i < tex.size();) {
        int length = 1;
        if (tex.at(i) == COMMAND && i + 1 < tex.size()) {
            while (i + length < tex.size() && tex.at(i + length).isLetter()) length++;
            // \, or \{
            if (length == 1) length++;
        }
        const QString token = tex.mid(i, length);
        if (!token.trimmed().isEmpty()) list << token;
        i += length;
    }
    // the braces of one token say nothing, those after a command of words do
    for (int i = 0; i + SMALL_GROUP <= list.size(); i++) {
        if (list.at(i) != GROUP_OPEN || list.at(i + 2) != GROUP_CLOSE) continue;
        if (i > 0 && isWordCommand(list.at(i - 1))) continue;
        list.removeAt(i + 2);
        list.removeAt(i);
    }
    return list;
}

// the end of the group that opens at i, past its }
int groupEnd(const QStringList& list, int i)
{
    int depth = 0;
    for (; i < list.size(); i++) {
        if (list.at(i) == GROUP_OPEN) depth++;
        else if (list.at(i) == GROUP_CLOSE && --depth == 0) return i + 1;
    }
    return list.size();
}

} // namespace

QString texSymbolKey(const QString& symbol)
{
    // a command ends at the next token
    return tokens(symbol).join(' ');
}

bool texHasSymbol(const QString& formula, const QString& symbol)
{
    const QStringList text = tokens(formula), wanted = tokens(symbol);
    if (wanted.isEmpty()) return false;
    for (int i = 0; i < text.size();) {
        const int end = i + wanted.size();
        if (text.mid(i, wanted.size()) == wanted && (end >= text.size() || text.at(end) != SUBSCRIPT)) return true;
        // the subscript and the words belong to another symbol
        const bool other = text.at(i) == SUBSCRIPT || isWordCommand(text.at(i));
        i++;
        if (!other) continue;
        // _\text{in}
        while (i < text.size() && isWordCommand(text.at(i))) i++;
        i = i < text.size() && text.at(i) == GROUP_OPEN ? groupEnd(text, i) : i + 1;
    }
    return false;
}
