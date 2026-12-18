/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The units of the values (ARCH-extension, 4.2)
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

#ifndef SI_UNITS_H
#define SI_UNITS_H

#include <QString>
#include <QStringList>

// the unit of a dimensionless quantity
extern const char* const UNIT_ONE;

// a base unit with an SI prefix or none: mV, kOhm, deg; % and 1
struct SiUnit {
    // the base unit; "1" for %, "rad" for deg; empty for no unit
    QString dimension;
    // of ten
    int     exponent = 0;
    // of a base unit that is no power of ten: deg
    double  factor = 1;

    bool isValid() const { return !dimension.isEmpty(); }
    // case matters: mW is no MW
    static SiUnit read(const QString& unit);
    // the unit as a text writes it, kOhm of k\u03A9 and of its Russian name; empty for none
    static QString written(const QString& word);
    // every unit it reads: the base ones, those with a prefix after their own
    static QStringList names();
    // the value in another unit of the dimension
    double convert(double value, const SiUnit& to) const;
};

// the letters of the SI prefixes, and the power of ten of one; 0 for another letter
QString siPrefixes();
int     siExponent(QChar prefix);

#endif
