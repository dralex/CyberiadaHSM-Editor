/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * A dialog with a language model: the messages, the blocks, the summary, the file (docs/ASSISTANT.md)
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
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>

#include "assistant_dialog.h"
#include "assistant_tools.h"

#define DIALOG_VERSION       1
#define DIALOG_SUFFIX        ".json"
#define TITLE_LENGTH         60
// the last messages of the user a summary leaves as they are
#define KEPT_MESSAGES        2
#define INSTRUCTIONS_TITLE   "Instructions"
#define PARAGRAPH            "\n\n"
#define SUMMARY_TITLE        "Summary of the earlier messages:"
#define OLDER_TEXT           "(%1: an older text, left out)"
#define NOT_RUN_TEXT         "not run"

namespace {

QStringList kindNames()
{
    return QStringList() << "file" << "selection" << "finding" << "dialog" << "project";
}

QStringList messageNames()
{
    return QStringList() << "user" << "answer" << "summary";
}

QStringList stateNames()
{
    return QStringList() << "new" << "changed" << "same";
}

QStringList callNames()
{
    return QStringList() << "done" << "failed" << "proposed" << "applied" << "rejected" << "replaced" << "running";
}

bool sameContent(const AssistantBlock& a, const AssistantBlock& b)
{
    return a.text == b.text && a.picture.data == b.picture.data;
}

} // namespace

QString AssistantCall::stateName(State state)
{
    return callNames().at(state);
}

QString AssistantCall::sentText() const
{
    QString state;
    switch (this->state) {
    case Running:  return NOT_RUN_TEXT;
    case Done:
    case Failed:   return text.isEmpty() ? QString(NOT_RUN_TEXT) : text;
    case Proposed: state = outdated ? "Not applied: the document was changed before the user decided."
                                    : "Proposed: it waits for the user. Another edit of this document replaces it."; break;
    case Applied:  state = QString("Applied. The document is now at the revision %1.").arg(result); break;
    case Rejected: state = "Not applied: the user rejected it."; break;
    case Replaced: state = "Not applied: a later edit replaced it."; break;
    }
    return state + "\n" + text;
}

QStringList AssistantDialog::modeNames()
{
    return QStringList() << "ask" << "review" << "direct";
}

AssistantDialog::AssistantDialog():
    id(QUuid::createUuid().toString(QUuid::WithoutBraces)), time(QDateTime::currentDateTime())
{
}

QString AssistantDialog::title() const
{
    for (const AssistantMessage& m: messages) {
        if (m.kind != AssistantMessage::User) continue;
        const QString text = m.text.simplified();
        return text.size() > TITLE_LENGTH ? text.left(TITLE_LENGTH).trimmed() + "..." : text;
    }
    return QString();
}

int AssistantDialog::addItem(const AssistantItem& added)
{
    int last = 0;
    for (AssistantItem& i: items) {
        last = qMax(last, i.key);
        bool same = i.kind == added.kind && i.path == added.path && i.tab == added.tab;
        // the findings and the dialogs differ by their texts
        if (i.kind == AssistantItem::Finding || i.kind == AssistantItem::Dialog) same = same && i.text == added.text;
        if (!same) continue;
        const int key = i.key;
        i = added;
        i.key = key;
        i.removed = false;
        return key;
    }
    items.append(added);
    items.last().key = last + 1;
    items.last().removed = false;
    return last + 1;
}

void AssistantDialog::removeItem(int key)
{
    AssistantItem* i = item(key);
    if (i) i->removed = true;
}

AssistantItem* AssistantDialog::item(int key)
{
    return const_cast<AssistantItem*>(static_cast<const AssistantDialog*>(this)->item(key));
}

const AssistantItem* AssistantDialog::item(int key) const
{
    for (const AssistantItem& i: items) {
        if (i.key == key) return &i;
    }
    return nullptr;
}

QList<AssistantItem> AssistantDialog::context() const
{
    QList<AssistantItem> list;
    for (const AssistantItem& i: items) {
        if (!i.removed) list << i;
    }
    return list;
}

