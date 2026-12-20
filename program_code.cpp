/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The names in the code of a program (docs/ARCH.md, DataModel)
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

#include <QRegularExpression>
#include <QStringList>

#include "program_code.h"
#include "code_highlighter.h"

namespace {

// the comments of the format: CGML_META, CGML_COMPONENT
const char* const FORMAT_COMMENT = "CGML_";
const char* const LANGUAGE_C = "c";

// a name, not a member of another one
const char* const NAME = "(?<![\\w.])(?<!->)[A-Za-z_]\\w*";
// what is called: a function or a method of an object
const char* const CALL = "(?<![\\w.])(?<!->)([A-Za-z_]\\w*)(?:\\s*\\.\\s*([A-Za-z_]\\w*))?\\s*\\(";
// the words of a C declaration before its names
const char* const SPECIFIERS = "(?:(?:static|extern|const|volatile|register|signed|unsigned|long|short|int|char|float|"
                               "double|bool|u?int(?:8|16|32|64)_t)\\b\\s*)+";
// those that say nothing of the values
const char* const PLAIN_SPECIFIERS[] = { "static", "extern", "const", "volatile", "register", "signed" };
const char* const TYPE_INT = "int";

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// a string that prints the header of a table (docs/DATA.md, Records), its end of line aside
const char* const TABLE_HEADER = "\\A\"#\\s*([A-Za-z_]\\w*(?:\\s*;\\s*[A-Za-z_]\\w*)*)\\s*(?:\\\\[rn])*\"\\z";
const char COLUMN_SEPARATOR = ';';

// "static long int" is long, "long unsigned" is unsigned long
QString typeName(const QString& specifiers)
{
    QStringList words = specifiers.simplified().split(' ');
    for (const char* word : PLAIN_SPECIFIERS) words.removeAll(word);
    if (words.size() > 1) words.removeAll(TYPE_INT);
    words.sort();
    // "long unsigned" of the sort
    for (int i = words.size() - 1; i > 0; i--) {
        if (words.at(i) == "unsigned") words.move(i, 0);
    }
    return words.isEmpty() ? QString(TYPE_INT) : words.join(' ');
}

void blank(QString* text, int start, int length)
{
    for (int i = start; i < start + length; i++) {
        if (text->at(i) != '\n') (*text)[i] = ' ';
    }
}

} // namespace

ProgramCode::ProgramCode(const Cyberiada::StateMachine* machine, const CodeLanguage* language):
    language(language), aliasNames(ExecutionContext::aliases(machine))
{
    for (const ProgramComponent& c : ExecutionContext::components(machine)) {
        if (hasConstants || !ExecutionContext::isConstants(c.type)) continue;
        hasConstants = true;
        constantLines = c;
    }
    collect(machine);
}

QString ProgramCode::eventName(const QString& trigger)
{
    return trigger.section('(', 0, 0).trimmed();
}

QString ProgramCode::event(const QString& trigger) const
{
    const QString name = eventName(trigger);
    for (const QPair<QString, QString>& alias : aliasNames) {
        if (alias.first == name) return alias.second;
    }
    return name;
}

QString ProgramCode::componentElement(const PlatformDescription& platform, const QString& id) const
{
    if (usesPart(id)) return partElement(id);
    const PlatformComponent* module = platform.module(id);
    for (const PlatformMethod& method : module ? module->methods : QList<PlatformMethod>()) {
        // one with a call is of the object: serial.print()
        if (!method.object && uses(method.name)) return element(method.name);
    }
    for (const PlatformEvent& event : module ? module->events : QList<PlatformEvent>()) {
        if (events.contains(event.name)) return events.value(event.name);
    }
    return QString();
}

const ProgramCode::Declaration* ProgramCode::declaration(const QString& name) const
{
    auto found = declared.find(name);
    if (found != declared.end()) return &found.value();
    found = local.find(name);
    return found != local.end() ? &found.value() : nullptr;
}

void ProgramCode::collect(const Cyberiada::ElementCollection* parent)
{
    auto action = [this](const Cyberiada::Action& a, const Cyberiada::Element* e) {
        const QString name = eventName(str(a.get_trigger())), trigger = event(name);
        const QString part = trigger.section('.', 0, 0);
        if (!name.isEmpty()) {
            if (!triggered.contains(name)) triggers << name;
            triggered[name] << str(e->get_id());
        }
        if (trigger.contains('.') && !parts.contains(part)) parts.insert(part, str(e->get_id()));
        else if (!trigger.contains('.') && !events.contains(trigger)) events.insert(trigger, str(e->get_id()));
        add(str(a.get_guard()), e);
        add(str(a.get_behavior()), e);
    };
    for (const Cyberiada::Element* e : parent->get_children()) {
        switch (e->get_type()) {
        case Cyberiada::elementFormalComment:
            if (!str(e->get_name()).startsWith(FORMAT_COMMENT)) {
                add(str(static_cast<const Cyberiada::Comment*>(e)->get_body()), e);
            }
            break;
        case Cyberiada::elementTransition:
            action(static_cast<const Cyberiada::Transition*>(e)->get_action(), e);
            break;
        case Cyberiada::elementSimpleState:
        case Cyberiada::elementCompositeState: {
            const Cyberiada::State* state = static_cast<const Cyberiada::State*>(e);
            for (const Cyberiada::Action& a : state->get_actions()) action(a, e);
            collect(state);
            break;
        }
        default:
            break;
        }
    }
}

