/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of a document asked for by a language model (docs/ASSISTANT.md, The edits)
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

#include <QCryptographicHash>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QScopedPointer>
#include <algorithm>
#include <set>

#include "arch_edit.h"
#include "assistant_context.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_model.h"
#include "document_operations.h"
#include "text_diff.h"

#define REVISION_LENGTH   8
#define NEAREST_NAMES     3
// a name is near when no more than this part of its letters differs
#define NEAREST_PART      2
#define TITLE_KINDS       3
#define LABEL_MARK        '$'
// left, top, right, bottom
#define BOX_SIDES         4
#define LAY_OUT           "lay-out"

QString DocumentEdit::difference(const QString& before, const QString& after)
{
    const QStringList a = TextDiff::splitLines(before), b = TextDiff::splitLines(after);
    QStringList list;
    const TextDiff::Result diff = TextDiff::diffLines(a, b);
    // of each place the old lines, then the new ones
    for (const TextDiff::Hunk& h: diff.hunks) {
        for (int i = 0; i < h.baseCount; i++) list << "- " + a.at(h.baseLine + i);
        for (int i = 0; i < h.targetCount; i++) list << "+ " + b.at(h.targetLine + i);
    }
    return list.join('\n');
}

QString DocumentEdit::revision(const QString& text)
{
    return QString::fromLatin1(QCryptographicHash::hash(text.trimmed().toUtf8(), QCryptographicHash::Sha1).toHex())
        .left(REVISION_LENGTH);
}

namespace {

int distance(const QString& a, const QString& b)
{
    QVector<int> row(b.size() + 1);
    for (int j = 0; j <= b.size(); j++) row[j] = j;
    for (int i = 1; i <= a.size(); i++) {
        int corner = row.at(0);
        row[0] = i;
        for (int j = 1; j <= b.size(); j++) {
            const int same = corner + (a.at(i - 1) == b.at(j - 1) ? 0 : 1);
            corner = row.at(j);
            row[j] = qMin(same, qMin(row.at(j), row.at(j - 1)) + 1);
        }
    }
    return row.last();
}

#define ARROW " -> "

// a line of the notation or an address made of one (EDIT-LLM-32): the kind before a name is left out, one
// without a name gets its mark: "initial -> Idle / n = 0" is "#initial -> Idle"
QString endAsRead(const QString& text)
{
    static const QStringList kinds = QStringList() << "deep history" << "history" << "initial" << "final" << "terminate"
                                                   << "choice" << "entry point" << "exit point" << "state" << "submachine" << "sm";
    const int cut = text.lastIndexOf("::");
    const QString path = cut < 0 ? QString() : text.left(cut + 2), last = text.mid(path.size()).trimmed();
    for (const QString& k: kinds) {
        if (last == k) return path + "#" + QString(k).replace(' ', '-');
        if (last.startsWith(k + " ")) return path + last.mid(k.size() + 1).section(" of ", 0, 0).trimmed();
    }
    return path + last;
}

QString asRead(const QString& text)
{
    const int arrow = text.indexOf(ARROW);
    if (arrow < 0) return endAsRead(text);
    const QString target = text.mid(arrow + int(sizeof(ARROW)) - 1);
    return endAsRead(text.left(arrow)) + ARROW + endAsRead(target.section(" / ", 0, 0));
}

QString withoutGuard(const QString& transition)
{
    static const QRegularExpression guard("\\s*\\[.*\\](?=.*" ARROW ")");
    return QString(transition).remove(guard);
}

// a reference without the quotes and the paths: Up CALL -> Down
QString bareName(const QString& reference)
{
    QStringList ends = QString(reference).remove('"').split(ARROW);
    for (QString& e: ends) e = e.section("::", -1);
    return ends.join(ARROW);
}

// the fields of one operation; an unknown one is refused, not dropped silently
class Operation {
public:
    explicit Operation(const QJsonObject& object): m_object(object) {}

    QString     name() const { return m_object.value("op").toString(); }
    bool        has(const char* field) const { return m_object.contains(QLatin1String(field)); }
    QString     text(const char* field) const
    {
        const QJsonValue v = m_object.value(QLatin1String(field));
        return v.isDouble() ? QString::number(v.toDouble()) : v.toString();
    }
    // one or a list
    QStringList list(const char* field) const
    {
        const QJsonValue v = m_object.value(QLatin1String(field));
        QStringList l;
        for (const QJsonValue& i: v.toArray()) l << i.toString();
        if (!v.isArray() && !v.toString().isEmpty()) l << v.toString();
        return l;
    }
    // of a list of finite numbers, else empty
    QList<double> numbers(const char* field) const
    {
        QList<double> l;
        const QJsonValue value = m_object.value(QLatin1String(field));
        // some models write the list as a string
        const QJsonArray values = value.isString() ? QJsonDocument::fromJson(value.toString().toUtf8()).array() : value.toArray();
        for (const QJsonValue& v: values) {
            if (!v.isDouble() || !qIsFinite(v.toDouble())) return QList<double>();
            l << v.toDouble();
        }
        return l;
    }
    bool        flag(const char* field) const { return m_object.value(QLatin1String(field)).toBool(); }
    bool        fields(const QStringList& required, const QStringList& allowed, QString* error) const
    {
        for (const QString& f: required) {
            if (m_object.value(f).isUndefined() || m_object.value(f).isNull()) {
                *error = QString("the field \"%1\" is missing").arg(f);
                return false;
            }
        }
        for (const QString& f: m_object.keys()) {
            if (f == "op" || required.contains(f) || allowed.contains(f)) continue;
            *error = QString("no field \"%1\" here, it takes: %2").arg(f, (required + allowed).join(", "));
            return false;
        }
        return true;
    }

private:
    QJsonObject m_object;
};

// a kind of documents: its operations over a copy
class Editor {
public:
    virtual ~Editor() {}
    virtual bool load(const std::string& buffer, QString* error) = 0;
    virtual bool run(const Operation& op, QString* error) = 0;
    // the next edit of a draft begins: its names are of the text as it is now, which is told
    virtual QString next(QString* error) = 0;
    // the end of the edit: the places of the new elements, the checks
    virtual bool finish(DocumentEdit* edit, QString* error) = 0;
    virtual QStringList operations() const = 0;
};

QString contentText(const CyberiadaSMModel& model, QString* error)
{
    AssistantContent content;
    return AssistantContext::encode(*model.rootDocument(), &content, error) ? content.text : QString();
}

QStringList brokenRules(const Cyberiada::Document* document)
{
    QStringList list;
    for (const Cyberiada::SMFinding& f: document->check_sm()) list << QString::fromStdString(f.message);
    for (const Cyberiada::FAFinding& f: document->check_fa()) list << QString::fromStdString(f.message);
    return list;
}

class DiagramEditor: public Editor {
public:
    explicit DiagramEditor(const QString& file, bool anew): m_model(nullptr), m_file(file), m_anew(anew) {}