QString AssistantDialog::nameOf(const AssistantItem& item) const
{
    if (!project.isEmpty() && !item.path.isEmpty() && item.kind == AssistantItem::File) {
        const QString name = QDir(project).relativeFilePath(item.path);
        if (!name.startsWith("..")) return name;
    }
    for (const AssistantItem& i: items) {
        if (i.key == item.key || i.removed || i.title != item.title || item.path.isEmpty()) continue;
        return QFileInfo(QFileInfo(item.path).path()).fileName() + "/" + item.title;
    }
    return item.title;
}

bool AssistantDialog::openCall(int* message, int* call) const
{
    for (int m = messages.size() - 1; m >= 0; m--) {
        for (int c = messages.at(m).calls.size() - 1; c >= 0; c--) {
            if (messages.at(m).calls.at(c).state != AssistantCall::Proposed) continue;
            *message = m;
            *call = c;
            return true;
        }
    }
    return false;
}

const AssistantBlock* AssistantDialog::lastBlock(int key, int first, int* message) const
{
    for (int i = messages.size() - 1; i >= first; i--) {
        for (const AssistantBlock& b: messages.at(i).blocks) {
            if (b.item != key || !b.carries()) continue;
            if (message) *message = i;
            return &b;
        }
    }
    return nullptr;
}

bool AssistantDialog::makeBlocks(AssistantSource* source, const LlmProfile& profile, const QString& lang,
                                 QList<AssistantBlock>* blocks, QString* error)
{
    blocks->clear();
    // the instructions are outside of the messages, so a summary does not take them away
    auto add = [&](AssistantBlock block, int first) {
        const AssistantBlock* any = lastBlock(block.item, 0);
        const AssistantBlock* sent = lastBlock(block.item, first);
        if (sent && sameContent(*sent, block)) {
            block.state = AssistantBlock::Same;
            block.text.clear();
            block.picture = LlmPicture();
        } else {
            block.state = any && !sameContent(*any, block) ? AssistantBlock::Changed : AssistantBlock::New;
        }
        blocks->append(block);
    };
    AssistantBlock instructions;
    instructions.title = INSTRUCTIONS_TITLE;
    instructions.text = AssistantContext::instructions(lang, mode != Ask, !project.isEmpty());
    add(instructions, 0);
    for (AssistantItem& i: items) {
        if (i.removed) continue;
        AssistantContent content;
        if (!source->read(&i, &content, error)) return false;
        if (!content.picture.data.isEmpty() && !profile.pictures) {
            *error = AssistantContext::tr("the model of %1 reads no pictures: %2").arg(profile.name, i.title);
            return false;
        }
        AssistantBlock block;
        block.item = i.key;
        block.title = i.title;
        block.picture = content.picture;
        block.text = AssistantContext::wrap(nameOf(i), content);
        add(block, firstSent());
    }
    return true;
}

int AssistantDialog::summaryInUse() const
{
    for (int i = messages.size() - 1; i >= 0; i--) {
        if (messages.at(i).kind == AssistantMessage::Summary && messages.at(i).used) return i;
    }
    return -1;
}

int AssistantDialog::firstSent() const
{
    const int summary = summaryInUse();
    return summary < 0 ? 0 : messages.at(summary).until;
}

int AssistantDialog::summaryLimit() const
{
    // an open proposal is not summarized, nor what comes after its message
    int end = messages.size(), kept = 0;
    for (int i = firstSent(); i < messages.size() && end == messages.size(); i++) {
        for (const AssistantCall& c: messages.at(i).calls) {
            if (c.isOpen()) end = i;
        }
    }
    for (int i = messages.size() - 1; i > firstSent(); i--) {
        if (messages.at(i).kind == AssistantMessage::User && ++kept >= KEPT_MESSAGES && i < end) return i;
    }
    return 0;
}

