/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The right side of a law written in TeX, calculated (docs/DATA.md, The calibration)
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

#ifndef TEX_EXPRESSION_H
#define TEX_EXPRESSION_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>

struct TexItem;

// c0 + c1 a + c2 b: a value linear in the symbols that are not known
struct LinearForm {
    double                constant = 0;
    // by the symbol; one that the value has is here with a zero too
    QMap<QString, double> parts;

    bool isKnown() const { return parts.isEmpty(); }
    bool isFinite() const;
};

// The tree of a formula. The symbols are as they are compared (texSymbolKey); no GUI
class TexExpression {
    Q_DECLARE_TR_FUNCTIONS(TexExpression)
public:
    // named: the symbols that have a meaning, e is the number without one. False with the reason
    // for what is not read
    static bool    read(const QString& tex, const QSet<QString>& named, TexExpression* expression, QString* error);

    // each once, from the left
    const QStringList& symbols() const { return m_symbols; }
    // a symbol as it is written first
    QString        written(const QString& symbol) const { return m_written.value(symbol, symbol); }
    // the symbols without a value are kept; false with the reason when the value is not linear in
    // them or cannot be calculated
    bool           calculate(const QHash<QString, double>& values, LinearForm* result, QString* error) const;
    // whatever the values of the others are
    bool           isLinear(const QSet<QString>& unknown, QString* error) const;

private:
    enum Operation { number = 0, symbol, sum, difference, product, quotient, power, function };

    struct Node {
        Operation operation = number;
        double    value = 0;
        // of a symbol, of a function
        QString   name;
        int       left = -1;
        int       right = -1;
    };

    class Reader;

    int            add(Operation operation, int left, int right = -1, const QString& name = QString());
    bool           calculate(int node, const QHash<QString, double>& values, LinearForm* result, QString* error) const;
    QString        names(const LinearForm& form) const;

    QVector<Node>  m_nodes;
    int            m_root = -1;
    QStringList    m_symbols;
    QHash<QString, QString> m_written;
};

#endif