    QStringList operations() const override
    {
        return QStringList() << "new-state" << "new-pseudostate" << "new-comment" << "new-machine" << "new-transition"
                             << "set-transition" << "set-behaviour" << "delete-behaviour" << "rename" << "move"
                             << "delete" << "set-text" << "set-meta" << LAY_OUT << "place";
    }

    bool load(const std::string& buffer, QString* error) override
    {
        m_model.setBaseFile(m_file);
        m_model.restoreSnapshot(buffer);
        const Cyberiada::LocalDocument* doc = m_model.rootDocument();
        if (!doc) {
            *error = "the document is empty";
            return false;
        }
        if (buffer.empty()) {
            // named as its file until the edit names it
            m_first = QString::fromStdString(m_model.newStateMachine(QFileInfo(m_file).completeBaseName().toStdString())->get_id());
            m_new = m_created = true;
        } else {
            m_before = contentText(m_model, error);
            m_broken = brokenRules(doc);
        }
        m_places = m_anew || !doc->has_geometry();
        collectNames();
        return true;
    }

    QString next(QString* error) override
    {
        m_labels.clear();
        m_first.clear();
        collectNames();
        return contentText(m_model, error);
    }

    void collectNames()
    {
        m_names.clear();
        // the names of the document as it was read stay valid whatever the operations rename
        const Cyberiada::StateMachineList machines = m_model.rootDocument()->get_state_machines();
        for (const Cyberiada::StateMachine* sm: machines) {
            for (const Cyberiada::Element* child: sm->get_children()) collect(child);
        }
        // the machine by its name, when no element of it has the same
        for (const Cyberiada::StateMachine* sm: machines) {
            const QString name = QString::fromStdString(sm->get_name());
            if (!m_names.contains(name)) m_names.insert(name, QString::fromStdString(sm->get_id()));
        }
    }

    bool run(const Operation& op, QString* error) override
    {
        const QString name = op.name();
        if (name == "new-state") return newState(op, error);
        if (name == "new-pseudostate") return newPseudostate(op, error);
        if (name == "new-comment") return newComment(op, error);
        if (name == "new-machine") {
            if (!op.fields(QStringList() << "name", QStringList() << "as", error)) return false;
            Cyberiada::Element* first = m_first.isEmpty() ? nullptr : m_model.idToElement(m_first);
            m_first.clear();
            if (first) {
                const QModelIndex index = m_model.elementToIndex(first);
                return refused(op.text("name").toStdString() == first->get_name() || m_model.updateTitle(index, op.text("name")),
                               "the name is empty", error) && made(first, op, error);
            }
            Cyberiada::StateMachine* sm = m_model.newStateMachine(op.text("name").toStdString());
            return made(sm, op, error);
        }
        if (name == LAY_OUT) {
            m_anew = true;
            return op.fields(QStringList(), QStringList(), error);
        }
        if (name == "new-transition") return newTransition(op, error);
        if (name == "set-transition") return setTransition(op, error);
        if (name == "set-behaviour" || name == "delete-behaviour") return behaviour(op, name == "delete-behaviour", error);
        if (name == "set-meta") {
            if (!op.fields(QStringList() << "name" << "value", QStringList(), error)) return false;
            const QString meta = op.text("name"), value = op.text("value");
            static const QStringList orders = QStringList() << "actionFirst" << "transitionFirst" << "exitFirst";
            static const QStringList flags = QStringList() << "propagate" << "block";
            if ((meta == "transitionOrder" && !orders.contains(value)) || (meta == "eventPropagation" && !flags.contains(value))) {
                *error = QString("%1 takes one of: %2").arg(meta, (meta == "transitionOrder" ? orders : flags).join(", "));
                return false;
            }
            if (meta == "standardVersion" || meta == "geometry" || meta == "type") {
                *error = QString("%1 is not changed by an edit").arg(meta);
                return false;
            }
            if (value.isEmpty()) {
                return refused(m_model.removeMetainformation(m_model.documentIndex(), meta), "this parameter stays", error);
            }
            return refused(m_model.updateMetainformation(m_model.documentIndex(), meta, value), "no such parameter", error);
        }
        if (name == "place") {
            if (!op.fields(QStringList() << "element" << "at", QStringList(), error)) return false;
            const Cyberiada::Element* e = find(op.text("element"), error);
            if (!e || !place(QString::fromStdString(e->get_id()), op, error)) return false;
            if (!m_boxes.contains(QString::fromStdString(e->get_id()))) *error = "\"at\" is [left, top, right, bottom], numbers";
            return error->isEmpty();
        }
        // the rest act on one element
        const char* field = "element";
        if (name == "set-text" && op.has("comment")) field = "comment";
        QStringList required = QStringList() << field, optional;
        if (name == "rename") required << "name";
        if (name == "move") required << "parent";
        if (name == "set-text") required << "text", optional << "on";
        if (!op.fields(required, optional, error)) return false;
        Cyberiada::Element* e = find(op.text(field), error);
        if (!e) return false;
        const QModelIndex index = m_model.elementToIndex(e);
        const QString id = QString::fromStdString(e->get_id());
        if (name == "rename") {
            const QString value = op.text("name");
            if (e->get_type() == Cyberiada::elementTransition) {
                *error = "a transition has no name: set-transition changes it";
                return false;
            }
            touch(id);
            return refused(m_model.updateTitle(index, value),
                           QString("the name \"%1\" is empty or taken by an element of this level").arg(value), error);
        }
        if (name == "move") {
            Cyberiada::Element* parent = find(op.text("parent"), error);
            if (!parent) return false;
            touch(id);
            return refused(m_model.updateParent(index, parent->get_id()),
                           "it is not a parent for this element: a part of it, no state or machine, or it has an element "
                           "that is only one there", error);
        }
        if (name == "delete") {
            touch(QString::fromStdString(e->get_parent() ? e->get_parent()->get_id() : std::string()));
            return refused(m_model.deleteElement(index), "this element is not deleted", error);
        }
        // set-text
        if (!isComment(e)) {
            *error = QString("%1 is not a comment").arg(op.text(field));
            return false;
        }
        touch(id);
        if (!refused(m_model.updateCommentBody(index, op.text("text")), "the text is not allowed in this comment", error)) return false;
        if (!op.has("on")) return true;
        Cyberiada::Comment* comment = static_cast<Cyberiada::Comment*>(m_model.idToElement(id));
        while (!comment->get_subjects().empty()) {
            if (!m_model.deleteCommentSubject(m_model.elementToIndex(comment), 0)) break;
        }
        return attach(id, op.list("on"), error);
    }

