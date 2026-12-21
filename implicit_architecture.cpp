/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The architecture a program tells of itself (docs/ARCH.md, The implicit view)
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
#include <cmath>

#include <QDir>
#include <QFileInfo>
#include <QSet>

#include "implicit_architecture.h"
#include "arch_edit.h"
#include "arch_router.h"
#include "code_highlighter.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_model.h"
#include "document_mode.h"
#include "program_code.h"
#include "project_root.h"

namespace {

// the base of a C number: by its prefix
const int NUMBER_BASE_ANY = 0;

// the clearances of the wires between two blocks, and of the board beyond its wires
const int BLOCK_STEPS = 3;

// the record of a module listing the events typed in (hsm-to-c D37)
const char* const RECORD_EVENTS = "events";
const char* const SIDE_LEFT = "left";
const char* const SIDE_RIGHT = "right";
const char* const SIDE_TOP = "top";
const char* const SIDE_BOTTOM = "bottom";

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

// the only pin of the capability; empty when the author has a choice
QString onlyPin(const ElementDefinition& board, const QString& capability)
{
    QString found;
    for (const ElementPort& port : board.ports) {
        if (!port.capabilities.contains(capability)) continue;
        if (!found.isEmpty()) return QString();
        found = port.name;
    }
    return found;
}

// the board the platform names, readable in the library
const ElementDefinition* boardDefinition(const PlatformDescription& platform)
{
    const ElementDefinition* board = ElementLibrary::instance().definition(platform.board);
    return board && board->readable && board->kind == ELEMENT_KIND_BOARD ? board : nullptr;
}

} // namespace

QString ImplicitArchitecture::boardOf(const Cyberiada::Document* program)
{
    if (!program || program->is_architecture() || program->get_state_machines().empty() ||
        !ExecutionContext::described(program)) return QString();
    const PlatformDescription* platform =
        PlatformCatalog::instance().platform(str(program->meta().get_string(CYBERIADA_META_PLATFORM)));
    return boardDefinition(*platform) ? platform->board : QString();
}

QString ImplicitArchitecture::runner(const Cyberiada::Document* architecture, const QString& file, const QString& program)
{
    if (!architecture->is_architecture() || program.isEmpty()) return QString();
    const QDir folder = QFileInfo(file).absoluteDir();
    const QString path = QDir::cleanPath(QFileInfo(program).absoluteFilePath());
    for (const Cyberiada::Element* e : architecture->find_elements_by_type(Cyberiada::elementArchElement)) {
        const QString run = str(static_cast<const Cyberiada::ArchElement*>(e)->get_run());
        if (!run.isEmpty() && QDir::cleanPath(folder.absoluteFilePath(run)) == path) return str(e->get_name());
    }
    return QString();
}

QString ImplicitArchitecture::defaultFile(const QString& program)
{
    const QFileInfo info(program);
    return info.absoluteDir().filePath(info.completeBaseName() + ARCHITECTURE_SUFFIX);
}

QString ImplicitArchitecture::fileProblem(const QString& file)
{
    const QFileInfo info(file);
    if (info.exists()) return tr("%1 exists").arg(QDir::toNativeSeparators(file));
    if (!info.absoluteDir().exists()) {
        return tr("no folder %1").arg(QDir::toNativeSeparators(info.absolutePath()));
    }
    // another name opens as a text
    if (modeForFile(file) != MODE_HSM) return tr("%1 is no name of a diagram (.graphml)").arg(info.fileName());
    return QString();
}

