/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * What the architecture and the data change in the programs (docs/ARCH.md, SyncEngine)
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

#include "sync_engine.h"
#include "arch_edit.h"
#include "arch_layout.h"
#include "arch_reference.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_model.h"
#include "program_edit.h"
#include "project_root.h"
#include "si_units.h"

namespace {

const char* const RULE_ARCHITECTURE = "PROG-4";
const char* const RULE_DATA = "DATA-10";

const char* const TYPE_PARAMETER = "type";
const char* const CONSTANTS_ID = "constants";

// the base of a C number: by its prefix
const int NUMBER_BASE_ANY = 0;
// the digits of a value in a source
const int SOURCE_DIGITS = 10;

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// 39 and 0x27 are one value
bool sameValue(const QString& a, const QString& b)
{
    if (a == b) return true;
    bool first = false, second = false;
    const qlonglong x = a.toLongLong(&first, NUMBER_BASE_ANY), y = b.toLongLong(&second, NUMBER_BASE_ANY);
    return first && second && x == y;
}

const QString* valueOf(const NamedValues& values, const QString& name)
{
    for (const QPair<QString, QString>& value : values) {
        if (value.first == name) return &value.second;
    }
    return nullptr;
}

} // namespace

const char* const SyncEngine::RULE_CONSTANTS = RULE_DATA;

// ---------------------------------------------------------------------------- a row

QString SyncRow::parameterText() const
{
    return kind == newInstance ? tr("(new)") : kind == renamedInstance ? tr("(renamed)") : parameter;
}

QString SyncRow::message() const
{
    if (rule == RULE_DATA) {
        if (!problem.isEmpty()) return tr("%1: %2").arg(parameter, problem);
        return now.isEmpty() ? tr("%1 is not among the constants, %2 gives %3").arg(parameter, origin, next)
                             : tr("%1/ %2 is out of sync, %3 gives %4").arg(parameter, now, origin, next);
    }
    if (!architecture.isEmpty()) {
        const QString text = tr("the board %1 of %2 has no part %3 (%4)").arg(board, label, component, type);
        if (!problem.isEmpty()) return text + ": " + problem;
        return used ? text : tr("%1, the program does not use it").arg(text);
    }
    switch (kind) {
    case newInstance:
        return used ? tr("the program has no part %1 (%2) of %3").arg(component, type, origin)
                    : tr("the program does not use the part %1 (%2) of %3").arg(component, type, origin);
    case renamedInstance:
        return tr("the part %1 is named %2 in %3").arg(component, next, origin);
    case valueChange:
        break;
    }
    if (!problem.isEmpty()) return tr("%1, %2/: %3").arg(component, parameter, problem);
    return now.isEmpty() ? tr("%1 has no %2/, %3 gives %4").arg(component, parameter, origin, next)
                         : tr("%1: %2/ %3 is out of sync, %4 gives %5").arg(component, parameter, now, origin, next);
}

// ---------------------------------------------------------------------------- the architectures

SyncEngine::SyncEngine(ProjectFiles& files): files(files)
{
    for (const QString& file : files.architectures()) architecture(file);
    for (const ProjectProgram& p : files.programs()) program(p);
    const QStringList order = files.architectures();
    std::stable_sort(m_boardRows.begin(), m_boardRows.end(), [&order](const SyncRow& a, const SyncRow& b) {
        return order.indexOf(a.architecture) < order.indexOf(b.architecture);
    });
    m_rows << m_boardRows;
}

SyncEngine::WantedComponent SyncEngine::wantedInstance(const ContextInstance& instance, const QString& origin,
                                                       const QString& path)
{
    WantedComponent c;
    c.id = instance.id;
    c.type = instance.type;
    c.origin = origin;
    if (!instance.title.isEmpty()) {
        c.values << Wanted{ CYBERIADA_ARCH_RECORD_NAME, instance.title, path + "." + CYBERIADA_ARCH_RECORD_NAME,
                            origin, QString() };
    }
    for (const QPair<QString, QString>& value : instance.values) {
        c.values << Wanted{ value.first, value.second.trimmed(), instance.sources.value(value.first), origin, QString() };
    }
    for (const PlatformParameter& parameter : instance.driver.parameters) {
        if (parameter.hasDefault) c.defaults.insert(parameter.name, parameter.defaultValue);
        if (!parameter.ports.isEmpty() || !parameter.capability.isEmpty()) c.pins << parameter.name;
    }
    return c;
}

