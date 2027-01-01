/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The tools a language model calls (docs/ASSISTANT.md, The tools)
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "assistant_tools.h"
#include "document_mode.h"
#include "program_interface.h"

#define TOOL_LIST       "list"
#define TOOL_INTERFACE  "interface"
#define TOOL_CHECK      "check"

namespace {

QJsonObject field(const char* type, const char* description)
{
    QJsonObject o;
    o.insert("type", type);
    o.insert("description", description);
    return o;
}

QJsonObject schema(const QJsonObject& properties, const QStringList& required)
{
    QJsonObject o;
    o.insert("type", "object");
    o.insert("properties", properties);
    o.insert("required", QJsonArray::fromStringList(required));
    return o;
}

QJsonObject documentSchema()
{
    QJsonObject p;
    p.insert("document", field("string", "the name of the document, as in <item name>"));
    return schema(p, QStringList() << "document");
}

// the operations differ in their fields: they are told in the instructions, and each is checked
QJsonObject editSchema()
{
    QJsonObject properties = documentSchema().value("properties").toObject(), operation, operations;
    QJsonObject op = field("string", "the operation");
    operation.insert("type", "object");
    QJsonObject fields;
    fields.insert("op", op);
    operation.insert("properties", fields);
    operation.insert("required", QJsonArray() << "op");
    operations = field("array", "applied in the order, all or none; each with the fields of its kind");
    operations.insert("items", operation);
    properties.insert("revision", field("string", "the revision the document was read at"));
    properties.insert("operations", operations);
    return schema(properties, QStringList() << "document" << "revision" << "operations");
}

QJsonObject createSchema()
{
    QJsonObject p;
    p.insert("document", field("string", "the name of the new file with its extension, `docs/lift.md` or `lift.graphml`: relative to the folder of the "
                                         "project, without one to that of the first document"));
    p.insert("text", field("string", "the whole text of the document; not of a diagram"));
    QJsonObject operations = editSchema().value("properties").toObject().value("operations").toObject();
    operations.insert("description", "of a diagram, in place of the text: the operations of `edit` that draw it");
    p.insert("operations", operations);
    return schema(p, QStringList() << "document");
}

LlmTool tool(const char* name, const char* description, const QJsonObject& parameters)
{
    LlmTool t;
    t.name = name;
    t.description = description;
    t.parameters = parameters;
    return t;
}

QJsonArray operationsOf(const QJsonObject& arguments)
{
    const QJsonValue v = arguments.value("operations");
    // some models write the list as a string
    if (v.isString()) return QJsonDocument::fromJson(v.toString().toUtf8()).array();
    return v.isObject() ? QJsonArray() << v : v.toArray();
}

QJsonObject argumentsOf(const QString& arguments)
{
    return QJsonDocument::fromJson(arguments.toUtf8()).object();
}

// the edits of a draft, the last one too; the text of a new document is an operation
QList<QJsonArray> editsOf(const AssistantCall& call)
{
    QList<QJsonArray> edits;
    const QStringList all = QStringList(call.earlier) << call.arguments;
    for (const QString& a: all) {
        const QJsonObject arguments = argumentsOf(a);
        QJsonArray operations = operationsOf(arguments);
        if (arguments.contains("text")) {
            QJsonObject text;
            text.insert("op", "set-text");
            text.insert("text", arguments.value("text"));
            operations = QJsonArray() << text;
        }
        edits << operations;
    }
    return edits;
}

bool isDiagram(const QString& path)
{
    return QFileInfo(path).suffix().toLower() == "graphml";
}

bool isOf(const AssistantCall& call, const AssistantItem& item)
{
    return item.path.isEmpty() ? call.item == item.key : call.path == item.path;
}

// of the document an edit is of: its title without the operations
QString draftName(const AssistantCall& call)
{
    return call.title.section(": ", 0, 0);
}

void addGroup(const InterfaceGroup& group, const QString& prefix, QStringList* lines)
{
    const QString name = group.id.isEmpty() ? group.title : group.type.isEmpty() ? group.id
                                                                                 : QString("%1 (%2)").arg(group.id, group.type);
    if (!group.rows.isEmpty()) *lines << prefix + name + ":" + (group.description.isEmpty() ? QString() : " " + group.description);
    for (const InterfaceRow& r: group.rows) {
        static const char* const kinds[] = { "alias", "event", "method", "unknown" };
        QString line = QString("%1  %2 %3").arg(prefix, kinds[r.kind], r.kind == InterfaceRow::Method && !r.signature.isEmpty()
                                                                           ? r.signature : r.name);
        if (!r.returns.isEmpty()) line += " -> " + r.returns;
        if (!r.event.isEmpty()) line += (r.kind == InterfaceRow::Alias ? " = " : ", near: ") + r.event;
        if (!r.description.isEmpty()) line += " - " + r.description.simplified();
        *lines << line;
    }
    for (const InterfaceGroup& g: group.groups) addGroup(g, prefix + (group.rows.isEmpty() ? "" : "  "), lines);
}

// where the new files go: the project, or beside the first document
QString folderOf(const AssistantDialog& dialog)
{
    if (!dialog.project.isEmpty()) return dialog.project;
    const QList<AssistantItem> context = dialog.context();
    for (const AssistantItem& i: context) {
        if (i.kind == AssistantItem::File && !i.path.isEmpty()) return QFileInfo(i.path).absolutePath();
    }
    return QString();
}

// the path of a name relative to that folder and inside it
bool resolve(const AssistantDialog& dialog, const QString& name, QString* path)
{
    const QString folder = folderOf(dialog);
    const QString clean = QDir::cleanPath(name);
    if (folder.isEmpty() || name.isEmpty() || QDir::isAbsolutePath(clean) || clean == ".." || clean.startsWith("../")) return false;
    *path = QDir::cleanPath(QDir(folder).absoluteFilePath(clean));
    return true;
}

} // namespace