bool ImplicitArchitecture::make(CyberiadaSMModel* model, const ArchMetrics& metrics,
                                const Cyberiada::Document* program, const QString& file, const QString& run,
                                QString* error)
{
    parts.clear();
    boardParts.clear();
    settings.clear();
    m_missing.clear();
    // the parts of the project are in its library
    const ProjectLibraryScope library(projectRoot(file));
    const PlatformDescription platform = ExecutionContext::platformOf(program, file);
    const Cyberiada::ConstStateMachineList machines = program->get_state_machines();
    const ElementDefinition* definition = platform.readable ? boardDefinition(platform) : nullptr;
    if (!definition || machines.empty()) {
        *error = tr("the program has no platform with a board");
        return false;
    }
    const ElementDefinition board = *definition;
    read(platform, board, machines.front());

    const QString name = str(program->get_name());
    if (!ArchEditor::newDocument(model, metrics, name.isEmpty() ? str(machines.front()->get_name()) : name,
                                 platform.id, QString(), nullptr, error, ArchScheme::Block)) return false;
    ArchEditor editor(model, metrics);
    // the names of the parts are the program's, the board takes a free one
    QSet<QString> taken;
    for (const Part& part : parts) taken.insert(part.id);
    for (const BoardPart& part : boardParts) taken.insert(part.id);
    QString boardId = ARCH_BOARD_ID;
    for (int n = ARCH_BOARD_FIRST_NUMBER; taken.contains(boardId); n++) boardId = ARCH_BOARD_ID + QString::number(n);
    const QPointF centre;
    if (!editor.newElement(board.id, boardId, &centre, error)) return false;
    if (!run.isEmpty() && !editor.setRun(boardId, run, error)) return false;
    fill(&editor, boardId, platform);
    // grown to its texts: in the middle again
    if (!editor.move(boardId, centre, nullptr, error)) return false;
    QList<Beside> beside;
    for (const Part& part : parts) beside << part;
    place(model, metrics, &editor, boardId, beside);
    for (const Part& part : parts) {
        for (const QPair<QString, QString>& wire : part.wires) {
            ArchWireEnd from, to;
            from.element = part.id;
            from.port = wire.first;
            to.element = boardId;
            to.port = wire.second;
            QString reason;
            if (!editor.newWire(from, to, QPolygonF(), &reason)) {
                m_missing << Missing{ part.id + "." + wire.first, reason };
            }
        }
    }
    return true;
}

void ImplicitArchitecture::read(const PlatformDescription& platform, const ElementDefinition& board,
                                const Cyberiada::StateMachine* machine)
{
    for (const ProgramComponent& c : ExecutionContext::components(machine)) {
        if (ExecutionContext::isConstants(c.type) || ExecutionContext::isAliases(c.type)) continue;
        const PlatformComponent* module = platform.module(c.type);
        const PlatformComponent* driver = module ? nullptr : platform.driver(c.type);
        if (module ? module->project : false) continue;
        const bool builtin = module || (driver && platform.instance(c.id));
        if (builtin && !platform.onBoard(c.id)) {
            // not drawn by the board: clock.tickMs
            for (const QPair<QString, QString>& value : c.values) {
                // events/ of a reader lists the events typed in: no setting
                if (value.first == CYBERIADA_ARCH_RECORD_NAME || (module && module->inputEvents && value.first == RECORD_EVENTS)) continue;
                settings << qMakePair(c.id + "." + value.first, value.second);
            }
        } else if (builtin || (driver && driver->software)) {
            const PlatformComponent& component = module ? *module : *driver;
            BoardPart part;
            part.id = c.id;
            part.type = c.type;
            for (const QPair<QString, QString>& value : c.values) {
                if (value.first == CYBERIADA_ARCH_RECORD_NAME) part.title = value.second;
                else if (value.first == CYBERIADA_ARCH_RECORD_DESCRIPTION) part.description = value.second;
                else if (component.parameter(value.first)) part.values << value;
            }
            // a port by the name of its pin
            if (const PlatformParameter* pin = builtin ? nullptr : component.pin()) {
                for (QPair<QString, QString>& value : part.values) {
                    if (value.first != pin->name) continue;
                    bool number = false;
                    const QString name = platform.pinOf(board, value.second.toInt(&number, NUMBER_BASE_ANY));
                    if (number && !name.isEmpty()) value.second = name;
                }
            }
            boardParts << part;
        } else if (driver) {
            readPart(platform, board, *driver, c);
        } else {
            m_missing << Missing{ c.id, QCoreApplication::translate("ProjectChecks",
                "the platform %1 has no component type '%2'").arg(platform.id, c.type) };
        }
    }
    // the built-ins the code uses without a declaration
    const ProgramCode code(machine, CodeStyle::instance().find(platform.language));
    for (const QPair<QString, QString>& builtin : platform.builtins) {
        const bool known = BoardPart::find(boardParts, builtin.second);
        BoardPart part;
        part.id = builtin.second;
        part.type = BoardHardware::typeOf(platform, part.id);
        if (!known && !part.type.isEmpty() && !code.componentElement(platform, part.id).isEmpty()) boardParts << part;
    }
}