    bool finish(DocumentEdit* edit, QString* error) override
    {
        // a document that is drawn gets places for the new elements, the others keep theirs (EDIT-LLM-17);
        // one that is not is laid out as a whole (EDIT-LLM-33)
        const Cyberiada::LocalDocument* doc = m_model.rootDocument();
        const Cyberiada::LayoutRouting routing = Cyberiada::layoutRoutingOrthogonal;
        const bool whole = m_anew || !m_boxes.isEmpty() || (m_created && !doc->has_geometry());
        bool placed = true;
        if (whole && !m_boxes.isEmpty()) placed = m_model.arrangeGeometry(m_boxes, routing, m_new);
        else if (whole) placed = m_model.reconstructGeometry(routing, m_new);
        else if (m_created) placed = m_model.updateGeometry(routing);
        edit->laidOut = whole;
        edit->arranged = whole && !m_boxes.isEmpty();
        if (!placed) {
            *error = "the new elements could not be placed";
            return false;
        }
        bool ok = true;
        edit->buffer = m_model.snapshot(&ok);
        if (!ok) {
            *error = "the changed diagram cannot be written";
            return false;
        }
        edit->before = m_before;
        edit->after = contentText(m_model, error);
        for (const QString& id: m_touched) {
            if (m_model.idToElement(id)) edit->elements << id;
        }
        for (const QString& f: brokenRules(doc)) {
            if (!m_broken.contains(f)) edit->warnings << f;
        }
        return !edit->after.isEmpty();
    }

private:
    static bool isComment(const Cyberiada::Element* e)
    {
        return e->get_type() == Cyberiada::elementComment || e->get_type() == Cyberiada::elementFormalComment;
    }

    void collect(const Cyberiada::Element* e)
    {
        try {
            const QString reference = QString::fromStdString(m_model.rootDocument()->reference_to_element(e));
            m_names.insert(reference, QString::fromStdString(e->get_id()));
        } catch (const Cyberiada::Exception&) {
            // no line of its own in the notation
        }
        if (const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(e)) {
            for (const Cyberiada::Element* child: c->get_children()) collect(child);
        }
    }

    bool refused(bool done, const QString& reason, QString* error)
    {
        if (!done && error->isEmpty()) *error = reason;
        return done;
    }

    void touch(const QString& id)
    {
        if (!id.isEmpty() && !m_touched.contains(id)) m_touched << id;
    }

    void renamed(const QString& id, const QString& to)
    {
        for (QHash<QString, QString>* names: {&m_names, &m_labels}) {
            for (QHash<QString, QString>::iterator i = names->begin(); i != names->end(); ++i) {
                if (i.value() == id) i.value() = to;
            }
        }
        m_touched.removeAll(id);
        touch(to);
    }

    // the new element with its label for the next operations
    bool made(Cyberiada::Element* e, const Operation& op, QString* error)
    {
        if (!e) return refused(false, "the rules of the diagram do not allow this element here", error);
        const QString id = QString::fromStdString(e->get_id());
        m_created = true;
        m_first.clear();
        touch(id);
        if (op.has("as")) m_labels.insert(op.text("as"), id);
        return !op.has("at") || place(id, op, error);
    }

    // where the element is on the picture it is drawn from, a box that is none is left to the layout (EDIT-LLM-35)
    bool place(const QString& id, const Operation& op, QString* error)
    {
        if (!m_places) {
            *error = "\"at\" is for a diagram that has no places yet: leave it out";
            return false;
        }
        const QList<double> box = op.numbers("at");
        if (box.size() != BOX_SIDES) return true;
        m_boxes.insert(id, QRectF(QPointF(box.at(0), box.at(1)), QPointF(box.at(2), box.at(3))).normalized());
        return true;
    }

