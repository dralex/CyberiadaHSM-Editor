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

#ifndef CODE_HIGHLIGHTER_H
#define CODE_HIGHLIGHTER_H

#include <QObject>
#include <QSet>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

#include "quantity_symbols.h"
#include "tex_symbol.h"

// where the code starts in a text (EDIT-TEXT-7)
enum CodeRole {
    codeRoleNone = 0,
    codeRoleBehaviour,       // "entry/ code"
    codeRoleTransition,      // "EVENT [code] / code"
    codeRoleFormalComment,   // the whole text
    codeRoleMarkup           // an informal comment body by its markup (EDIT-TEXT-11)
};

// where the behaviour code of a text of the role starts: past an `entry/` or `EVENT [guard] /`
// header, 0 for a formal comment; -1 without code (EDIT-INDENT-8)
int codeBehaviourStart(const QString& text, CodeRole role);

// the markup language of an informal comment (PNST 1044 9.3)
enum CodeMarkup {
    codeMarkupPlain = 0,
    codeMarkupMarkdown
};

enum CodeTokenKind {
    codeTokenKeyword = 0,
    codeTokenType,
    codeTokenString,
    codeTokenNumber,
    codeTokenComment,
    // a sign, a bracket, a separator
    codeTokenOperator,
    // a preprocessor line but its strings, numbers and comments
    codeTokenPreprocessor,
    // the Markdown elements
    codeTokenHeading,
    codeTokenEmphasis,
    codeTokenCode,
    codeTokenLink,
    codeTokenMarker,
    // the text of a quote, beside its marker and inline elements
    codeTokenQuote,
    // the TeX of a formula between its dollars
    codeTokenMath,
    codeTokenKindsCount
};

struct TextScheme;

struct CodeSpan {
    int start;
    int length;
    CodeTokenKind kind;
};

// a character of a Markdown formula the source editor edits on Ctrl+click (EDIT-MD-25)
const int CodeFormulaProperty = QTextFormat::UserProperty + 50;
// a character of a framed symbol (EDIT-DATA-2): the number of its quantity, and where the symbol starts
// in its line, which tells two symbols side by side apart; the hover is the tooltip of the format
const int CodeQuantityProperty = QTextFormat::UserProperty + 51;
const int CodeQuantityStartProperty = QTextFormat::UserProperty + 52;

// one rule set of syntax/<language>.json
struct CodeLanguage {
    // the file name without .json: the id of its text mode (EDIT-MODE-1)
    QString id;
    QString name;
    QStringList aliases;
    // the file extensions of its sources, lower case with the dot (EDIT-MODE-13)
    QStringList extensions;
    QString lineComment;
    QString blockOpen;
    QString blockClose;
    QString quotes;
    bool preprocessor = false;
    // how its lines indent: braces, brackets, offside or empty (docs/INDENT.md); the words of
    // a label and of a statement whose block is not indented
    QString indent;
    QStringList indentLabels;
    QStringList indentFlat;
    QSet<QString> keywords;
    QSet<QString> types;
    // the plugin that brings it, empty for a built-in one (EDIT-PLUG-60)
    QString owner;
};

// a language file of a plugin: the input of setPluginLanguages and what became of it
struct CodeLanguageFile {
    QString owner;     // the plugin id
    QString name;      // as the descriptor names it
    QString path;      // absolute
    QString id;        // the language added, empty when skipped
    QString warning;   // why it is skipped
};

// the languages and the switches; the language itself belongs to a document
class CodeStyle : public QObject {
    Q_OBJECT

public:
    CodeStyle(CodeStyle &other) = delete;
    void operator=(const CodeStyle &) = delete;
    ~CodeStyle();

    static CodeStyle& instance() {
        static CodeStyle instance;
        return instance;
    }

    // the platformLanguage value matched by the name or an alias, any case;
    // null for an empty or unknown value
    const CodeLanguage* find(const QString& name) const;
    QStringList languages() const;
    // the language of a mode id, of a file extension (".cpp", any case); null without one
    const CodeLanguage* findId(const QString& id) const;
    const CodeLanguage* forExtension(const QString& extension) const;
    QStringList ids() const;
    // the languages of the plugins after the built-in ones, in the order given; a file
    // that is missing, malformed or whose id, name or alias is taken is skipped. A
    // language replaced stays allocated, so a pointer held to it never dangles
    void setPluginLanguages(QList<CodeLanguageFile>& files);
    // the language to draw with, null when the switches make the text plain
    const CodeLanguage* effective(const CodeLanguage* lang) const;
    bool isActive() const;

