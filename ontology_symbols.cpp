/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The ontology pages compared with the data descriptions (docs/DATA.md)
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

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

#include "data_edit.h"
#include "ontology_symbols.h"
#include "si_units.h"
#include "tex_symbol.h"

namespace {

const char* const KIND_GIVEN = "given";
const char* const KIND_METHOD = "method";
const char* const KIND_DERIVED = "derived";
const char* const FIELD_ONTOLOGY = "ontology";
const char* const FIELD_VALUE = "value";
const char* const FIELD_TEX = "tex";

// the id of a symbol without a Latin letter
const char* const UNNAMED = "q";
const int         DECIMAL_BASE = 10;
const double      ROUNDING_SLACK = 1e-9;

// spaces, a line of the paragraph may end there
#define GAP       "[^\\S\\n]*(?:\\n[^\\S\\n]*)?"
// 10, 3,2 and 22 000
#define NUMBER    "[-\\x{2212}]?(?:[0-9]{1,3}(?:[ \\x{00A0}\\x{202F}][0-9]{3})+(?![0-9])|[0-9]+)(?:[.,][0-9]+)?"
const char* const EQUAL_NUMBER = "\\G" GAP "=" GAP "(" NUMBER ")";
// a range and a product are no value
const char* const NO_VALUE = "\\G" GAP "(?:(?:[-\\x{2212}\\x{2013}\\x{2014}]|\\.{2,}|\\x{2026})" GAP "[-\\x{2212}]?[0-9]|[\\x{00D7}\\x{00B7}/^])";
const char* const UNCERTAINTY = "\\G" GAP "\\x{00B1}" GAP NUMBER;
// the whole word: mV/s is no m
const char* const UNIT_WORD = "\\G" GAP "([\\p{L}\\x{00B0}%]++)(?![/^\\x{00B7}\\x{00B2}\\x{00B3}\\x{207B}])";
const char* const WORD = "\\G" GAP "[\\p{L}\\x{00B0}%]";
#undef GAP
#undef NUMBER

QRegularExpressionMatch at(const char* pattern, const QString& text, int position)
{
    static QHash<QString, QRegularExpression> patterns;
    auto it = patterns.find(pattern);
    if (it == patterns.end()) {
        it = patterns.insert(pattern, QRegularExpression(pattern, QRegularExpression::UseUnicodePropertiesOption));
    }
    return it->match(text, position);
}

bool isMarkdown(const QString& file)
{
    const QString suffix = QFileInfo(file).suffix().toLower();
    return suffix == "md" || suffix == "markdown";
}

OntologyValue number(const QString& written)
{
    OntologyValue value;
    for (const QChar c : written) {
        if (c == ',') value.text += '.';
        else if (c == QChar(0x2212)) value.text += '-';
        else if (!c.isSpace()) value.text += c;
    }
    value.number = value.text.toDouble();
    const int point = value.text.indexOf('.');
    value.decimals = point < 0 ? 0 : value.text.size() - point - 1;
    return value;
}

// the unit that follows the number in the text; false when the number is no value
bool readUnit(const QString& text, int position, OntologyValue* value)
{
    if (at(NO_VALUE, text, position).hasMatch()) return false;
    const QRegularExpressionMatch uncertainty = at(UNCERTAINTY, text, position);
    if (uncertainty.hasMatch()) position = uncertainty.capturedEnd();
    const QRegularExpressionMatch word = at(UNIT_WORD, text, position);
    if (word.hasMatch()) value->unit = SiUnit::written(word.captured(1));
    // before a mark or at the end
    else if (!at(WORD, text, position).hasMatch()) value->unit = UNIT_ONE;
    return true;
}

QString valueText(const QString& number, const DataQuantity& q)
{
    const QString value = q.hasUncertainty ? number + u8" \u00B1 " + DataEdit::numberText(q.uncertainty) : number;
    return q.unit == UNIT_ONE ? value : value + ' ' + q.unit;
}

} // namespace

