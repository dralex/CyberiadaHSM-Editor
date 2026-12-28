/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The events a program may wait for and its names of them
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
#include <QVector>

#include "program_events.h"

namespace {

// the triggers of any event and of an event of no handler (PNST 1044)
const char* const EVENT_ANY = "ANY";
const char* const EVENT_UNKNOWN = "UNKNOWN";
// the end of the signals in the generated code
const char* const SIGNAL_LAST = "SM_LAST";
// the record of a module listing the events typed in, its separators (hsm-to-c D37)
const char* const RECORD_EVENTS = "events";
const char* const EVENT_SEPARATORS = "[\\s,]+";
const char* const IDENTIFIER = "\\A[A-Za-z_][A-Za-z0-9_]*\\z";
// the least likeness of the nearest event to a misspelt one
const double      NEAREST_RATIO = 0.8;

// the edit distance of two names
int editDistance(const QString& a, const QString& b)
{
    QVector<int> row(b.size() + 1);
    for (int j = 0; j <= b.size(); j++) row[j] = j;
    for (int i = 1; i <= a.size(); i++) {
        int diagonal = row[0];
        row[0] = i;
        for (int j = 1; j <= b.size(); j++) {
            const int above = row[j];
            row[j] = std::min({row[j] + 1, row[j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
            diagonal = above;
        }
    }
    return row[b.size()];
}

} // namespace

ProgramEvents::ProgramEvents(const PlatformDescription& platform, const Cyberiada::ElementCollection* machine):
    m_context(ExecutionContext::ofProgram(platform, machine)), m_aliases(ExecutionContext::aliases(machine))
{
    for (const PlatformComponent& m : platform.modules) {
        if (m.inputEvents) m_readers << m.name;
        for (const PlatformEvent& e : m.events) {
            m_names << e.name;
            if (!modules.contains(e.name)) modules.insert(e.name, m.name);
            if (!e.pin.isEmpty()) pins.insert(e.name, e.pin);
        }
    }
    for (const ContextInstance& i : m_context.instances()) {
        for (const PlatformEvent& e : i.driver.events) m_names << i.id + '.' + e.name;
    }
    for (const ProgramComponent& c : ExecutionContext::components(machine)) {
        if (!m_readers.contains(c.type)) continue;
        for (const QPair<QString, QString>& value : c.values) {
            if (value.first != RECORD_EVENTS) continue;
            for (const QString& name : eventsOf(value.second)) {
                m_typed << name;
                if (!listed.contains(name)) listed.insert(name, c.id);
            }
        }
    }
    m_names += m_typed;
}

bool ProgramEvents::isSpecial(const QString& event)
{
    return event.isEmpty() || event == EVENT_ANY || event == EVENT_UNKNOWN;
}

ProgramEvents::Raised ProgramEvents::source(const QString& event) const
{
    const int dot = event.indexOf('.');
    if (portOf(event)) return pinTaken;
    if (dot < 0) return modules.contains(event) || listed.contains(event) ? raised : nobody;
    const ContextInstance* instance = m_context.instance(event.left(dot));
    if (!instance) return noPart;
    return instance->driver.raises(event.mid(dot + 1)) ? raised : noEvent;
}

const ContextInstance* ProgramEvents::portOf(const QString& event, QString* pin) const
{
    const QString number = pins.value(event);
    if (number.isEmpty()) return nullptr;
    for (const ContextInstance& i : m_context.instances()) {
        const PlatformParameter* parameter = i.driver.pin();
        if (!parameter) continue;
        for (const QPair<QString, QString>& value : i.values) {
            if (value.first != parameter->name || value.second != number) continue;
            if (pin) *pin = number;
            return m_context.instance(i.id);
        }
    }
    return nullptr;
}

QString ProgramEvents::nearest(const QString& event) const
{
    // spelt right, its events are those of the port
    if (portOf(event)) return QString();
    return nearestOf(event, m_names);
}

QString ProgramEvents::nearestOf(const QString& event, const QStringList& names)
{
    QString best;
    double bestLikeness = NEAREST_RATIO;
    for (const QString& name : names) {
        const int longest = std::max(event.size(), name.size());
        const double likeness = longest ? 1.0 - double(editDistance(event, name)) / longest : 0.0;
        if (likeness >= bestLikeness && (best.isEmpty() || likeness > bestLikeness)) {
            best = name;
            bestLikeness = likeness;
        }
    }
    return best;
}

QString ProgramEvents::aliasProblem(const QString& name, const QString& another) const
{
    static const QRegularExpression identifier(IDENTIFIER);
    if (!identifier.match(name).hasMatch()) return tr("'%1' is not a C identifier").arg(name);
    if (isSpecial(name) || name == SIGNAL_LAST || ExecutionContext::isServiceRecord(name)) return tr("the name '%1' is reserved").arg(name);
    if (modules.contains(name)) return tr("'%1' is an event of %2").arg(name, modules.value(name));
    if (listed.contains(name)) return tr("'%1' is listed in events/ of %2").arg(name, listed.value(name));
    if (name == another) return QString();
    for (const QPair<QString, QString>& alias : m_aliases) {
        if (alias.first == name) return tr("'%1' is an alias of %2").arg(name, alias.second);
    }
    return QString();
}

QStringList ProgramEvents::eventsOf(const QString& value)
{
    static const QRegularExpression separators(EVENT_SEPARATORS);
    QStringList names;
    // split without the flag: Qt 5.12 has no Qt::SkipEmptyParts, 5.15 deprecates the other
    for (const QString& name : value.split(separators)) {
        if (!name.isEmpty()) names << name;
    }
    return names;
}
