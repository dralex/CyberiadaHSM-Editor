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

#include <QMap>

#include "tex_symbol.h"

namespace {

const QChar  COMMAND = '\\';
const char* const SUBSCRIPT = "_";
const char* const SUPERSCRIPT = "^";
const char* const GROUP_OPEN = "{";
const char* const GROUP_CLOSE = "}";
// the groups of words, not of symbols
const char* const WORD_COMMANDS[] = { "\\text", "\\textrm", "\\textit", "\\textbf", "\\mathrm", "\\mathsf",
                                      "\\mathtt", "\\operatorname", "\\begin", "\\end" };
// the commands that take the next character: \left(
const char* const BRACE_COMMANDS[] = { "\\left", "\\right", "\\big", "\\Big", "\\bigg", "\\Bigg", "\\bigl", "\\bigr",
                                       "\\Bigl", "\\Bigr", "\\biggl", "\\biggr", "\\Biggl", "\\Biggr" };
// what ends a run of letters in JKQTMathText, its mathEnvironmentSpecialEndChars
const char* const RUN_ENDS = "(&[|)]\\${}_^+-/*=<>~";
// a group of one token: { x }
const int SMALL_GROUP = 3;
const char* const EQUALS = "=";
const char* const ACCENTS[] = { "\\bar", "\\hat", "\\vec", "\\dot", "\\ddot", "\\tilde", "\\overline" };
// the commands that are letters, \pi is a number
const char* const GREEK[] = {
    "\\alpha", "\\beta", "\\gamma", "\\delta", "\\epsilon", "\\varepsilon", "\\zeta", "\\eta", "\\theta",
    "\\vartheta", "\\iota", "\\kappa", "\\lambda", "\\mu", "\\nu", "\\xi", "\\rho", "\\varrho", "\\sigma",
    "\\tau", "\\upsilon", "\\phi", "\\varphi", "\\chi", "\\psi", "\\omega", "\\Gamma", "\\Delta", "\\Theta",
    "\\Lambda", "\\Xi", "\\Sigma", "\\Upsilon", "\\Phi", "\\Psi", "\\Omega", "\\ell", "\\hbar"
};
const ushort PI_LETTER = 0x03C0;
const ushort ASCII_END = 0x80;
// the commands of the units
const char* const OHM = "\\Omega";
const char* const OHM_SIGN = u8"\u03A9";
const char* const MICRO = "\\mu";
const char* const MICRO_SIGN = u8"\u00B5";
const char* const PERCENT = "\\%";
// what stands between a number and its unit, or between its digits
const char* const SENTENCE_ENDS = ".,;";
const char* const SPACES[] = { "\\,", "\\;", "\\:", "\\!", "\\ ", "\\quad", "~" };

// a command or a character, the spaces left out
struct Token {
    QString text;
    // its characters
    int     begin;
    int     end;
    // the same with the braces it is alone in
    int     from;
    int     to;
};
typedef QVector<Token> Tokens;

template <int N>
bool isOneOf(const QString& token, const char* const (&names)[N])
{
    return std::any_of(std::begin(names), std::end(names), [&token](const char* name) { return token == name; });
}

bool isWordCommand(const QString& token)
{
    return isOneOf(token, WORD_COMMANDS);
}

Tokens allTokens(const QString& tex)
{
    Tokens list;
    for (int i = 0; i < tex.size();) {
        int length = 1;
        if (tex.at(i) == COMMAND && i + 1 < tex.size()) {
            while (i + length < tex.size() && tex.at(i + length).isLetter()) length++;
            // \, or \{
            if (length == 1) length++;
        }
        const QString token = tex.mid(i, length);
        if (!token.trimmed().isEmpty()) list << Token{token, i, i + length, i, i + length};
        i += length;
    }
    return list;
}

// the braces of one token say nothing, those after a command of words do
Tokens tokens(const QString& tex)
{
    Tokens list = allTokens(tex);
    for (int i = 0; i + SMALL_GROUP <= list.size(); i++) {
        if (list.at(i).text != GROUP_OPEN || list.at(i + 2).text != GROUP_CLOSE) continue;
        if (i > 0 && isWordCommand(list.at(i - 1).text)) continue;
        list[i + 1].from = list.at(i).from;
        list[i + 1].to = list.at(i + 2).to;
        list.removeAt(i + 2);
        list.removeAt(i);
    }
    return list;
}

// the end of the group that opens at i, past its }
int groupEnd(const Tokens& list, int i)
{
    int depth = 0;
    for (; i < list.size(); i++) {
        if (list.at(i).text == GROUP_OPEN) depth++;
        else if (list.at(i).text == GROUP_CLOSE && --depth == 0) return i + 1;
    }
    return list.size();
}

// the tokens stand at i, as a whole symbol
bool standsAt(const Tokens& text, int i, const QStringList& wanted)
{
    const int end = i + wanted.size();
    if (wanted.isEmpty() || end > text.size()) return false;
    for (int k = 0; k < wanted.size(); k++) {
        if (text.at(i + k).text != wanted.at(k)) return false;
    }
    return end == text.size() || text.at(end).text != SUBSCRIPT;
}

bool isLetter(const QString& token)
{
    if (token.size() == 1) return token.at(0).isLetter() && token.at(0) != QChar(PI_LETTER);
    return isOneOf(token, GREEK);
}

// the end of the argument at i: a token or a group, with the command of its words
int argumentEnd(const Tokens& list, int i)
{
    if (i < list.size() && isWordCommand(list.at(i).text)) i++;
    if (i >= list.size()) return i;
    return list.at(i).text == GROUP_OPEN ? groupEnd(list, i) : i + 1;
}

// the end of the symbol that begins at i, i for none
int symbolEnd(const Tokens& list, int i)
{
    int k = i;
    if (k < list.size() && isOneOf(list.at(k).text, ACCENTS)) k++;
    if (k >= list.size() || !isLetter(list.at(k).text)) return i;
    k++;
    if (k + 1 < list.size() && list.at(k).text == SUBSCRIPT) k = argumentEnd(list, k + 1);
    return k;
}

// the characters of the tokens, the braces a token is alone in kept where they belong to a command
QString written(const QString& formula, const Tokens& list, int begin, int end)
{
    if (end - begin == 1) return formula.mid(list.at(begin).begin, list.at(begin).end - list.at(begin).begin);
    return formula.mid(list.at(begin).from, list.at(end - 1).to - list.at(begin).from);
}

// the tokens from i to the end are a unit: its letters, empty for anything else
QString unitText(const Tokens& list, int i)
{
    QString letters;
    bool unit = false;
    for (; i < list.size(); i++) {
        const QString& t = list.at(i).text;
        if (isWordCommand(t) || t == OHM || t == PERCENT) unit = true;
        if (isWordCommand(t) || t == GROUP_OPEN || t == GROUP_CLOSE || isOneOf(t, SPACES)) continue;
        if (t == OHM) letters += QString(OHM_SIGN);
        else if (t == MICRO) letters += QString(MICRO_SIGN);
        else if (t == PERCENT) letters += t.mid(1);
        else if (t.size() == 1 && t.at(0).isLetter()) letters += t;
        else return QString();
    }
    return unit ? letters : QString();
}

} // namespace