void ImplicitArchitecture::readPart(const PlatformDescription& platform, const ElementDefinition& board,
                                    const PlatformComponent& driver, const ProgramComponent& component)
{
    const ElementDefinition* definition = ElementLibrary::instance().definition(component.type);
    if (!definition || !definition->readable) {
        m_missing << Missing{ component.id, QCoreApplication::translate("ProjectChecks",
            "the element library has no type '%1'").arg(component.type) };
        return;
    }
    Part part;
    part.id = component.id;
    part.type = component.type;
    QMap<QString, QString> values;
    for (const QPair<QString, QString>& value : component.values) {
        values.insert(value.first, value.second);
        if (value.first == CYBERIADA_ARCH_RECORD_NAME) part.title = value.second;
        else if (definition->parameter(value.first)) part.parameters << value;
    }
    // the ports on a pin by the values of the program: activeLow/ 1 puts the cathode of an LED there
    QSet<QString> wired;
    for (const PlatformParameter& parameter : driver.parameters) {
        for (const PlatformWiring& row : parameter.wiring) {
            if (row.value == values.value(parameter.name, parameter.defaultValue)) wired.insert(row.pin);
        }
    }
    QSet<QString> driven;
    for (const PlatformParameter& parameter : driver.parameters) {
        if (parameter.ports.isEmpty()) continue;
        QString port = parameter.ports.first();
        for (int i = parameter.ports.size() - 1; i >= 0; i--) {
            driven.insert(parameter.ports.at(i));
            if (wired.contains(parameter.ports.at(i))) port = parameter.ports.at(i);
        }
        const QString value = values.value(parameter.name, parameter.defaultValue);
        if (value.isEmpty()) continue;
        bool number = false;
        const QString pin = platform.pinOf(board, value.toInt(&number, NUMBER_BASE_ANY));
        if (number && !pin.isEmpty()) part.wires << qMakePair(port, pin);
        else m_missing << Missing{ part.id + "." + port, tr("the board has no pin %1").arg(value) };
    }
    for (const ElementPort& port : definition->ports) {
        if (port.requires.isEmpty() || driven.contains(port.name)) continue;
        const QString pin = onlyPin(board, port.requires);
        if (!pin.isEmpty()) part.wires << qMakePair(port.name, pin);
    }
    // as the block diagram draws them: the port of its block variant, a bus to the bus port of the
    // board (the LCD to I2C)
    const ElementDefinition boardBlock = board.blockDiagram();
    QList<QPair<QString, QString>> lines;
    for (const QPair<QString, QString>& wire : part.wires) {
        QPair<QString, QString> line(definition->blockPort(wire.first), wire.second);
        if (!line.first.isEmpty() && !definition->port(line.first)) {
            line.second.clear();
            for (const ElementPort& bus : boardBlock.ports) {
                if (bus.members.contains(wire.second)) line.second = bus.name;
            }
        }
        if (line.first.isEmpty() || line.second.isEmpty()) {
            m_missing << Missing{ part.id + "." + wire.first, tr("the block diagram draws no line of %1").arg(wire.first) };
            continue;
        }
        if (!lines.contains(line)) lines << line;
    }
    part.wires = lines;
    parts << part;
}

void ImplicitArchitecture::fill(ArchEditor* editor, const QString& board, const PlatformDescription& platform)
{
    QString reason;
    for (const QPair<QString, QString>& setting : settings) {
        if (!editor->setParameter(board, setting.first, setting.second, &reason)) {
            m_missing << Missing{ setting.first, reason };
        }
    }
    for (const BoardPart& part : boardParts) {
        if (!editor->newPart(board, part, &reason, &platform)) m_missing << Missing{ part.id, reason };
    }
    for (int i = 0; i < parts.size();) {
        const Part& part = parts.at(i);
        // a name that is no id of an architecture, or one given twice
        if (!editor->newElement(part.type, part.id, nullptr, &reason)) {
            m_missing << Missing{ part.id, reason };
            parts.removeAt(i);
            continue;
        }
        if (!part.title.isEmpty() && !editor->setTitle(part.id, part.title, &reason)) {
            m_missing << Missing{ part.id, reason };
        }
        for (const QPair<QString, QString>& value : part.parameters) {
            if (!editor->setParameter(part.id, value.first, value.second, &reason)) {
                m_missing << Missing{ part.id + "." + value.first, reason };
            }
        }
        i++;
    }
}