void SyncEngine::architecture(const QString& file)
{
    QString error;
    const Cyberiada::Document* document = files.document(file, &error);
    if (!document || !document->is_architecture()) return;
    // the block diagram is read, not the circuit implementing it (EDIT-ARCH-43)
    const bool block = archSchemeOf(document) == ArchScheme::Block;
    if (!block && !document->meta().get_string(ARCH_META_IMPLEMENTS).empty()) return;
    const PlatformDescription platform = ExecutionContext::platformOf(document, file);
    if (!platform.readable) return;
    const ProjectLibraryScope library(projectRoot(file));
    const ArchLayout layout(document);
    const ArchNets nets(document, layout);
    const BoardPins pins(layout, nets, platform);
    const QString origin = files.label(file);
    // the active level of a block diagram: of the circuit implementing it, none without one
    const QString circuitFile = block ? files.implementingCircuits(file).value(0) : QString();
    const Cyberiada::Document* circuit = circuitFile.isEmpty() ? nullptr : files.document(circuitFile, &error);
    const ArchImplemented implemented = ArchImplemented::given(document, file);
    const ArchLayout circuitLayout(circuit && circuit->is_architecture() ? circuit : nullptr, ArchMetrics(), false,
                                   &implemented);
    const ArchNets circuitNets(circuit, circuitLayout);
    const BoardPins circuitPins(circuitLayout, circuitNets, platform);

    // the boards that run a program of the platform
    QHash<QString, QString> runs;
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() != Cyberiada::elementArchElement) continue;
        const Cyberiada::ArchElement* board = static_cast<const Cyberiada::ArchElement*>(place.element);
        const QString run = str(board->get_run());
        const QString path = run.isEmpty() ? run : ProjectFiles::beside(file, run);
        const ProjectProgram* program = files.program(path);
        if (!program || program->platform != platform.id) continue;
        runs.insert(str(board->get_id()), path);
        WantedProgram& wanted = wantedPrograms[path];
        if (!wanted.platform.readable) wanted.platform = platform;
        if (!place.board()) continue;

        const QString id = str(board->get_id());
        auto runner = std::find_if(wanted.runners.begin(), wanted.runners.end(),
                                   [&file](const Runner& r) { return r.file == file; });
        if (runner == wanted.runners.end()) {
            wanted.runners << Runner{ file, id, place.definition, QStringList() };
            runner = wanted.runners.end() - 1;
        }
        for (const BoardPart& part : place.parts) {
            runner->parts << part.id;
            if (part.kind == BoardPart::Builtin) {
                const PlatformComponent* own = platform.component(part.id);
                if (!own) continue;
                WantedComponent c;
                c.id = part.id;
                c.type = own->name;
                c.origin = origin;
                c.instance = false;
                c.onBoard = true;
                if (!part.title.isEmpty()) {
                    c.values << Wanted{ CYBERIADA_ARCH_RECORD_NAME, part.title,
                                        BoardPart::path(BoardPart::path(id, part.id), CYBERIADA_ARCH_RECORD_NAME), origin, QString() };
                }
                want(&wanted, c);
                continue;
            }
            const PlatformComponent* driver = platform.driver(part.type);
            // ARCH-11, ARCH-14, and a port on no pin: ARCH-12
            if (!driver || !driver->software || platform.component(part.id)) continue;
            if (driver->pin() && platform.pinNumber(place.definition, part.pin()) < 0) continue;
            WantedComponent c = wantedInstance(ExecutionContext::instanceOf(platform, *driver, place, part), origin,
                                               BoardPart::path(id, part.id));
            c.path = BoardPart::path(id, part.id);
            want(&wanted, c);
        }

        // the settings of the built-ins: serial.baud/ 9600
        for (const Cyberiada::Record& record : board->get_records()) {
            const QString name = str(record.name);
            const int dot = name.indexOf('.');
            if (dot < 0) continue;
            WantedComponent c;
            c.id = name.left(dot);
            c.instance = false;
            c.origin = origin;
            const PlatformComponent* found = platform.component(c.id);
            const PlatformParameter* parameter = found ? found->parameter(name.mid(dot + 1)) : nullptr;
            if (!parameter) continue;      // ARCH-11
            c.type = found->name;
            if (parameter->hasDefault) c.defaults.insert(parameter->name, parameter->defaultValue);
            c.values << Wanted{ parameter->name, str(record.value).trimmed(), str(board->get_id()) + "." + name, origin, QString() };
            want(&wanted, c);
        }
    }
    if (runs.isEmpty()) return;

    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() != Cyberiada::elementArchElement) continue;
        const Cyberiada::ArchElement* element = static_cast<const Cyberiada::ArchElement*>(place.element);
        const PlatformComponent* driver = platform.driver(str(element->get_element_type()));
        const QString id = str(element->get_id());
        // the name of a component of the platform is ARCH-14
        if (!driver || platform.component(id)) continue;
        // the board whose pins it is on, else the only one that runs a program
        QString board;
        for (const ArchPortPlace& port : place.ports) {
            const QList<BoardPin> found = pins.of(place, port.name);
            if (board.isEmpty() && !found.isEmpty()) board = found.first().element;
        }
        if (board.isEmpty() && runs.size() == 1) board = runs.begin().key();
        if (!runs.contains(board)) continue;

        const ArchElementPlace* wired = circuit ? circuitLayout.element(id) : nullptr;
        want(&wantedPrograms[runs.value(board)],
             wantedInstance(ExecutionContext::instanceOf(*driver, place, pins, wired, &circuitPins), origin, id));
    }
}

