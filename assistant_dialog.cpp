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
#define BESIDE_FOLDER        ".cyberiada"
#define BESIDE_DIALOGS       BESIDE_FOLDER "/dialogs"
#define NAME_LENGTH          40
#define TITLE_LENGTH         60
// the last messages of the user a summary leaves as they are
#define KEPT_MESSAGES        2
#define INSTRUCTIONS_TITLE   "Instructions"
#define PARAGRAPH            "\n\n"
#define SUMMARY_TITLE        "Summary of the earlier messages:"
#define OLDER_TEXT           "(%1: an older text, left out)"
#define NOT_RUN_TEXT         "not run"
#define NOT_FOLLOWED_TEXT    "the run was not followed to its end"

namespace {

bool isInside(const QString& path, const QString& base)
{
    return path == base || path.startsWith(base.endsWith('/') ? base : base + "/");
}

// "." is the base itself
QString keptPath(const QString& path, const QString& base)
{
    if (base.isEmpty() || !isInside(path, base)) return path;
    const QString name = QDir(base).relativeFilePath(path);
    return name.isEmpty() ? "." : name;
}

QString wholePath(const QString& path, const QString& base)
{
    return path.isEmpty() || base.isEmpty() ? path : QDir::cleanPath(QDir(base).absoluteFilePath(path));
}

// the letters and the digits of the title, for the name of a file
QString fileTitle(const QString& title)
{
    QString name;
    for (const QChar& c: title.toLower()) {
        if (name.size() >= NAME_LENGTH) break;
        if (c.isLetterOrNumber()) name += c;
        else if (!name.isEmpty() && !name.endsWith('-')) name += '-';
    }
    while (name.endsWith('-')) name.chop(1);
    return name.isEmpty() ? QString("dialog") : name;
}

// a folder made by the editor is not seen by git until the user deletes the file
bool makeBeside(const QString& folder)
{
    const QDir top(QFileInfo(folder).absolutePath());
    if (top.exists()) return QDir().mkpath(folder);
    if (!QDir().mkpath(folder)) return false;
    QFile ignore(top.filePath(".gitignore"));
    return ignore.open(QIODevice::WriteOnly) && ignore.write("*\n") > 0;
}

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
    return QStringList() << "done" << "failed" << "proposed" << "applied" << "rejected" << "replaced" << "running" << "joined" << "offered" << "started";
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
    if (card) {
        switch (this->state) {
        case Offered:  return "A card was made for the user, who decides on the run and starts it. It has not run yet.";
        case Started:  return "The user has started it, it is still running.";
        case Rejected: return "Not run: the user rejected it.";
        case Done:     return "The user ran it.\n" + text;
        default:       return "The run failed: " + text;
        }
    }
    switch (this->state) {
    case Running:  return NOT_RUN_TEXT;
    case Done:
    case Failed:   return text.isEmpty() ? QString(NOT_RUN_TEXT) : text;
    case Proposed: if (outdated) { state = "Not applied: the document was changed before the user decided."; break; }
                   // the words stay when the draft goes on: the server need not read them anew
    case Joined:   state = QString("In the draft, which is now at the revision %1. The user decides on the draft as a whole.").arg(result);
                   break;
    case Applied:  state = QString("Applied. The document is now at the revision %1.").arg(result); break;
    case Rejected: state = earlier.isEmpty() ? "Not applied: the user rejected it."
                                             : "Not applied: the user rejected the whole draft."; break;
    case Replaced: state = "Not applied: a later edit replaced it."; break;
    case Offered:
    case Started:  break;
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

bool AssistantDialog::openCall(int* message, int* call, AssistantCall::State state) const
{
    for (int m = messages.size() - 1; m >= 0; m--) {
        for (int c = messages.at(m).calls.size() - 1; c >= 0; c--) {
            if (messages.at(m).calls.at(c).state != state) continue;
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

void AssistantDialog::setTools(AssistantSource* source)
{
    pluginTools.clear();
    for (const LlmTool& t: source->pluginTools()) {
        if (!t.handedOver || mode != Ask) pluginTools << t;
    }
    // the files of a project are not all read for it
    platform = !project.isEmpty();
    for (int i = 0; i < items.size() && !platform; i++) {
        platform = !items.at(i).removed && items.at(i).kind == AssistantItem::File && source->hasInterface(items.at(i));
    }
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
    r.tools = AssistantTools::tools(mode, !project.isEmpty(), platform) + pluginTools;
    r.toolNote = AssistantContext::toolNote(language);
    // a document read again: the last text is the valid one
    QHash<QString, QString> lastRead;
    for (const AssistantMessage& m: messages) {
        for (const AssistantCall& c: m.calls) {
            // the same run twice has two outcomes
            if (!c.isEdit() && !c.card && c.state == AssistantCall::Done) lastRead.insert(c.name + " " + c.title, c.id);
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
            if (c.isEdit() || c.card) names << c.sentText();
        }
        m.text = names.join('\n');
        r.messages << m;
    }
    m.role = LLM_ROLE_USER;
    m.text = AssistantContext::summaryRequest(language);
    r.messages << m;
    return r;
}

LlmRequest AssistantDialog::answerRequest(const QString& question) const
{
    LlmRequest r = request();
    LlmMessage m;
    m.role = LLM_ROLE_USER;
    m.text = AssistantContext::answerRequest(language) + PARAGRAPH + question;
    r.messages << m;
    return r;
}

QJsonObject AssistantDialog::toJson(const QString& base) const
{
    QJsonObject o;
    o.insert("version", DIALOG_VERSION);
    o.insert("id", id);
    if (!owner.isEmpty()) o.insert("owner", owner);
    o.insert("time", time.toString(Qt::ISODate));
    o.insert("title", title());
    o.insert("profile", profile);
    o.insert("language", language);
    o.insert("mode", modeNames().at(mode));
    if (!project.isEmpty()) o.insert("project", keptPath(project, base));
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
        if (!i.path.isEmpty()) item.insert("path", keptPath(i.path, base));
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
            if (!c.path.isEmpty()) call.insert("path", keptPath(c.path, base));
            if (!c.revision.isEmpty()) call.insert("revision", c.revision);
            if (!c.result.isEmpty()) call.insert("result", c.result);
            if (!c.earlier.isEmpty()) call.insert("earlier", QJsonArray::fromStringList(c.earlier));
            if (c.fresh) call.insert("fresh", true);
            if (c.problems) call.insert("problems", c.problems);
            if (c.card) call.insert("card", true);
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

bool AssistantDialog::fromJson(const QJsonObject& o, AssistantDialog* dialog, const QString& base)
{
    if (o.value("version").toInt() != DIALOG_VERSION || o.value("id").toString().isEmpty()) return false;
    AssistantDialog d;
    d.id = o.value("id").toString();
    d.owner = o.value("owner").toString();
    d.time = QDateTime::fromString(o.value("time").toString(), Qt::ISODate);
    d.profile = o.value("profile").toString();
    d.language = o.value("language").toString();
    // a dialog of before the modes only asked
    d.mode = Mode(qMax(0, modeNames().indexOf(o.value("mode").toString())));
    d.project = wholePath(o.value("project").toString(), base);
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
        i.path = wholePath(item.value("path").toString(), base);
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
            c.path = wholePath(call.value("path").toString(), base);
            c.revision = call.value("revision").toString();
            c.result = call.value("result").toString();
            for (const QJsonValue& e: call.value("earlier").toArray()) c.earlier << e.toString();
            c.fresh = call.value("fresh").toBool() || c.name == ASSISTANT_TOOL_CREATE;
            c.problems = call.value("problems").toInt();
            c.card = call.value("card").toBool();
            if (c.state == AssistantCall::Started) {
                c.state = AssistantCall::Failed;
                c.text = NOT_FOLLOWED_TEXT;
            }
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
            if (c.isEdit()) parts << QString("```\n%1\n```").arg(c.sentText());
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

QStringList AssistantDialog::limitTo(const QString& base)
{
    QStringList out;
    // a link inside the folder may lead out of it
    const QString folder = QFileInfo(base).canonicalFilePath();
    auto inside = [&folder](const QString& path) {
        const QString real = QFileInfo(path).canonicalFilePath();
        return !folder.isEmpty() && !real.isEmpty() && isInside(real, folder);
    };
    for (AssistantItem& i: items) {
        if (i.removed || i.path.isEmpty() || inside(i.path)) continue;
        i.removed = true;
        out << i.title;
    }
    if (!project.isEmpty() && !inside(project)) project.clear();
    if (mode == Direct) mode = Review;
    return out;
}

QString AssistantStore::beside(const QString& folder)
{
    return QDir(folder).filePath(BESIDE_DIALOGS);
}

QString AssistantStore::baseOf(const QString& file)
{
    const QString folder = QFileInfo(file).absolutePath();
    const QString end = "/" BESIDE_DIALOGS;
    if (!folder.endsWith(end)) return QString();
    const QString base = folder.left(folder.size() - end.size());
    return base.isEmpty() ? QString("/") : base;
}

QList<AssistantStore::Entry> AssistantStore::list(const QStringList& folders)
{
    QList<Entry> entries;
    for (const QString& folder: folders) {
        const QDir dir(folder);
        // the path of no folder is the current one
        if (folder.isEmpty() || !dir.exists()) continue;
        const QStringList names = dir.entryList(QStringList() << "*" DIALOG_SUFFIX, QDir::Files);
        for (const QString& name: names) {
            QFile file(dir.absoluteFilePath(name));
            if (!file.open(QIODevice::ReadOnly)) continue;
            const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
            if (o.value("version").toInt() != DIALOG_VERSION) continue;
            Entry e;
            e.file = file.fileName();
            e.title = o.value("title").toString();
            e.time = QDateTime::fromString(o.value("time").toString(), Qt::ISODate);
            const QString base = baseOf(e.file);
            QStringList paths = QStringList() << o.value("project").toString();
            for (const QJsonValue& i: o.value("items").toArray()) paths << i.toObject().value("path").toString();
            paths.removeAll(QString());
            for (const QString& path: paths) e.paths << wholePath(path, base);
            entries << e;
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return a.time != b.time ? a.time > b.time : a.file < b.file;
    });
    return entries;
}

bool AssistantStore::load(const QString& file, AssistantDialog* dialog)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly) ||
        !AssistantDialog::fromJson(QJsonDocument::fromJson(f.readAll()).object(), dialog, baseOf(file))) {
        return false;
    }
    dialog->file = file;
    return true;
}

bool AssistantStore::save(AssistantDialog* dialog, const QString& folder)
{
    QString path = dialog->file;
    if (path.isEmpty()) {
        const QDir dir(folder);
        const QString name = dialog->time.date().toString(Qt::ISODate) + "-" + fileTitle(dialog->title());
        path = dir.absoluteFilePath(name + DIALOG_SUFFIX);
        for (int n = 2; QFileInfo::exists(path); n++) path = dir.absoluteFilePath(QString("%1-%2" DIALOG_SUFFIX).arg(name).arg(n));
    }
    const QString base = baseOf(path);
    const QString place = QFileInfo(path).absolutePath();
    if (base.isEmpty() ? !QDir().mkpath(place) : !makeBeside(place)) return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    // the texts of the documents are in it: for its owner only
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.write(QJsonDocument(dialog->toJson(base)).toJson(QJsonDocument::Compact));
    if (!file.commit()) return false;
    dialog->file = path;
    return true;
}

bool AssistantStore::remove(const QString& file)
{
    return QFile::remove(file);
}
