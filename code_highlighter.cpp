/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The Code Syntax Highlighting by the Platform Language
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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextDocument>
#include <algorithm>

#include "code_highlighter.h"
#include "markdown_importer.h"
#include "markdown_lines.h"
#include "settings_manager.h"
#include "text_scheme.h"

static void initSyntaxResource()
{
    // the resources live in the static core library (see FontManager)
    Q_INIT_RESOURCE(smeditor);
}

static QStringList jsonStrings(const QJsonValue& value)
{
    QStringList result;
    for (const QJsonValue& v : value.toArray()) {
        result.append(v.toString());
    }
    return result;
}

// a syntax file (docs/PLUGIN-API.md, Languages); false when it is not a language
static bool readLanguage(const QByteArray& json, const QString& id, CodeLanguage* lang)
{
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) return false;
    QJsonObject o = doc.object();
    if (!o.value("name").isString() || o.value("name").toString().trimmed().isEmpty()) return false;
    lang->id = id;
    lang->name = o.value("name").toString().trimmed();
    lang->aliases = jsonStrings(o.value("aliases"));
    lang->aliases.removeAll(QString());
    for (const QString& e : jsonStrings(o.value("extensions"))) {
        if (!e.isEmpty()) lang->extensions.append(e.toLower());
    }
    lang->lineComment = o.value("lineComment").toString();
    QStringList block = jsonStrings(o.value("blockComment"));
    if (block.size() == 2) {
        lang->blockOpen = block[0];
        lang->blockClose = block[1];
    }
    lang->quotes = o.value("quotes").toString();
    lang->preprocessor = o.value("preprocessor").toBool();
    // the indent style (EDIT-INDENT-5): an unknown one indents as the line above
    lang->indent = o.value("indent").toString();
    lang->indentLabels = jsonStrings(o.value("indentLabels"));
    lang->indentFlat = jsonStrings(o.value("indentFlat"));
    for (const QString& k : jsonStrings(o.value("keywords"))) lang->keywords.insert(k);
    for (const QString& t : jsonStrings(o.value("types"))) lang->types.insert(t);
    return true;
}

CodeStyle::CodeStyle()
{
    initSyntaxResource();
    loadLanguages();
    connect(&SettingsManager::instance(), &SettingsManager::highlightSettingsChanged,
            this, &CodeStyle::styleChanged);
}

CodeStyle::~CodeStyle()
{
    qDeleteAll(registry);
    qDeleteAll(retired);
}

void CodeStyle::loadLanguages()
{
    QDir dir(":/Syntax/syntax");
    for (const QString& file : dir.entryList(QStringList("*.json"), QDir::Files, QDir::Name)) {
        QFile f(dir.filePath(file));
        if (!f.open(QIODevice::ReadOnly)) continue;
        CodeLanguage* lang = new CodeLanguage();
        if (readLanguage(f.readAll(), QFileInfo(file).completeBaseName(), lang)) registry.append(lang);
        else delete lang;
    }
}

QString CodeStyle::clash(const CodeLanguage& lang) const
{
    // the fixed modes share the ids of the languages (EDIT-MODE-1)
    static const QStringList reserved = { "hsm", "inspection", "fa", "diff", "text", "markdown" };
    if (reserved.contains(lang.id) || findId(lang.id)) return QString("the id '%1'").arg(lang.id);
    if (find(lang.name)) return QString("the name '%1'").arg(lang.name);
    for (const QString& alias : lang.aliases) {
        if (find(alias)) return QString("the alias '%1'").arg(alias);
    }
    return QString();
}

void CodeStyle::setPluginLanguages(QList<CodeLanguageFile>& files)
{
    bool had = false;
    for (int i = registry.size() - 1; i >= 0; i--) {
        if (registry.at(i)->owner.isEmpty()) continue;
        retired.append(registry.takeAt(i));
        had = true;
    }
    for (CodeLanguageFile& file : files) {
        file.id.clear();
        file.warning.clear();
        QFile f(file.path);
        if (!f.open(QIODevice::ReadOnly)) {
            file.warning = QString("the language file '%1' is missing").arg(file.name);
            continue;
        }
        CodeLanguage* lang = new CodeLanguage();
        lang->owner = file.owner;
        if (!readLanguage(f.readAll(), QFileInfo(file.path).completeBaseName(), lang)) {
            file.warning = QString("the language file '%1' is not a language").arg(file.name);
            delete lang;
            continue;
        }
        QString taken = clash(*lang);
        if (!taken.isEmpty()) {
            file.warning = QString("the language file '%1' is skipped: %2 is taken").arg(file.name, taken);
            delete lang;
            continue;
        }
        file.id = lang->id;
        registry.append(lang);
    }
    if (had || !files.isEmpty()) emit languagesChanged();
}