// one component of several architectures: the values both give are one
void SyncEngine::want(WantedProgram* program, const WantedComponent& component)
{
    for (WantedComponent& c : program->components) {
        if (c.id != component.id) continue;
        if (c.type != component.type) {
            c.problem = tr("%1 is %2 in %3 and %4 in %5").arg(c.id, c.type, c.origin, component.type, component.origin);
            return;
        }
        for (const Wanted& value : component.values) {
            auto same = std::find_if(c.values.begin(), c.values.end(), [&value](const Wanted& w) { return w.name == value.name; });
            if (same == c.values.end()) {
                c.values << value;
            } else if (!sameValue(same->value, value.value)) {
                same->problem = tr("%1 gives %2, %3 gives %4").arg(same->origin, same->value, value.origin, value.value);
            }
        }
        for (auto i = component.defaults.begin(); i != component.defaults.end(); ++i) c.defaults.insert(i.key(), i.value());
        c.onBoard = c.onBoard || component.onBoard;
        return;
    }
    program->components << component;
}

// ---------------------------------------------------------------------------- the programs

void SyncEngine::program(const ProjectProgram& program)
{
    QString error;
    const Cyberiada::Document* document = files.document(program.file, &error);
    if (!document) return;
    SyncRow row;
    row.program = program.file;
    row.label = program.label;
    QStringList machines;
    QList<Component> found;
    for (const Cyberiada::StateMachine* machine : document->get_state_machines()) {
        machines << str(machine->get_id());
        for (const ProgramComponent& c : ExecutionContext::components(machine)) {
            Component component;
            static_cast<ProgramComponent&>(component) = c;
            component.machine = machines.last();
            found << component;
        }
    }
    if (machines.isEmpty()) return;
    const bool run = wantedPrograms.contains(program.file);
    const WantedProgram wanted = wantedPrograms.value(program.file);
    if (run) {
        row.machine = machines.first();
        instances(program, wanted, found, row);
        // a new comment goes to the machine that uses the name
        for (SyncRow& r : m_rows) {
            if (r.program != program.file || !r.element.isEmpty()) continue;
            for (int i = 0; i < machines.size() && r.place.isEmpty(); i++) {
                r.place = program.machines.at(i).partElement(r.component);
                if (!r.place.isEmpty()) r.machine = machines.at(i);
            }
        }
    }
    constants(program, machines, row);
    // the new instances are the last of their program
    std::stable_partition(m_rows.begin(), m_rows.end(), [&program](const SyncRow& r) {
        return r.program != program.file || r.kind != SyncRow::newInstance;
    });
}

