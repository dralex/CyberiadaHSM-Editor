/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The edits of the events of a program and of its names of them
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


#include <QPair>
#include <QVector>

#include "program_edit.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_model.h"
#include "program_code.h"
#include "program_events.h"
#include "project_checks.h"

namespace {

const char* const ALIASES_ID = "aliases";
const char* const ALIASES_BODY = "type/ aliases";
const char PARAMETERS = '(';

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

bool isState(const Cyberiada::Element* element)
{
    return element->get_type() == Cyberiada::elementSimpleState || element->get_type() == Cyberiada::elementCompositeState;
}

// the actions with the trigger: the element, the index of the action
void collectTriggers(const Cyberiada::ElementCollection* parent, const QString& event, QVector<QPair<QString, int>>* found)
{
    for (const Cyberiada::Element* e : parent->get_children()) {
        if (e->get_type() == Cyberiada::elementTransition) {
            const Cyberiada::Action& a = static_cast<const Cyberiada::Transition*>(e)->get_action();
            if (ProgramCode::eventName(str(a.get_trigger())) == event) *found << qMakePair(str(e->get_id()), 0);
        } else if (isState(e)) {
            const Cyberiada::State* state = static_cast<const Cyberiada::State*>(e);
            for (size_t i = 0; i < state->get_actions().size(); i++) {
                const QString trigger = ProgramCode::eventName(str(state->get_actions().at(i).get_trigger()));
                if (trigger == event) *found << qMakePair(str(e->get_id()), int(i));
            }
            collectTriggers(state, event, found);
        }
    }
}

// under the last component of the machine; none when its components have no geometry
Cyberiada::Rect nextPlace(const Cyberiada::StateMachine* machine)
{
    Cyberiada::Rect place;
    for (const Cyberiada::Element* e : machine->get_children()) {
        if (!CyberiadaSMModel::isComponentComment(e)) continue;
        const Cyberiada::Comment* comment = static_cast<const Cyberiada::Comment*>(e);
        if (comment->has_geometry()) place = comment->get_geometry_rect();
    }
    if (place.valid) place.y += place.height + GRID_SPACING_DEFAULT;
    return place;
}

// one undo step for an edit of several calls of the model
class Step {
public:
    Step(CyberiadaSMModel* model, const QString& text): model(model) { model->beginUndoStep(text); }
    ~Step() { model->endUndoStep(); }
    Step(const Step&) = delete;
    Step& operator=(const Step&) = delete;
private:
    CyberiadaSMModel* model;
};

} // namespace

ProgramEdit::ProgramEdit(CyberiadaSMModel* model, const PlatformDescription& platform, const Cyberiada::ID& machine):
    model(model), platform(platform), machine(machine)
{
}

Cyberiada::ID ProgramEdit::machineOf(const CyberiadaSMModel* model, const Cyberiada::Element* element)
{
    for (; element; element = element->get_parent()) {
        if (element->get_type() == Cyberiada::elementSM) return element->get_id();
    }
    const Cyberiada::LocalDocument* document = model->rootDocument();
    const Cyberiada::ConstStateMachineList machines = document ? document->get_state_machines()
                                                               : Cyberiada::ConstStateMachineList();
    return machines.empty() ? Cyberiada::ID() : machines.front()->get_id();
}

QString ProgramEdit::componentTitle(const QString& id)
{
    return QString(CYBERIADA_COMPONENT_NODE_TITLE) + " " + id;
}

bool ProgramEdit::newComponent(CyberiadaSMModel* model, const Cyberiada::ID& machine, const QString& id, const QString& body)
{
    return newFormalComment(model, machine, componentTitle(id), body);
}

bool ProgramEdit::newFormalComment(CyberiadaSMModel* model, const Cyberiada::ID& machine, const QString& title,
                                   const QString& body)
{
    Cyberiada::Element* element = model->idToElement(str(machine));
    if (!element || element->get_type() != Cyberiada::elementSM) return false;
    Cyberiada::StateMachine* parent = static_cast<Cyberiada::StateMachine*>(element);
    Cyberiada::Comment* comment = model->newFormalComment(parent, body.toStdString(), nextPlace(parent));
    return comment && model->updateTitle(model->elementToIndex(comment), title);
}