const CodeLanguage* CodeStyle::find(const QString& name) const
{
    QString key = name.trimmed();
    if (key.isEmpty()) return nullptr;
    for (const CodeLanguage* lang : registry) {
        if (lang->name.compare(key, Qt::CaseInsensitive) == 0) return lang;
        for (const QString& alias : lang->aliases) {
            if (alias.compare(key, Qt::CaseInsensitive) == 0) return lang;
        }
    }
    return nullptr;
}

bool CodeStyle::isActive() const
{
    const SettingsManager& sm = SettingsManager::instance();
    if (!sm.getHighlightCode()) return false;
    return !exportPlain || sm.getHighlightInExports();
}

const CodeLanguage* CodeStyle::effective(const CodeLanguage* lang) const
{
    return isActive() ? lang : nullptr;
}

CodeMarkup CodeStyle::findMarkup(const QString& value, bool* known)
{
    QString key = value.trimmed().toLower();
    if (known) *known = true;
    if (key == "markdown" || key == "md") return codeMarkupMarkdown;
    if (known) *known = key.isEmpty() || key == "plain";
    return codeMarkupPlain;
}

CodeMarkup CodeStyle::commentMarkup(const QString& own, CodeMarkup document)
{
    return own.trimmed().isEmpty() ? document : findMarkup(own);
}

QString CodeStyle::markupValue(CodeMarkup markup)
{
    return markup == codeMarkupMarkdown ? QString("markdown") : QString();
}

QStringList CodeStyle::languages() const
{
    QStringList result;
    for (const CodeLanguage* lang : registry) result.append(lang->name);
    return result;
}

QStringList CodeStyle::ids() const
{
    QStringList result;
    for (const CodeLanguage* lang : registry) result.append(lang->id);
    return result;
}

const CodeLanguage* CodeStyle::findId(const QString& id) const
{
    for (const CodeLanguage* lang : registry) {
        if (lang->id == id) return lang;
    }
    return nullptr;
}

const CodeLanguage* CodeStyle::forExtension(const QString& extension) const
{
    QString key = extension.toLower();
    if (key.isEmpty()) return nullptr;
    for (const CodeLanguage* lang : registry) {
        if (lang->extensions.contains(key)) return lang;
    }
    return nullptr;
}

void CodeStyle::overrideExportPlain(bool on)
{
    if (exportPlain == on) return;
    exportPlain = on;
    emit styleChanged();
}

QTextCharFormat CodeStyle::format(CodeTokenKind kind) const
{
    // colour only: a weight or a slant would change the text size and the layout
    QTextCharFormat fmt;
    // an operator keeps the text colour, which an item or a widget may have its own
    if (kind == codeTokenOperator) return fmt;
    fmt.setForeground(builtinTextScheme(TEXT_SCHEME_DEFAULT).tokenColor(kind));
    return fmt;
}

// the [start, end) parts of the text that hold code
static QVector<QPair<int, int>> codeSegments(const QString& text, CodeRole role)
{
    QVector<QPair<int, int>> result;
    int n = text.length();
    switch (role) {
    case codeRoleFormalComment:
        result.append(qMakePair(0, n));
        break;
    case codeRoleBehaviour: {
        static const QRegularExpression prefix(R"(^\s*(entry|exit|do)\s*/)");
        QRegularExpressionMatch m = prefix.match(text);
        result.append(qMakePair(m.hasMatch() ? m.capturedEnd(0) : 0, n));
        break;
    }
    case codeRoleTransition: {
        // the event runs up to [ or / as in TransitionAction::parseLabel
        int i = 0;
        while (i < n && text[i] != '[' && text[i] != '/' && text[i] != ']') i++;
        if (i < n && text[i] == '[') {
            int close = text.indexOf(']', i + 1);
            int end = close < 0 ? n : close;
            result.append(qMakePair(i + 1, end));
            i = close < 0 ? n : close + 1;
        }
        int slash = text.indexOf('/', i);
        if (slash >= 0) result.append(qMakePair(slash + 1, n));
        break;
    }
    default:
        break;
    }
    return result;
}