void ImplicitArchitecture::place(CyberiadaSMModel* model, const ArchMetrics& metrics, ArchEditor* editor,
                                 const QString& board, const QList<Beside>& parts)
{
    struct Block {
        QString id;
        // of the block with its texts, its centre the origin
        QRectF  rect;
        bool    wired = false;
        // of its first wire, along the side
        double  pin = 0;
    };
    const ArchLayout layout(model->rootDocument(), metrics);
    const ArchElementPlace* centre = layout.element(board);
    QMap<QString, QList<Block>> sides;
    QMap<QString, int> wires;
    for (const Beside& part : parts) {
        const ArchElementPlace* drawn = layout.element(part.id);
        if (!drawn) continue;
        const ArchPortPlace* pin = part.wires.isEmpty() ? nullptr : layout.port(board, part.wires.first().second);
        Block block;
        block.id = part.id;
        block.rect = QRectF(QPointF(-drawn->size.width() / 2, -drawn->size.height() / 2), drawn->size);
        if (metrics.outside) block.rect |= metrics.outside(*drawn);
        // the unwired ones under the board
        const QString side = pin ? pin->side : SIDE_BOTTOM;
        const bool row = side == SIDE_TOP || side == SIDE_BOTTOM;
        block.wired = pin;
        if (pin) block.pin = row ? pin->pos.x() : pin->pos.y();
        sides[side] << block;
        wires[side] += part.wires.size();
    }
    const double step = ArchRouter::clearance();
    for (const QString& side : { QString(SIDE_TOP), QString(SIDE_BOTTOM), QString(SIDE_LEFT), QString(SIDE_RIGHT) }) {
        QList<Block> blocks = sides.value(side);
        std::stable_sort(blocks.begin(), blocks.end(), [](const Block& a, const Block& b) {
            return a.wired == b.wired ? a.pin < b.pin : a.wired;
        });
        const bool row = side == SIDE_TOP || side == SIDE_BOTTOM;
        const bool before = side == SIDE_TOP || side == SIDE_LEFT;
        // two blocks let a wire of each pass; the board is as far as its wires need to turn
        const double gap = BLOCK_STEPS * step;
        const double away = (wires.value(side) + BLOCK_STEPS) * step;
        // up to the grid: the snap would narrow the gap
        const auto pitch = [&](const Block& block) {
            const double size = (row ? block.rect.width() : block.rect.height()) + gap;
            return std::ceil(size / GRID_SPACING_DEFAULT) * GRID_SPACING_DEFAULT;
        };
        double length = -gap;
        // in the order of their pins, about the middle of them
        double pins = 0;
        int wired = 0;
        for (const Block& block : blocks) {
            length += pitch(block);
            pins += block.pin;
            if (block.wired) wired++;
        }
        double at = (wired > 0 ? pins / wired : 0) - length / 2;
        for (const Block& block : blocks) {
            const ArchElementPlace* drawn = layout.element(block.id);
            QPointF point;
            if (row) {
                point = QPointF(at - block.rect.left(), before ? -centre->size.height() / 2 - away - block.rect.bottom()
                                                               : centre->size.height() / 2 + away - block.rect.top());
            } else {
                point = QPointF(before ? -centre->size.width() / 2 - away - block.rect.right()
                                       : centre->size.width() / 2 + away - block.rect.left(), at - block.rect.top());
            }
            point = ArchEditor::onGrid(*drawn, point, GRID_SPACING_DEFAULT);
            at = (row ? point.x() + block.rect.left() : point.y() + block.rect.top()) + pitch(block);
            QString reason;
            editor->move(block.id, point, nullptr, &reason, GRID_SPACING_DEFAULT);
        }
    }
}