bool ProgramEdit::appendToSection(CyberiadaSMModel* model, const Cyberiada::ID& machine, const QString& title,
                                  const QString& line)
{
    Cyberiada::Element* element = model->idToElement(str(machine));
    if (!element || element->get_type() != Cyberiada::elementSM) return false;
    for (Cyberiada::Element* e : static_cast<Cyberiada::StateMachine*>(element)->get_children()) {
        // the names of the hsmd conventions: the case does not matter
        if (e->get_type() != Cyberiada::elementFormalComment || str(e->get_name()).trimmed().compare(title, Qt::CaseInsensitive)) {
            continue;
        }
        QString body = str(static_cast<Cyberiada::Comment*>(e)->get_body());
        while (!body.isEmpty() && body.at(body.size() - 1).isSpace()) body.chop(1);
        return model->updateCommentBody(model->elementToIndex(e), body.isEmpty() ? line : body + "\n" + line);
    }
    return newFormalComment(model, machine, title, line);
}

Cyberiada::StateMachine* ProgramEdit::stateMachine() const
{
    Cyberiada::Element* element = model->idToElement(str(machine));
    return element && element->get_type() == Cyberiada::elementSM ? static_cast<Cyberiada::StateMachine*>(element) : nullptr;
}

Cyberiada::Comment* ProgramEdit::aliasComment(const QString& name, bool any) const
{
    for (const ProgramComponent& c : ExecutionContext::components(stateMachine())) {
        if (!ExecutionContext::isAliases(c.type)) continue;
        bool has = any;
        for (const QPair<QString, QString>& value : c.values) has = has || value.first == name;
        if (has) return static_cast<Cyberiada::Comment*>(model->idToElement(c.element));
    }
    return nullptr;
}

QString ProgramEdit::eventOf(const QString& alias) const
{
    for (const QPair<QString, QString>& a : ExecutionContext::aliases(stateMachine())) {
        if (a.first == alias) return a.second;
    }
    return QString();
}

bool ProgramEdit::editable(QString* error) const
{
    if (stateMachine() && !model->machineReadOnly()) return true;
    *error = tr("the document is read-only");
    return false;
}

QString ProgramEdit::eventProblem(const QString& event, const QString& alias) const
{
    const ProgramEvents events(platform, stateMachine());
    if (ProgramEvents::eventsOf(event).size() != 1 || ProgramEvents::isSpecial(event)) {
        return tr("the alias '%1' names one event").arg(alias);
    }
    if (event == alias || !eventOf(event).isEmpty()) return tr("'%1' is the alias of an alias, '%2'").arg(alias, event);
    // without a description nothing is known of the events
    return platform.readable ? ProjectChecks::eventProblem(events, event) : QString();
}

bool ProgramEdit::updateBody(Cyberiada::Comment* comment, const QString& body)
{
    return model->updateCommentBody(model->elementToIndex(comment), body);
}

bool ProgramEdit::replaceTriggers(const QString& event, const QString& newEvent)
{
    QVector<QPair<QString, int>> found;
    collectTriggers(stateMachine(), event, &found);
    bool done = true;
    for (const QPair<QString, int>& use : found) {
        const Cyberiada::Element* element = model->idToElement(use.first);
        const Cyberiada::Action& action = isState(element) ?
            static_cast<const Cyberiada::State*>(element)->get_actions().at(size_t(use.second)) :
            static_cast<const Cyberiada::Transition*>(element)->get_action();
        // the parameters of the event stay
        const QString trigger = str(action.get_trigger());
        const int parameters = trigger.indexOf(PARAMETERS);
        const QString rest = parameters < 0 ? QString() : trigger.mid(parameters);
        done = model->updateTrigger(model->elementToIndex(element), use.second, newEvent + rest) && done;
    }
    return done;
}