int codeBehaviourStart(const QString& text, CodeRole role)
{
    if (role != codeRoleBehaviour && role != codeRoleTransition && role != codeRoleFormalComment) return -1;
    QVector<QPair<int, int>> segments = codeSegments(text, role);
    if (segments.isEmpty()) return -1;
    int start = segments.last().first;
    // a transition's code follows its slash, a guard before it is no behaviour
    if (role == codeRoleTransition && (start == 0 || text[start - 1] != '/')) return -1;
    return start;
}

static bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == '_';
}

// the signs, the brackets and the separators
static bool isOperatorChar(QChar c)
{
    static const QString operators = QStringLiteral("!%&()*+,-./:;<=>?@[\\]^{|}~");
    return operators.contains(c);
}

// only blanks before i on its line, from the start of the code at most
static bool startsLine(const QString& text, int i, int from)
{
    while (i > from && text[i - 1] != '\n') {
        if (!text[i - 1].isSpace()) return false;
        i--;
    }
    return true;
}

// the end of the preprocessor line at from: its line feed, a \ before it continuing the line
static int directiveEnd(const QString& text, int from, int end)
{
    int lf = text.indexOf('\n', from);
    while (lf >= 0 && lf < end && lf > from && text[lf - 1] == '\\') lf = text.indexOf('\n', lf + 1);
    return (lf < 0 || lf > end) ? end : lf;
}

QVector<CodeSpan> CodeStyle::spans(const QString& text, CodeRole role, const CodeLanguage& lang)
{
    QVector<CodeSpan> result;
    // the signs side by side and the pieces of a preprocessor line make one span each
    auto add = [&result](int start, int length, CodeTokenKind kind) {
        if (!result.isEmpty() && (kind == codeTokenOperator || kind == codeTokenPreprocessor)) {
            CodeSpan& last = result.last();
            if (last.kind == kind && last.start + last.length == start) {
                last.length += length;
                return;
            }
        }
        result.append(CodeSpan{start, length, kind});
    };
    for (const QPair<int, int>& seg : codeSegments(text, role)) {
        int i = seg.first;
        int end = seg.second;
        // the end of the preprocessor line the scan is in
        int directive = -1;
        while (i < end) {
            QChar c = text[i];
            int j = i + 1;
            CodeTokenKind kind = codeTokenKindsCount;
            if (!lang.lineComment.isEmpty() && text.midRef(i).startsWith(lang.lineComment)) {
                j = text.indexOf('\n', i);
                if (j < 0 || j > end) j = end;
                kind = codeTokenComment;
            } else if (!lang.blockOpen.isEmpty() && text.midRef(i).startsWith(lang.blockOpen)) {
                j = text.indexOf(lang.blockClose, i + lang.blockOpen.length());
                j = (j < 0 || j >= end) ? end : j + lang.blockClose.length();
                kind = codeTokenComment;
            } else if (lang.quotes.contains(c)) {
                while (j < end && text[j] != c && text[j] != '\n') {
                    if (text[j] == '\\') j++;
                    j++;
                }
                if (j < end && text[j] == c) j++;
                j = qMin(j, end);
                kind = codeTokenString;
            } else if (c.isDigit() && (i == 0 || !isWordChar(text[i - 1]))) {
                while (j < end && (isWordChar(text[j]) || text[j] == '.')) j++;
                kind = codeTokenNumber;
            } else if (lang.preprocessor && c == '#' && i >= directive && startsLine(text, i, seg.first)) {
                directive = directiveEnd(text, i, end);
                kind = codeTokenPreprocessor;
            } else if (c.isLetter() || c == '_') {
                while (j < end && isWordChar(text[j])) j++;
                QString word = text.mid(i, j - i);
                if (lang.keywords.contains(word)) {
                    kind = codeTokenKeyword;
                } else if (lang.types.contains(word)) {
                    kind = codeTokenType;
                }
            } else if (isOperatorChar(c)) {
                kind = codeTokenOperator;
            }
            // a preprocessor line keeps its strings, numbers and comments, the rest is its own
            if (i < directive && kind != codeTokenString && kind != codeTokenNumber &&
                kind != codeTokenComment) {
                kind = codeTokenPreprocessor;
            }
            if (kind != codeTokenKindsCount) add(i, j - i, kind);
            i = j;
        }
    }
    return result;
}

