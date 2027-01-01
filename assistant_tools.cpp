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
    p.insert("document", field("string", "the name of the new file with its extension, `docs/lift.md`: relative to the folder of the "
                                         "project, without one to that of the first document"));
    p.insert("text", field("string", "the whole text of the document"));
    return schema(p, QStringList() << "document" << "text");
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

QJsonObject argumentsOf(const AssistantCall& call)
{
    return QJsonDocument::fromJson(call.arguments.toUtf8()).object();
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

QList<LlmTool> AssistantTools::tools(AssistantDialog::Mode mode, bool project)
{
    QList<LlmTool> list;
    list << tool(ASSISTANT_TOOL_READ, "The current text of a document with its revision.", documentSchema())
         << tool(TOOL_CHECK, "The problems the editor finds in a document.", documentSchema())
         << tool(TOOL_INTERFACE, "The events and the methods a state machine diagram may use on its platform.", documentSchema());
    if (project) {
        list << tool(TOOL_LIST, "The files of the project by their roles.", schema(QJsonObject(), QStringList()));
    }
    if (mode != AssistantDialog::Ask) {
        list << tool(ASSISTANT_TOOL_EDIT, "Changes a document by a list of operations, described in the instructions.", editSchema())
             << tool(ASSISTANT_TOOL_CREATE, "Makes a new text document: Markdown, a program or a data file, not a diagram.", createSchema());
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
    for (const LlmTool& t: dialog->pluginTools) plugin = plugin || (done && t.name == call->name);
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
        if (m_source->startPlugin(call->name, item, values, done, &error)) call->state = AssistantCall::Running;
        else call->text = error;
        return;
    }
    if (call->name == ASSISTANT_TOOL_EDIT) {
        edit(dialog, call, arguments);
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
        const QStringList findings = m_source->check(item, nullptr, &error);
        if (error.isEmpty()) {
            call->text = findings.isEmpty() ? QString("no problems found") : findings.join('\n');
            call->state = AssistantCall::Done;
        }
    } else {
        const QString text = m_source->programInterface(item, &error);
        if (error.isEmpty()) {
            call->text = text;
            call->state = AssistantCall::Done;
        }
    }
    if (!error.isEmpty()) call->text = error;
}

void AssistantTools::edit(AssistantDialog* dialog, AssistantCall* call, const QJsonObject& arguments)
{
    AssistantDocument document;
    AssistantItem item;
    DocumentEdit edit;
    const QJsonArray operations = operationsOf(arguments);
    call->revision = arguments.value("revision").toString();
    call->title += ": " + DocumentOperations::title(operations);
    if (dialog->mode == AssistantDialog::Direct && !open(*dialog, *call, &call->text)) return;
    if (!target(*dialog, *call, &document, &item, &call->text)) return;
    if (call->revision != document.revision()) {
        call->text = QString("the document is not at the revision \"%1\", it was changed: read it again").arg(call->revision);
        return;
    }
    if (!DocumentOperations::apply(document.content.kind, document.buffer, document.file, operations, &edit, &call->text)) return;
    // what the edit broke, not what was wrong before
    QString error;
    const QStringList before = m_source->check(item, nullptr, &error);
    QStringList found = edit.warnings;
    const QStringList after = m_source->check(item, &edit.buffer, &error);
    for (const QString& f: after) {
        if (!before.contains(f) && !found.contains(f)) found << f;
    }
    call->text = "The lines changed:\n" + edit.lines();
    if (!found.isEmpty()) call->text += "\nNew problems:\n" + found.join('\n');
    if (dialog->mode == AssistantDialog::Direct) {
        if (finish(item, call, edit, &error)) return;
        call->text = error;
        return;
    }
    propose(dialog, call);
}

void AssistantTools::propose(AssistantDialog* dialog, AssistantCall* call)
{
    // one proposal of a document at a time: they are of one revision
    for (AssistantMessage& m: dialog->messages) {
        for (AssistantCall& c: m.calls) {
            if (&c != call && c.state == AssistantCall::Proposed && c.item == call->item && c.path == call->path) {
                c.state = AssistantCall::Replaced;
            }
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
    if (!isDocumentFile(*path) || modeForFile(*path) == MODE_HSM) {
        *error = QString("\"%1\" is not a text document: it needs an extension as .md").arg(name);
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

bool AssistantTools::newText(const AssistantCall& call, AssistantDocument* document, DocumentEdit* edit, QString* error)
{
    document->content.kind = "text";
    document->file = call.path;
    QJsonObject text;
    text.insert("op", "set-text");
    text.insert("text", argumentsOf(call).value("text").toString());
    if (text.value("text").toString().trimmed().isEmpty()) {
        *error = "the text is empty";
        return false;
    }
    return DocumentOperations::apply("text", std::string(), call.path, QJsonArray() << text, edit, error);
}

void AssistantTools::create(AssistantDialog* dialog, AssistantCall* call, const QJsonObject& arguments)
{
    AssistantDocument document;
    DocumentEdit edit;
    QString error;
    if (!newFile(*dialog, arguments.value("document").toString(), &call->path, &call->text)) {
        call->path.clear();
        return;
    }
    call->title = QDir(folderOf(*dialog)).relativeFilePath(call->path);
    if (!newText(*call, &document, &edit, &call->text)) return;
    const int lines = edit.after.trimmed().count('\n') + 1;
    call->text = QString("A new document, %1 line%2.").arg(lines).arg(lines > 1 ? "s" : "");
    if (dialog->mode == AssistantDialog::Direct) {
        if (!finishNew(dialog, call, edit, &error)) call->text = error;
        return;
    }
    propose(dialog, call);
}

bool AssistantTools::finishNew(AssistantDialog* dialog, AssistantCall* call, const DocumentEdit& edit, QString* error)
{
    if (!m_source->create(call->path, edit, tr("Assistant: %1").arg(call->title), error)) return false;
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
    const QString kinds = call->title.section(": ", 1);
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
    if (call.name == ASSISTANT_TOOL_CREATE) {
        QString path;
        return newFile(dialog, argumentsOf(call).value("document").toString(), &path, error) && newText(call, document, edit, error);
    }
    if (!target(dialog, call, document, &item, error)) return false;
    if (document->revision() != call.revision) {
        *error = tr("The document was changed after this edit was proposed");
        return false;
    }
    return DocumentOperations::apply(document->content.kind, document->buffer, document->file,
                                     operationsOf(argumentsOf(call)), edit, error);
}

bool AssistantTools::apply(AssistantDialog* dialog, AssistantCall* call, QString* error)
{
    AssistantDocument document;
    AssistantItem item;
    DocumentEdit edit;
    if (call->name == ASSISTANT_TOOL_CREATE) {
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
            const bool outdated = c.name == ASSISTANT_TOOL_CREATE ? QFileInfo(c.path).exists() || m_source->isOpen(c.path) : !target(*dialog, c, &document, &item, &error) || document.revision() != c.revision;
            changed = changed || outdated != c.outdated;
            c.outdated = outdated;
        }
    }
    return changed;
}