// ---------------------------------------------------------------------------- a row

QString OntologyRow::changeText() const
{
    switch (change) {
    case section: return tr("section");
    case value:   return tr("value");
    case symbol:  return tr("symbol");
    case gone:    return tr("gone");
    case added:   return tr("new");
    }
    return QString();
}

QString OntologyLaw::key() const
{
    return texSymbolKey(tex);
}

QString OntologyRow::sectionText() const
{
    return place.heading.isEmpty() ? QFileInfo(place.file).fileName() : place.heading;
}

QString OntologyRow::message() const
{
    switch (change) {
    case section: return tr("%1: the ontology has it in %2").arg(id, next);
    case value:   return now.isEmpty() ? tr("%1: no value, the ontology gives %2").arg(id, next)
                                       : tr("%1: %2, the ontology gives %3").arg(id, now, next);
    case symbol:  return tr("%1: the symbol %2 is %3 in the ontology").arg(id, now, next);
    case gone:    return tr("%1: the ontology has no symbol %2").arg(id, now);
    case added:   return tr("no quantity for %1").arg(tex);
    }
    return QString();
}

// ---------------------------------------------------------------------------- the pages

void OntologySymbols::clear()
{
    pages.clear();
    m_symbols.clear();
    m_laws.clear();
    m_read = false;
}

const OntologySymbols::Page& OntologySymbols::page(const QString& file)
{
    auto it = pages.find(file);
    if (it != pages.end()) return it.value();
    Page page;
    page.file = file;
    page.text = files.text(file);
    page.headings = markdownHeadings(page.text);
    int line = 1, position = 0;
    for (const MarkdownMathRange& m : markdownSourceRanges(page.text).math) {
        line += page.text.midRef(position, m.begin - position).count('\n');
        position = m.begin;
        // lastIndexOf counts from the end for -1
        const int start = m.begin > 0 ? page.text.lastIndexOf('\n', m.begin - 1) + 1 : 0;
        page.formulas << Formula{page.text.mid(m.texBegin, m.texEnd - m.texBegin), m.end, line, m.begin - start + 1};
    }
    return pages.insert(file, page).value();
}

OntologyPlace OntologySymbols::placeOf(const Page& page, const Formula& formula) const
{
    OntologyPlace place;
    place.file = page.file;
    place.line = formula.line;
    place.column = formula.column;
    for (const MarkdownHeading& h : page.headings) {
        if (h.line > formula.line) break;
        place.heading = h.title;
        place.anchor = h.anchor;
    }
    return place;
}

const QList<OntologySymbol>& OntologySymbols::symbols()
{
    if (m_read) return m_symbols;
    m_read = true;
    QHash<QString, int> places;
    QSet<QString> laws;
    for (const QString& file : files.ontologies()) {
        if (!isMarkdown(file)) continue;
        const Page& page = this->page(file);
        for (const Formula& f : page.formulas) {
            OntologyValue value;
            bool valued = false;
            QString tex = texSymbolAlone(f.tex);
            if (!tex.isEmpty()) {
                const QRegularExpressionMatch equal = at(EQUAL_NUMBER, page.text, f.end);
                if (equal.hasMatch()) {
                    value = number(equal.captured(1));
                    valued = readUnit(page.text, equal.capturedEnd(), &value);
                }
            } else {
                const TexEquation equation = texEquation(f.tex);
                if (equation.law) {
                    laws << texSymbolKey(equation.symbol);
                    const QString tex = f.tex.left(f.tex.size() - texTail(f.tex));
                    const OntologyLaw law{tex.trimmed(), tex.mid(equation.right).trimmed(), equation.symbol, placeOf(page, f)};
                    if (std::none_of(m_laws.begin(), m_laws.end(), [&law](const OntologyLaw& l) { return l.key() == law.key(); })) {
                        m_laws << law;
                    }
                }
                if (equation.number.isEmpty()) continue;
                tex = equation.symbol;
                value = number(equation.number);
                value.unit = SiUnit::written(equation.unit);
                valued = !equation.unit.isEmpty() || readUnit(page.text, f.end, &value);
            }
            const QString key = texSymbolKey(tex);
            if (!places.contains(key)) {
                places.insert(key, m_symbols.size());
                OntologySymbol symbol;
                symbol.tex = tex;
                symbol.key = key;
                symbol.place = placeOf(page, f);
                m_symbols << symbol;
            }
            if (!valued) continue;
            value.line = f.line;
            value.file = file;
            m_symbols[places.value(key)].values << value;
        }
    }
    for (OntologySymbol& s : m_symbols) s.law = laws.contains(s.key);
    return m_symbols;
}

