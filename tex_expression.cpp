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


#include <algorithm>
#include <cmath>
#include <iterator>

#include "tex_expression.h"
#include "tex_symbol.h"

namespace {

const char* const EULER = "e";
const char* const EXPONENT = "\\exp";
const char* const ROOT = "\\sqrt";
const char* const PI = "\\pi";
const char* const PI_SIGN = u8"\u03C0";
const char* const FRACTION = "\\frac";
const char* const GROUP_OPEN = "{";
const char* const GROUP_CLOSE = "}";
const char* const LEFT = "\\left";
const char* const RIGHT = "\\right";
const char* const POWER = "^";
const char* const DIVIDE = "/";
const char* const PLUS = "+";
const char* const MINUS = "-";
const char* const MINUS_SIGN = u8"\u2212";
const char* const TIMES[] = { "\\cdot", "\\times", "*" };
// for the form of a law; not 1, which is a power of its own
const double ANY_VALUE = 2;

struct Bracket {
    const char* open;
    const char* close;
};
const Bracket BRACKETS[] = { {"(", ")"}, {"[", "]"}, {"\\{", "\\}"} };

struct Function {
    const char* name;
    double      (*value)(double);
};
const Function FUNCTIONS[] = {
    {EXPONENT, std::exp}, {ROOT, std::sqrt}, {"\\ln", std::log}, {"\\sin", std::sin}, {"\\cos", std::cos}
};

const Function* functionOf(const QString& name)
{
    for (const Function& f : FUNCTIONS) {
        if (name == f.name) return &f;
    }
    return nullptr;
}

template <size_t N>
bool isOneOf(const QString& text, const char* const (&list)[N])
{
    return std::any_of(std::begin(list), std::end(list), [&text](const char* one) { return text == one; });
}

bool isDigit(const QString& text)
{
    return text.size() == 1 && text.at(0).isDigit();
}

} // namespace

bool LinearForm::isFinite() const
{
    return std::isfinite(constant) && std::all_of(parts.begin(), parts.end(), [](double p) { return std::isfinite(p); });
}

int TexExpression::add(Operation operation, int left, int right, const QString& name)
{
    Node node;
    node.operation = operation;
    node.left = left;
    node.right = right;
    node.name = name;
    m_nodes << node;
    return m_nodes.size() - 1;
}

// ---------------------------------------------------------------------------- the text

// each method reads from the place and gives its node, -1 after an error
class TexExpression::Reader {
public:
    Reader(const QString& tex, const QSet<QString>& named, TexExpression* expression):
        tex(tex), named(named), result(expression), items(texItems(tex)) {}

    bool read()
    {
        result->m_root = sum();
        if (error.isEmpty() && place < items.size()) unread();
        return error.isEmpty();
    }

    QString error;

private:
    bool is(const char* text) const { return place < items.size() && items.at(place).text == text; }

    bool take(const char* text)
    {
        if (!is(text)) return false;
        place++;
        return true;
    }

    int fail(const QString& reason)
    {
        if (error.isEmpty()) error = reason;
        return -1;
    }

    int unread()
    {
        return fail(place < items.size() ? TexExpression::tr("%1 is not read").arg(tex.mid(items.at(place).begin).trimmed())
                                         : TexExpression::tr("the formula is not complete"));
    }

    bool takeMinus() { return take(MINUS) || take(MINUS_SIGN); }

    int sum()
    {
        int node;
        if (takeMinus()) {
            const int zero = result->add(number, -1);
            const int term = product();
            node = term < 0 ? -1 : result->add(difference, zero, term);
        } else {
            take(PLUS);
            node = product();
        }
        while (node >= 0) {
            const bool minus = takeMinus();
            if (!minus && !take(PLUS)) break;
            const int term = product();
            node = term < 0 ? -1 : result->add(minus ? difference : sumOperation(), node, term);
        }
        return node;
    }

    static Operation sumOperation() { return TexExpression::sum; }