    // the markupLanguage or dMarkup value: empty and "plain" are plain, "markdown"
    // or "md" Markdown; known is false for any other value
    static CodeMarkup findMarkup(const QString& value, bool* known = nullptr);
    // the value written for the markup, empty for plain
    static QString markupValue(CodeMarkup markup);
    // an informal comment: its own dMarkup when set, else the document markup
    static CodeMarkup commentMarkup(const QString& own, CodeMarkup document);
    // an export draws plain text unless the preference keeps the colours
    void overrideExportPlain(bool on);

    // the colors of White as built in: the canvas, the dialogs, the exports (EDIT-COLOR-1);
    // none for an operator, it keeps the text color of the item or the widget
    QTextCharFormat format(CodeTokenKind kind) const;

    // the coloured spans of the whole text
    static QVector<CodeSpan> spans(const QString& text, CodeRole role, const CodeLanguage& lang);
    // the Markdown spans; a fenced block by the language of its tag, else by the fallback;
    // the targets of the links (EDIT-MODE-28) and the formulas with their dollars (EDIT-MD-25)
    // given apart when asked
    QVector<CodeSpan> markdownSpans(const QString& text, const CodeLanguage* fallback,
                                    QVector<CodeSpan>* targets = nullptr,
                                    QVector<CodeSpan>* formulas = nullptr) const;

signals:
    void styleChanged();
    // the plugin languages changed: the holders of a language look it up again
    void languagesChanged();

private:
    CodeStyle();
    void loadLanguages();
    // the id, the name or an alias another language has, empty when none
    QString clash(const CodeLanguage& lang) const;

    QVector<CodeLanguage*> registry;
    QVector<CodeLanguage*> retired;
    bool exportPlain = false;
};

class CodeHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    CodeHighlighter(QTextDocument* document, CodeRole role,
                    const CodeLanguage* language = nullptr,
                    CodeMarkup markup = codeMarkupPlain);

    CodeRole getRole() const { return role; }
    void setRole(CodeRole newRole);
    const CodeLanguage* getLanguage() const { return language; }
    void setLanguage(const CodeLanguage* newLanguage);
    CodeMarkup getMarkup() const { return markup; }
    void setMarkup(CodeMarkup newMarkup);
    // the colors of a text editor's scheme instead of CodeStyle's (EDIT-COLOR-1)
    void setScheme(const TextScheme& scheme);
    // the Markdown link targets underlined, their format an anchor of the target (EDIT-MODE-28);
    // the formulas underlined in their colours with CodeFormulaProperty (EDIT-MD-25)
    void setOpenLinks(bool on);
    // the symbols of the quantities flagged in the formulas, an empty list for none
    void setQuantities(const QList<QuantitySymbol>& list);

protected:
    void highlightBlock(const QString& text) override;

private:
    // the settings changed: the spans are found again
    void restyle();
    // after an edit: the lines before it whose colours it changed
    void reformatEarlier();
    QTextCharFormat format(CodeTokenKind kind) const;

    CodeRole role;
    // the code language; for the markup role, the fallback of a fenced block
    const CodeLanguage* language;
    CodeMarkup markup;
    // the token colors of the scheme, empty for CodeStyle's
    QVector<QColor> tokenColors;
    // the spans of the whole text, found once while the text and the settings stay
    QString cachedText;
    QVector<CodeSpan> cachedSpans;
    QVector<CodeSpan> cachedTargets;
    QVector<CodeSpan> cachedFormulas;
    bool cacheValid = false;
    bool openLinks = false;
    QList<QuantitySymbol> quantities;
    TexSymbols quantitySymbols;
    // in the whole text: the places of the symbols in the formulas
    QVector<TexSymbolPlace> cachedQuantities;
    // the earlier lines to re-highlight, [from, end), from -1 when none
    int staleFrom = -1;
    int staleEnd = -1;
};

#endif // CODE_HIGHLIGHTER_H