QList<LlmTool> AssistantTools::tools(AssistantDialog::Mode mode, bool project, bool platform)
{
    QList<LlmTool> list;
    list << tool(ASSISTANT_TOOL_READ, "The current text of a document with its revision.", documentSchema())
         << tool(TOOL_CHECK, "The problems the editor finds in a document.", documentSchema());
    if (platform) {
        list << tool(TOOL_INTERFACE, "The events and the methods a state machine diagram may use on its platform.", documentSchema());
    }
    if (project) {
        list << tool(TOOL_LIST, "The files of the project by their roles.", schema(QJsonObject(), QStringList()));
    }
    if (mode != AssistantDialog::Ask) {
        list << tool(ASSISTANT_TOOL_EDIT, "Changes a document by a list of operations, described in the instructions.", editSchema())
             << tool(ASSISTANT_TOOL_CREATE, "Makes a new document: a state machine diagram by the operations of `edit`, or Markdown, a program or a data file by its text.", createSchema());
    }
    return list;
}

QString AssistantTools::text(const ProgramInterface& interface)
{
    QStringList lines;
    for (const InterfaceGroup& g: interface.groups()) addGroup(g, QString(), &lines);
    return lines.join('\n');
}

bool AssistantTools::find(const AssistantDialog& dialog, const QString& name, AssistantItem* item, QString* error)
{
    QStringList names;
    // one a draft makes is no file yet
    for (const AssistantMessage& m: dialog.messages) {
        for (const AssistantCall& c: m.calls) {
            QString made;
            if (!c.fresh || c.state != AssistantCall::Proposed) continue;
            names << draftName(c);
            if (names.last() != name && !(resolve(dialog, name, &made) && made == c.path)) continue;
            item->path = c.path;
            item->title = names.last();
            return true;
        }
    }
    const QList<AssistantItem> context = dialog.context();
    for (const AssistantItem& i: context) {
        if (i.kind != AssistantItem::File) continue;
        const QString known = dialog.nameOf(i);
        QString made;
        // one made in a folder is known by its name there too
        if (known == name || (!i.path.isEmpty() && resolve(dialog, name, &made) && made == i.path)) {
            *item = i;
            return true;
        }
        names << known;
    }
    if (!dialog.project.isEmpty()) {
        const QList<AssistantFile> files = m_source->files(dialog.project);
        const AssistantFile* found = nullptr;
        int count = 0;
        for (const AssistantFile& f: files) {
            // the name alone when one file has it
            const bool exact = f.name == name;
            if (exact || QFileInfo(f.path).fileName() == name) {
                found = &f;
                count = exact ? 1 : count + 1;
            }
            if (exact) break;
            if (!names.contains(f.name)) names << f.name;
        }
        if (count == 1) {
            item->path = found->path;
            item->title = found->name;
            return true;
        }
    }
    *error = QString("no document \"%1\" here").arg(name);
    const QStringList near = DocumentOperations::nearest(name, names);
    if (!near.isEmpty() || !names.isEmpty()) *error += ", there is: " + (near.isEmpty() ? names : near).join(", ");
    return false;
}