// the code has the name of the part or, of a module, one of its functions or events
bool SyncEngine::uses(const ProjectProgram& program, const PlatformDescription& platform, const QString& id)
{
    return std::any_of(program.machines.begin(), program.machines.end(), [&platform, &id](const ProgramCode& m) {
        return m.usesPart(id) || !m.componentElement(platform, id).isEmpty();
    });
}

void SyncEngine::instances(const ProjectProgram& program, const WantedProgram& wanted,
                           const QList<Component>& found, SyncRow row)
{
    row.rule = RULE_ARCHITECTURE;
    auto component = [&found](const QString& id) {
        auto c = std::find_if(found.begin(), found.end(), [&id](const Component& f) { return f.id == id; });
        return c == found.end() ? nullptr : &*c;
    };
    // the parts of the program the architecture has not
    QList<const Component*> extra, software;
    for (const Component& c : found) {
        // a module of the name of a driver comes first, as in hsmc
        if (wanted.platform.module(c.type) || !wanted.platform.driver(c.type) || wanted.platform.instance(c.id)) continue;
        auto known = std::find_if(wanted.components.begin(), wanted.components.end(),
                                  [&c](const WantedComponent& w) { return w.id == c.id; });
        const bool part = wanted.platform.driver(c.type)->software;
        // a timer or a port may be of one architecture alone; of the name of an element it is of
        // another type
        if (part && (known == wanted.components.end() || !known->path.isEmpty())) software << &c;
        else if (known == wanted.components.end()) extra << &c;
    }
    auto wantedName = [&wanted](const QString& id) {
        return std::any_of(wanted.components.begin(), wanted.components.end(),
                           [&id](const WantedComponent& w) { return w.id == id; });
    };
    // the only timer of its type missing on each side is one renamed
    auto pair = [&](const WantedComponent& w) -> const Component* {
        const Component* old = nullptr;
        int missing = 0, unknown = 0;
        for (const WantedComponent& other : wanted.components) {
            if (!other.path.isEmpty() && other.type == w.type && !component(other.id)) missing++;
        }
        for (const Component* c : software) {
            if (c->type != w.type || wantedName(c->id)) continue;
            unknown++;
            old = c;
        }
        return missing == 1 && unknown == 1 ? old : nullptr;
    };
    auto uses = [&program, &wanted](const QString& id) { return SyncEngine::uses(program, wanted.platform, id); };
    for (const WantedComponent& w : wanted.components) {
        row.component = w.id;
        row.type = w.type;
        row.origin = w.origin;
        row.problem = w.problem;
        const Component* c = component(w.id);
        if (c || (!w.instance && (!w.onBoard || uses(w.id) || !w.values.isEmpty()))) {
            values(w, c, row);
            continue;
        }
        if (!w.instance) {
            // the board has it, the program neither declares nor uses it
            SyncRow r = row;
            r.kind = SyncRow::newInstance;
            r.next = w.type;
            r.used = false;
            r.source = tr("a component of the board, not used by the program");
            m_rows << r;
            continue;
        }
        // an instance of the type on the same pins under another name
        const QList<const Component*>& others = w.path.isEmpty() ? extra : software;
        auto renamed = std::find_if(others.begin(), others.end(), [&w, &wantedName](const Component* e) {
            if (e->type != w.type || w.pins.isEmpty() || wantedName(e->id)) return false;
            int same = 0;
            for (const Wanted& value : w.values) {
                if (!w.pins.contains(value.name)) continue;
                const QString* now = valueOf(e->values, value.name);
                if (!now || !sameValue(*now, value.value)) return false;
                same++;
            }
            return same > 0;
        });
        const Component* old = renamed != others.end() ? *renamed
            : w.path.isEmpty() || !w.pins.isEmpty() ? nullptr : pair(w);
        if (old) {
            extra.removeAll(old);
            software.removeAll(old);
            SyncRow r = row;
            r.kind = SyncRow::renamedInstance;
            r.component = r.now = old->id;
            r.next = w.id;
            r.element = r.place = old->element;
            r.source = tr("the element %1 on the same pins").arg(w.id);
            if (!w.path.isEmpty() && !w.pins.isEmpty()) {
                r.source = tr("%1 on the same pin").arg(w.path);
            } else if (!w.path.isEmpty()) {
                // the pins tell a part, only the code a timer
                r.used = uses(w.id) || uses(old->id);
                r.source = tr("%1, the only one missing").arg(w.path);
            }
            m_rows << r;
            row.component = old->id;
            values(w, old, row);
            continue;
        }
        SyncRow r = row;
        r.kind = SyncRow::newInstance;
        r.next = w.type;
        r.used = uses(w.id);
        const QString source = w.path.isEmpty() ? tr("the element %1").arg(w.id) : w.path;
        r.source = r.used ? source : tr("%1, not used by the program").arg(source);
        for (const Wanted& value : w.values) {
            if (r.problem.isEmpty()) r.problem = value.problem;
            auto usual = w.defaults.find(value.name);
            if (usual == w.defaults.end() || !sameValue(usual.value(), value.value)) r.values << qMakePair(value.name, value.value);
        }
        m_rows << r;
    }
    for (const Component* c : extra) m_extras << SyncExtra{ program.file, c->element, c->id, c->type };
    boardParts(program, wanted, software, found);
}