    // the name as it was read, a label of this edit, then the name as it is now: a name of the
    // start may have gone to another element since
    Cyberiada::Element* find(const QString& reference, QString* error)
    {
        QString text = reference.trimmed();
        if (text.startsWith(LABEL_MARK) && m_labels.contains(text.mid(1))) return m_model.idToElement(m_labels.value(text.mid(1)));
        Cyberiada::Element* e = m_names.contains(text) ? m_model.idToElement(m_names.value(text)) : nullptr;
        if (e) return e;
        if (m_names.contains(text)) {
            *error = QString("%1 is deleted by this edit").arg(reference);
            return nullptr;
        }
        QString reason;
        try {
            e = m_model.rootDocument()->find_element_by_reference(text.toStdString());
        } catch (const Cyberiada::AmbiguousReferenceException&) {
            reason = QString("%1 names several elements: write the path").arg(reference);
        } catch (const Cyberiada::Exception&) {
        }
        // a name with a space is quoted in the notation, and a path is asked for an inner element: one
        // that only this element can mean is taken without them
        if (!e && reason.isEmpty()) {
            const QString bare = QString(text).remove('"');
            QStringList found;
            for (QHash<QString, QString>::const_iterator i = m_names.constBegin(); i != m_names.constEnd(); ++i) {
                const QString name = QString(i.key()).remove('"');
                if (name == bare) found = QStringList() << i.value();
                if (name == bare) break;
                const bool transition = name.contains(ARROW);
                if (transition == bare.contains(ARROW) &&
                    (transition ? bareName(name) == bareName(bare) : name.endsWith("::" + bare))) found << i.value();
            }
            if (found.size() == 1) e = m_model.idToElement(found.first());
            if (found.size() > 1) reason = QString("%1 names several elements: write the path").arg(reference);
        }
        if (!e && reason.isEmpty()) e = findAsRead(text, &reason);
        if (!e && reason.isEmpty()) {
            reason = QString("no element %1").arg(reference);
            const QStringList near = DocumentOperations::nearest(text, m_names.keys());
            if (!near.isEmpty()) reason += ", there is: " + near.join("; ");
        }
        if (!e) *error = reason;
        return e;
    }

    // the line of the text instead of the address, or a transition without its guard (EDIT-LLM-32)
    Cyberiada::Element* findAsRead(const QString& text, QString* reason)
    {
        const QString line = asRead(text).remove('"');
        QStringList found, guarded, ids;
        for (QHash<QString, QString>::const_iterator i = m_names.constBegin(); i != m_names.constEnd(); ++i) {
            const QString name = QString(i.key()).remove('"');
            if (name == line) return m_model.idToElement(i.value());
            const bool transition = name.contains(ARROW);
            if (transition != line.contains(ARROW)) continue;
            if (transition ? bareName(name) == bareName(line) : name.endsWith("::" + line)) found << i.value();
            if (transition && !line.contains('[') && bareName(withoutGuard(name)) == bareName(line)) {
                guarded << i.key();
                ids << i.value();
            }
        }
        // one this edit made
        if (found.isEmpty() && guarded.isEmpty()) {
            try {
                return m_model.rootDocument()->find_element_by_reference(asRead(text).toStdString());
            } catch (const Cyberiada::Exception&) {
                return nullptr;
            }
        }
        if (found.isEmpty() && guarded.size() > 1) {
            guarded.sort();
            *reason = QString("%1 is one of several, write the guard: %2").arg(text, guarded.join("; "));
            return nullptr;
        }
        if (found.isEmpty()) found = ids;
        if (found.size() > 1) *reason = QString("%1 names several elements: write the path").arg(text);
        return found.size() == 1 ? m_model.idToElement(found.first()) : nullptr;
    }

    Cyberiada::ElementCollection* parentOf(const Operation& op, QString* error)
    {
        Cyberiada::Element* e = nullptr;
        if (op.has("parent")) {
            e = find(op.text("parent"), error);
            if (!e) return nullptr;
        } else {
            Cyberiada::StateMachineList machines = m_model.rootDocument()->get_state_machines();
            if (machines.size() != 1) {
                *error = "the document has several state machines: the field \"parent\" is needed";
                return nullptr;
            }
            e = machines.front();
        }
        Cyberiada::ElementCollection* c = dynamic_cast<Cyberiada::ElementCollection*>(e);
        if (!c || isComment(e)) *error = QString("%1 holds no elements").arg(op.text("parent"));
        return isComment(e) ? nullptr : c;
    }

    bool newState(const Operation& op, QString* error)
    {
        if (!op.fields(QStringList() << "name", QStringList() << "parent" << "entry" << "exit" << "of" << "as" << "at", error)) return false;
        Cyberiada::ElementCollection* parent = parentOf(op, error);
        if (!parent) return false;
        const QString name = op.text("name");
        for (const Cyberiada::Element* e: parent->get_children()) {
            if (e->get_name() == name.toStdString() && !name.isEmpty() && dynamic_cast<const Cyberiada::ElementCollection*>(e)) {
                *error = QString("%1 is already there").arg(name);
                return false;
            }
        }
        if (name.trimmed().isEmpty()) {
            *error = "a state needs a name";
            return false;
        }
        if (op.has("of")) {
            Cyberiada::Element* machine = find(op.text("of"), error);
            if (!machine) return false;
            Cyberiada::SubmachineState* s = m_model.newSubmachineState(parent, machine->get_id());
            if (!made(s, op, error)) return false;
            return refused(m_model.updateTitle(m_model.elementToIndex(s), name), "the name is taken", error);
        }
        Cyberiada::State* s = m_model.newState(parent, name.toStdString());
        if (!made(s, op, error)) return false;
        const QModelIndex index = m_model.elementToIndex(s);
        if (!op.text("entry").isEmpty() &&
            !refused(m_model.newAction(index, Cyberiada::actionEntry, QString(), QString(), op.text("entry")), "the entry action", error)) {
            return false;
        }
        return op.text("exit").isEmpty() ||
            refused(m_model.newAction(index, Cyberiada::actionExit, QString(), QString(), op.text("exit")), "the exit action", error);
    }