bool AssistantDialog::isSent(int message, int block, const QList<AssistantBlock>* next) const
{
    const AssistantBlock& b = messages.at(message).blocks.at(block);
    const AssistantItem* owner = b.item ? item(b.item) : nullptr;
    if (b.item && (!owner || owner->removed)) return false;
    if (next) {
        for (const AssistantBlock& n: *next) {
            if (n.item == b.item && n.carries()) return false;
        }
    }
    int last = -1;
    if (!lastBlock(b.item, b.item ? firstSent() : 0, &last)) return false;
    // an unchanged block is sent by the older one it names
    return b.carries() ? last == message : last < message;
}

const AssistantBlock& AssistantDialog::shownBlock(int message, int block) const
{
    const AssistantBlock& b = messages.at(message).blocks.at(block);
    if (b.carries()) return b;
    for (int i = message - 1; i >= 0; i--) {
        for (const AssistantBlock& older: messages.at(i).blocks) {
            if (older.item == b.item && older.carries()) return older;
        }
    }
    return b;
}

QString AssistantDialog::messageText(int message, const QList<AssistantBlock>& blocks, const QString& text,
                                     const QList<AssistantBlock>* next, QList<LlmPicture>* pictures) const
{
    QStringList parts;
    for (int i = 0; i < blocks.size(); i++) {
        const AssistantBlock& b = blocks.at(i);
        if (!b.item || !b.carries()) continue;
        // message is -1 for the next one, whose blocks are all current
        if (message < 0 || isSent(message, i, next)) {
            parts << b.text;
            if (!b.picture.data.isEmpty()) pictures->append(b.picture);
        } else if (item(b.item) && !item(b.item)->removed) {
            parts << QString(OLDER_TEXT).arg(b.title);
        }
    }
    parts << text;
    return parts.join(PARAGRAPH);
}

LlmRequest AssistantDialog::request(const AssistantMessage* next) const
{
    LlmRequest r;
    const QList<AssistantBlock>* blocks = next ? &next->blocks : nullptr;
    const AssistantBlock* instructions = lastBlock(0, 0);
    if (blocks) {
        for (const AssistantBlock& b: *blocks) {
            if (!b.item && b.carries()) instructions = &b;
        }
    }
    if (instructions) r.system = instructions->text;
    r.tools = AssistantTools::tools(mode, !project.isEmpty()) + pluginTools;
    r.toolNote = AssistantContext::toolNote(language);
    // a document read again: the last text is the valid one
    QHash<QString, QString> lastRead;
    for (const AssistantMessage& m: messages) {
        for (const AssistantCall& c: m.calls) {
            if (c.name != ASSISTANT_TOOL_EDIT && c.state == AssistantCall::Done) lastRead.insert(c.name + " " + c.title, c.id);
        }
    }
    const int summary = summaryInUse();
    if (summary >= 0) {
        LlmMessage m;
        m.role = LLM_ROLE_USER;
        m.text = QString(SUMMARY_TITLE PARAGRAPH) + messages.at(summary).text;
        r.messages << m;
    }
    for (int i = firstSent(); i < messages.size(); i++) {
        const AssistantMessage& message = messages.at(i);
        if (message.kind == AssistantMessage::Summary) continue;
        LlmMessage m;
        const bool user = message.kind == AssistantMessage::User;
        m.role = user ? LLM_ROLE_USER : LLM_ROLE_ASSISTANT;
        m.text = user ? messageText(i, message.blocks, message.text, blocks, &m.pictures) : message.text;
        m.thinking = message.thinking;
        m.server = message.server;
        for (const AssistantCall& c: message.calls) {
            LlmCall call;
            call.id = c.id;
            call.name = c.name;
            call.arguments = c.arguments;
            m.calls << call;
        }
        if (!m.text.isEmpty() || !m.calls.isEmpty()) r.messages << m;
        for (const AssistantCall& c: message.calls) {
            LlmMessage result;
            result.role = LLM_ROLE_TOOL;
            result.callId = c.id;
            result.failed = c.state == AssistantCall::Failed;
            result.text = lastRead.value(c.name + " " + c.title, c.id) == c.id ? c.sentText() : QString(OLDER_TEXT).arg(c.title);
            r.messages << result;
        }
    }
    if (next) {
        LlmMessage m;
        m.role = LLM_ROLE_USER;
        m.text = messageText(-1, next->blocks, next->text, nullptr, &m.pictures);
        r.messages << m;
    }
    return r;
}