void AssistantTools::run(AssistantDialog* dialog, AssistantCall* call,
                         const std::function<void(bool ok, const QString& text)>& done)
{
    QString error;
    QJsonParseError parse;
    const QJsonDocument json = QJsonDocument::fromJson(call->arguments.trimmed().isEmpty() ? QByteArray("{}")
                                                                                          : call->arguments.toUtf8(), &parse);
    const QJsonObject arguments = json.object();
    const QString name = arguments.value("document").toString();
    call->title = name;
    call->state = AssistantCall::Failed;
    bool offered = false;
    const QList<LlmTool> list = tools(dialog->mode, !dialog->project.isEmpty());
    for (const LlmTool& t: list) offered = offered || t.name == call->name;
    bool plugin = false;
    for (const LlmTool& t: dialog->pluginTools) {
        if (!done || t.name != call->name) continue;
        plugin = true;
        call->card = t.handedOver;
    }
    if (!json.isObject()) {
        call->text = QString("the arguments are not a JSON object: %1").arg(parse.errorString());
        return;
    }
    if (!offered && !plugin) {
        call->text = call->isEdit() ? QString("the user has forbidden changes: describe the change instead")
                                                        : QString("there is no tool \"%1\"").arg(call->name);
        return;
    }
    if (call->name == TOOL_LIST) {
        const QList<AssistantFile> files = m_source->files(dialog->project);
        call->text = AssistantContext::fileList(files);
        call->state = AssistantCall::Done;
        return;
    }
    if (call->name == ASSISTANT_TOOL_CREATE) {
        create(dialog, call, arguments);
        return;
    }
    AssistantItem item;
    if (!find(*dialog, name, &item, &error)) {
        call->card = false;
        call->text = error;
        return;
    }
    call->title = item.title;
    call->item = item.key;
    call->path = item.path;
    if (plugin) {
        QJsonObject values = arguments;
        values.remove("document");
        QStringList told;
        for (const QString& key: values.keys()) told << key + "=" + values.value(key).toVariant().toString();
        if (!told.isEmpty()) call->title += ": " + told.join(" ");
        if (call->card) {
            // one that cannot be started is no card
            if (m_source->checkPlugin(call->name, values, &error)) call->state = AssistantCall::Offered;
            else call->card = false;
            call->text = error;
            return;
        }
        if (m_source->startPlugin(call->name, item, values, done, &error)) call->state = AssistantCall::Running;
        else call->text = error;
        return;
    }
    if (call->name == ASSISTANT_TOOL_EDIT) {
        edit(dialog, call, arguments);
        return;
    }
    AssistantDocument drafted;
    DocumentEdit made;
    const bool open = draft(dialog, item, &drafted, &made);
    const std::string* changed = open ? &made.buffer : nullptr;
    const QString note = open ? QString("Of the draft, the user has not applied it yet.\n") : QString();
    if (call->name == ASSISTANT_TOOL_READ && open) {
        drafted.content.text = made.after;
        call->text = note + AssistantContext::wrap(name, drafted.content);
        call->state = AssistantCall::Done;
        return;
    }
    if (call->name == ASSISTANT_TOOL_READ) {
        AssistantDocument document;
        if (m_source->document(item, &document, &error)) {
            if (document.content.picture.data.isEmpty()) {
                call->text = AssistantContext::wrap(name, document.content);
                call->state = AssistantCall::Done;
            } else {
                call->text = "a picture: only the user adds it to the dialog";
            }
            return;
        }
    } else if (call->name == TOOL_CHECK) {
        const QStringList findings = m_source->check(item, changed, &error);
        if (error.isEmpty()) {
            call->text = note;
            call->text += findings.isEmpty() ? QString("no problems found") : findings.join('\n');
            call->state = AssistantCall::Done;
        }
    } else {
        const QString text = m_source->programInterface(item, changed, &error);
        if (error.isEmpty()) {
            call->text = note + text;
            call->state = AssistantCall::Done;
        }
    }
    if (!error.isEmpty()) call->text = error;
}

