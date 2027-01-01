/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The context of a dialog with a language model: its items and their texts (docs/ASSISTANT.md)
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

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>
#include <QTextCodec>
#include <cyberiadamlpp.h>

#include "assistant_context.h"
#include "document_mode.h"
#include "project_files.h"

#define INSTRUCTIONS_FILE  ":/assistant/%1.md"
#define EDITOR_VIEW_META   "cyberiadaEditorView"
#define FILE_SIZE_LIMIT    (4 * 1024 * 1024)
#define BYTES_PER_TOKEN    4
// the servers count a picture by its size in pixels, about this for a page
#define PICTURE_TOKENS     1500
#define RUSSIAN_LETTERS    "\u0430-\u044f\u0451"

namespace {

bool fail(QString* error, const QString& message)
{
    if (error) *error = message;
    return false;
}

const QMap<QString, QString>& pictureTypes()
{
    static const QMap<QString, QString> types = {
        {"png", "image/png"}, {"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"}
    };
    return types;
}

QString instructionFile(const QString& language)
{
    QFile file(QString(INSTRUCTIONS_FILE).arg(language == "ru" ? "ru" : "en"));
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).remove('\r') : QString();
}

// the sections of the instructions sent on a condition
#define SECTION_EDITS      "edits"
#define SECTION_ASK        "ask"
#define SECTION_PROJECT    "project"
#define SECTION_CALLS      "calls"
#define SECTION_OPERATIONS "operations"
// those of the MCP server, in English only
#define SECTION_SERVER         "server"
#define SECTION_SERVER_EDITS   "server_edits"
#define SECTION_SERVER_ASK     "server_ask"
#define SECTION_SERVER_PROJECT "server_project"
// always sent, the server takes it alone
#define NOTATION_HEADING   "# Notation\n"
#define SECTION_SUMMARY    "summary"
#define SECTION_ANSWER     "answer"

// a heading with the mark of a condition under it; without the mark: the sections always sent
QString section(const QString& text, const QString& condition)
{
    static const QRegularExpression mark("^# [^\\n]*\\n<!-- (\\w+) -->\\n");
    QStringList found;
    for (int from = 0; from < text.size();) {
        int to = text.indexOf("\n# ", from);
        if (to < 0) to = text.size();
        QString part = text.mid(from, to - from).trimmed();
        from = to + 1;
        const QRegularExpressionMatch m = mark.match(part);
        if (m.captured(1) != condition) continue;
        if (m.hasMatch()) part.remove(m.capturedStart(1) - 5, m.capturedLength(1) + 10);
        found << part;
    }
    return found.join("\n\n");
}

} // namespace

bool AssistantContext::encode(const Cyberiada::LocalDocument& document, AssistantContent* content, QString* error)
{
    try {
        Cyberiada::LocalDocument copy(document);
        copy.meta().remove_string(EDITOR_VIEW_META);
        if (copy.is_architecture()) {
            Cyberiada::String text;
            static_cast<const Cyberiada::Document&>(copy).encode(text, Cyberiada::formatCyberiada10, true, true);
            content->kind = "architecture";
            content->text = QString::fromStdString(text);
        } else {
            content->kind = "diagram";
            content->text = QString::fromStdString(copy.encode_text());
        }
    } catch (const Cyberiada::Exception& e) {
        return fail(error, tr("the diagram cannot be written as a text: %1").arg(QString::fromStdString(e.str())));
    }
    return true;
}

QString AssistantContext::references(const Cyberiada::LocalDocument& document, const QStringList& ids)
{
    QStringList lines;
    for (const QString& id: ids) {
        const Cyberiada::Element* element = document.find_element_by_id(id.toStdString());
        if (!element) continue;
        try {
            lines << QString::fromStdString(document.reference_to_element(element));
        } catch (const Cyberiada::Exception&) {
            // an architecture and a part with no line of its own: the name
            if (!element->get_name().empty()) lines << QString::fromStdString(element->get_name());
        }
    }
    return lines.join('\n');
}

bool AssistantContext::isPicture(const QString& path)
{
    return pictureTypes().contains(QFileInfo(path).suffix().toLower());
}

QString AssistantContext::pictureFilePatterns()
{
    return "*." + QStringList(pictureTypes().keys()).join(" *.");
}

bool AssistantContext::readFile(const QString& path, AssistantContent* content, QString* error)
{
    const QString name = QFileInfo(path).fileName();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return fail(error, tr("%1 cannot be read").arg(name));
    if (file.size() > FILE_SIZE_LIMIT) return fail(error, tr("%1 is too large").arg(name));
    if (isPicture(path)) {
        content->kind = "picture";
        content->picture.type = pictureTypes().value(QFileInfo(path).suffix().toLower());
        content->picture.data = file.readAll();
        return true;
    }
    if (modeForFile(path) == MODE_HSM) {
        const QSharedPointer<Cyberiada::LocalDocument> document = ProjectFiles::readDocument(path);
        if (!document) return fail(error, tr("%1 cannot be read as a diagram").arg(name));
        return encode(*document, content, error);
    }
    const QByteArray bytes = file.readAll();
    QTextCodec::ConverterState state;
    const QString text = QTextCodec::codecForName("UTF-8")->toUnicode(bytes.constData(), bytes.size(), &state);
    if (state.invalidChars || state.remainingChars || bytes.contains('\0')) {
        return fail(error, tr("%1 is not a text in UTF-8").arg(name));
    }
    content->kind = "text";
    content->text = text;
    content->text.remove('\r');
    return true;
}