LlmRequest AssistantDialog::summaryRequest(int until) const
{
    LlmRequest r;
    const int summary = summaryInUse();
    LlmMessage m;
    m.role = LLM_ROLE_USER;
    if (summary >= 0) {
        m.text = QString(SUMMARY_TITLE PARAGRAPH) + messages.at(summary).text;
        r.messages << m;
    }
    for (int i = firstSent(); i < until; i++) {
        const AssistantMessage& message = messages.at(i);
        if (message.kind == AssistantMessage::Summary || (message.text.isEmpty() && message.calls.isEmpty())) continue;
        m.role = message.kind == AssistantMessage::User ? LLM_ROLE_USER : LLM_ROLE_ASSISTANT;
        QStringList names;
        for (const AssistantBlock& b: message.blocks) {
            // the texts of the items are sent in full anyway: their names are enough
            if (b.item && b.carries()) names << QString("(%1)").arg(b.title);
        }
        if (!message.text.isEmpty()) names << message.text;
        for (const AssistantCall& c: message.calls) {
            names << QString("(%1 %2)").arg(c.name, c.title);
            if (c.name == ASSISTANT_TOOL_EDIT) names << c.sentText();
        }
        m.text = names.join('\n');
        r.messages << m;
    }
    m.role = LLM_ROLE_USER;
    m.text = AssistantContext::summaryRequest(language);
    r.messages << m;
    return r;
}

QJsonObject AssistantDialog::toJson() const
{
    QJsonObject o;
    o.insert("version", DIALOG_VERSION);
    o.insert("id", id);
    o.insert("time", time.toString(Qt::ISODate));
    o.insert("title", title());
    o.insert("profile", profile);
    o.insert("language", language);
    o.insert("mode", modeNames().at(mode));
    if (!project.isEmpty()) o.insert("project", project);
    o.insert("requests", requests);
    o.insert("input_tokens", inputTokens);
    o.insert("uncounted", uncounted);
    o.insert("output_tokens", outputTokens);
    QJsonArray list;
    for (const AssistantItem& i: items) {
        QJsonObject item;
        item.insert("key", i.key);
        item.insert("kind", kindNames().at(i.kind));
        item.insert("title", i.title);
        if (!i.path.isEmpty()) item.insert("path", i.path);
        if (!i.elements.isEmpty()) item.insert("elements", QJsonArray::fromStringList(i.elements));
        if (!i.text.isEmpty()) item.insert("text", i.text);
        // a tab without a file is not there the next time
        if (i.removed || (i.path.isEmpty() && i.tab)) item.insert("removed", true);
        list.append(item);
    }
    o.insert("items", list);
    list = QJsonArray();
    for (const AssistantMessage& m: messages) {
        QJsonObject message;
        message.insert("kind", messageNames().at(m.kind));
        message.insert("text", m.text);
        if (!m.error.isEmpty()) message.insert("error", m.error);
        if (m.stopped) message.insert("stopped", true);
        if (m.truncated) message.insert("truncated", true);
        if (m.kind == AssistantMessage::Summary) {
            message.insert("until", m.until);
            message.insert("used", m.used);
        }
        QJsonArray blocks;
        for (const AssistantBlock& b: m.blocks) {
            QJsonObject block;
            block.insert("item", b.item);
            block.insert("state", stateNames().at(b.state));
            block.insert("title", b.title);
            if (!b.text.isEmpty()) block.insert("text", b.text);
            if (!b.picture.data.isEmpty()) {
                block.insert("picture_type", b.picture.type);
                block.insert("picture", QString::fromLatin1(b.picture.data.toBase64()));
            }
            blocks.append(block);
        }
        if (!blocks.isEmpty()) message.insert("blocks", blocks);
        QJsonArray calls;
        for (const AssistantCall& c: m.calls) {
            QJsonObject call;
            call.insert("id", c.id);
            call.insert("name", c.name);
            call.insert("arguments", c.arguments);
            call.insert("state", callNames().at(c.state));
            call.insert("title", c.title);
            call.insert("text", c.text);
            if (c.item) call.insert("item", c.item);
            if (!c.path.isEmpty()) call.insert("path", c.path);
            if (!c.revision.isEmpty()) call.insert("revision", c.revision);
            if (!c.result.isEmpty()) call.insert("result", c.result);
            calls.append(call);
        }
        if (!calls.isEmpty()) message.insert("calls", calls);
        if (!m.thinking.isNull()) {
            message.insert("thinking", m.thinking);
            message.insert("server", m.server);
        }
        list.append(message);
    }
    o.insert("messages", list);
    return o;
}

