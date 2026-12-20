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

#include <algorithm>

#include <QRegularExpression>
#include <QStringList>
#include <QVector>

#include "program_code.h"
#include "code_highlighter.h"

namespace {

// the comments of the format: CGML_META, CGML_COMPONENT
const char* const FORMAT_COMMENT = "CGML_";
// the files compiled with the program (hsmd conventions)
const char* const SECTION_SCRIPTS = "init scripts";
const char* const SPACE = "\\s+";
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
// the words of C before a declaration that are no types
const char* const QUALIFIERS[] = { "const", "volatile", "static", "extern", "register", "inline", "typedef", "auto",
                                   "restrict" };
const char* const TAGS[] = { "struct", "union", "enum" };
const char* const WORD_ENUM = "enum";
const char* const WORD_FOR = "for";
const char* const WORD_GOTO = "goto";
// what follows the name of a declaration
const char* const DECLARATOR_ENDS[] = { "=", ";", ",", "[", ")", "(" };
// a directive that defines a macro
const char* const DEFINE = "\\A\\s*#\\s*define\\s+([A-Za-z_]\\w*)";

// a name, a number or a sign of the code, -> one
struct Token {
    QString text;
    bool    name = false;
};

QVector<Token> tokens(const QString& code)
{
    QVector<Token> result;
    for (int i = 0; i < code.size();) {
        const QChar c = code.at(i);
        if (c.isSpace()) {
            i++;
            continue;
        }
        int j = i + 1;
        Token t;
        auto word = [&code](int k) { return k < code.size() && (code.at(k).isLetterOrNumber() || code.at(k) == '_'); };
        if (c.isLetter() || c == '_') {
            while (word(j)) j++;
            t.name = true;
        } else if (c.isDigit() || (c == '.' && j < code.size() && code.at(j).isDigit())) {
            while (word(j) || (j < code.size() && code.at(j) == '.')) j++;
        } else if (c == '-' && j < code.size() && code.at(j) == '>') {
            j++;
        }
        t.text = code.mid(i, j - i);
        result << t;
        i = j;
    }
    return result;
}

template <size_t N>
QStringList words(const char* const (&list)[N])
{
    QStringList result;
    for (const char* word : list) result << word;
    return result;
}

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

// a comment of the hsmd conventions: case, _ and the trailing colon do not matter
bool isSection(const QString& name, const char* section)
{
    QString key = name.trimmed();
    if (key.endsWith(':')) key.chop(1);
    return key.toLower().replace('_', ' ').simplified() == section;
}

// the end of the preprocessor line at from: its line feed, a \ before it continuing the line
int directiveEnd(const QString& text, int from)
{
    int lf = text.indexOf('\n', from);
    while (lf > from && text.at(lf - 1) == '\\') lf = text.indexOf('\n', lf + 1);
    return lf < 0 ? int(text.size()) : lf;
}

} // namespace