void SyncEngine::boardParts(const ProjectProgram& program, const WantedProgram& wanted,
                            const QList<const Component*>& software, const QList<Component>& found)
{
    const PlatformDescription& platform = wanted.platform;
    for (const Runner& runner : wanted.runners) {
        QString error;
        const Cyberiada::Document* document = files.document(runner.file, &error);
        const ProjectLibraryScope library(projectRoot(runner.file));
        SyncRow row;
        row.kind = SyncRow::newInstance;
        row.rule = RULE_ARCHITECTURE;
        row.program = program.file;
        row.architecture = runner.file;
        row.board = runner.board;
        row.label = files.label(runner.file);
        row.origin = program.label;
        // the lines of the author stay in the program
        auto fill = [&platform](SyncRow* r, const Component& c, const PlatformComponent& component) {
            r->machine = c.machine;
            r->element = r->place = c.element;
            for (const QPair<QString, QString>& value : c.values) {
                if (value.first == CYBERIADA_ARCH_RECORD_NAME || value.first == CYBERIADA_ARCH_RECORD_DESCRIPTION ||
                    component.parameter(value.first)) r->values << value;
            }
        };
        // the hardware the program uses, declared or not
        for (const BoardHardware& hardware : BoardHardware::of(runner.definition, platform, QList<BoardPart>())) {
            const PlatformComponent* component = platform.component(hardware.id);
            if (!component || runner.parts.contains(hardware.id)) continue;
            auto c = std::find_if(found.begin(), found.end(), [&hardware](const Component& f) { return f.id == hardware.id; });
            SyncRow r = row;
            r.component = hardware.id;
            r.type = r.next = hardware.type;
            r.used = uses(program, platform, hardware.id);
            if (c == found.end() && !r.used) continue;
            if (c != found.end()) {
                fill(&r, *c, *component);
                r.source = r.used ? tr("declared in %1").arg(program.label) : tr("declared in %1, not used").arg(program.label);
            } else {
                for (const ProgramCode& m : program.machines) {
                    if (r.place.isEmpty()) r.place = m.componentElement(platform, hardware.id);
                }
                r.source = tr("used by %1").arg(program.label);
            }
            m_boardRows << r;
        }
        for (const Component* c : software) {
            if (runner.parts.contains(c->id)) continue;
            const PlatformComponent* driver = platform.driver(c->type);
            SyncRow r = row;
            fill(&r, *c, *driver);
            r.component = c->id;
            r.type = r.next = c->type;
            r.used = uses(program, platform, c->id);
            r.source = r.used ? tr("declared in %1").arg(program.label) : tr("declared in %1, not used").arg(program.label);
            r.problem = ArchEditor::partProblem(document, platform, c->id);
            if (const PlatformParameter* parameter = driver->pin()) {
                // the number of the program is the name of the pin there
                QString pin;
                for (QPair<QString, QString>& value : r.values) {
                    if (value.first != parameter->name) continue;
                    bool number = false;
                    const QString name = platform.pinOf(runner.definition, value.second.toInt(&number, NUMBER_BASE_ANY));
                    if (number && !name.isEmpty()) value.second = name;
                    pin = value.second;
                }
                if (r.problem.isEmpty()) r.problem = ArchEditor::pinProblem(document, platform, runner.board, *driver, pin);
            }
            m_boardRows << r;
        }
    }
}

