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

// the symbol as it is compared: no spaces, no braces around one token (R_{1} is R_1)
QString texSymbolKey(const QString& symbol);
// the formula has the symbol, not as a part of another one: T is neither in T_0 nor in x_T nor
// in \mathrm{TTL}
bool    texHasSymbol(const QString& formula, const QString& symbol);

#endif
