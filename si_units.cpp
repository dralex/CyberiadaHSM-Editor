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

const char* const BASE_UNITS[] = { "V", "A", "Ohm", "F", "H", "Hz", "s", "W", "m", "g", "lx", "rad" };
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

// the letters a text writes a unit with and those of the format
struct WrittenUnit {
    const char* text;
    const char* unit;
};
const WrittenUnit WRITTEN_UNITS[] = {
    { u8"В", "V" }, { u8"А", "A" }, { u8"Ом", "Ohm" }, { u8"\u03A9", "Ohm" }, { u8"\u2126", "Ohm" }, { u8"Ф", "F" },
    { u8"Гн", "H" }, { u8"Гц", "Hz" }, { u8"с", "s" }, { u8"сек", "s" }, { u8"Вт", "W" }, { u8"м", "m" }, { u8"г", "g" },
    { u8"лк", "lx" }, { u8"рад", "rad" }, { u8"град", "deg" }, { u8"\u00B0", "deg" }
};
// the longer ones first
const WrittenUnit WRITTEN_PREFIXES[] = {
    { u8"мк", "u" }, { u8"\u00B5", "u" }, { u8"\u03BC", "u" }, { u8"п", "p" }, { u8"н", "n" }, { u8"м", "m" },
    { u8"к", "k" }, { u8"М", "M" }, { u8"Г", "G" }
};

QString writtenBase(const QString& word)
{
    for (const WrittenUnit& u : WRITTEN_UNITS) {
        if (word == QString(u.text)) return u.unit;
    }
    SiUnit unit;
    return readBase(word, &unit) ? word : QString();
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

QString SiUnit::written(const QString& word)
{
    const QString base = writtenBase(word);
    if (!base.isEmpty()) return base;
    if (read(word).isValid()) return word;
    for (const WrittenUnit& p : WRITTEN_PREFIXES) {
        const QString prefix(p.text);
        const QString rest = word.startsWith(prefix) ? writtenBase(word.mid(prefix.size())) : QString();
        if (!rest.isEmpty()) return p.unit + rest;
    }
    // a Latin prefix of a sign: k\u03A9
    const QString rest = word.size() > 1 && siExponent(word.at(0)) ? writtenBase(word.mid(1)) : QString();
    return rest.isEmpty() ? rest : word.at(0) + rest;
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