AssistantCall* AssistantTools::draft(AssistantDialog* dialog, const AssistantItem& item, AssistantDocument* document,
                                     DocumentEdit* edit)
{
    if (!m_drafts || dialog->mode == AssistantDialog::Direct) return nullptr;
    for (int m = dialog->messages.size() - 1; m >= 0; m--) {
        QList<AssistantCall>& calls = dialog->messages[m].calls;
        for (int i = calls.size() - 1; i >= 0; i--) {
            if (calls.at(i).state != AssistantCall::Proposed || !isOf(calls.at(i), item)) continue;
            QString error;
            return preview(*dialog, calls.at(i), document, edit, &error) ? &calls[i] : nullptr;
        }
    }
    return nullptr;
}

bool AssistantTools::isLaidOut(const AssistantDialog& dialog, const AssistantCall& call)
{
    for (int m = dialog.messages.size() - 1; dialog.mode == AssistantDialog::Direct && m >= 0 && dialog.messages.at(m).kind != AssistantMessage::User; m--) {
        const QList<AssistantCall>& calls = dialog.messages.at(m).calls;
        for (int i = calls.size() - 1; i >= 0; i--) {
            const AssistantCall& c = calls.at(i);
            if (c.state == AssistantCall::Applied && c.path == call.path && c.item == call.item) return c.whole && c.result == call.revision;
        }
    }
    return false;
}

void AssistantTools::edit(AssistantDialog* dialog, AssistantCall* call, const QJsonObject& arguments)
{
    AssistantDocument document;
    AssistantItem item;
    DocumentEdit edit;
    AssistantCall next = *call;
    next.revision = arguments.value("revision").toString();
    next.title += ": " + DocumentOperations::title(operationsOf(arguments));
    call->title = next.title;
    if (dialog->mode == AssistantDialog::Direct && !open(*dialog, *call, &call->text)) return;
    item.key = call->item;
    item.path = call->path;
    if (const AssistantCall* before = draft(dialog, item, &document, &edit)) {
        const QString now = DocumentEdit::revision(edit.after);
        if (next.revision != now) {
            call->text = QString("the document has a draft at the revision %1, not \"%2\": go on from it, `read` gives its text")
                .arg(now, next.revision);
            return;
        }
        next.revision = before->revision;
        next.fresh = before->fresh;
        next.earlier = QStringList(before->earlier) << before->arguments;
    } else {
        document = AssistantDocument();
        if (!target(*dialog, *call, &document, &item, &call->text)) return;
        if (next.revision != document.revision()) {
            call->text = QString("the document is not at the revision \"%1\", it was changed: read it again").arg(next.revision);
            return;
        }
    }
    edit = DocumentEdit();
    if (!preview(*dialog, next, &document, &edit, &call->text)) return;
    *call = next;
    decide(dialog, call, item, edit);
}

void AssistantTools::decide(AssistantDialog* dialog, AssistantCall* call, const AssistantItem& item, const DocumentEdit& edit)
{
    // what the edit broke, not what was wrong before
    QString error;
    const QStringList before = call->fresh ? QStringList() : m_source->check(item, nullptr, &error);
    QStringList found = edit.warnings;
    const QStringList after = m_source->check(item, &edit.buffer, &error);
    for (const QString& f: after) {
        if (!before.contains(f) && !found.contains(f)) found << f;
    }
    const bool checked = error.isEmpty();
    error.clear();
    const QString lines = edit.lastLines();
    if (call->name == ASSISTANT_TOOL_CREATE) {
        const int count = edit.after.trimmed().count('\n') + 1;
        call->text = QString("A new document, %1 line%2.").arg(count).arg(count > 1 ? "s" : "");
        if (isDiagram(call->path)) call->text += "\n" + edit.after;
    } else {
        call->text = lines.isEmpty() ? QString("The diagram is laid out anew.") : "The lines changed:\n" + lines;
    }
    call->problems = found.size();
    // an arranged one keeps its places: the boxes are of that edit only
    call->whole = edit.laidOut && !edit.arranged;
    if (!found.isEmpty()) call->text += "\nNew problems:\n" + found.join('\n');
    // a text has no rules to check
    else if (checked && isDiagram(call->path)) call->text += "\nChecked: no new problems.";
    // Check knows the form only, not the likeness: a model that is not asked here leaves it out (EDIT-LLM-35)
    bool picture = false;
    const QList<AssistantItem> context = dialog->context();
    for (const AssistantItem& i: context) picture = picture || (i.kind == AssistantItem::File && AssistantContext::isPicture(i.path));
    if (call->name == ASSISTANT_TOOL_CREATE && picture && isDiagram(call->path) && !edit.arranged) {
        call->text += "\nNo element has `at`. When this is the statechart of the picture, give the boxes of its elements now by `edit` "
            "with the operations `place`, and compare the lines with the picture.";
    } else if (call->name == ASSISTANT_TOOL_CREATE && edit.arranged) {
        call->text += "\nBefore you answer, compare these lines with the picture one by one: for each transition at which end the "
            "arrow is, its event, guard and action; then the states that are missing. Correct what differs by `edit`.";
    }
    if (dialog->mode == AssistantDialog::Direct) {
        if (!(call->fresh ? finishNew(dialog, call, edit, &error) : finish(item, call, edit, &error))) call->text = error;
        return;
    }
    call->result = DocumentEdit::revision(edit.after);
    propose(dialog, call, m_drafts && !call->earlier.isEmpty() ? AssistantCall::Joined : AssistantCall::Replaced);
}