    bool newPseudostate(const Operation& op, QString* error)
    {
        if (!op.fields(QStringList() << "kind", QStringList() << "parent" << "name" << "as" << "at", error)) return false;
        Cyberiada::ElementCollection* parent = parentOf(op, error);
        if (!parent) return false;
        const QString kind = op.text("kind");
        Cyberiada::ElementType type = Cyberiada::elementRoot;
        Cyberiada::Element* e = nullptr;
        if (kind == "initial") type = Cyberiada::elementInitial;
        else if (kind == "history") type = Cyberiada::elementShallowHistory;
        else if (kind == "deep-history") type = Cyberiada::elementDeepHistory;
        for (const Cyberiada::Element* c: parent->get_children()) {
            if (type == Cyberiada::elementRoot || c->get_type() != type) continue;
            *error = QString("there is one %1 already, only one is allowed on a level").arg(kind);
            return false;
        }
        if (kind == "initial") e = m_model.newInitial(parent);
        else if (kind == "final") e = m_model.newFinal(parent);
        else if (kind == "terminate") e = m_model.newTerminate(parent);
        else if (kind == "choice") e = m_model.newChoice(parent);
        else if (kind == "history") e = m_model.newShallowHistory(parent);
        else if (kind == "deep-history") e = m_model.newDeepHistory(parent);
        else if (kind == "entry-point") e = m_model.newEntryPoint(parent);
        else if (kind == "exit-point") e = m_model.newExitPoint(parent);
        else {
            *error = "kind is one of: initial, final, terminate, choice, history, deep-history, entry-point, exit-point";
            return false;
        }
        if (!made(e, op, error)) return false;
        return op.text("name").isEmpty() ||
            refused(m_model.updateTitle(m_model.elementToIndex(e), op.text("name")), "the name is not allowed", error);
    }

    bool newComment(const Operation& op, QString* error)
    {
        if (!op.fields(QStringList() << "text", QStringList() << "parent" << "on" << "as" << "at", error)) return false;
        Cyberiada::ElementCollection* parent = parentOf(op, error);
        if (!parent) return false;
        Cyberiada::Comment* c = m_model.newComment(parent, op.text("text").toStdString());
        return made(c, op, error) && attach(QString::fromStdString(c->get_id()), op.list("on"), error);
    }

    bool attach(const QString& comment, const QStringList& subjects, QString* error)
    {
        for (const QString& s: subjects) {
            Cyberiada::Element* target = find(s, error);
            if (!target) return false;
            const QModelIndex index = m_model.elementToIndex(m_model.idToElement(comment));
            if (!refused(m_model.newCommentSubject(index, target, Cyberiada::commentSubjectElement, QString()),
                         QString("%1 cannot be the subject of this comment").arg(s), error)) return false;
        }
        return true;
    }

    static bool propagation(const Operation& op, Cyberiada::EventPropagation* value, QString* error)
    {
        if (!op.has("flag")) return true;
        const QString flag = op.text("flag");
        if (flag.isEmpty()) *value = Cyberiada::eventPropagationNone;
        else if (flag == "propagate") *value = Cyberiada::eventPropagationPropagate;
        else if (flag == "block") *value = Cyberiada::eventPropagationBlock;
        else {
            *error = "flag is propagate, block or empty";
            return false;
        }
        return true;
    }

    // else in the guard of a choice is written with or without the brackets
    static QString guardText(const Operation& op)
    {
        QString g = op.text("guard").trimmed();
        if (g.startsWith('[') && g.endsWith(']')) g = g.mid(1, g.size() - 2).trimmed();
        return g;
    }

    bool newTransition(const Operation& op, QString* error)
    {
        if (!op.fields(QStringList() << "source" << "target", QStringList() << "event" << "guard" << "action" << "flag" << "as", error)) {
            return false;
        }
        Cyberiada::Element* source = find(op.text("source"), error);
        Cyberiada::Element* target = source ? find(op.text("target"), error) : nullptr;
        if (!target) return false;
        Cyberiada::EventPropagation flag = Cyberiada::eventPropagationNone;
        if (!propagation(op, &flag, error)) return false;
        const bool choice = source->get_type() == Cyberiada::elementChoice;
        if (choice && (guardText(op).isEmpty() || !op.text("event").isEmpty() || !op.text("action").isEmpty())) {
            *error = "a transition from a choice has a guard or else, no event and no action";
            return false;
        }
        const Cyberiada::Action action(op.text("event").trimmed().toStdString(), guardText(op).toStdString(),
                                       op.text("action").toStdString(), flag);
        Cyberiada::Transition* t = m_model.newTransition(m_model.rootDocument()->get_parent_sm(source), Cyberiada::transitionExternal,
                                                         source, target, action);
        if (!t && error->isEmpty()) {
            *error = "not allowed: the ends are in different state machines, the source has its only transition already, or the "
                     "event is not a name";
        }
        return made(t, op, error);
    }