    // the next item begins a factor: a product written side by side
    bool atFactor() const
    {
        if (place >= items.size()) return false;
        const TexItem& item = items.at(place);
        if (item.symbol || isDigit(item.text) || functionOf(item.text)) return true;
        for (const Bracket& b : BRACKETS) {
            if (item.text == b.open) return true;
        }
        return is(FRACTION) || is(PI) || is(PI_SIGN) || is(GROUP_OPEN) || is(LEFT);
    }

    int product()
    {
        int node = factor();
        // a / b c is read in two ways
        bool divided = false;
        while (node >= 0) {
            if (take(DIVIDE)) {
                const int divisor = factor();
                node = divisor < 0 ? -1 : result->add(quotient, node, divisor);
                divided = true;
                continue;
            }
            const bool sign = place < items.size() && isOneOf(items.at(place).text, TIMES);
            if (sign) place++;
            else if (!atFactor()) break;
            else if (divided) return fail(TexExpression::tr("%1: brackets are needed after /").arg(tex.mid(items.at(place).begin).trimmed()));
            const int next = factor();
            node = next < 0 ? -1 : result->add(TexExpression::product, node, next);
            divided = false;
        }
        return node;
    }

    int factor()
    {
        // e^x is the exponent
        if (is(EULER) && place + 1 < items.size() && items.at(place + 1).text == POWER && !named.contains(EULER)) {
            place += 2;
            const int argument = this->argument();
            return argument < 0 ? -1 : result->add(function, argument, -1, EXPONENT);
        }
        const int base = value();
        if (base < 0 || !take(POWER)) return base;
        const int exponent = argument();
        return exponent < 0 ? -1 : result->add(power, base, exponent);
    }

    // of a command or of ^: a group, else one item
    int argument()
    {
        if (is(GROUP_OPEN)) return value();
        if (place < items.size() && isDigit(items.at(place).text)) return constant(items.at(place++).text.toDouble());
        if (place < items.size() && (items.at(place).symbol || is(PI) || is(PI_SIGN))) return value();
        return unread();
    }

    int constant(double number)
    {
        const int node = result->add(TexExpression::number, -1);
        result->m_nodes[node].value = number;
        return node;
    }

    int digits()
    {
        QString text;
        bool point = false;
        for (; place < items.size(); place++) {
            const TexItem& item = items.at(place);
            // 2 3 is no 23
            if (!text.isEmpty() && item.begin != items.at(place - 1).end) break;
            if (isDigit(item.text)) {
                text += item.text;
                continue;
            }
            const bool separator = item.text == "." || item.text == ",";
            if (!separator || point || place + 1 >= items.size() || !isDigit(items.at(place + 1).text)) break;
            point = true;
            text += '.';
        }
        return constant(text.toDouble());
    }

    int closed(int node, const char* close)
    {
        return node < 0 || take(close) ? node : unread();
    }

    int brackets()
    {
        const int from = place;
        const bool left = take(LEFT);
        for (const Bracket& b : BRACKETS) {
            if (!take(b.open)) continue;
            const int node = sum();
            if (node < 0) return node;
            if (left && !take(RIGHT)) return unread();
            return closed(node, b.close);
        }
        place = from;
        return unread();
    }

    int value()
    {
        if (place >= items.size()) return unread();
        const TexItem& item = items.at(place);
        if (isDigit(item.text)) return digits();
        if (take(PI) || take(PI_SIGN)) return constant(std::acos(-1.0));
        if (take(GROUP_OPEN)) return closed(sum(), GROUP_CLOSE);
        if (take(FRACTION)) {
            const int above = argument();
            const int below = above < 0 ? -1 : argument();
            return below < 0 ? -1 : result->add(quotient, above, below);
        }
        if (functionOf(item.text)) {
            place++;
            // \sqrt[3]{x}
            if (item.text == ROOT && is("[")) return unread();
            const bool bracketed = is(GROUP_OPEN) || is(LEFT) || is("(");
            const int argument = is(GROUP_OPEN) || !bracketed ? this->argument() : brackets();
            if (argument < 0) return -1;
            // \sin 2 x is read in two ways
            if (!bracketed && item.text != ROOT && (atFactor() || is(POWER))) {
                return fail(TexExpression::tr("%1: brackets are needed after %2").arg(tex.mid(item.begin).trimmed(), item.text));
            }
            return result->add(function, argument, -1, item.text);
        }
        if (!item.symbol) return brackets();
        place++;
        if (item.text == EULER && !named.contains(EULER)) return constant(std::exp(1.0));
        if (!result->m_symbols.contains(item.text)) {
            result->m_symbols << item.text;
            result->m_written.insert(item.text, item.written);
        }
        return result->add(symbol, -1, -1, item.text);
    }