void ProgramCode::add(const QString& text, const Cyberiada::Element* element)
{
    if (text.isEmpty()) return;
    const QString id = str(element->get_id());
    QString code = text, statements = text;
    if (language) {
        for (const CodeSpan& span : CodeStyle::spans(text, codeRoleFormalComment, *language)) {
            const bool silent = span.kind == codeTokenComment || span.kind == codeTokenString;
            if (span.kind == codeTokenString) tableHeader(text.mid(span.start, span.length), id);
            if (silent) blank(&code, span.start, span.length);
            if (silent || span.kind == codeTokenPreprocessor) blank(&statements, span.start, span.length);
        }
    }
    static const QRegularExpression name(NAME);
    QRegularExpressionMatchIterator it = name.globalMatch(code);
    while (it.hasNext()) {
        const QString found = it.next().captured();
        if (!names.contains(found)) names.insert(found, id);
    }
    static const QRegularExpression call(CALL);
    QStringList calls;
    for (it = call.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString found = m.captured(2).isEmpty() ? m.captured(1) : m.captured(1) + "." + m.captured(2);
        if (!calls.contains(found)) calls << found;
    }
    for (const QString& found : calls) called[found] << id;
    if (language && language->id == LANGUAGE_C) declarations(statements, id);
}

void ProgramCode::tableHeader(const QString& string, const QString& element)
{
    static const QRegularExpression header(TABLE_HEADER);
    const QRegularExpressionMatch m = header.match(string);
    if (!m.hasMatch()) return;
    for (const QString& name : m.captured(1).split(COLUMN_SEPARATOR)) {
        if (!columns.contains(name.trimmed())) columns.insert(name.trimmed(), element);
    }
}

// the declarations of scalars by the words of C, the parameters of the functions left out
void ProgramCode::declarations(const QString& code, const QString& element)
{
    static const QRegularExpression specifiers(QString("(?<!\\w)") + SPECIFIERS);
    static const QRegularExpression declarator("\\G\\s*(\\*[\\s*]*)?(?:const\\s+)?([A-Za-z_]\\w*)\\s*");
    int parentheses = 0, braces = 0;
    for (int i = 0; i < code.size();) {
        const QChar c = code.at(i);
        if (c == '(') parentheses++;
        else if (c == ')') parentheses--;
        else if (c == '{') braces++;
        else if (c == '}') braces--;
        const bool word = c.isLetterOrNumber() || c == '_';
        if (!word || (i > 0 && (code.at(i - 1).isLetterOrNumber() || code.at(i - 1) == '_'))) {
            i++;
            continue;
        }
        const QRegularExpressionMatch type = specifiers.match(code, i, QRegularExpression::NormalMatch,
                                                              QRegularExpression::AnchoredMatchOption);
        if (!type.hasMatch()) {
            i++;
            continue;
        }
        i = type.capturedEnd();
        if (parentheses > 0) continue;
        for (;;) {
            const QRegularExpressionMatch m = declarator.match(code, i);
            // a function follows with its parameters
            if (!m.hasMatch() || (m.capturedEnd() < code.size() && code.at(m.capturedEnd()) == '(')) break;
            i = m.capturedEnd();
            Declaration d;
            d.element = element;
            d.type = typeName(type.captured());
            if (!m.captured(1).isEmpty()) d.type += " *";
            if (i < code.size() && code.at(i) == '[') d.type += " []";
            QHash<QString, Declaration>& to = braces > 0 ? local : declared;
            if (!to.contains(m.captured(2))) to.insert(m.captured(2), d);
            // the initial value
            int depth = 0;
            for (; i < code.size(); i++) {
                const QChar v = code.at(i);
                if (QString("([{").contains(v)) depth++;
                else if (QString(")]}").contains(v)) depth--;
                if (depth < 0 || (depth == 0 && (v == ',' || v == ';'))) break;
            }
            if (i >= code.size() || code.at(i) != ',') break;
            i++;
        }
    }
}