// a fenced block: code by its language, or one code span
static void addFenceBody(QVector<CodeSpan>& result, const QString& text, int from, int to,
                         const CodeLanguage* lang)
{
    if (from >= to) return;
    if (!lang) {
        result.append(CodeSpan{from, to - from, codeTokenCode});
        return;
    }
    for (const CodeSpan& span : CodeStyle::spans(text.mid(from, to - from), codeRoleFormalComment, *lang)) {
        result.append(CodeSpan{span.start + from, span.length, span.kind});
    }
}

// the parts of [from, to) the formulas and the HTML comments hold: the dollars as markers,
// the TeX as math, a comment as comment; the holes they make in the range, absolute, in order
static QVector<QPair<int, int>> addSourceSpans(QVector<CodeSpan>& result,
                                               const MarkdownSourceRanges& src, int from, int to)
{
    QVector<QPair<int, int>> holes;
    for (const QPair<int, int>& c : src.comments) {
        int b = qMax(from, c.first), e = qMin(to, c.second);
        if (b >= e) continue;
        holes.append(qMakePair(b, e));
        result.append(CodeSpan{b, e - b, codeTokenComment});
    }
    for (const MarkdownMathRange& m : src.math) {
        int b = qMax(from, m.begin), e = qMin(to, m.end);
        if (b >= e) continue;
        holes.append(qMakePair(b, e));
        auto piece = [&](int x, int y, CodeTokenKind kind) {
            x = qMax(x, b);
            y = qMin(y, e);
            if (x < y) result.append(CodeSpan{x, y - x, kind});
        };
        piece(m.begin, m.texBegin, codeTokenMarker);
        piece(m.texBegin, m.texEnd, codeTokenMath);
        piece(m.texEnd, m.end, codeTokenMarker);
    }
    std::sort(holes.begin(), holes.end());
    return holes;
}

// [from, to) in one kind around the holes
static void addAround(QVector<CodeSpan>& result, const QVector<QPair<int, int>>& holes, int from, int to,
                      CodeTokenKind kind)
{
    int at = from;
    for (const QPair<int, int>& h : holes) {
        if (h.first > at) result.append(CodeSpan{at, h.first - at, kind});
        at = qMax(at, h.second);
    }
    if (to > at) result.append(CodeSpan{at, to - at, kind});
}

// a line of a paragraph after its markers: where it starts, its text, a quote's or not
struct InlinePiece {
    int start;
    QString text;
    bool quote;
};

// the target of a link match: the destination of [text](dest) without its <>, the address of
// <url>, a bare URL itself; [from, to) in the matched text, empty when none
static QPair<int, int> linkTarget(const QRegularExpressionMatch& m)
{
    int from = m.capturedStart(1), to = m.capturedEnd(1);
    if (from >= 0) {
        const QString dest = m.captured(1);
        if (dest.length() > 2 && dest.startsWith('<') && dest.endsWith('>')) {
            from++;
            to--;
        }
        return qMakePair(from, to);
    }
    if (m.capturedStart(3) >= 0) return qMakePair(m.capturedStart(3), m.capturedEnd(3));
    return qMakePair(m.capturedStart(0), m.capturedEnd(0));
}