const QList<OntologyLaw>& OntologySymbols::laws()
{
    symbols();
    return m_laws;
}

const OntologySymbol* OntologySymbols::symbol(const QString& key)
{
    for (const OntologySymbol& s : symbols()) {
        if (s.key == key) return &s;
    }
    return nullptr;
}

OntologyPlace OntologySymbols::find(const QString& tex)
{
    if (const OntologySymbol* s = symbol(texSymbolKey(tex))) return s->place;
    for (const QString& file : files.ontologies()) {
        if (!isMarkdown(file)) continue;
        const Page& page = this->page(file);
        for (const Formula& f : page.formulas) {
            if (texHasSymbol(f.tex, tex)) return placeOf(page, f);
        }
    }
    return OntologyPlace();
}

OntologySymbols::Link OntologySymbols::link(const QString& description, const DataQuantity& q)
{
    Link link;
    if (q.ontology.isEmpty()) return link;
    const QString target = q.ontology.section('#', 0, 0);
    link.file = ProjectFiles::beside(description, target);
    link.state = Link::noFile;
    if (target.isEmpty() || !QFileInfo(link.file).isFile()) return link;
    link.state = Link::notMarkdown;
    if (!isMarkdown(link.file)) return link;
    const Page& page = this->page(link.file);
    const QString anchor = QUrl::fromPercentEncoding(q.ontology.section('#', 1).toUtf8()).toLower();
    if (!anchor.isEmpty()) {
        const QList<MarkdownHeading>& headings = page.headings;
        const auto heading = std::find_if(headings.begin(), headings.end(),
                                          [&anchor](const MarkdownHeading& h) { return h.anchor == anchor; });
        link.state = Link::noHeading;
        if (heading == headings.end()) return link;
        link.first = heading->line;
        const int level = heading->level;
        const auto next = std::find_if(heading + 1, headings.end(),
                                       [level](const MarkdownHeading& h) { return h.level <= level; });
        if (next != headings.end()) link.last = next->line;
    }
    link.state = Link::good;
    if (q.tex.isEmpty()) return link;
    for (const Formula& f : page.formulas) {
        if (f.line >= link.first && (!link.last || f.line < link.last) && texHasSymbol(f.tex, q.tex)) return link;
    }
    link.state = Link::noSymbol;
    return link;
}

bool OntologySymbols::isInside(const Link& link, const OntologyPlace& place)
{
    return place.file == link.file && place.line >= link.first && (!link.last || place.line < link.last);
}

QString OntologySymbols::target(const OntologyPlace& place, const QString& description)
{
    const QString path = QFileInfo(description).absoluteDir().relativeFilePath(place.file);
    return place.anchor.isEmpty() ? path : path + '#' + place.anchor;
}

// ---------------------------------------------------------------------------- the rows

QList<OntologySymbol> OntologySymbols::undescribed(const QList<ProjectDataFile>& descriptions)
{
    QSet<QString> described;
    for (const ProjectDataFile& d : descriptions) {
        // what it has is not known
        if (!isReadable(d.model)) return QList<OntologySymbol>();
        for (const DataQuantity& q : d.model.quantities()) described << texSymbolKey(q.tex);
    }
    QList<OntologySymbol> fresh;
    for (const OntologySymbol& s : symbols()) {
        if (!described.contains(s.key)) fresh << s;
    }
    return fresh;
}