bool AssistantDialog::fromJson(const QJsonObject& o, AssistantDialog* dialog)
{
    if (o.value("version").toInt() != DIALOG_VERSION || o.value("id").toString().isEmpty()) return false;
    AssistantDialog d;
    d.id = o.value("id").toString();
    d.time = QDateTime::fromString(o.value("time").toString(), Qt::ISODate);
    d.profile = o.value("profile").toString();
    d.language = o.value("language").toString();
    // a dialog of before the modes only asked
    d.mode = Mode(qMax(0, modeNames().indexOf(o.value("mode").toString())));
    d.project = o.value("project").toString();
    d.requests = o.value("requests").toInt();
    d.inputTokens = o.value("input_tokens").toInt();
    d.uncounted = o.value("uncounted").toInt();
    d.outputTokens = o.value("output_tokens").toInt();
    const QJsonArray items = o.value("items").toArray();
    for (const QJsonValue& v: items) {
        const QJsonObject item = v.toObject();
        AssistantItem i;
        const int kind = kindNames().indexOf(item.value("kind").toString());
        if (kind < 0) return false;
        i.kind = AssistantItem::Kind(kind);
        i.key = item.value("key").toInt();
        i.title = item.value("title").toString();
        i.path = item.value("path").toString();
        i.text = item.value("text").toString();
        for (const QJsonValue& e: item.value("elements").toArray()) i.elements << e.toString();
        i.removed = item.value("removed").toBool();
        d.items << i;
    }
    const QJsonArray messages = o.value("messages").toArray();
    for (const QJsonValue& v: messages) {
        const QJsonObject message = v.toObject();
        AssistantMessage m;
        const int kind = messageNames().indexOf(message.value("kind").toString());
        if (kind < 0) return false;
        m.kind = AssistantMessage::Kind(kind);
        m.text = message.value("text").toString();
        m.error = message.value("error").toString();
        m.stopped = message.value("stopped").toBool();
        m.truncated = message.value("truncated").toBool();
        m.until = qBound(0, message.value("until").toInt(), d.messages.size());
        m.used = message.value("used").toBool();
        for (const QJsonValue& w: message.value("blocks").toArray()) {
            const QJsonObject block = w.toObject();
            AssistantBlock b;
            const int state = stateNames().indexOf(block.value("state").toString());
            if (state < 0) return false;
            b.state = AssistantBlock::State(state);
            b.item = block.value("item").toInt();
            b.title = block.value("title").toString();
            b.text = block.value("text").toString();
            b.picture.type = block.value("picture_type").toString();
            b.picture.data = QByteArray::fromBase64(block.value("picture").toString().toLatin1());
            m.blocks << b;
        }
        for (const QJsonValue& w: message.value("calls").toArray()) {
            const QJsonObject call = w.toObject();
            AssistantCall c;
            const int state = callNames().indexOf(call.value("state").toString());
            if (state < 0) return false;
            c.state = AssistantCall::State(state);
            c.id = call.value("id").toString();
            c.name = call.value("name").toString();
            c.arguments = call.value("arguments").toString();
            c.title = call.value("title").toString();
            c.text = call.value("text").toString();
            c.item = call.value("item").toInt();
            c.path = call.value("path").toString();
            c.revision = call.value("revision").toString();
            c.result = call.value("result").toString();
            m.calls << c;
        }
        if (message.contains("thinking")) m.thinking = message.value("thinking");
        m.server = message.value("server").toString();
        d.messages << m;
    }
    *dialog = d;
    return true;
}