ProgramCode::ProgramCode(const Cyberiada::StateMachine* machine, const CodeLanguage* language):
    language(language), aliasNames(ExecutionContext::aliases(machine))
{
    for (const ProgramComponent& c : ExecutionContext::components(machine)) {
        components << c.id;
        if (hasConstants || !ExecutionContext::isConstants(c.type)) continue;
        hasConstants = true;
        constantLines = c;
    }
    collect(machine);
    for (const QString& name : plainNames) {
        if (known.contains(name) || declared.contains(name) || local.contains(name)) continue;
        if (hasConstants && std::any_of(constantLines.values.begin(), constantLines.values.end(),
                                        [&name](const QPair<QString, QString>& v) { return v.first == name; })) continue;
        undeclaredNames << name;
    }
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
            if (isSection(str(e->get_name()), SECTION_SCRIPTS)) {
                // the files of the hsmd conventions, no code
                static const QRegularExpression space(SPACE);
                scriptFiles << str(static_cast<const Cyberiada::Comment*>(e)->get_body()).split(space);
                scriptFiles.removeAll(QString());
            } else if (!str(e->get_name()).startsWith(FORMAT_COMMENT)) {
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

QSet<QString> ProgramCode::declaredIn(const QString& text, const CodeLanguage* language)
{
    ProgramCode code(language);
    code.scan(text, QString(), true);
    return code.known;
}

void ProgramCode::add(const QString& text, const Cyberiada::Element* element)
{
    if (!text.isEmpty()) scan(text, str(element->get_id()), element->get_type() == Cyberiada::elementFormalComment);
}

void ProgramCode::scan(const QString& text, const QString& id, bool global)
{
    QString code = text, statements = text;
    if (language) {
        for (const CodeSpan& span : CodeStyle::spans(text, codeRoleFormalComment, *language)) {
            const bool silent = span.kind == codeTokenComment || span.kind == codeTokenString;
            if (span.kind == codeTokenString) tableHeader(text.mid(span.start, span.length), id);
            if (silent) blank(&code, span.start, span.length);
            if (silent) blank(&statements, span.start, span.length);
            if (span.kind != codeTokenPreprocessor) continue;
            // with its numbers and strings, its own spans
            macros(text.mid(span.start, span.length));
            blank(&statements, span.start, directiveEnd(text, span.start) - span.start);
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
    if (language && language->id == LANGUAGE_C) {
        const int before = globalNames.size();
        declarations(statements, id);
        // an action is the body of a function in the generated code
        if (!global) globalNames.erase(globalNames.begin() + before, globalNames.end());
        knownNames(statements);
    }
}

void ProgramCode::tableHeader(const QString& string, const QString& element)
{
    static const QRegularExpression header(TABLE_HEADER);
    const QRegularExpressionMatch m = header.match(string);
    if (!m.hasMatch()) return;
    for (const QString& name : m.captured(1).split(COLUMN_SEPARATOR)) {
        if (columns.contains(name.trimmed())) continue;
        columns.insert(name.trimmed(), element);
        columnOrder << name.trimmed();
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
            if (!to.contains(m.captured(2))) {
                to.insert(m.captured(2), d);
                if (braces == 0) globalNames << m.captured(2);
            }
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

void ProgramCode::macros(const QString& directive)
{
    static const QRegularExpression define(DEFINE);
    const QRegularExpressionMatch m = define.match(directive);
    if (m.hasMatch()) known.insert(m.captured(1));
}

// what the code declares by the words of C, of any type, and the names it uses as values: a
// declaration starts a statement, a parameter of a function defined or the first part of a for
void ProgramCode::knownNames(const QString& code)
{
    static const QStringList qualifiers = words(QUALIFIERS), tags = words(TAGS), ends = words(DECLARATOR_ENDS);
    const QVector<Token> t = tokens(code);
    auto text = [&t](int i) { return i >= 0 && i < t.size() ? t.at(i).text : QString(); };
    auto isName = [&t](int i) { return i >= 0 && i < t.size() && t.at(i).name; };
    auto typeWord = [this](const QString& w) { return language->types.contains(w); };
    auto word = [this](const QString& w) { return language->keywords.contains(w) || language->types.contains(w); };
    // the index after the bracket that closes the one at i
    auto closing = [&t](int i) {
        int depth = 0;
        for (; i < t.size(); i++) {
            const QString& c = t.at(i).text;
            if (c == "(" || c == "[" || c == "{") depth++;
            else if ((c == ")" || c == "]" || c == "}") && --depth == 0) return i + 1;
        }
        return int(t.size());
    };
    // of each token: in parentheses, and in those of the parameters of a function defined or of a for
    QVector<bool> enclosed(t.size()), declaring(t.size());
    QVector<bool> open;
    for (int i = 0; i < t.size(); i++) {
        if (text(i) == "(") open << (text(closing(i)) == "{" || text(i - 1) == WORD_FOR);
        enclosed[i] = !open.isEmpty();
        declaring[i] = !open.isEmpty() && open.last();
        if (text(i) == ")" && !open.isEmpty()) open.removeLast();
    }
    for (int i = 0; i < t.size(); i++) {
        const QString now = text(i), before = text(i - 1);
        // an object of members is a part: PROG-2, PROG-4
        const QString after = text(i + 1);
        if (t.at(i).name && !word(now) && before != "." && before != "->" && after != "(" && after != "." &&
            after != "->" && !plainNames.contains(now)) {
            plainNames << now;
        }
        if (now == WORD_GOTO && isName(i + 1)) known.insert(text(i + 1));
        const bool statement = i == 0 || before == ";" || before == "{" || before == "}";
        if (!statement && before != "(" && before != ",") continue;
        if (enclosed[i] && !declaring[i]) continue;
        // a label
        if (statement && t.at(i).name && !word(now) && text(i + 1) == ":") {
            known.insert(now);
            continue;
        }
        int j = i;
        bool typed = false;
        while (isName(j)) {
            const QString w = text(j);
            if (typeWord(w)) {
                typed = true;
            } else if (tags.contains(w)) {
                typed = true;
                if (isName(j + 1)) known.insert(text(++j));
                if (text(j + 1) == "{") {
                    const int end = closing(j + 1);
                    for (int k = j + 2; w == WORD_ENUM && k < end - 1; k++) {
                        if (isName(k) && (text(k - 1) == "{" || text(k - 1) == ",")) known.insert(text(k));
                    }
                    j = end;
                    continue;
                }
            } else if (!qualifiers.contains(w)) {
                break;
            }
            j++;
        }
        // a type of the program: my_t x, my_t *p
        if (!typed && isName(j) && !word(text(j))) {
            int k = j + 1;
            while (text(k) == "*") k++;
            if (isName(k) && !word(text(k)) && ends.contains(text(k + 1))) {
                known.insert(text(j++));
                typed = true;
            }
        }
        while (typed) {
            while (text(j) == "*" || qualifiers.contains(text(j))) j++;
            // a pointer to a function: (*name)(...)
            if (text(j) == "(" && text(j + 1) == "*" && isName(j + 2)) {
                known.insert(text(j + 2));
                break;
            }
            if (!isName(j) || word(text(j))) break;
            known.insert(text(j++));
            if (text(j) == "(") break;
            // the size and the initial value
            for (int depth = 0; j < t.size(); j++) {
                const QString& c = t.at(j).text;
                if (c == "(" || c == "[" || c == "{") depth++;
                else if (c == ")" || c == "]" || c == "}") {
                    if (depth == 0) break;
                    depth--;
                } else if (depth == 0 && (c == "," || c == ";")) {
                    break;
                }
            }
            if (text(j) != "," || enclosed[i]) break;
            j++;
        }
    }
}