bool ProgramEdit::insertEvent(Cyberiada::Element* element, const QString& name, QString* error)
{
    if (!editable(error)) return false;
    if (element && element->get_type() == Cyberiada::elementTransition) {
        if (model->updateTrigger(model->elementToIndex(element), 0, name)) return true;
        const Cyberiada::Element* source =
            model->idToElement(str(static_cast<const Cyberiada::Transition*>(element)->source_element_id()));
        *error = source && (source->get_type() == Cyberiada::elementInitial || source->get_type() == Cyberiada::elementChoice) ?
            tr("a transition of an initial vertex and of a choice has no event") :
            tr("'%1' is not a name of an event").arg(name);
        return false;
    }
    if (element && isState(element)) {
        if (model->newAction(model->elementToIndex(element), Cyberiada::actionTransition, name)) return true;
        *error = tr("'%1' is not a name of an event").arg(name);
        return false;
    }
    *error = tr("select a transition or a state for the event");
    return false;
}

bool ProgramEdit::newAlias(const QString& name, const QString& event, bool use, QString* error)
{
    if (!editable(error)) return false;
    *error = ProgramEvents(platform, stateMachine()).aliasProblem(name);
    if (error->isEmpty()) *error = eventProblem(event, name);
    if (!error->isEmpty()) return false;
    const Step step(model, tr("alias"));
    Cyberiada::Comment* comment = aliasComment(QString(), true);
    const bool done = comment ?
        updateBody(comment, ExecutionContext::withValue(str(comment->get_body()), name, event)) :
        newComponent(model, machine, ALIASES_ID, ExecutionContext::withValue(ALIASES_BODY, name, event));
    return (!use || replaceTriggers(event, name)) && done;
}

bool ProgramEdit::renameAlias(const QString& name, const QString& newName, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Comment* comment = aliasComment(name);
    *error = comment ? ProgramEvents(platform, stateMachine()).aliasProblem(newName, name) : tr("no alias '%1'").arg(name);
    if (!error->isEmpty()) return false;
    if (name == newName) return true;
    const Step step(model, tr("alias"));
    const bool done = updateBody(comment, ExecutionContext::withName(str(comment->get_body()), name, newName));
    return replaceTriggers(name, newName) && done;
}

bool ProgramEdit::setAlias(const QString& name, const QString& event, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Comment* comment = aliasComment(name);
    *error = comment ? eventProblem(event, name) : tr("no alias '%1'").arg(name);
    if (!error->isEmpty()) return false;
    const Step step(model, tr("alias"));
    return updateBody(comment, ExecutionContext::withValue(str(comment->get_body()), name, event));
}

bool ProgramEdit::deleteAlias(const QString& name, QString* error)
{
    if (!editable(error)) return false;
    Cyberiada::Comment* comment = aliasComment(name);
    if (!comment) {
        *error = tr("no alias '%1'").arg(name);
        return false;
    }
    const QString event = eventOf(name);
    const Step step(model, tr("alias"));
    // a wrong one of no single event leaves the triggers as they are
    bool done = ProgramEvents::eventsOf(event).size() != 1 || replaceTriggers(name, event);
    int others = 0;
    for (const ProgramComponent& c : ExecutionContext::components(stateMachine())) {
        if (c.element != str(comment->get_id())) continue;
        for (const QPair<QString, QString>& value : c.values) {
            if (value.first != name) others++;
        }
    }
    if (others) return updateBody(comment, ExecutionContext::withoutValue(str(comment->get_body()), name)) && done;
    return model->deleteElement(model->elementToIndex(comment)) && done;
}

bool ProgramEdit::replaceEvent(const QString& event, const QString& newEvent, QString* error)
{
    if (!editable(error)) return false;
    const Step step(model, tr("event"));
    if (replaceTriggers(event, newEvent)) return true;
    *error = tr("'%1' is not a name of an event").arg(newEvent);
    return false;
}