TexSymbols texSymbols(const QStringList& symbols)
{
    TexSymbols result;
    for (const QString& symbol : symbols) {
        QStringList list;
        for (const Token& t : tokens(symbol)) list << t.text;
        result << list;
    }
    return result;
}

QString texSymbolKey(const QString& symbol)
{
    // a command ends at the next token
    return texSymbols(QStringList(symbol)).first().join(' ');
}

QVector<TexSymbolPlace> texSymbolPlaces(const QString& formula, const TexSymbols& wanted)
{
    QVector<TexSymbolPlace> places;
    if (wanted.isEmpty()) return places;
    const Tokens text = tokens(formula);
    for (int i = 0; i < text.size();) {
        int found = -1;
        for (int k = 0; k < wanted.size(); k++) {
            if (standsAt(text, i, wanted.at(k)) && (found < 0 || wanted.at(k).size() > wanted.at(found).size())) found = k;
        }
        if (found >= 0) {
            const int last = i + wanted.at(found).size() - 1;
            // {k} alone is the k, the subscript goes with its braces
            places << TexSymbolPlace{found, text.at(i).begin, last == i ? text.at(i).end : text.at(last).to};
            i = last + 1;
            continue;
        }
        // the subscript and the words belong to another symbol
        const bool other = text.at(i).text == SUBSCRIPT || isWordCommand(text.at(i).text);
        i++;
        if (!other) continue;
        // _\text{in}
        while (i < text.size() && isWordCommand(text.at(i).text)) i++;
        i = i < text.size() && text.at(i).text == GROUP_OPEN ? groupEnd(text, i) : i + 1;
    }
    return places;
}

bool texHasSymbol(const QString& formula, const QString& symbol)
{
    return !texSymbolPlaces(formula, texSymbols(QStringList(symbol))).isEmpty();
}

QString texSymbolAlone(const QString& formula)
{
    const Tokens list = tokens(formula);
    const int end = symbolEnd(list, 0);
    return end > 0 && end == list.size() ? written(formula, list, 0, end) : QString();
}