QString AssistantContext::wrap(const QString& title, const AssistantContent& content)
{
    QString text = content.text;
    while (text.endsWith('\n')) text.chop(1);
    if (!text.isEmpty()) text.append('\n');
    QString name = title;
    name.replace('"', '\'');
    const QString revision = content.isDocument() ? QString(" revision=\"%1\"").arg(DocumentEdit::revision(content.text)) : QString();
    return QString("<item name=\"%1\" kind=\"%2\"%3>\n").arg(name, content.kind, revision) + text + "</item>";
}

QString AssistantContext::fileList(const QList<AssistantFile>& files)
{
    QStringList lines;
    QString role;
    for (const AssistantFile& f: files) {
        if (f.role != role) lines << f.role + ":";
        role = f.role;
        lines << "  " + f.name + (f.description.isEmpty() ? QString() : " - " + f.description.simplified());
    }
    return lines.join('\n');
}

QString AssistantContext::instructions(const QString& language, bool edits, bool project)
{
    const QString text = instructionFile(language);
    QStringList parts;
    parts << section(text, QString()) << section(text, edits ? SECTION_EDITS : SECTION_ASK);
    if (edits) parts << section(text, SECTION_OPERATIONS);
    if (project) parts << section(text, SECTION_PROJECT);
    return parts.join("\n\n");
}

QString AssistantContext::serverInstructions(bool edits, bool project)
{
    const QString text = instructionFile("en");
    const int notation = text.indexOf(NOTATION_HEADING);
    QStringList parts;
    parts << section(text, SECTION_SERVER) << section(text, edits ? SECTION_SERVER_EDITS : SECTION_SERVER_ASK);
    if (project) parts << section(text, SECTION_SERVER_PROJECT);
    parts << text.mid(notation, text.indexOf("\n# ", notation) - notation).trimmed();
    return parts.join("\n\n");
}

QString AssistantContext::operations()
{
    // without its heading
    return section(instructionFile("en"), SECTION_OPERATIONS).section('\n', 1).trimmed();
}

QString AssistantContext::toolNote(const QString& language)
{
    return section(instructionFile(language), SECTION_CALLS);
}

QString AssistantContext::answerRequest(const QString& language)
{
    return section(instructionFile(language), SECTION_ANSWER).section('\n', 1).trimmed();
}

QString AssistantContext::summaryRequest(const QString& language)
{
    // without its heading
    return section(instructionFile(language), SECTION_SUMMARY).section('\n', 1).trimmed();
}

QString AssistantContext::languageOf(const QString& message)
{
    // the names of the elements tell nothing of the language: DoorsOpen, timer1.TIMEOUT, count_up
    static const QRegularExpression word("(?<![\\w.:])\\w[^\\W\\d_A-Z\u0410-\u042f\u0401]*(?![\\w(]|[.:]\\w)",
                                         QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression russian("^[" RUSSIAN_LETTERS "]+$", QRegularExpression::CaseInsensitiveOption |
                                            QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression letters("^[^\\W\\d_]+$", QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression cyrillic("\\p{Cyrillic}", QRegularExpression::UseUnicodePropertiesOption);
    int ru = 0, other = 0;
    QRegularExpressionMatchIterator i = word.globalMatch(message);
    while (i.hasNext()) {
        const QString w = i.next().captured();
        if (russian.match(w).hasMatch()) ru++;
        // another language of these letters shares most of its words' letters with Russian
        else if (cyrillic.match(w).hasMatch()) return "en";
        else if (letters.match(w).hasMatch()) other++;
    }
    if (!ru && !other) return QString();
    return ru > other ? "ru" : "en";
}

QString AssistantContext::requestText(const LlmRequest& request)
{
    QString text = QString("===== system =====\n\n%1\n").arg(request.system);
    if (!request.tools.isEmpty()) {
        text += "\n===== tools =====\n\n";
        for (const LlmTool& t: request.tools) {
            text += QString("%1: %2\n%3\n").arg(t.name, t.description,
                                                QString::fromUtf8(QJsonDocument(t.parameters).toJson(QJsonDocument::Compact)));
        }
    }
    for (const LlmMessage& m: request.messages) {
        text += QString("\n===== %1 =====\n\n").arg(m.role);
        for (const LlmPicture& p: m.pictures) text += QString("(%1, %2 bytes)\n").arg(p.type).arg(p.data.size());
        if (!m.text.isEmpty() || m.calls.isEmpty()) text += m.text + "\n";
        for (const LlmCall& c: m.calls) text += QString("(%1 %2)\n").arg(c.name, c.arguments);
    }
    return text;
}

int AssistantContext::tokens(const QString& text)
{
    return (text.toUtf8().size() + BYTES_PER_TOKEN - 1) / BYTES_PER_TOKEN;
}

int AssistantContext::tokens(const LlmRequest& request)
{
    int n = tokens(request.system);
    for (const LlmTool& t: request.tools) {
        n += tokens(t.name + t.description + QString::fromUtf8(QJsonDocument(t.parameters).toJson(QJsonDocument::Compact)));
    }
    for (const LlmMessage& m: request.messages) {
        n += tokens(m.text) + m.pictures.size() * PICTURE_TOKENS;
        for (const LlmCall& c: m.calls) n += tokens(c.name + c.arguments);
    }
    return n;
}