    const QString&   tex;
    const QSet<QString>& named;
    TexExpression*   result;
    QVector<TexItem> items;
    int              place = 0;
};

bool TexExpression::read(const QString& tex, const QSet<QString>& named, TexExpression* expression, QString* error)
{
    *expression = TexExpression();
    Reader reader(tex, named, expression);
    const bool ok = reader.read();
    if (!ok && error) *error = reader.error;
    return ok;
}

// ---------------------------------------------------------------------------- the value

QString TexExpression::names(const LinearForm& form) const
{
    QStringList list;
    for (const QString& s : m_symbols) {
        if (form.parts.contains(s)) list << written(s);
    }
    return list.join(", ");
}

bool TexExpression::calculate(const QHash<QString, double>& values, LinearForm* result, QString* error) const
{
    if (m_root < 0 || !calculate(m_root, values, result, error)) return false;
    if (result->isFinite()) return true;
    *error = tr("the law has no value here");
    return false;
}

bool TexExpression::isLinear(const QSet<QString>& unknown, QString* error) const
{
    QHash<QString, double> values;
    for (const QString& s : m_symbols) {
        if (!unknown.contains(s)) values.insert(s, ANY_VALUE);
    }
    LinearForm form;
    return m_root >= 0 && calculate(m_root, values, &form, error);
}

bool TexExpression::calculate(int node, const QHash<QString, double>& values, LinearForm* result, QString* error) const
{
    const Node& n = m_nodes.at(node);
    *result = LinearForm();
    if (n.operation == number) {
        result->constant = n.value;
        return true;
    }
    if (n.operation == symbol) {
        if (values.contains(n.name)) result->constant = values.value(n.name);
        else result->parts.insert(n.name, 1);
        return true;
    }
    LinearForm a, b;
    if (!calculate(n.left, values, &a, error) || (n.right >= 0 && !calculate(n.right, values, &b, error))) return false;
    auto scaled = [](const LinearForm& form, double by) {
        LinearForm f = form;
        f.constant *= by;
        for (double& part : f.parts) part *= by;
        return f;
    };
    switch (n.operation) {
    case sum:
    case difference: {
        const double sign = n.operation == sum ? 1 : -1;
        *result = a;
        result->constant += sign * b.constant;
        for (auto part = b.parts.begin(); part != b.parts.end(); ++part) result->parts[part.key()] += sign * part.value();
        return true;
    }
    case product:
        if (!a.isKnown() && !b.isKnown()) {
            *error = tr("%1 and %2 are multiplied: one of them must be known").arg(names(a), names(b));
            return false;
        }
        *result = a.isKnown() ? scaled(b, a.constant) : scaled(a, b.constant);
        return true;
    case quotient:
        if (!b.isKnown()) break;
        *result = scaled(a, 1 / b.constant);
        return true;
    case power:
        if (b.isKnown() && b.constant == 1) {
            *result = a;
            return true;
        }
        if (!a.isKnown() || !b.isKnown()) {
            if (b.isKnown()) b = a;
            break;
        }
        result->constant = std::pow(a.constant, b.constant);
        return true;
    default:
        if (!a.isKnown()) {
            b = a;
            break;
        }
        result->constant = functionOf(n.name)->value(a.constant);
        return true;
    }
    *error = tr("the law is not linear in %1").arg(names(b));
    return false;
}