TexEquation texEquation(const QString& formula)
{
    TexEquation result;
    const Tokens list = tokens(formula);
    const int end = symbolEnd(list, 0);
    if (end == 0 || end >= list.size() || list.at(end).text != EQUALS) return result;
    result.symbol = written(formula, list, 0, end);
    result.right = list.at(end).end;

    int i = end + 1;
    QString number;
    if (i < list.size() && list.at(i).text == "-") number = list.at(i++).text;
    bool digit = false, point = false;
    for (; i < list.size(); i++) {
        const QString& t = list.at(i).text;
        const bool separator = t == "." || t == ",";
        if (separator ? !digit || point : t.size() != 1 || !t.at(0).isDigit()) break;
        digit = digit || !separator;
        point = point || separator;
        number += separator ? QString(".") : t;
    }
    if (digit && !number.endsWith('.')) {
        while (i < list.size() && isOneOf(list.at(i).text, SPACES)) i++;
        result.unit = unitText(list, i);
        if (i == list.size() || !result.unit.isEmpty()) {
            result.number = number;
            return result;
        }
    }
    for (i = end + 1; i < list.size() && !result.law;) {
        result.law = symbolEnd(list, i) > i;
        i = isWordCommand(list.at(i).text) ? argumentEnd(list, i) : i + 1;
    }
    return result;
}

QVector<TexItem> texItems(const QString& formula)
{
    QVector<TexItem> items;
    const Tokens list = tokens(formula);
    for (int i = 0; i < list.size();) {
        const int end = qMax(symbolEnd(list, i), i + 1);
        const bool symbol = symbolEnd(list, i) > i;
        QStringList texts;
        for (int k = i; k < end; k++) texts << list.at(k).text;
        if (!isOneOf(texts.first(), SPACES)) {
            items << TexItem{texts.join(' '), written(formula, list, i, end), symbol, list.at(i).from, list.at(end - 1).to};
        }
        i = end;
    }
    return items;
}

int texTail(const QString& formula)
{
    int end = formula.size();
    while (end && (formula.at(end - 1).isSpace() || QString(SENTENCE_ENDS).contains(formula.at(end - 1)))) end--;
    // the space of a command "\\," is a part of it
    return end && formula.at(end - 1) == '\\' ? 0 : formula.size() - end;
}

QString texSymbolName(const QString& symbol)
{
    const Tokens list = tokens(symbol);
    auto name = [](const QString& text) {
        QString letters;
        for (const QChar c : text) {
            if (c.unicode() < ASCII_END && c.isLetterOrNumber()) letters += c;
        }
        return letters;
    };
    const int letter = !list.isEmpty() && isOneOf(list.first().text, ACCENTS) ? 1 : 0;
    if (letter >= list.size()) return QString();
    QString result = name(list.at(letter).text);
    if (result.isEmpty()) return result;
    QString subscript;
    for (int i = letter + 2; i < list.size(); i++) {
        if (!isWordCommand(list.at(i).text)) subscript += name(list.at(i).text);
    }
    if (!subscript.isEmpty()) result += subscript.at(0).isDigit() ? subscript : "_" + subscript;
    return letter ? result + "_" + name(list.first().text) : result;
}

QString texMarked(const QString& formula, const QVector<TexSymbolPlace>& places, QVector<TexMark>* marks)
{
    const Tokens text = allTokens(formula);
    const QString ends(RUN_ENDS);
    marks->clear();
    // what a mark puts before a character and after it
    QMap<int, QString> before, after;
    auto mark = [&](int begin, int end, bool letters) {
        marks->append(TexMark{begin, end, letters});
        // an inner mark opens after the outer one and closes before it
        before[begin] += QString("\\textcolor{#%1}{").arg(marks->size(), 6, 16, QChar('0'));
        after[end].prepend("}");
    };
    auto inPlace = [&places](int begin, int end) {
        return std::any_of(places.begin(), places.end(),
                           [begin, end](const TexSymbolPlace& p) { return p.begin < end && begin < p.end; });
    };
    for (int i = 0; i < text.size();) {
        const Token& t = text.at(i);
        const bool script = i > 0 && (text.at(i - 1).text == SUBSCRIPT || text.at(i - 1).text == SUPERSCRIPT);
        if (t.text.startsWith(COMMAND)) {
            // with the groups it takes
            int end = i + 1;
            while (end < text.size() && text.at(end).text == GROUP_OPEN) end = groupEnd(text, end);
            if (inPlace(t.begin, t.end)) mark(t.begin, text.at(end - 1).end, false);
            if (isWordCommand(t.text)) i = end;
            else i += isOneOf(t.text, BRACE_COMMANDS) ? 2 : 1;
            continue;
        }
        int end = i;
        while (end < text.size() && text.at(end).text.size() == 1 && !ends.contains(text.at(end).text)) {
            end++;
            // x_12 is x_1 and 2
            if (script) break;
        }
        if (end == i) {
            i++;
            continue;
        }
        if (inPlace(t.begin, text.at(end - 1).end)) mark(t.begin, text.at(end - 1).end, true);
        i = end;
    }
    QString result;
    for (int i = 0; i <= formula.size(); i++) {
        result += after.value(i) + before.value(i);
        if (i < formula.size()) result += formula.at(i);
    }
    return result;
}