// the inline elements, the formulas and the comments of the lines of a paragraph: the rules
// match over the lines joined by a line feed, an element is cut back to its lines; an earlier
// element wins an overlap, a formula or a comment wins them all; the rest of a quote's line
// in the quote colour; the link targets apart when asked
static void addParagraphSpans(QVector<CodeSpan>& result, const QVector<InlinePiece>& pieces,
                              const MarkdownSourceRanges& src, QVector<CodeSpan>* targets)
{
    static const QRegularExpression code(R"((`+)(.+?)\1)", QRegularExpression::DotMatchesEverythingOption);
    // the groups: 1 the destination, 2 the title, 3 the address of <url>
    static const QRegularExpression link(R"(!?\[[^\]]*\]\(([^)\s]*)(\s+"[^"]*")?\)|<((?:https?|ftp|mailto):[^>\s]+)>|\bhttps?://[^\s<>()]+)");
    static const QRegularExpression strong(R"((\*\*|__|~~)(?=\S)(.+?)(?<=\S)\1)",
                                           QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression em(R"((?<![*\w])\*(?=[^\s*])(.+?)(?<=[^\s*])\*(?!\*)|(?<![_\w])_(?=[^\s_])(.+?)(?<=[^\s_])_(?![_\w]))",
                                       QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression* rules[] = { &code, &link, &strong, &em };
    const CodeTokenKind kinds[] = { codeTokenCode, codeTokenLink, codeTokenEmphasis, codeTokenEmphasis };
    // the joined text, where each line starts in it, the parts taken in it
    QString joined;
    QVector<int> at;
    QVector<QPair<int, int>> taken;
    QVector<CodeSpan> found;
    // [from, to) of the joined text cut to the lines, absolute
    auto cut = [&](QVector<CodeSpan>& into, int from, int to, CodeTokenKind kind) {
        for (int i = 0; i < pieces.size(); i++) {
            int b = qMax(from, at[i]), e = qMin(to, at[i] + pieces.at(i).text.length());
            if (b < e) into.append(CodeSpan{pieces.at(i).start + b - at[i], e - b, kind});
        }
    };
    for (int i = 0; i < pieces.size(); i++) {
        const InlinePiece& p = pieces.at(i);
        if (i > 0) joined += QChar('\n');
        at.append(joined.length());
        joined += p.text;
        for (const QPair<int, int>& h : addSourceSpans(found, src, p.start, p.start + p.text.length())) {
            taken.append(qMakePair(h.first - p.start + at[i], h.second - p.start + at[i]));
        }
    }
    for (size_t r = 0; r < sizeof(rules) / sizeof(rules[0]); r++) {
        QRegularExpressionMatchIterator it = rules[r]->globalMatch(joined);
        while (it.hasNext()) {
            QRegularExpressionMatch m = it.next();
            int from = m.capturedStart(0), to = m.capturedEnd(0);
            bool overlaps = false;
            for (const QPair<int, int>& t : taken) {
                if (from < t.second && t.first < to) { overlaps = true; break; }
            }
            if (overlaps) continue;
            taken.append(qMakePair(from, to));
            cut(found, from, to, kinds[r]);
            if (targets && rules[r] == &link) {
                QPair<int, int> target = linkTarget(m);
                cut(*targets, target.first, target.second, codeTokenLink);
            }
        }
    }
    std::sort(found.begin(), found.end(),
              [](const CodeSpan& a, const CodeSpan& b) { return a.start < b.start; });
    int k = 0;
    for (const InlinePiece& p : pieces) {
        int end = p.start + p.text.length();
        int pos = p.start;
        for (; k < found.size() && found[k].start < end; k++) {
            if (p.quote && found[k].start > pos) result.append(CodeSpan{pos, found[k].start - pos, codeTokenQuote});
            result.append(found[k]);
            pos = found[k].start + found[k].length;
        }
        if (p.quote && end > pos) result.append(CodeSpan{pos, end - pos, codeTokenQuote});
    }
}

QVector<CodeSpan> CodeStyle::markdownSpans(const QString& text, const CodeLanguage* fallback,
                                           QVector<CodeSpan>* targets, QVector<CodeSpan>* formulas) const
{
    if (targets) targets->clear();
    if (formulas) formulas->clear();
    static const QRegularExpression heading(R"(^ {0,3}#{1,6}(\s|$))");
    static const QRegularExpression rule(R"(^ {0,3}([-*_])( *\1){2,} *$)");
    static const QRegularExpression quote(R"(^ {0,3}(> ?)+)");
    static const QRegularExpression list(R"(^\s*([-*+]|\d{1,9}[.)])(\s|$))");
    // a link definition to nothing, the Markdown comment: [text]: #, [//]: # (text), [//]: <>
    static const QRegularExpression remark(R"(^ {0,3}\[[^\]]+\]:\s*(#|<>)(\s.*)?$)");

    QVector<CodeSpan> result;
    int n = text.length();
    int pos = 0;
    // the open fence: its marker, its language and where its body starts
    QString fenceMarker;
    // a quote goes on over its lazy lines until a blank line or another block
    bool inQuote = false;
    // the formulas and the HTML comments as the reader finds them (EDIT-TEXT-11)
    const MarkdownSourceRanges src = markdownSourceRanges(text);
    if (formulas) {
        for (const MarkdownMathRange& m : src.math) formulas->append(CodeSpan{m.begin, m.end - m.begin, codeTokenMath});
    }
    auto holds = [&](int from, int to) {
        if (from >= to) return false;
        for (const MarkdownMathRange& m : src.math) if (m.begin <= from && m.end >= to) return true;
        for (const QPair<int, int>& c : src.comments) if (c.first <= from && c.second >= to) return true;
        return false;
    };
    // the lines of the paragraph being read: one text where md4c reads a line feed inside
    // the inline text of a block, so an element broken by it is found whole
    QVector<InlinePiece> pieces;
    auto flush = [&]() {
        if (!pieces.isEmpty()) addParagraphSpans(result, pieces, src, targets);
        pieces.clear();
    };
    int run = 0;
    auto joins = [&](int lf) {
        while (run < src.inlines.size() && src.inlines.at(run).second <= lf) run++;
        return run < src.inlines.size() && src.inlines.at(run).first < lf;
    };
    const CodeLanguage* fenceLang = nullptr;
    int bodyStart = -1;
    while (pos <= n) {
        int eol = text.indexOf('\n', pos);
        if (eol < 0) eol = n;
        QString line = text.mid(pos, eol - pos);
        QString marker;
        QString tag;
        bool fence = markdownFence(line, &marker, &tag);
        if (bodyStart >= 0) {
            if (fence && markdownFenceCloses(fenceMarker, marker, tag)) {
                addFenceBody(result, text, bodyStart, pos, fenceLang);
                result.append(CodeSpan{pos, line.length(), codeTokenMarker});
                bodyStart = -1;
            }
        } else if (fence) {
            flush();
            inQuote = false;
            fenceMarker = marker;
            const CodeLanguage* tagged = find(tag);
            fenceLang = tagged ? tagged : fallback;
            result.append(CodeSpan{pos, line.length(), codeTokenMarker});
            bodyStart = qMin(eol + 1, n);
        } else if (holds(pos, eol)) {
            // a line of a display formula or of a comment
            flush();
            addSourceSpans(result, src, pos, eol);
        } else if (remark.match(line).hasMatch()) {
            flush();
            inQuote = false;
            result.append(CodeSpan{pos, line.length(), codeTokenComment});
        } else if (heading.match(line).hasMatch()) {
            flush();
            inQuote = false;
            addAround(result, addSourceSpans(result, src, pos, eol), pos, eol, codeTokenHeading);
        } else if (rule.match(line).hasMatch()) {
            flush();
            inQuote = false;
            result.append(CodeSpan{pos, line.length(), codeTokenMarker});
        } else if (line.trimmed().isEmpty()) {
            flush();
            inQuote = false;
        } else {
            int start = 0;
            QRegularExpressionMatch q = quote.match(line);
            if (q.hasMatch()) {
                result.append(CodeSpan{pos, q.capturedLength(0), codeTokenMarker});
                start = q.capturedEnd(0);
                inQuote = true;
            } else if (inQuote && list.match(line).hasMatch()) {
                // a list item starts a block of its own
                inQuote = false;
            }
            QRegularExpressionMatch l = list.match(line.mid(start));
            if (l.hasMatch()) {
                result.append(CodeSpan{pos + start + l.capturedStart(1), l.capturedLength(1), codeTokenMarker});
                start += l.capturedEnd(1);
            }
            if (!joins(pos - 1)) flush();
            pieces.append(InlinePiece{pos + start, line.mid(start), inQuote});
        }
        if (eol >= n) break;
        pos = eol + 1;
    }
    flush();
    // an unclosed fence runs to the end
    if (bodyStart >= 0) addFenceBody(result, text, bodyStart, n, fenceLang);
    return result;
}

CodeHighlighter::CodeHighlighter(QTextDocument* document, CodeRole role,
                                 const CodeLanguage* language, CodeMarkup markup):
    QSyntaxHighlighter(document), role(role), language(language), markup(markup)
{
    connect(&CodeStyle::instance(), &CodeStyle::styleChanged, this, &CodeHighlighter::restyle);
    // after the base class has highlighted the edited lines
    connect(document, &QTextDocument::contentsChange, this, &CodeHighlighter::reformatEarlier);
    // the first pass is otherwise deferred to the event loop and the edits
    // before it are not highlighted: an export right after a load or an undo
    // would draw plain text
    QMetaObject::invokeMethod(this, "_q_delayedRehighlight", Qt::DirectConnection);
}

void CodeHighlighter::setRole(CodeRole newRole)
{
    if (role == newRole) return;
    role = newRole;
    restyle();
}

void CodeHighlighter::setLanguage(const CodeLanguage* newLanguage)
{
    if (language == newLanguage) return;
    language = newLanguage;
    restyle();
}

void CodeHighlighter::setMarkup(CodeMarkup newMarkup)
{
    if (markup == newMarkup) return;
    markup = newMarkup;
    restyle();
}

void CodeHighlighter::setScheme(const TextScheme& scheme)
{
    QVector<QColor> colors;
    for (int kind = 0; kind < codeTokenKindsCount; kind++) colors << scheme.tokenColor(CodeTokenKind(kind));
    if (colors == tokenColors) return;
    tokenColors = colors;
    // the spans stay, only their colours change
    rehighlight();
}

QTextCharFormat CodeHighlighter::format(CodeTokenKind kind) const
{
    if (tokenColors.isEmpty()) return CodeStyle::instance().format(kind);
    QTextCharFormat fmt;
    fmt.setForeground(tokenColors.at(kind));
    return fmt;
}

void CodeHighlighter::setOpenLinks(bool on)
{
    if (openLinks == on) return;
    openLinks = on;
    // the targets are found with the spans, only their format changes
    rehighlight();
}

void CodeHighlighter::setQuantities(const QList<QuantitySymbol>& list)
{
    if (quantities == list) return;
    quantities = list;
    quantitySymbols = texSymbols(QuantitySymbols::tex(list));
    restyle();
}

void CodeHighlighter::restyle()
{
    cacheValid = false;
    rehighlight();
}

// the first position before end coloured otherwise by the two span lists, -1 when none
static int firstDifference(const QVector<CodeSpan>& a, const QVector<CodeSpan>& b, int end)
{
    auto kinds = [end](const QVector<CodeSpan>& spans) {
        QVector<int> k(end, -1);
        for (const CodeSpan& s : spans) {
            for (int i = qMax(0, s.start); i < qMin(end, s.start + s.length); i++) k[i] = s.kind;
        }
        return k;
    };
    QVector<int> ka = kinds(a), kb = kinds(b);
    for (int i = 0; i < end; i++) {
        if (ka.at(i) != kb.at(i)) return i;
    }
    return -1;
}

// the first position before end whose frame comes, goes or is of another symbol, -1 when none
static int firstDifference(const QVector<TexSymbolPlace>& a, const QVector<TexSymbolPlace>& b, int end)
{
    int i = 0;
    while (i < a.size() && i < b.size() && a.at(i).symbol == b.at(i).symbol && a.at(i).begin == b.at(i).begin &&
           a.at(i).end == b.at(i).end) {
        i++;
    }
    int at = end;
    if (i < a.size()) at = qMin(at, a.at(i).begin);
    if (i < b.size()) at = qMin(at, b.at(i).begin);
    return at < end ? at : -1;
}

void CodeHighlighter::reformatEarlier()
{
    if (staleFrom < 0) return;
    int from = staleFrom, end = staleEnd;
    staleFrom = staleEnd = -1;
    // as the base class reformats the edited lines, without an edit block of its own
    QMetaObject::invokeMethod(this, "_q_reformatBlocks", Qt::DirectConnection,
                              Q_ARG(int, from), Q_ARG(int, 0), Q_ARG(int, end - from));
}

void CodeHighlighter::highlightBlock(const QString& text)
{
    // a span may cross the lines (a block comment, a guard, a fence, a formula), so
    // the whole text is scanned, once per change of the text or the settings
    const CodeStyle& style = CodeStyle::instance();
    QString whole = document()->toPlainText();
    int blockStart = currentBlock().position();
    if (!cacheValid || whole != cachedText) {
        // an edit: the text before the edited line keeps its offsets
        bool edited = cacheValid;
        QVector<CodeSpan> before;
        before.swap(cachedSpans);
        QVector<TexSymbolPlace> framedBefore;
        framedBefore.swap(cachedQuantities);
        cachedTargets.clear();
        cachedFormulas.clear();
        if (role == codeRoleMarkup) {
            if (markup == codeMarkupMarkdown && style.isActive()) {
                cachedSpans = style.markdownSpans(whole, language, &cachedTargets, &cachedFormulas);
                for (int i = 0; !quantities.isEmpty() && i < cachedFormulas.size(); i++) {
                    const CodeSpan& formula = cachedFormulas.at(i);
                    for (TexSymbolPlace p : texSymbolPlaces(whole.mid(formula.start, formula.length), quantitySymbols)) {
                        p.begin += formula.start;
                        p.end += formula.start;
                        cachedQuantities << p;
                    }
                }
            }
        } else if (const CodeLanguage* lang = style.effective(language)) {
            cachedSpans = CodeStyle::spans(whole, role, *lang);
        }
        cachedText = whole;
        cacheValid = true;
        if (edited) {
            for (int changed : { firstDifference(before, cachedSpans, blockStart),
                                 firstDifference(framedBefore, cachedQuantities, blockStart) }) {
                if (changed < 0) continue;
                staleFrom = staleFrom < 0 ? changed : qMin(staleFrom, changed);
                staleEnd = qMax(staleEnd, blockStart);
            }
        }
    }
    const QVector<CodeSpan>& all = cachedSpans;
    if (all.isEmpty()) {
        setCurrentBlockState(0);
        return;
    }
    int blockEnd = blockStart + text.length();
    uint tail = 0;
    for (const CodeSpan& span : all) {
        int from = qMax(span.start, blockStart);
        int to = qMin(span.start + span.length, blockEnd);
        if (from < to) {
            QTextCharFormat fmt = format(span.kind);
            // a kind without a colour keeps the text one
            if (fmt.hasProperty(QTextFormat::ForegroundBrush)) setFormat(from - blockStart, to - from, fmt);
        }
        // the spans past this line, relative to its end: the next line is
        // re-highlighted only when they change
        if (span.start + span.length > blockEnd) {
            tail = tail * 31 + uint(span.start - blockEnd) * 7 + uint(span.length) * 3 + uint(span.kind);
        }
    }
    // the targets underlined, each its own anchor for the editor (EDIT-MODE-28); an underline
    // keeps the layout
    for (int i = 0; openLinks && i < cachedTargets.size(); i++) {
        const CodeSpan& target = cachedTargets.at(i);
        int from = qMax(target.start, blockStart);
        int to = qMin(target.start + target.length, blockEnd);
        if (from >= to) continue;
        QTextCharFormat fmt = format(codeTokenLink);
        fmt.setFontUnderline(true);
        fmt.setAnchor(true);
        fmt.setAnchorHref(cachedText.mid(target.start, target.length));
        setFormat(from - blockStart, to - from, fmt);
    }
    // a formula keeps the colours of its dollars and its TeX, the flag tells the editor (EDIT-MD-25)
    for (int i = 0; openLinks && i < cachedFormulas.size(); i++) {
        const CodeSpan& formula = cachedFormulas.at(i);
        int from = qMax(formula.start, blockStart);
        int to = qMin(formula.start + formula.length, blockEnd);
        for (int at = from - blockStart; at < to - blockStart; at++) {
            QTextCharFormat fmt = QSyntaxHighlighter::format(at);
            fmt.setFontUnderline(true);
            fmt.setProperty(CodeFormulaProperty, true);
            setFormat(at, 1, fmt);
        }
    }
    for (const TexSymbolPlace& p : cachedQuantities) {
        int from = qMax(p.begin, blockStart);
        int to = qMin(p.end, blockEnd);
        for (int at = from - blockStart; at < to - blockStart; at++) {
            QTextCharFormat fmt = QSyntaxHighlighter::format(at);
            fmt.setProperty(CodeQuantityProperty, p.symbol);
            fmt.setProperty(CodeQuantityStartProperty, p.begin - blockStart);
            fmt.setToolTip(quantities.at(p.symbol).text);
            setFormat(at, 1, fmt);
        }
        if (from < to && p.end > blockEnd) tail = tail * 31 + uint(p.begin - blockEnd) * 7 + uint(p.symbol);
    }
    setCurrentBlockState(int(tail & 0x7fffffff));
}