void AssistantTools::propose(AssistantDialog* dialog, AssistantCall* call, AssistantCall::State before)
{
    // one proposal of a document at a time: they are of one revision
    for (AssistantMessage& m: dialog->messages) {
        for (AssistantCall& c: m.calls) {
            if (&c != call && c.state == AssistantCall::Proposed && c.item == call->item && c.path == call->path) c.state = before;
        }
    }
    call->state = AssistantCall::Proposed;
}

bool AssistantTools::newFile(const AssistantDialog& dialog, const QString& name, QString* path, QString* error)
{
    // what no file system or only some of them take; a hidden file or folder is not a document
    static const QRegularExpression bad("[\\x00-\\x1f\\\\:*?\"<>|]|(^|/)\\.[^./]|[. ](/|$)");
    if (folderOf(dialog).isEmpty()) {
        *error = "no document here has a folder: ask the user to save one first";
        return false;
    }
    if (bad.match(name).hasMatch() || !resolve(dialog, name, path)) {
        *error = QString("\"%1\" is not a name inside the folder").arg(name);
        return false;
    }
    if (!isDocumentFile(*path) || (modeForFile(*path) == MODE_HSM && !isDiagram(*path))) {
        *error = QString("\"%1\" is not a document of the editor: a diagram is a .graphml, a text an .md for one").arg(name);
        return false;
    }
    if (QFileInfo(*path).exists() || QFileInfo(*path).isSymLink() || m_source->isOpen(*path)) {
        *error = QString("\"%1\" exists already: change it by `edit`").arg(name);
        return false;
    }
    // the folders that are there: no link leads out
    QFileInfo parent(QFileInfo(*path).absolutePath());
    while (!parent.exists()) parent = QFileInfo(parent.absolutePath());
    const QString top = QDir(folderOf(dialog)).canonicalPath();
    if (!parent.isDir() || !(parent.canonicalFilePath() + "/").startsWith(top.endsWith('/') ? top : top + "/")) {
        *error = QString("\"%1\" is not a name inside the folder").arg(name);
        return false;
    }
    return true;
}

void AssistantTools::create(AssistantDialog* dialog, AssistantCall* call, const QJsonObject& arguments)
{
    AssistantDocument document;
    DocumentEdit edit;
    call->fresh = true;
    const QString name = arguments.value("document").toString();
    AssistantItem item;
    if (newFile(*dialog, name, &item.path, &call->text) && draft(dialog, item, &document, &edit)) {
        call->text = QString("\"%1\" has a draft already: change it by `edit`").arg(name);
        return;
    }
    if (!call->text.isEmpty()) return;
    call->path = item.path;
    call->title = item.title = QDir(folderOf(*dialog)).relativeFilePath(call->path);
    edit = DocumentEdit();
    if (!preview(*dialog, *call, &document, &edit, &call->text)) return;
    decide(dialog, call, item, edit);
}

bool AssistantTools::finishNew(AssistantDialog* dialog, AssistantCall* call, const DocumentEdit& edit, QString* error)
{
    if (!m_source->create(call->path, edit, tr("Assistant: %1").arg(draftName(*call)), error)) return false;
    // the dialog goes on with it
    AssistantItem item;
    item.path = call->path;
    item.title = QFileInfo(call->path).fileName();
    call->item = dialog->addItem(item);
    call->state = AssistantCall::Applied;
    call->outdated = false;
    call->result = DocumentEdit::revision(edit.after);
    return true;
}