    bool setTransition(const Operation& op, QString* error)
    {
        if (!op.fields(QStringList() << "transition", QStringList() << "source" << "target" << "event" << "guard" << "action" << "flag", error)) {
            return false;
        }
        Cyberiada::Element* e = find(op.text("transition"), error);
        if (!e) return false;
        if (e->get_type() != Cyberiada::elementTransition) {
            *error = QString("%1 is not a transition").arg(op.text("transition"));
            return false;
        }
        Cyberiada::Transition* t = static_cast<Cyberiada::Transition*>(e);
        const QString id = QString::fromStdString(t->get_id());
        touch(id);
        if (op.has("source") || op.has("target")) {
            Cyberiada::Element* source = op.has("source") ? find(op.text("source"), error)
                                                          : m_model.idToElement(t->source_element_id().c_str());
            Cyberiada::Element* target = !source ? nullptr : op.has("target") ? find(op.text("target"), error)
                                                                              : m_model.idToElement(t->target_element_id().c_str());
            if (!target) return false;
            if (op.has("source") && (source->get_type() == Cyberiada::elementInitial || source->get_type() == Cyberiada::elementEntryPoint)) {
                // the rule of a new transition (EDIT-SEM-2)
                for (const Cyberiada::Transition* other: m_model.rootDocument()->get_parent_sm(source)->get_transitions()) {
                    if (other == t || other->source_element_id() != source->get_id()) continue;
                    *error = QString("%1 has its only transition already").arg(op.text("source"));
                    return false;
                }
            }
            if (!refused(m_model.updateGeometry(m_model.elementToIndex(t), source->get_id(), target->get_id()),
                         "the transition cannot have these ends", error)) return false;
            // the id is made of the ends; the line is laid anew between them
            renamed(id, QString::fromStdString(t->get_id()));
            t->clean_geometry();
            m_created = true;
        }
        if (!op.has("event") && !op.has("guard") && !op.has("action") && !op.has("flag")) return true;
        const Cyberiada::Action old = t->get_action();
        Cyberiada::EventPropagation flag = old.get_propagation();
        if (!propagation(op, &flag, error)) return false;
        const QString event = op.has("event") ? op.text("event").trimmed() : QString::fromStdString(old.get_trigger());
        const QString guard = op.has("guard") ? guardText(op) : QString::fromStdString(old.get_guard());
        const QString action = op.has("action") ? op.text("action") : QString::fromStdString(old.get_behavior());
        const QModelIndex index = m_model.elementToIndex(t);
        if (event.isEmpty() && guard.isEmpty() && action.trimmed().isEmpty()) {
            return !t->has_action() || refused(m_model.deleteAction(index), "the text of the transition stays", error);
        }
        if (!refused(m_model.updateAction(index, -1, event, guard, action),
                     "not allowed: the event is not a name, or a transition from a choice has more than a guard", error)) return false;
        const Cyberiada::Action now = t->get_action();
        t->get_action().update(now.get_trigger(), now.get_guard(), now.get_behavior(), flag);
        return true;
    }

    bool behaviour(const Operation& op, bool remove, QString* error)
    {
        QStringList required = QStringList() << "element" << "event";
        if (!remove) required << "action";
        if (!op.fields(required, remove ? QStringList() << "guard" : QStringList() << "guard" << "flag", error)) return false;
        Cyberiada::Element* e = find(op.text("element"), error);
        if (!e) return false;
        if (e->get_type() != Cyberiada::elementSimpleState && e->get_type() != Cyberiada::elementCompositeState) {
            *error = QString("%1 is not a state: only a state has a behaviour").arg(op.text("element"));
            return false;
        }
        Cyberiada::State* s = static_cast<Cyberiada::State*>(e);
        const QModelIndex index = m_model.elementToIndex(e);
        const QString event = op.text("event").trimmed(), guard = guardText(op);
        const Cyberiada::ActionType type = event == "entry" ? Cyberiada::actionEntry : event == "exit" ? Cyberiada::actionExit
                                                                                                       : Cyberiada::actionTransition;
        int found = -1, count = 0;
        const std::vector<Cyberiada::Action>& actions = s->get_actions();
        for (size_t i = 0; i < actions.size(); i++) {
            const Cyberiada::Action& a = actions.at(i);
            if (a.get_type() != type) continue;
            if (type == Cyberiada::actionTransition && a.get_trigger() != event.toStdString()) continue;
            // a guard not told is any, when there is one such reaction
            if (type == Cyberiada::actionTransition && op.has("guard") && a.get_guard() != guard.toStdString()) continue;
            if (found < 0) found = int(i);
            count++;
        }
        touch(QString::fromStdString(e->get_id()));
        if (count > 1) {
            *error = QString("%1 has several reactions to %2: the field \"guard\" tells them apart").arg(op.text("element"), event);
            return false;
        }
        if (remove) {
            if (found < 0) *error = QString("%1 has no %2").arg(op.text("element"), event);
            return found >= 0 && refused(m_model.deleteAction(index, found), "the behaviour stays", error);
        }
        Cyberiada::EventPropagation flag = found < 0 ? Cyberiada::eventPropagationNone : actions.at(size_t(found)).get_propagation();
        if (!propagation(op, &flag, error)) return false;
        const QString action = op.text("action");
        const QString oldGuard = found < 0 ? guard : QString::fromStdString(actions.at(size_t(found)).get_guard());
        if (!refused(found < 0 ? m_model.newAction(index, type, type == Cyberiada::actionTransition ? event : QString(), guard, action)
                               : m_model.updateAction(index, found, event, oldGuard, action),
                     QString("\"%1\" is not a name of an event").arg(event), error)) return false;
        if (type != Cyberiada::actionTransition || action.trimmed() == "defer") return true;
        Cyberiada::Action& a = found < 0 ? s->get_actions().back() : s->get_actions().at(size_t(found));
        const Cyberiada::Action now = a;
        a.update(now.get_trigger(), now.get_guard(), now.get_behavior(), flag);
        return true;
    }

    CyberiadaSMModel        m_model;
    QString                 m_file;
    QString                 m_before;
    QStringList             m_broken;
    QHash<QString, QString> m_names;     // the references of the start to the ids
    QHash<QString, QString> m_labels;
    QStringList             m_touched;
    QMap<QString, QRectF>   m_boxes;     // of the new elements on a picture
    QString                 m_first;     // the machine of a new diagram, not named by the edit yet
    bool                    m_created = false;
    bool                    m_new = false;
    bool                    m_places = false;   // no element had a place
    bool                    m_anew;
};

class ArchitectureEditor: public Editor {
public:
    explicit ArchitectureEditor(const QString& file): m_model(nullptr), m_file(file) {}