void SyncEngine::values(const WantedComponent& wanted, const Component* found, SyncRow row)
{
    if (found) {
        row.element = row.place = found->element;
        row.machine = found->machine;
        if (found->type != wanted.type || !wanted.problem.isEmpty()) {
            SyncRow r = row;
            r.parameter = TYPE_PARAMETER;
            r.now = found->type;
            r.next = wanted.problem.isEmpty() ? wanted.type : QString();
            r.source = wanted.path.isEmpty() ? tr("the element %1").arg(wanted.id) : wanted.path;
            m_rows << r;
        }
    }
    for (const Wanted& value : wanted.values) {
        const QString* now = found ? valueOf(found->values, value.name) : nullptr;
        auto usual = wanted.defaults.find(value.name);
        const bool differs = now ? !sameValue(*now, value.value)
                                 : usual == wanted.defaults.end() || !sameValue(usual.value(), value.value);
        if (!differs && value.problem.isEmpty()) continue;
        SyncRow r = row;
        r.parameter = value.name;
        if (now) r.now = *now;
        if (r.problem.isEmpty()) r.problem = value.problem;
        if (r.problem.isEmpty()) r.next = value.value;
        r.source = value.source;
        r.origin = value.origin;
        m_rows << r;
    }
}

void SyncEngine::constants(const ProjectProgram& program, const QStringList& machines, SyncRow row)
{
    if (!program.inC) return;
    row.rule = RULE_DATA;
    row.component = CONSTANTS_ID;
    row.type = CONSTANTS_ID;
    const int first = m_rows.size();
    for (const ProjectDataFile& d : files.dataFiles()) {
        row.origin = d.label;
        for (const DataCode& code : d.model.code()) {
            const DataQuantity* q = d.model.quantity(code.quantity);
            const DataType type = DataType::read(code.type);
            if (!code.isConstant() || !q || !type.isValid()) continue;
            const ProjectFiles::Value value = files.value(d.file, *q);
            double inCode = 0;
            if (!value.known || !DataModel::codeValue(*q, code, value.number, &inCode)) continue;
            // DATA-7 tells it, no value to write
            if (!type.holds(inCode, type.size(program.types))) continue;
            const QString literal = DataModel::literal(code.type, inCode);
            for (int i = 0; i < program.machines.size(); i++) {
                const ProgramCode& machine = program.machines.at(i);
                if (!machine.uses(code.name)) continue;
                SyncRow r = row;
                r.machine = machines.at(i);
                r.parameter = code.name;
                r.next = literal;
                r.source = q->id + " = " + QString::number(value.number, 'g', SOURCE_DIGITS) +
                           (q->unit == UNIT_ONE ? QString() : " " + q->unit);
                const ProgramComponent* lines = machine.constants();
                r.place = lines ? lines->element : machine.element(code.name);
                if (lines) {
                    r.component = lines->id;
                    r.element = lines->element;
                    if (const QString* now = valueOf(lines->values, code.name)) r.now = *now;
                }
                // two descriptions of one name are DATA-2
                auto other = std::find_if(m_rows.begin() + first, m_rows.end(), [&r](const SyncRow& o) {
                    return o.machine == r.machine && o.parameter == r.parameter;
                });
                if (other != m_rows.end() && other->next != r.next && other->problem.isEmpty()) {
                    other->problem = tr("%1 gives %2, %3 gives %4").arg(other->origin, other->next, r.origin, r.next);
                    other->next.clear();
                }
                if (other == m_rows.end()) m_rows << r;
            }
        }
    }
    m_constantLines += m_rows.mid(first);
    m_rows.erase(std::remove_if(m_rows.begin() + first, m_rows.end(), [](const SyncRow& r) {
        return r.problem.isEmpty() && r.now == r.next;
    }), m_rows.end());
}