bool OntologySymbols::valueRow(const DataQuantity& q, const Link& link, OntologyRow* row)
{
    if (q.kind != KIND_GIVEN && q.kind != KIND_METHOD) return false;
    const OntologySymbol* s = symbol(texSymbolKey(q.tex));
    const SiUnit unit = SiUnit::read(q.unit);
    if (!s || !unit.isValid()) return false;
    // those of its own section, if it has some
    QList<OntologyValue> values;
    for (const OntologyValue& v : s->values) {
        OntologyPlace place;
        place.file = v.file;
        place.line = v.line;
        if (link.state == Link::good && isInside(link, place)) values << v;
    }
    if (values.isEmpty()) values = s->values;

    const ProjectFiles::Value now = files.value(row->file, q);
    // DATA-4 tells it
    if (!now.known && !q.from.isEmpty()) return false;
    bool found = false;
    for (const OntologyValue& v : values) {
        const SiUnit from = SiUnit::read(v.unit);
        if (!from.isValid() || from.dimension != unit.dimension) continue;
        const double number = from.convert(v.number, unit);
        // the text may round the value
        const double half = from.convert(std::pow(double(DECIMAL_BASE), -v.decimals) / 2, unit);
        if (now.known && qAbs(now.number - number) <= qMax(half, q.uncertainty) + ROUNDING_SLACK * qAbs(number)) return false;
        if (found) continue;
        found = true;
        row->number = DataEdit::numberText(number);
        row->place = s->place;
        row->place.file = v.file;
        row->place.line = v.line;
    }
    if (!found) return false;
    row->change = OntologyRow::value;
    row->now = now.known ? valueText(DataEdit::numberText(now.number), q) : QString();
    row->next = valueText(row->number, q);
    if (q.hasUncertainty) row->number += u8" \u00B1 " + DataEdit::numberText(q.uncertainty);
    if (!q.from.isEmpty()) row->problem = tr("change %1 or the text").arg(q.from);
    return true;
}

void OntologySymbols::quantityRows(const ProjectDataFile& d, const DataQuantity& q, QList<OntologyRow>* rows)
{
    if (q.tex.isEmpty()) return;
    OntologyRow row;
    row.file = d.file;
    row.label = d.label;
    row.id = q.id;
    row.tex = q.tex;
    const Link link = this->link(d.file, q);
    if (link.state != Link::good && link.state != Link::notMarkdown) {
        OntologyRow change = row;
        change.place = find(q.tex);
        if (change.place.isValid()) {
            change.change = OntologyRow::section;
            change.now = q.ontology;
            change.next = target(change.place, d.file);
            *rows << change;
        } else if (link.state != Link::none) {
            change.change = OntologyRow::gone;
            change.now = q.tex;
            change.problem = tr("the ontology has no symbol %1").arg(q.tex);
            *rows << change;
        }
    }
    if (valueRow(q, link, &row)) *rows << row;
}