bool AssistantTools::finish(const AssistantItem& item, AssistantCall* call, const DocumentEdit& edit, QString* error)
{
    QJsonArray operations;
    const QList<QJsonArray> edits = editsOf(*call);
    for (const QJsonArray& e: edits) {
        for (const QJsonValue& o: e) operations << o;
    }
    const QString kinds = DocumentOperations::title(operations);
    if (!m_source->apply(item, edit, tr("Assistant: %1").arg(kinds), error)) return false;
    call->state = AssistantCall::Applied;
    call->outdated = false;
    call->result = DocumentEdit::revision(edit.after);
    return true;
}

bool AssistantTools::open(const AssistantDialog& dialog, const AssistantCall& call, QString* error)
{
    AssistantItem item;
    if (const AssistantItem* own = call.item ? dialog.item(call.item) : nullptr) item = *own;
    else item.path = call.path;
    return m_source->open(item, error);
}

bool AssistantTools::target(const AssistantDialog& dialog, const AssistantCall& call, AssistantDocument* document,
                            AssistantItem* item, QString* error)
{
    const AssistantItem* own = call.item ? dialog.item(call.item) : nullptr;
    if (own) *item = *own;
    else item->path = call.path;
    if ((call.item && !own) || (item->path.isEmpty() && !item->tab)) {
        *error = "the document is closed";
        return false;
    }
    if (item->title.isEmpty()) item->title = QFileInfo(item->path).fileName();
    if (!m_source->document(*item, document, error)) return false;
    if (!document->locked.isEmpty()) {
        *error = document->locked;
        return false;
    }
    return true;
}

bool AssistantTools::preview(const AssistantDialog& dialog, const AssistantCall& call, AssistantDocument* document,
                             DocumentEdit* edit, QString* error)
{
    AssistantItem item;
    const QList<QJsonArray> edits = editsOf(call);
    if (!call.fresh) {
        if (!target(dialog, call, document, &item, error)) return false;
        if (document->revision() != call.revision) {
            *error = tr("The document was changed after this edit was proposed");
            return false;
        }
        return DocumentOperations::apply(document->content.kind, document->buffer, document->file, edits, isLaidOut(dialog, call), edit, error);
    }
    const QJsonObject first = argumentsOf(call.earlier.value(0, call.arguments));
    if (!newFile(dialog, first.value("document").toString(), &document->file, error)) return false;
    const bool diagram = isDiagram(document->file);
    document->content.kind = diagram ? "diagram" : "text";
    if (diagram == first.contains("text")) {
        *error = diagram ? "a diagram is made by `operations`, not by a text" : "a text document is made by `text`";
        return false;
    }
    if (!diagram && first.value("text").toString().trimmed().isEmpty()) {
        *error = "the text is empty";
        return false;
    }
    return DocumentOperations::apply(document->content.kind, std::string(), document->file, edits, false, edit, error);
}

bool AssistantTools::apply(AssistantDialog* dialog, AssistantCall* call, QString* error)
{
    AssistantDocument document;
    AssistantItem item;
    DocumentEdit edit;
    if (call->fresh) {
        return preview(*dialog, *call, &document, &edit, error) && finishNew(dialog, call, edit, error);
    }
    if (!open(*dialog, *call, error)) return false;
    // the operations again: the places the user moved the elements to since are kept
    if (!preview(*dialog, *call, &document, &edit, error) || !target(*dialog, *call, &document, &item, error)) return false;
    return finish(item, call, edit, error);
}

bool AssistantTools::refresh(AssistantDialog* dialog)
{
    bool changed = false;
    for (AssistantMessage& m: dialog->messages) {
        for (AssistantCall& c: m.calls) {
            if (c.state != AssistantCall::Proposed) continue;
            AssistantDocument document;
            AssistantItem item;
            QString error;
            const bool outdated = c.fresh ? QFileInfo(c.path).exists() || m_source->isOpen(c.path)
                                          : !target(*dialog, c, &document, &item, &error) || document.revision() != c.revision;
            changed = changed || outdated != c.outdated;
            c.outdated = outdated;
        }
    }
    return changed;
}
