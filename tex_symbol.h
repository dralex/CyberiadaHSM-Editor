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

#ifndef TEX_SYMBOL_H
#define TEX_SYMBOL_H

#include <QString>
#include <QStringList>
#include <QVector>

// a symbol in a formula: its number in the list of the symbols and its characters, with the braces
// of its subscript
struct TexSymbolPlace {
    int symbol;
    int begin;
    int end;
};

// a formula whose left side is one symbol
struct TexEquation {
    // as written, empty for another formula
    QString symbol;
    // the right side when it is a number, with a point; the words after it are its unit
    QString number;
    QString unit;
    // the right side has other symbols
    bool    law = false;
    // of the formula, where the right side begins
    int     right = 0;
};

// a piece of a formula: a whole symbol, else a command or a character; the spaces left out
struct TexItem {
    // as written; of a symbol as it is compared
    QString text;
    QString written;
    bool    symbol;
    // with the braces it is alone in
    int     begin;
    int     end;
};

// characters of a formula a marked one draws apart
struct TexMark {
    int  begin;
    int  end;
    // each character is a glyph, else the mark is one drawing: a command, a group of words
    bool letters;
};

// the symbols as they are compared, each read once for many formulas
typedef QVector<QStringList> TexSymbols;
TexSymbols texSymbols(const QStringList& symbols);

// the symbol as it is compared: no spaces, no braces around one token (R_{1} is R_1)
QString texSymbolKey(const QString& symbol);
// the formula has the symbol, not as a part of another one: T is neither in T_0 nor in x_T nor
// in \mathrm{TTL}
bool    texHasSymbol(const QString& formula, const QString& symbol);
// the symbols in the formula from the left, the longest one at a place, none inside another
QVector<TexSymbolPlace> texSymbolPlaces(const QString& formula, const TexSymbols& symbols);
// the formula that is one symbol: a letter, with an accent or a subscript; as written, empty for
// another formula and for \pi (docs/DATA.md, The data from the ontology)
QString texSymbolAlone(const QString& formula);
TexEquation texEquation(const QString& formula);
QVector<TexItem> texItems(const QString& formula);
// the characters of the sentence after the formula: spaces, a point, a comma
int texTail(const QString& formula);
// a formal name of the symbol: R1 of R_1, U_in of U_{in}, x_bar of \bar{x}; may be empty
QString texSymbolName(const QString& symbol);
// the formula with the color #000001, #000002... round the characters of the places: the same
// drawing, where each mark tells its place by its color (docs/MARKDOWN.md, The frames)
QString texMarked(const QString& formula, const QVector<TexSymbolPlace>& places, QVector<TexMark>* marks);

#endif
