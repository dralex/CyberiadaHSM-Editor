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

#include <cmath>

#include "si_units.h"

const char* const UNIT_ONE = "1";

namespace {

const int DECIMAL_BASE = 10;
const double DEGREES_OF_PI = 180;

struct SiPrefix {
    char letter;
    int  exponent;
};
const SiPrefix PREFIXES[] = { { 'p', -12 }, { 'n', -9 }, { 'u', -6 }, { 'm', -3 }, { 'k', 3 }, { 'M', 6 }, { 'G', 9 } };

const char* const BASE_UNITS[] = { "V", "A", "Ohm", "F", "H", "Hz", "s", "W", "m", "g", "rad" };
const char* const UNIT_PERCENT = "%";
const int         PERCENT_EXPONENT = -2;
const char* const UNIT_DEGREE = "deg";
const char* const UNIT_RADIAN = "rad";

bool readBase(const QString& unit, SiUnit* result)
{
    if (unit == UNIT_DEGREE) {
        result->dimension = UNIT_RADIAN;
        result->factor = std::acos(-1.0) / DEGREES_OF_PI;
        return true;
    }
    for (const char* base : BASE_UNITS) {
        if (unit != base) continue;
        result->dimension = unit;
        return true;
    }
    return false;
}

} // namespace

SiUnit SiUnit::read(const QString& unit)
{
    SiUnit result;
    if (unit == UNIT_ONE || unit == UNIT_PERCENT) {
        result.dimension = UNIT_ONE;
        result.exponent = unit == UNIT_PERCENT ? PERCENT_EXPONENT : 0;
        return result;
    }
    // "m" is the metre, "mm" its thousandth
    if (readBase(unit, &result) || unit.size() < 2) return result;
    const int exponent = siExponent(unit.at(0));
    if (exponent && readBase(unit.mid(1), &result)) result.exponent = exponent;
    return result;
}

QStringList SiUnit::names()
{
    QStringList names;
    names << UNIT_ONE << UNIT_PERCENT << UNIT_DEGREE;
    for (const char* base : BASE_UNITS) {
        names << base;
        for (const SiPrefix& p : PREFIXES) names << QLatin1Char(p.letter) + QString(base);
    }
    return names;
}

double SiUnit::convert(double value, const SiUnit& to) const
{
    const int power = exponent - to.exponent;
    // a whole power of ten is exact, its inverse is not
    const double ten = std::pow(static_cast<double>(DECIMAL_BASE), std::abs(power));
    const double scaled = power < 0 ? value / ten : value * ten;
    return factor == to.factor ? scaled : scaled * factor / to.factor;
}

QString siPrefixes()
{
    QString letters;
    for (const SiPrefix& p : PREFIXES) letters += QLatin1Char(p.letter);
    return letters;
}

int siExponent(QChar prefix)
{
    for (const SiPrefix& p : PREFIXES) {
        if (prefix == QLatin1Char(p.letter)) return p.exponent;
    }
    return 0;
}