QString AssistantDialog::toMarkdown() const
{
    QStringList parts;
    parts << "# " + title();
    for (const AssistantMessage& m: messages) {
        QStringList names;
        for (const AssistantBlock& b: m.blocks) {
            if (b.item && b.carries()) names << b.title;
        }
        if (!names.isEmpty()) parts << QString("*%1: %2*").arg(AssistantContext::tr("Given"), names.join(", "));
        const QString who = m.kind == AssistantMessage::User ? AssistantContext::tr("You") :
            m.kind == AssistantMessage::Answer ? AssistantContext::tr("Assistant") : AssistantContext::tr("Summary");
        if (!m.text.isEmpty() || m.calls.isEmpty()) parts << QString("**%1:**").arg(who) << m.text.trimmed();
        for (const AssistantCall& c: m.calls) {
            parts << QString("*%1 %2*").arg(c.name, c.title);
            if (c.name == ASSISTANT_TOOL_EDIT) parts << QString("```\n%1\n```").arg(c.sentText());
        }
        if (!m.error.isEmpty()) parts << QString("*%1*").arg(m.error);
    }
    return parts.join(PARAGRAPH) + "\n";
}

QString AssistantDialog::toText() const
{
    QStringList parts;
    for (const AssistantMessage& m: messages) {
        if (m.text.isEmpty() || m.kind == AssistantMessage::Summary) continue;
        parts << QString("%1: %2").arg(m.kind == AssistantMessage::User ? "user" : "assistant", m.text.trimmed());
    }
    return parts.join(PARAGRAPH);
}

QString AssistantStore::path(const QString& id) const
{
    // the name of a file of the folder, whatever the dialog says
    return QDir(m_folder).filePath(QFileInfo(id).fileName() + DIALOG_SUFFIX);
}

QList<AssistantStore::Entry> AssistantStore::list() const
{
    QList<Entry> entries;
    if (m_folder.isEmpty()) return entries;
    const QStringList names = QDir(m_folder).entryList(QStringList() << "*" DIALOG_SUFFIX, QDir::Files);
    for (const QString& name: names) {
        QFile file(QDir(m_folder).filePath(name));
        if (!file.open(QIODevice::ReadOnly)) continue;
        const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
        if (o.value("version").toInt() != DIALOG_VERSION) continue;
        Entry e;
        e.id = QFileInfo(name).completeBaseName();
        e.title = o.value("title").toString();
        e.time = QDateTime::fromString(o.value("time").toString(), Qt::ISODate);
        entries << e;
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return a.time != b.time ? a.time > b.time : a.id < b.id;
    });
    return entries;
}

bool AssistantStore::load(const QString& id, AssistantDialog* dialog) const
{
    QFile file(path(id));
    if (m_folder.isEmpty() || !file.open(QIODevice::ReadOnly)) return false;
    return AssistantDialog::fromJson(QJsonDocument::fromJson(file.readAll()).object(), dialog);
}

bool AssistantStore::save(const AssistantDialog& dialog) const
{
    if (m_folder.isEmpty()) return true;
    if (!QDir().mkpath(m_folder)) return false;
    QSaveFile file(path(dialog.id));
    if (!file.open(QIODevice::WriteOnly)) return false;
    // the texts of the documents are in it: for its owner only
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.write(QJsonDocument(dialog.toJson()).toJson(QJsonDocument::Compact));
    return file.commit();
}

bool AssistantStore::remove(const QString& id) const
{
    return !m_folder.isEmpty() && QFile::remove(path(id));
}