    QStringList operations() const override
    {
        return QStringList() << "new-element" << "new-part" << "new-wire" << "rewire" << "set-parameter" << "set-title"
                             << "set-run" << "rename" << "delete" << "new-comment" << "set-text";
    }

    bool load(const std::string& buffer, QString* error) override
    {
        m_model.setBaseFile(m_file);
        m_model.restoreSnapshot(buffer);
        if (!m_model.rootDocument() || !m_model.isArchitecture()) {
            *error = "the document is not an architecture";
            return false;
        }
        m_before = contentText(m_model, error);
        m_broken = broken();
        return true;
    }

    QString next(QString* error) override { return contentText(m_model, error); }

    bool run(const Operation& op, QString* error) override
    {
        ArchEditor editor(&m_model, ArchElementItem::metrics());
        const QString name = op.name(), element = op.text("element");
        const QStringList none;
        if (name == "new-element") {
            if (!op.fields(QStringList() << "type" << "name", none, error)) return false;
            return touched(op.text("name"), editor.newElement(op.text("type"), op.text("name"), nullptr, error));
        }
        if (name == "new-part") {
            if (!op.fields(QStringList() << "board" << "type", QStringList() << "name" << "pin", error)) return false;
            BoardPart part;
            part.type = op.text("type");
            part.id = op.text("name");
            if (!op.text("pin").isEmpty()) part.values << qMakePair(QString(BoardPart::PIN), op.text("pin"));
            return touched(op.text("board"), editor.newPart(op.text("board"), part, error));
        }
        if (name == "new-wire") {
            if (!op.fields(QStringList() << "source" << "target", none, error)) return false;
            ArchWireEnd from, to;
            return end(op.text("source"), &from, error) && end(op.text("target"), &to, error) &&
                editor.newWire(from, to, QPolygonF(), error);
        }
        if (name == "rewire") {
            if (!op.fields(QStringList() << "element", QStringList() << "source" << "target", error)) return false;
            if (op.has("source") == op.has("target")) {
                *error = "rewire takes a new source or a new target";
                return false;
            }
            ArchWireEnd to;
            return end(op.text(op.has("source") ? "source" : "target"), &to, error) &&
                touched(element, editor.rewire(element, op.has("source"), to, error));
        }
        if (name == "set-parameter") {
            if (!op.fields(QStringList() << "element" << "name" << "value", none, error)) return false;
            return touched(element, editor.setParameter(element, op.text("name"), op.text("value"), error));
        }
        if (name == "set-title" || name == "set-run") {
            if (!op.fields(QStringList() << "element" << "text", none, error)) return false;
            return touched(element, name == "set-title" ? editor.setTitle(element, op.text("text"), error)
                                                        : editor.setRun(element, op.text("text"), error));
        }
        if (name == "rename") {
            if (!op.fields(QStringList() << "element" << "name", none, error)) return false;
            return touched(op.text("name"), editor.renameElement(element, op.text("name"), error));
        }
        if (name == "delete") return op.fields(QStringList() << "element", none, error) && editor.remove(element, error);
        if (name == "new-comment") {
            QString id;
            const bool done = op.fields(QStringList() << "text", none, error) &&
                editor.newComment(QPointF(), op.text("text"), error, &id);
            return touched(id, done);
        }
        // set-text
        if (!op.fields(QStringList() << "element" << "text", none, error)) return false;
        Cyberiada::Element* e = m_model.idToElement(element);
        const bool comment = e && (e->get_type() == Cyberiada::elementComment || e->get_type() == Cyberiada::elementFormalComment);
        if (!comment || !m_model.updateCommentBody(m_model.elementToIndex(e), op.text("text"))) {
            *error = QString("%1 is not a comment with such a text").arg(element);
            return false;
        }
        return touched(element, true);
    }

    bool finish(DocumentEdit* edit, QString* error) override
    {
        bool ok = true;
        edit->buffer = m_model.snapshot(&ok);
        edit->before = m_before;
        edit->after = contentText(m_model, error);
        for (const QString& id: m_touched) {
            if (m_model.idToElement(id)) edit->elements << id;
        }
        for (const QString& f: broken()) {
            if (!m_broken.contains(f)) edit->warnings << f;
        }
        if (!ok) *error = "the changed architecture cannot be written";
        return ok && !edit->after.isEmpty();
    }

private:
    QStringList broken() const
    {
        QStringList list;
        for (const Cyberiada::ArchFinding& f: static_cast<const Cyberiada::Document*>(m_model.rootDocument())->check_arch()) {
            list << QString::fromStdString(f.message);
        }
        return list;
    }

    static bool end(const QString& text, ArchWireEnd* e, QString* error)
    {
        if (ArchWireEnd::parse(text, e) && !e->atPoint) return true;
        *error = QString("%1 is not <element>.<port> nor a junction").arg(text);
        return false;
    }

    bool touched(const QString& id, bool done)
    {
        if (done && !id.isEmpty() && !m_touched.contains(id)) m_touched << id;
        return done;
    }

    CyberiadaSMModel m_model;
    QString          m_file;
    QString          m_before;
    QStringList      m_broken;
    QStringList      m_touched;
};

class TextEditor: public Editor {
public:
    explicit TextEditor(const QString& file): m_file(file) {}

    QStringList operations() const override { return QStringList() << "replace" << "insert" << "set-text"; }

    QString next(QString*) override { return m_text; }

    bool load(const std::string& buffer, QString*) override
    {
        m_before = m_text = QString::fromUtf8(buffer.data(), int(buffer.size()));
        return true;
    }