void OntologySymbols::renamed(const QList<ProjectDataFile>& descriptions, QList<OntologyRow>* rows, QList<OntologySymbol>* fresh)
{
    // the rows gone whose section is there, by the section
    QHash<QString, QList<int>> sections;
    QHash<int, Link> links;
    for (int i = 0; i < rows->size(); i++) {
        const OntologyRow& row = rows->at(i);
        if (row.change != OntologyRow::gone) continue;
        for (const ProjectDataFile& d : descriptions) {
            const DataQuantity* q = d.file == row.file ? d.model.quantity(row.id) : nullptr;
            if (!q) continue;
            const Link link = this->link(d.file, *q);
            if (link.state != Link::noSymbol) continue;
            links.insert(i, link);
            sections[link.file + '\n' + QString::number(link.first)] << i;
        }
    }
    for (int i = 0; i < rows->size(); i++) {
        if (!links.contains(i)) continue;
        const Link link = links.value(i);
        OntologyRow& row = (*rows)[i];
        QStringList symbols;
        int found = -1;
        for (int k = 0; k < fresh->size(); k++) {
            if (!isInside(link, fresh->at(k).place)) continue;
            found = k;
            symbols << fresh->at(k).tex;
        }
        if (symbols.isEmpty()) continue;
        if (symbols.size() > 1 || sections.value(link.file + '\n' + QString::number(link.first)).size() > 1) {
            // which one it is now is the author's to tell
            row.problem = tr("%1, new in its section: %2").arg(row.problem, symbols.join(", "));
            continue;
        }
        row.change = OntologyRow::symbol;
        row.next = fresh->at(found).tex;
        row.place = fresh->at(found).place;
        row.problem.clear();
        fresh->removeAt(found);
    }
}

QList<OntologyRow> OntologySymbols::rows(const QList<ProjectDataFile>& descriptions)
{
    QList<OntologyRow> rows;
    if (files.ontologies().isEmpty() || descriptions.isEmpty()) return rows;
    QSet<QString> ids;
    for (const ProjectDataFile& d : descriptions) {
        for (const DataQuantity& q : d.model.quantities()) {
            quantityRows(d, q, &rows);
            ids << q.id;
        }
    }
    QList<OntologySymbol> fresh = undescribed(descriptions);
    renamed(descriptions, &rows, &fresh);
    for (const OntologySymbol& s : fresh) {
        OntologyRow row;
        row.change = OntologyRow::added;
        row.file = descriptions.first().file;
        row.label = descriptions.first().label;
        row.tex = s.tex;
        row.place = s.place;
        const QString name = texSymbolName(s.tex);
        row.id = name.isEmpty() ? QString(UNNAMED) : name;
        for (int n = 2; ids.contains(row.id); n++) row.id = QString("%1_%2").arg(name.isEmpty() ? QString(UNNAMED) : name).arg(n);
        ids << row.id;
        if (!s.values.isEmpty()) {
            row.kind = KIND_GIVEN;
            row.number = s.values.first().text;
            row.unit = s.values.first().unit;
        } else if (s.law) {
            row.kind = KIND_DERIVED;
        }
        rows << row;
    }
    return rows;
}

QString OntologySymbols::missing(const OntologyRow& row)
{
    if (row.change != OntologyRow::added) return row.problem;
    if (row.kind.isEmpty() && row.unit.isEmpty()) return tr("Choose the kind and the unit of %1").arg(row.id);
    if (row.kind.isEmpty()) return tr("Choose the kind of %1").arg(row.id);
    return row.unit.isEmpty() ? tr("Choose the unit of %1").arg(row.id) : QString();
}

bool OntologySymbols::apply(DataEdit& edit, const QList<OntologyRow>& rows, const QString& description)
{
    for (const OntologyRow& r : rows) {
        if (r.file != description) continue;
        bool ok = true;
        switch (r.change) {
        case OntologyRow::section: ok = edit.setQuantity(r.id, FIELD_ONTOLOGY, r.next); break;
        case OntologyRow::value:   ok = edit.setQuantity(r.id, FIELD_VALUE, r.number); break;
        case OntologyRow::symbol:  ok = edit.setQuantity(r.id, FIELD_TEX, r.next); break;
        case OntologyRow::gone:    break;
        case OntologyRow::added:
            ok = edit.newQuantity(r.id, r.tex, r.title, r.unit, r.kind) &&
                 (r.number.isEmpty() || edit.setQuantity(r.id, FIELD_VALUE, r.number)) &&
                 edit.setQuantity(r.id, FIELD_ONTOLOGY, target(r.place, description));
            break;
        }
        if (!ok) return false;
    }
    return true;
}