// ---------------------------------------------------------------------------- the change

static bool addParts(ArchEditor* editor, const QList<SyncRow>& rows)
{
    bool done = true;
    for (const SyncRow& r : rows) {
        BoardPart part;
        part.id = r.component;
        part.type = r.type;
        for (const QPair<QString, QString>& value : r.values) {
            if (value.first == CYBERIADA_ARCH_RECORD_NAME) part.title = value.second;
            else if (value.first == CYBERIADA_ARCH_RECORD_DESCRIPTION) part.description = value.second;
            else part.values << value;
        }
        QString error;
        done = editor->newPart(r.board, part, &error) && done;
    }
    return done;
}

bool SyncEngine::apply(CyberiadaSMModel* model, const ArchMetrics& metrics, const QList<SyncRow>& rows)
{
    if (rows.isEmpty() || model->readOnly()) return false;
    bool done = true;
    model->beginUndoStep(tr("sync configuration"));
    if (model->isArchitecture()) {
        ArchEditor editor(model, metrics);
        done = addParts(&editor, rows);
        model->endUndoStep();
        return done;
    }
    // a comment once, with all its lines
    struct Change {
        QString machine, element, component, type;
        NamedValues values;
        QString name;
    };
    QList<Change> changes;
    for (const SyncRow& r : rows) {
        auto change = std::find_if(changes.begin(), changes.end(), [&r](const Change& c) {
            return r.element.isEmpty() ? c.element.isEmpty() && c.machine == r.machine && c.component == r.component
                                       : c.element == r.element;
        });
        if (change == changes.end()) {
            changes << Change{ r.machine, r.element, r.component, r.type, NamedValues(), QString() };
            change = changes.end() - 1;
        }
        switch (r.kind) {
        case SyncRow::valueChange:     change->values << qMakePair(r.parameter, r.next); break;
        case SyncRow::newInstance:     change->values << r.values; break;
        case SyncRow::renamedInstance: change->name = r.next; break;
        }
    }
    for (const Change& change : changes) {
        Cyberiada::Element* element = change.element.isEmpty() ? nullptr : model->idToElement(change.element);
        QString body;
        if (element && CyberiadaSMModel::isComponentComment(element)) {
            body = str(static_cast<const Cyberiada::Comment*>(element)->get_body());
        } else if (!change.element.isEmpty()) {
            done = false;
            continue;
        } else {
            body = ExecutionContext::withValue(body, TYPE_PARAMETER, change.type);
        }
        for (const QPair<QString, QString>& value : change.values) {
            body = ExecutionContext::withValue(body, value.first, value.second);
        }
        if (element) {
            if (!change.values.isEmpty()) done = model->updateCommentBody(model->elementToIndex(element), body) && done;
            if (!change.name.isEmpty()) {
                done = model->updateTitle(model->elementToIndex(element), ProgramEdit::componentTitle(change.name)) && done;
            }
            continue;
        }
        done = ProgramEdit::newComponent(model, change.machine.toStdString(), change.component, body) && done;
    }
    model->endUndoStep();
    return done;
}