    bool run(const Operation& op, QString* error) override
    {
        const QString name = op.name();
        if (name == "set-text") {
            if (!op.fields(QStringList() << "text", QStringList(), error)) return false;
            m_text = op.text("text");
            return true;
        }
        if (name == "insert") {
            if (!op.fields(QStringList() << "text", QStringList() << "after", error)) return false;
            QString text = op.text("text");
            if (!text.endsWith('\n')) text += '\n';
            if (op.text("after").isEmpty()) {
                m_text.prepend(text);
                return true;
            }
            int at = place(op.text("after"), error);
            if (at < 0) return false;
            // after the whole line
            at = m_text.indexOf('\n', at + op.text("after").size() - (op.text("after").endsWith('\n') ? 1 : 0));
            if (at < 0) {
                m_text += '\n';
                at = m_text.size() - 1;
            }
            m_text.insert(at + 1, text);
            return true;
        }
        if (!op.fields(QStringList() << "old" << "new", QStringList() << "all", error)) return false;
        const QString old = op.text("old");
        if (op.flag("all") && !old.isEmpty() && m_text.contains(old)) {
            m_text.replace(old, op.text("new"));
            return true;
        }
        const int at = place(old, error);
        if (at < 0) return false;
        m_text.replace(at, old.size(), op.text("new"));
        return true;
    }

    bool finish(DocumentEdit* edit, QString* error) override
    {
        if (QFileInfo(m_file).suffix().toLower() == "json") {
            QJsonParseError before, after;
            QJsonDocument::fromJson(m_before.toUtf8(), &before);
            QJsonDocument::fromJson(m_text.toUtf8(), &after);
            if (before.error == QJsonParseError::NoError && after.error != QJsonParseError::NoError) {
                *error = QString("the result is not JSON: %1, near \"%2\"").arg(after.errorString(), QString::fromUtf8(
                    m_text.toUtf8().mid(qMax(0, after.offset - 20), 40)).simplified());
                return false;
            }
        }
        const QByteArray bytes = m_text.toUtf8();
        edit->buffer = std::string(bytes.constData(), size_t(bytes.size()));
        edit->before = m_before;
        edit->after = m_text;
        return true;
    }

private:
    int place(const QString& text, QString* error) const
    {
        const int at = text.isEmpty() ? -1 : m_text.indexOf(text);
        if (at < 0) *error = "the text to change is not in the document: \"" + text.left(80) + "\"";
        else if (m_text.indexOf(text, at + 1) >= 0) *error = "the text to change is there more than once: write more of it";
        else return at;
        return -1;
    }

    QString m_file;
    QString m_before;
    QString m_text;
};

} // namespace

QStringList DocumentOperations::nearest(const QString& name, const QStringList& names)
{
    QList<QPair<int, QString>> found;
    // the last part is what is mistyped, or the path before it
    const QString last = bareName(name).toLower();
    for (const QString& n: names) {
        if (n.contains(ARROW) != name.contains(ARROW)) continue;
        const int d = distance(last, bareName(n).toLower());
        if (d <= qMax(1, last.size() / NEAREST_PART)) found << qMakePair(d, n);
    }
    std::sort(found.begin(), found.end());
    QStringList list;
    for (int i = 0; i < found.size() && i < NEAREST_NAMES; i++) list << found.at(i).second;
    return list;
}

QString DocumentOperations::title(const QJsonArray& operations)
{
    QStringList kinds;
    for (const QJsonValue& o: operations) {
        const QString kind = o.toObject().value("op").toString();
        if (!kinds.contains(kind)) kinds << kind;
    }
    QString text = QStringList(kinds.mid(0, TITLE_KINDS)).join(", ");
    if (kinds.size() > TITLE_KINDS) text += " ...";
    return text;
}

bool DocumentOperations::apply(const QString& kind, const std::string& buffer, const QString& file,
                               const QList<QJsonArray>& edits, bool anew, DocumentEdit* edit, QString* error)
{
    QScopedPointer<Editor> editor;
    error->clear();
    if (kind == "diagram") editor.reset(new DiagramEditor(file, anew));
    else if (kind == "architecture") editor.reset(new ArchitectureEditor(file));
    else if (kind == "text") editor.reset(new TextEditor(file));
    if (!editor) {
        *error = QString("a document of the kind %1 is not edited").arg(kind);
        return false;
    }
    for (const QJsonArray& operations: edits) {
        if (!operations.isEmpty()) continue;
        *error = "no operations";
        return false;
    }
    QString between;
    try {
        if (!editor->load(buffer, error)) return false;
        for (int n = 0; n < edits.size(); n++) {
            const QJsonArray& operations = edits.at(n);
            if (n > 0) between = editor->next(error);
            for (int i = 0; i < operations.size(); i++) {
                const Operation op(operations.at(i).toObject());
                QString reason;
                bool done = false;
                if (!editor->operations().contains(op.name())) {
                    reason = QString("a %1 has no such operation, it has: %2").arg(kind, editor->operations().join(", "));
                } else {
                    try {
                        done = editor->run(op, &reason);
                    } catch (const Cyberiada::Exception& e) {
                        reason = QString::fromStdString(e.str());
                    }
                }
                if (done) continue;
                *error = QString("operation %1 (%2): %3. Nothing was changed.").arg(i + 1).arg(op.name(), reason);
                return false;
            }
        }
        if (!editor->finish(edit, error)) {
            if (error->isEmpty()) *error = "the changed document cannot be written";
            return false;
        }
    } catch (const Cyberiada::Exception& e) {
        *error = QString::fromStdString(e.str());
        return false;
    }
    edit->between = edits.size() > 1 ? between : edit->before;
    bool same = edits.size() > 1 && between == edit->after;
    for (const QJsonValue& o: edits.last()) {
        const QString op = o.toObject().value("op").toString();
        same = same && op != LAY_OUT && op != "place";
    }
    if (same || !edit->changes()) {
        *error = "the operations change nothing";
        *edit = DocumentEdit();
        return false;
    }
    return true;
}
