/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The checks of the architectures, the programs and the project (docs/ARCH.md, Checks)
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

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QVector>

#include "project_checks.h"
#include "arch_edit.h"
#include "arch_layout.h"
#include "arch_router.h"
#include "cyberiada_constants.h"
#include "execution_context.h"
#include "project_model.h"
#include "project_root.h"
#include "program_names.h"
#include "code_highlighter.h"

namespace {

const char* const SEVERITY_ERROR = "error";
const char* const SEVERITY_WARNING = "warning";
const char* const LANGUAGE_C = "c";
const char* const SEVERITY_INFO = "info";

const char* const KIND_JUNCTION = "junction";
// the two ends of a data link
const char* const LINK_SEPARATOR = " \u2500\u2500 ";
// a junction joins at least
const int         JUNCTION_WIRES = 2;
const char* const FILE_RULE = "graphml-read";
const char* const PLATFORM_RULE = "platform-json";
// a program and its architecture
const char* const RULE_SYNC = "PROG-4";
// the names the author gives the events
const char* const RULE_ALIAS = "PROG-5";

inline QString str(const std::string& s)
{
    return QString::fromStdString(s);
}

inline const Cyberiada::ArchElement* archElement(const ArchElementPlace& place)
{
    return static_cast<const Cyberiada::ArchElement*>(place.element);
}

inline bool isElement(const ArchElementPlace& place)
{
    return place.element->get_type() == Cyberiada::elementArchElement;
}

// the level an element or a junction is in, nullptr outside the levels
const Cyberiada::Element* levelOf(const Cyberiada::Element* element)
{
    const Cyberiada::Element* parent = element ? element->get_parent() : nullptr;
    return parent && parent->get_type() == Cyberiada::elementLevel ? parent : nullptr;
}

QString pinsText(const QList<BoardPin>& pins)
{
    QStringList texts;
    for (const BoardPin& pin : pins) texts << pin.text();
    return texts.join(", ");
}

// the triggers of a machine with their elements
struct Uses {
    QList<QPair<QString, QString>> triggers;

    void add(const Cyberiada::Action& action, const Cyberiada::Element* element)
    {
        if (action.has_trigger()) triggers << qMakePair(str(action.get_trigger()).trimmed(), str(element->get_id()));
    }
    void collect(const Cyberiada::ElementCollection* parent)
    {
        for (const Cyberiada::Element* e : parent->get_children()) {
            if (e->get_type() == Cyberiada::elementTransition) {
                add(static_cast<const Cyberiada::Transition*>(e)->get_action(), e);
            } else if (e->get_type() == Cyberiada::elementSimpleState ||
                       e->get_type() == Cyberiada::elementCompositeState) {
                const Cyberiada::State* state = static_cast<const Cyberiada::State*>(e);
                for (const Cyberiada::Action& action : state->get_actions()) add(action, e);
                collect(state);
            }
        }
    }
};

} // namespace

ProjectChecks::ProjectChecks(const ProjectFiles& files): files(files), ontology(this->files)
{
}

void ProjectChecks::readProject(const ProjectModel& project)
{
    ontology.clear();
    files.read(project);
    const SyncEngine sync(files);
    syncRows = sync.rows();
    syncExtras = sync.extras();
}

void ProjectChecks::synced(const QString& program, bool architectures)
{
    for (const SyncRow& row : syncRows) {
        if (row.program != program || (!architectures && row.rule == RULE_SYNC)) continue;
        // a part the program does not use is no mistake
        report(row.rule, row.used ? SEVERITY_WARNING : SEVERITY_INFO, row.place, row.message());
    }
    if (!architectures) return;
    for (const SyncExtra& extra : syncExtras) {
        if (extra.program != program) continue;
        report(RULE_SYNC, SEVERITY_WARNING, extra.element,
               tr("no architecture that runs the program has the part %1 (%2)").arg(extra.component, extra.type));
    }
}

void ProjectChecks::report(const QString& rule, const char* severity, const QString& element, const QString& message)
{
    reportIn(file, rule, severity, element, message);
}

void ProjectChecks::reportIn(const QString& in, const QString& rule, const char* severity, const QString& element,
                             const QString& message)
{
    CheckFinding f;
    f.rule = rule;
    f.severity = severity;
    f.file = in;
    f.element = element;
    f.message = message;
    findings << f;
}

QList<CheckFinding> ProjectChecks::checkArchitecture(const Cyberiada::Document* document, const QString& path)
{
    findings.clear();
    pairs.clear();
    file = ProjectFiles::clean(path);
    architecture(document);
    return findings;
}

QList<CheckFinding> ProjectChecks::checkProgram(const Cyberiada::Document* document, const QString& path,
                                                const ProjectModel& project)
{
    findings.clear();
    readProject(project);
    file = ProjectFiles::clean(path);
    program(document);
    synced(file);
    programData(file);
    return findings;
}

QList<CheckFinding> ProjectChecks::checkProject(const ProjectModel& project)
{
    findings.clear();
    pairs.clear();
    if (!project.isValid()) return findings;
    readProject(project);
    for (const ProjectFinding& f : project.findings()) {
        CheckFinding c;
        c.rule = f.rule;
        c.severity = f.severity;
        c.file = ProjectFiles::clean(project.file());
        c.line = f.line;
        c.column = f.column;
        c.message = f.message;
        findings << c;
    }
    // the programs of run/ follow the entries
    QStringList queue;
    for (const ProjectEntry& e : project.entries()) {
        // an entry of no file is a finding of CYBERIADA.md
        const bool diagram = e.role == ProjectRole::architecture || e.role == ProjectRole::program;
        if (diagram && !e.missing && QFileInfo(e.file).isFile()) queue << ProjectFiles::clean(e.file);
    }
    QSet<QString> checked;
    for (int i = 0; i < queue.size(); i++) {
        if (checked.contains(queue.at(i))) continue;
        file = queue.at(i);
        checked.insert(file);
        QString error;
        const Cyberiada::Document* doc = files.document(file, &error);
        if (!doc) {
            report(FILE_RULE, SEVERITY_ERROR, QString(), error);
            continue;
        }
        if (!doc->is_architecture()) {
            program(doc);
            synced(file);
            programData(file);
            continue;
        }
        programs.clear();
        architecture(doc);
        queue << programs;
    }
    const QList<ProjectDataFile>& descriptions = files.dataFiles();
    for (int i = 0; i < descriptions.size(); i++) data(descriptions.at(i), descriptions.mid(0, i));
    dataSymbols(descriptions);
    return findings;
}

bool ProjectChecks::described(const PlatformDescription& platform, const Cyberiada::Document* document)
{
    // the files of the description and of the project HAL, once
    for (const PlatformFinding& f : platform.findings) {
        if (told.contains(f.file)) continue;
        CheckFinding c;
        c.rule = PLATFORM_RULE;
        c.severity = SEVERITY_ERROR;
        c.file = f.file;
        c.line = f.line;
        c.column = f.column;
        c.message = f.message;
        findings << c;
    }
    for (const PlatformFinding& f : platform.findings) told.insert(f.file);
    if (platform.readable) return true;

    const QString id = str(document->meta().get_string(CYBERIADA_META_PLATFORM));
    const PlatformDescription* found = id.isEmpty() ? nullptr : PlatformCatalog::instance().description(id);
    QString reason;
    if (id.isEmpty()) reason = tr("the document names no platform");
    else if (!found) reason = tr("the platform %1 has no description").arg(id);
    else if (!found->readable) reason = tr("the description of the platform %1 is broken").arg(id);
    else {
        reason = tr("the platform %1 is described for %2, not for %3")
            .arg(id, found->language, str(document->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
    }
    report("PROG-1", SEVERITY_INFO, QString(), tr("%1: the parts and the events are not checked").arg(reason));
    return false;
}

void ProjectChecks::architecture(const Cyberiada::Document* document)
{
    if (!document || !document->is_architecture()) return;
    // the definitions of the file's project first (EDIT-PROJ-8)
    const ProjectLibraryScope library(file.isEmpty() ? ElementLibrary::instance().projectFolder() : projectRoot(file));
    for (const Cyberiada::ArchFinding& f : document->check_arch()) {
        report(str(f.rule), SEVERITY_ERROR, str(f.element), str(f.message));
    }
    // a refining circuit takes the records of its block diagram as edited
    const QString refined = ProjectFiles::refinedFile(document, file);
    ArchRefinement refinement;
    if (!refined.isEmpty()) {
        QString error;
        const bool there = QFileInfo(refined).isFile();
        refinement = ArchRefinement::given(there ? files.document(refined, &error) : nullptr, refined);
        if (there && !refinement.document) refinement.state = ArchRefinement::Unreadable;
    }
    const ArchLayout layout(document, ArchMetrics(), false, refined.isEmpty() ? nullptr : &refinement);
    const ArchNets nets(document, layout);
    const QString platform = str(document->meta().get_string(CYBERIADA_META_PLATFORM));
    schemes(document, layout);
    // a diagram of systems has no platform of its own
    bool hardware = false;
    for (const ArchElementPlace& place : layout.elements()) {
        if (!isElement(place)) continue;
        element(place);
        // the records of the block diagram are checked there
        if (!place.owner) {
            reference(place);
            run(place, platform);
        } else if (!place.records()->get_run().empty()) {
            const QString program = place.recordPath(place.records()->get_run());
            if (QFileInfo(program).isFile()) programs << ProjectFiles::clean(program);
        }
        hardware = hardware || (place.known && (place.definition.kind == ELEMENT_KIND_BOARD ||
                                                place.definition.kind == ELEMENT_KIND_DEVICE));
    }
    connections(document, layout, nets);
    junctions(document, layout);
    wires(layout);
    if (platform.isEmpty() && !hardware) return;
    const PlatformDescription description = ExecutionContext::platformOf(document, file);
    if (!described(description, document)) return;
    for (const ArchElementPlace& place : layout.elements()) {
        if (isElement(place) && !place.owner) boardSettings(description, place);
    }
    boardParts(description, layout, nets);
    drivenElements(description, layout, nets);
}

void ProjectChecks::element(const ArchElementPlace& place)
{
    const QString id = str(place.element->get_id());
    const QString type = str(archElement(place)->get_element_type());
    if (type.isEmpty()) return;      // ARCH-4 of the library
    const ElementDefinition* definition = ElementLibrary::instance().definition(type);
    if (!definition) {
        report("ARCH-9", SEVERITY_ERROR, id, tr("the element library has no type '%1'").arg(type));
        return;
    }
    if (!told.contains(definition->file)) {
        told.insert(definition->file);
        for (const ElementFinding& f : definition->findings) {
            CheckFinding c;
            c.rule = f.rule;
            c.severity = f.severity;
            c.file = definition->file;
            c.line = f.line;
            c.message = f.message;
            findings << c;
        }
    }
    if (!definition->readable) {
        report("ARCH-9", SEVERITY_ERROR, id, tr("the definition of the type '%1' is broken").arg(type));
        return;
    }
    // the ports of a system are those of its architecture
    for (const ArchPortPlace& port : place.ports) {
        if (port.port && !port.known && !place.system()) {
            report("ARCH-9", SEVERITY_ERROR, str(port.port->get_id()),
                   tr("the type '%1' has no port '%2'").arg(type, port.name));
        }
    }
    if (!place.owner) parameters(place);
}

void ProjectChecks::parameters(const ArchElementPlace& place)
{
    const QString id = str(place.element->get_id());
    const Cyberiada::ArchElement* element = archElement(place);
    for (const Cyberiada::Record& record : element->get_records()) {
        const QString name = str(record.name), value = str(record.value).trimmed();
        // <component>.<parameter>: a setting of the platform (ARCH-11)
        if (ArchEditor::reservedRecord(name) || name.contains('.')) continue;
        const ElementParameter* parameter = place.definition.parameter(name);
        if (!parameter) {
            report("ARCH-9", SEVERITY_ERROR, id,
                   tr("the type '%1' has no parameter '%2'").arg(place.definition.id, name));
            continue;
        }
        switch (ArchEditor::parameterFit(*parameter, value)) {
        case ArchEditor::valueFits:
            break;
        case ArchEditor::valueNotListed:
            report("ARCH-9", SEVERITY_ERROR, id,
                   tr("%1: '%2' is not one of: %3").arg(name, value, parameter->choices.join(", ")));
            break;
        case ArchEditor::valueNoNumber:
            report("ARCH-9", SEVERITY_ERROR, id,
                   parameter->unit.isEmpty() ? tr("%1: '%2' is not a number").arg(name, value)
                                             : tr("%1: '%2' is not a number of %3").arg(name, value, parameter->unit));
            break;
        case ArchEditor::valueOutOfRange:
            report("ARCH-9", SEVERITY_ERROR, id,
                   tr("%1: '%2' is out of %3").arg(name, value, ArchEditor::rangeText(*parameter)));
            break;
        }
    }
    for (const ElementParameter& parameter : place.definition.parameters) {
        if (parameter.required && !element->has_record(parameter.name.toStdString())) {
            report("ARCH-9", SEVERITY_ERROR, id, tr("the parameter '%1' is not set").arg(parameter.name));
        }
    }
}

void ProjectChecks::reference(const ArchElementPlace& place)
{
    const QString id = str(place.element->get_id());
    const ArchReference& r = place.reference;
    const std::string record = CYBERIADA_ARCH_RECORD_ARCHITECTURE;
    const QString target = archElement(place)->has_record(record) ? str(archElement(place)->get_record(record)) : QString();
    switch (r.state) {
    case ArchReference::None:
        if (place.system()) report("ARCH-16", SEVERITY_ERROR, id, tr("a system needs its architecture/"));
        return;
    // nothing to be relative to yet
    case ArchReference::Unsaved:
        return;
    case ArchReference::Missing:
    case ArchReference::Unreadable:
    case ArchReference::Foreign:
    case ArchReference::Cycle:
        report("ARCH-16", SEVERITY_ERROR, id,
               tr("architecture/ %1: %2").arg(target, r.reason()));
        return;
    case ArchReference::Read:
        break;
    }
    if (!place.system()) return;
    for (const ArchPortPlace& port : place.ports) {
        if (port.port && !port.known) {
            report("ARCH-16", SEVERITY_ERROR, str(port.port->get_id()),
                   tr("%1 has no boundary port '%2'").arg(target, port.name));
        }
    }
    const Cyberiada::Element* level = levelOf(place.element);
    if (!level || r.level.isEmpty()) return;
    const QString kind = str(static_cast<const Cyberiada::Level*>(level)->get_level_kind());
    if (kind != r.level) {
        report("ARCH-15", SEVERITY_ERROR, id,
               tr("the system is on the level %1, its diagram is of the level %2").arg(kind, r.level));
    }
}

void ProjectChecks::schemes(const Cyberiada::Document* document, const ArchLayout& layout)
{
    const QString scheme = str(document->meta().get_string(ARCH_META_SCHEME));
    if (!scheme.isEmpty() && scheme != ARCH_SCHEME_BLOCK && scheme != ARCH_SCHEME_CIRCUIT) {
        report("ARCH-17", SEVERITY_ERROR, QString(), tr("the scheme '%1' is neither %2 nor %3")
               .arg(scheme, ARCH_SCHEME_BLOCK, ARCH_SCHEME_CIRCUIT));
    }
    const QString refines = str(document->meta().get_string(ARCH_META_REFINES));
    if (layout.scheme() == ArchScheme::Block) {
        if (!refines.isEmpty()) report("ARCH-17", SEVERITY_ERROR, QString(), tr("a block diagram refines nothing"));
        for (const ArchElementPlace& place : layout.elements()) {
            if (isElement(place) && place.known && place.definition.circuit()) {
                report("ARCH-17", SEVERITY_ERROR, str(place.element->get_id()),
                       tr("a block diagram has no %1: it is of the circuit").arg(str(archElement(place)->get_element_type())));
            }
        }
        for (const QString& junction : layout.junctionIds()) {
            report("ARCH-17", SEVERITY_ERROR, junction, tr("a block diagram has no junctions"));
        }
        const QStringList circuits = files.refiningCircuits(file);
        if (circuits.size() > 1) {
            QStringList names;
            for (const QString& c : circuits) names << QFileInfo(c).fileName();
            report("ARCH-17", SEVERITY_ERROR, QString(), tr("the block diagram is refined by %1").arg(names.join(", ")));
        }
        QString error;
        const Cyberiada::Document* circuit = circuits.isEmpty() ? nullptr : files.document(circuits.first(), &error);
        if (circuit) pair(document, file, circuit, circuits.first());
        return;
    }
    if (refines.isEmpty()) return;
    const ArchRefinement& refinement = layout.refinement();
    if (refinement.state != ArchRefinement::Read) {
        report("ARCH-17", SEVERITY_ERROR, QString(), tr("refines/ %1: %2").arg(refines, refinement.reason()));
        return;
    }
    const QString own = str(document->meta().get_string(CYBERIADA_META_PLATFORM));
    const QString other = str(refinement.document->meta().get_string(CYBERIADA_META_PLATFORM));
    if (own != other) {
        report("ARCH-17", SEVERITY_ERROR, QString(), tr("the block diagram is of the platform '%1', the circuit of '%2'")
               .arg(other, own));
    }
    QStringList others = files.refiningCircuits(refinement.file);
    others.removeAll(file);
    if (!others.isEmpty()) {
        QStringList names;
        for (const QString& c : others) names << QFileInfo(c).fileName();
        report("ARCH-17", SEVERITY_ERROR, QString(), tr("the block diagram is refined by %1 too").arg(names.join(", ")));
    }
    for (const ArchElementPlace& place : layout.elements()) {
        if (!place.owner) continue;
        QStringList stored;
        for (const Cyberiada::Record& record : archElement(place)->get_records()) {
            if (record.name != CYBERIADA_ARCH_RECORD_TYPE) stored << str(record.name) + "/";
        }
        if (!stored.isEmpty()) {
            report("ARCH-17", SEVERITY_ERROR, str(place.element->get_id()),
                   tr("%1 is of the block diagram, which owns it").arg(stored.join(", ")));
        }
    }
    pair(refinement.document, refinement.file, document, file);
}

// the pins of the ports a block diagram links: a bus port gives each of its members its pin
static QHash<QString, QStringList> linkedPins(const ArchElementPlace& place, const BoardPins& pins)
{
    QHash<QString, QStringList> linked;
    for (const ArchPortPlace& port : place.ports) {
        if (!port.definition.members.isEmpty()) {
            const QList<BoardPin> bus = pins.bus(place, port.name);
            for (int i = 0; i < bus.size() && i < port.definition.members.size(); i++) {
                linked[port.definition.members.at(i)] << bus.at(i).text();
            }
            continue;
        }
        for (const BoardPin& pin : pins.of(place, port.name)) linked[port.name] << pin.text();
    }
    return linked;
}

// the data links between the ports of the elements: element.port ── element.port, by the connection
static QHash<QString, QString> dataLinks(const ArchLayout& layout)
{
    QHash<QString, QString> links;
    for (const ArchWirePlace& wire : layout.wires()) {
        if (!wire.dataLink) continue;
        QStringList ends;
        for (const std::string& id : {wire.connection->source_element_id(), wire.connection->target_element_id()}) {
            QString element, name;
            if (layout.portOf(QString::fromStdString(id), &element, &name)) ends << element + "." + name;
        }
        if (ends.size() != 2) continue;
        std::sort(ends.begin(), ends.end());
        links.insert(ends.join(QString::fromUtf8(LINK_SEPARATOR)), QString::fromStdString(wire.connection->get_id()));
    }
    return links;
}

void ProjectChecks::pair(const Cyberiada::Document* blocks, const QString& blocksFile,
                         const Cyberiada::Document* circuit, const QString& circuitFile)
{
    if (pairs.contains(circuitFile)) return;
    pairs.insert(circuitFile);
    const ArchRefinement refinement = ArchRefinement::given(blocks, blocksFile);
    const ArchLayout blockLayout(blocks), circuitLayout(circuit, ArchMetrics(), false, &refinement);
    const ArchNets blockNets(blocks, blockLayout), circuitNets(circuit, circuitLayout);
    const BoardPins blockPins(blockLayout, blockNets, blockLayout.platform());
    const BoardPins circuitPins(circuitLayout, circuitNets, circuitLayout.platform());
    for (const ArchElementPlace& place : blockLayout.elements()) {
        if (!isElement(place)) continue;
        const QString id = str(place.element->get_id());
        const ArchElementPlace* other = circuitLayout.element(id);
        if (!other || !isElement(*other)) {
            reportIn(blocksFile, "ARCH-18", SEVERITY_WARNING, id,
                     tr("%1 is not in the circuit %2").arg(id, QFileInfo(circuitFile).fileName()));
            continue;
        }
        const QString type = str(archElement(place)->get_element_type());
        const QString otherType = str(archElement(*other)->get_element_type());
        if (type != otherType) {
            reportIn(circuitFile, "ARCH-18", SEVERITY_ERROR, id,
                     tr("%1 is of the type '%2' here, of '%3' in the block diagram").arg(id, otherType, type));
            continue;
        }
        if (place.board() || place.system()) continue;
        const QHash<QString, QStringList> linked = linkedPins(place, blockPins);
        for (const ArchPortPlace& port : other->ports) {
            if (!linked.contains(port.name)) continue;
            QStringList here, there = linked.value(port.name);
            for (const BoardPin& pin : circuitPins.of(*other, port.name)) here << pin.text();
            here.sort();
            there.sort();
            if (here == there) continue;
            reportIn(circuitFile, "ARCH-18", SEVERITY_ERROR, id,
                     tr("%1.%2 is on %3 here, on %4 in the block diagram")
                     .arg(id, port.name, here.isEmpty() ? tr("no pin") : here.join(", "), there.join(", ")));
        }
    }
    for (const ArchElementPlace& place : circuitLayout.elements()) {
        if (!isElement(place) || (place.known && place.definition.circuit())) continue;
        const QString id = str(place.element->get_id());
        if (!blockLayout.element(id)) {
            reportIn(circuitFile, "ARCH-18", SEVERITY_WARNING, id,
                     tr("%1 is not in the block diagram %2").arg(id, QFileInfo(blocksFile).fileName()));
        }
    }
    const QHash<QString, QString> blockLinks = dataLinks(blockLayout), circuitLinks = dataLinks(circuitLayout);
    for (auto i = blockLinks.constBegin(); i != blockLinks.constEnd(); i++) {
        if (!circuitLinks.contains(i.key())) {
            reportIn(blocksFile, "ARCH-18", SEVERITY_ERROR, i.value(), tr("the data link %1 is not in the circuit").arg(i.key()));
        }
    }
    for (auto i = circuitLinks.constBegin(); i != circuitLinks.constEnd(); i++) {
        if (!blockLinks.contains(i.key())) {
            reportIn(circuitFile, "ARCH-18", SEVERITY_ERROR, i.value(), tr("the data link %1 is not in the block diagram").arg(i.key()));
        }
    }
}

void ProjectChecks::run(const ArchElementPlace& place, const QString& platform)
{
    const QString target = str(archElement(place)->get_run());
    if (target.isEmpty() || file.isEmpty()) return;
    const QString id = str(place.element->get_id());
    const QString path = ProjectFiles::clean(QFileInfo(file).absoluteDir().absoluteFilePath(target));
    if (!QFileInfo(path).isFile()) {
        report("arch-run", SEVERITY_ERROR, id, tr("run/ %1: no such file").arg(target));
        return;
    }
    QString error;
    const Cyberiada::Document* program = files.document(path, &error);
    if (!program) {
        report("arch-run", SEVERITY_ERROR, id, tr("run/ %1: %2").arg(target, error));
        return;
    }
    if (program->is_architecture() || program->get_state_machines().empty()) {
        report("arch-run", SEVERITY_ERROR, id, tr("run/ %1 has no state machine").arg(target));
        return;
    }
    programs << path;
    const QString own = str(program->meta().get_string(CYBERIADA_META_PLATFORM));
    if (own != platform) {
        report("arch-run", SEVERITY_ERROR, id,
               own.isEmpty() ? tr("run/ %1 names no platform, the architecture is of %2").arg(target, platform)
               : platform.isEmpty() ? tr("run/ %1 is of the platform %2, the architecture names none").arg(target, own)
               : tr("run/ %1 is of the platform %2, the architecture of %3").arg(target, own, platform));
    }
}

void ProjectChecks::connections(const Cyberiada::Document* document, const ArchLayout& layout, const ArchNets& nets)
{
    QStringList levels;
    for (const ArchElementPlace& place : layout.elements()) {
        if (place.element->get_type() == Cyberiada::elementLevel) levels << str(place.element->get_id());
    }
    // the nets of a connection already told of
    QSet<int> bad;
    struct End {
        QString                   text, kind, voltage;
        const Cyberiada::Element* level = nullptr;
    };
    for (const Cyberiada::Connection* connection : document->get_architecture()->get_connections()) {
        const QString id = str(connection->get_id());
        const std::string ids[] = { connection->source_element_id(), connection->target_element_id() };
        End ends[sizeof(ids) / sizeof(ids[0])];
        bool found = true;
        for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
            End& end = ends[i];
            QString element, port;
            if (layout.portOf(str(ids[i]), &element, &port)) {
                end.text = element + "." + port;
                end.kind = nets.portKind(element, port, &end.voltage);
                end.level = levelOf(layout.element(element)->element);
            } else {
                const Cyberiada::Element* junction = document->find_element_by_id(ids[i]);
                found = found && junction && junction->get_type() == Cyberiada::elementJunction;
                end.text = str(ids[i]);
                end.kind = KIND_JUNCTION;
                end.level = levelOf(junction);
            }
        }
        if (!found) continue;        // ARCH-6 of the library
        const End& a = ends[0];
        const End& b = ends[1];
        if (!ArchEditor::wirable(a.kind, b.kind, a.voltage, b.voltage)) {
            bad.insert(nets.connectionNet(id));
            report("ARCH-10", SEVERITY_ERROR, id,
                   a.kind == b.kind ? tr("%1 (%2) cannot be wired to %3 (%4)").arg(a.text, a.voltage, b.text, b.voltage)
                                    : tr("%1 (%2) cannot be wired to %3 (%4)").arg(a.text, a.kind, b.text, b.kind));
        }
        if (a.level && b.level &&
            qAbs(levels.indexOf(str(a.level->get_id())) - levels.indexOf(str(b.level->get_id()))) > 1) {
            report("ARCH-15", SEVERITY_ERROR, id, tr("%1 and %2 are on levels that are not neighbours").arg(a.text, b.text));
        }
    }
    netKinds(layout, nets, bad);
}

// two ports of a net wired through a third one: the supply and the ground over a pin
void ProjectChecks::netKinds(const ArchLayout& layout, const ArchNets& nets, const QSet<int>& reported)
{
    struct Member {
        QString element, text, kind, voltage;
    };
    QMap<int, QList<Member>> members;
    QSet<int> bad = reported;
    for (const ArchElementPlace& place : layout.elements()) {
        const QString id = str(place.element->get_id());
        for (const ArchPortPlace& port : place.ports) {
            const int net = nets.portNet(id, port.name);
            if (net < 0 || bad.contains(net)) continue;
            Member m;
            m.element = id;
            m.text = id + "." + port.name;
            m.kind = nets.portKind(id, port.name, &m.voltage);
            QList<Member>& others = members[net];
            for (const Member& other : others) {
                if (ArchEditor::wirable(other.kind, m.kind, other.voltage, m.voltage)) continue;
                bad.insert(net);
                const bool supplies = other.kind == m.kind;
                report("ARCH-10", SEVERITY_ERROR, id,
                       tr("%1 (%2) and %3 (%4) are in one net")
                           .arg(other.text, supplies ? other.voltage : other.kind, m.text, supplies ? m.voltage : m.kind));
                break;
            }
            others << m;
        }
    }
}

void ProjectChecks::junctions(const Cyberiada::Document* document, const ArchLayout& layout)
{
    QHash<QString, int> wires;
    for (const Cyberiada::Connection* connection : document->get_architecture()->get_connections()) {
        wires[str(connection->source_element_id())]++;
        wires[str(connection->target_element_id())]++;
    }
    for (const QString& id : layout.junctionIds()) {
        const int count = wires.value(id);
        if (count < JUNCTION_WIRES) {
            report("arch-junction", SEVERITY_WARNING, id,
                   count ? tr("the junction has one wire") : tr("the junction has no wires"));
        }
    }
}

void ProjectChecks::wires(const ArchLayout& layout)
{
    for (const ArchWirePlace& wire : layout.wires()) {
        if (!wire.stored) continue;
        QStringList through;
        for (const ArchElementPlace& place : layout.elements()) {
            if (isElement(place) && ArchRouter::through(wire.route, QRectF(
                    place.scene - QPointF(place.size.width(), place.size.height()) / 2, place.size))) {
                through << str(place.element->get_id());
            }
        }
        if (!through.isEmpty()) {
            report("arch-wire", SEVERITY_WARNING, str(wire.connection->get_id()),
                   tr("the wire is drawn through %1").arg(through.join(", ")));
        }
    }
}

void ProjectChecks::boardParts(const PlatformDescription& platform, const ArchLayout& layout, const ArchNets& nets)
{
    QMap<QString, QString> boards;
    for (const ArchElementPlace& place : layout.elements()) {
        const QString id = str(place.element->get_id());
        for (const BoardPart& part : place.parts) {
            if (part.kind == BoardPart::Builtin) {
                const QString type = BoardHardware::typeOf(platform, part.id);
                if (part.type != type) {
                    report("ARCH-11", SEVERITY_ERROR, id,
                           tr("%1: the component of the platform %2 is of the type '%3', not '%4'")
                               .arg(part.id, platform.id, type, part.type));
                }
                continue;
            }
            const PlatformComponent* driver = platform.driver(part.type);
            if (!driver || !driver->software) {
                report("ARCH-11", SEVERITY_ERROR, id,
                       tr("%1: the platform %2 has no timer and no port of the type '%3'").arg(part.id, platform.id, part.type));
            }
            const QString other = boards.value(part.id);
            boards.insert(part.id, id);
            // a name that is not formal is ARCH-7 of the library
            if (platform.module(part.id) || platform.instance(part.id)) {
                report("ARCH-14", SEVERITY_ERROR, id,
                       tr("the name '%1' is of a component of the platform %2").arg(part.id, platform.id));
            } else if (layout.element(part.id)) {
                report("ARCH-14", SEVERITY_ERROR, id, tr("the name '%1' of a part is of an element too").arg(part.id));
            } else if (!other.isEmpty()) {
                report("ARCH-14", SEVERITY_ERROR, id,
                       tr("the name '%1' of a part is of one on the board %2 too").arg(part.id, other));
            }
        }
        if (place.board()) boardPorts(platform, layout, nets, place);
    }
}

// the pins of the ports and of the built-ins: ARCH-12, ARCH-13 and the limit of a driver
void ProjectChecks::boardPorts(const PlatformDescription& platform, const ArchLayout& layout, const ArchNets& nets,
                               const ArchElementPlace& place)
{
    const QString id = str(place.element->get_id());
    QHash<QString, int> count;
    QHash<QString, QString> taken;
    for (const BoardPart& part : place.parts) {
        const PlatformComponent* driver = part.kind == BoardPart::Port ? platform.driver(part.type) : nullptr;
        const PlatformParameter* parameter = driver ? driver->pin() : nullptr;
        if (!parameter) continue;
        if (driver->limit && ++count[driver->name] == driver->limit + 1) {
            report("ARCH-11", SEVERITY_ERROR, id,
                   tr("%1: the platform %2 has at most %3 of '%4'")
                       .arg(part.id, platform.id).arg(driver->limit).arg(driver->name));
        }
        const QString name = part.pin(), pin = id + "." + name;
        if (platform.pinNumber(place.definition, name) < 0) {
            report("ARCH-12", SEVERITY_ERROR, id,
                   name.isEmpty() ? tr("%1 has no pin").arg(part.id)
                                  : tr("%1: the board %2 has no pin '%3'").arg(part.id, id, name));
            continue;
        }
        if (!place.definition.port(name)->capabilities.contains(parameter->capability)) {
            report("ARCH-12", SEVERITY_ERROR, id,
                   tr("%1 needs a pin with %2, %3 has none").arg(part.id, parameter->capability, pin));
        }
        if (taken.contains(name)) {
            report("ARCH-13", SEVERITY_ERROR, id, tr("%1 is used by %2 and %3").arg(pin, taken.value(name), part.id));
            continue;
        }
        taken.insert(name, part.id);
        // a program may use the levels together, the author is told (ARCH-extension 7, ARCH-13)
        const QStringList users = BoardPins::users(layout, nets, platform, id, name);
        if (!users.isEmpty()) {
            report("ARCH-13", SEVERITY_WARNING, id,
                   tr("%1 is used by the port %2 and by %3").arg(pin, part.id, users.join(", ")));
        }
    }
    for (const BoardHardware& hardware : place.hardware) {
        for (const QString& pin : hardware.used ? hardware.ports : QStringList()) {
            if (platform.pinNumber(place.definition, pin) < 0) continue;
            QStringList users = BoardPins::users(layout, nets, platform, id, pin);
            users.removeAll(hardware.id);
            if (users.isEmpty()) continue;
            // the pins of a module are free while the program leaves it alone
            report("ARCH-13", platform.instance(hardware.id) ? SEVERITY_ERROR : SEVERITY_WARNING, id,
                   tr("%1 is used by %2 and %3").arg(id + "." + pin, hardware.id, users.join(", ")));
        }
    }
}

void ProjectChecks::boardSettings(const PlatformDescription& platform, const ArchElementPlace& place)
{
    const QString id = str(place.element->get_id());
    const bool board = place.board();
    if (board && !platform.board.isEmpty() && place.definition.id != platform.board) {
        report("arch-board", SEVERITY_WARNING, id,
               tr("the board of the platform %1 is %2").arg(platform.id, platform.board));
    }
    for (const Cyberiada::Record& record : archElement(place)->get_records()) {
        const QString name = str(record.name), value = str(record.value).trimmed();
        QString component, field;
        if (!BoardPart::split(name, &component, &field) || !place.known) continue;
        if (!board) {
            report("ARCH-11", SEVERITY_ERROR, id, tr("%1: only a board has settings of the platform").arg(name));
            continue;
        }
        const PlatformComponent* found = platform.component(component);
        if (const BoardPart* part = BoardPart::find(place.parts, component)) {
            // its type, its name and its pin are told by boardParts()
            if (field == CYBERIADA_ARCH_RECORD_TYPE || field == CYBERIADA_ARCH_RECORD_NAME ||
                field == CYBERIADA_ARCH_RECORD_DESCRIPTION) continue;
            if (part->kind != BoardPart::Builtin) {
                found = platform.driver(part->type);
                if (!found || !found->software || (found->pin() && found->pin()->name == field)) continue;
            }
        }
        const PlatformParameter* parameter = found ? found->parameter(field) : nullptr;
        if (!found) {
            report("ARCH-11", SEVERITY_ERROR, id,
                   tr("%1: the platform %2 has no component '%3'").arg(name, platform.id, component));
        } else if (!parameter) {
            report("ARCH-11", SEVERITY_ERROR, id,
                   tr("%1: the component '%2' has no parameter '%3'").arg(name, component, field));
        } else if (!parameter->choices.isEmpty() && !parameter->choices.contains(value)) {
            report("ARCH-11", SEVERITY_ERROR, id,
                   tr("%1: '%2' is not one of: %3").arg(name, value, parameter->choices.join(", ")));
        }
    }
}

void ProjectChecks::drivenElements(const PlatformDescription& platform, const ArchLayout& layout, const ArchNets& nets)
{
    const BoardPins pins(layout, nets, platform);
    struct Use {
        QString element, port;
        bool    shared;
    };
    // by the net: the parts on one board pin
    QMap<int, QList<Use>> uses;
    for (const ArchElementPlace& place : layout.elements()) {
        if (!isElement(place) || !place.known) continue;
        const QString id = str(place.element->get_id());
        const QString type = place.definition.id;
        const PlatformComponent* driver = platform.driver(type);
        if (!driver) {
            if (place.definition.kind == ELEMENT_KIND_DEVICE) {
                report("ARCH-11", SEVERITY_ERROR, id,
                       tr("the platform %1 has no driver of the type '%2'").arg(platform.id, type));
            }
            continue;
        }
        if (platform.module(id) || platform.instance(id)) {
            report("ARCH-14", SEVERITY_ERROR, id,
                   tr("the name '%1' is of a component of the platform %2").arg(id, platform.id));
        }
        // the ports the driver takes a pin from, then those that need a capability
        QStringList ports;
        QSet<QString> named, optional, shared;
        for (const PlatformParameter& parameter : driver->parameters) {
            if (parameter.ports.isEmpty()) continue;
            for (const QString& port : parameter.ports) named.insert(port);
            // of several ports one is enough; the first is told of when none is wired
            BoardPin pin;
            QString port = pins.port(place, parameter.ports, &pin);
            for (int i = 0; port.isEmpty() && i < parameter.ports.size(); i++) {
                if (pins.of(place, parameter.ports.at(i)).size() > 1) port = parameter.ports.at(i);
            }
            if (port.isEmpty() && parameter.ports.size() > 1) {
                if (parameter.required()) {
                    report("ARCH-12", SEVERITY_ERROR, id,
                           tr("%1: none of the ports %2 is wired to a pin of the board").arg(id, parameter.ports.join(", ")));
                }
                continue;
            }
            if (port.isEmpty()) port = parameter.ports.first();
            if (ports.contains(port)) continue;
            ports << port;
            if (!parameter.required()) optional.insert(port);
            if (parameter.shared) shared.insert(port);
        }
        for (const ElementPort& port : place.definition.ports) {
            if (!port.requires.isEmpty() && !named.contains(port.name)) ports << port.name;
            if (port.shared) shared.insert(port.name);
        }
        // the pin of a use: of another part but a shared one too
        auto use = [&](const BoardPin& pin, const QString& name, bool sharedUse) {
            Use made;
            made.element = id;
            made.port = name;
            made.shared = sharedUse;
            const int net = nets.portNet(pin.element, pin.port);
            for (const Use& other : uses.value(net)) {
                if (other.element == id || (other.shared && made.shared)) continue;
                report("ARCH-13", SEVERITY_ERROR, id,
                       tr("%1 is used by %2.%3 and %4.%5").arg(pin.text(), other.element, other.port, id, name));
                break;
            }
            uses[net] << made;
        };
        // a bus port of a block diagram: the pins of the board's bus port (ARCH-extension 3.4)
        for (const ElementPort& port : place.definition.ports) {
            if (port.members.isEmpty()) continue;
            const QList<BoardPin> bus = pins.bus(place, port.name);
            if (bus.isEmpty()) {
                report("ARCH-12", SEVERITY_ERROR, id, tr("%1.%2 is linked to no %2 of the board").arg(id, port.name));
                continue;
            }
            for (int i = 0; i < bus.size() && i < port.members.size(); i++) use(bus.at(i), port.members.at(i), true);
        }
        for (const QString& name : ports) {
            const QList<BoardPin> found = pins.of(place, name);
            if (found.isEmpty()) {
                if (!optional.contains(name)) {
                    report("ARCH-12", SEVERITY_ERROR, id, tr("%1.%2 is wired to no pin of the board").arg(id, name));
                }
                continue;
            }
            if (found.size() > 1) {
                report("ARCH-12", SEVERITY_ERROR, id, tr("%1.%2 is wired to several pins: %3").arg(id, name, pinsText(found)));
                continue;
            }
            const ElementPort* port = place.definition.port(name);
            if (port && !port->requires.isEmpty() && !found.first().capabilities.contains(port->requires)) {
                report("ARCH-12", SEVERITY_ERROR, id,
                       tr("%1.%2 needs a pin with %3, %4 has none").arg(id, name, port->requires, found.first().text()));
            }
            // the net of the pin: a part may be behind a resistor
            use(found.first(), name, shared.contains(name));
        }
    }
}

void ProjectChecks::program(const Cyberiada::Document* document)
{
    if (!document || document->is_architecture()) return;
    if (document->is_fa()) {
        try {
            for (const Cyberiada::FAFinding& f : document->check_fa()) {
                report(str(f.requirement), SEVERITY_ERROR, str(f.element), str(f.message));
            }
        } catch (const Cyberiada::Exception& e) {
            report(FILE_RULE, SEVERITY_ERROR, QString(), tr("the automaton is not checked: %1").arg(str(e.str())));
        }
        return;
    }
    const PlatformDescription platform = ExecutionContext::platformOf(document, file);
    const bool known = described(platform, document);
    for (const Cyberiada::StateMachine* machine : document->get_state_machines()) {
        if (!known) {
            aliases(ProgramEvents(PlatformDescription(), machine), machine, false);
            continue;
        }
        for (const ProgramComponent& c : ExecutionContext::components(machine)) {
            if (platform.module(c.type) || platform.driver(c.type) || ExecutionContext::isConstants(c.type) ||
                ExecutionContext::isAliases(c.type)) continue;
            report("PROG-2", SEVERITY_ERROR, c.element,
                   c.type.isEmpty() ? tr("the component '%1' has no type/").arg(c.id)
                                    : tr("the platform %1 has no component type '%2'").arg(platform.id, c.type));
        }
        events(platform, machine);
        const CodeLanguage* language =
            CodeStyle::instance().find(str(document->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
        if (language && language->id == LANGUAGE_C) names(platform, machine, language);
    }
}

void ProjectChecks::names(const PlatformDescription& platform, const Cyberiada::StateMachine* machine,
                          const CodeLanguage* language)
{
    const ProgramCode code(machine, language);
    const QSet<QString> data = ProgramNames::dataNames(files.dataFiles());
    QStringList known = code.declaredNames().values() + code.componentIds() + data.values();
    const ProgramComponent* lines = code.constants();
    for (int i = 0; lines && i < lines->values.size(); i++) known << lines->values.at(i).first;
    const QSet<QString> scripts = ProgramNames::scriptNames(code, file, files);
    known += scripts.values();
    known.sort();
    for (const QString& name : ProgramNames::lost(code, platform, data + scripts)) {
        QString message = tr("%1 is declared nowhere: not in the program, the data or the platform %2").arg(name, platform.id);
        const QString nearest = ProgramEvents::nearestOf(name, known);
        if (!nearest.isEmpty()) message += "; " + nearest + "?";
        report("PROG-6", SEVERITY_WARNING, code.element(name), message);
        findings.last().subject = name;
    }
}

QString ProjectChecks::eventProblem(const ProgramEvents& events, const QString& event)
{
    const QString id = event.section('.', 0, 0), name = event.section('.', 1);
    switch (events.source(event)) {
    case ProgramEvents::raised:
        break;
    case ProgramEvents::noPart:
        return tr("%1: the program has no part '%2'").arg(event, id);
    case ProgramEvents::noEvent:
        return tr("%1: the part '%2' (%3) has no event '%4'").arg(event, id, events.context().instance(id)->type, name);
    case ProgramEvents::nobody: {
        QString message = tr("%1: nothing of the platform %2 raises the event").arg(event, events.context().platform().id);
        const QString nearest = events.nearest(event);
        if (!nearest.isEmpty()) message += ": " + nearest + "?";
        if (!events.readers().isEmpty()) {
            message += "; " + tr("one typed in is listed in events/ of %1").arg(events.readers().join(", "));
        }
        return message;
    }
    }
    return QString();
}

void ProjectChecks::events(const PlatformDescription& platform, const Cyberiada::StateMachine* machine)
{
    const ProgramEvents known(platform, machine);
    aliases(known, machine, true);
    QStringList names;
    for (const QPair<QString, QString>& alias : known.aliases()) names << alias.first;
    Uses uses;
    uses.collect(machine);
    for (const auto& trigger : uses.triggers) {
        // the parameters of the event are its own matter, an alias is told by its own rule
        const QString event = ProgramCode::eventName(trigger.first);
        if (ProgramEvents::isSpecial(event) || names.contains(event)) continue;
        const QString problem = eventProblem(known, event);
        if (!problem.isEmpty()) report("PROG-3", SEVERITY_ERROR, trigger.second, problem);
    }
}

// the names of the events the author gives; described: the events of the platform are known
void ProjectChecks::aliases(const ProgramEvents& events, const Cyberiada::StateMachine* machine, bool described)
{
    const NamedValues all = events.aliases();
    if (all.isEmpty()) return;
    QStringList names, used, seen;
    for (const QPair<QString, QString>& alias : all) names << alias.first;
    Uses uses;
    uses.collect(machine);
    for (const auto& trigger : uses.triggers) used << ProgramCode::eventName(trigger.first);
    for (const ProgramComponent& c : ExecutionContext::components(machine)) {
        if (!ExecutionContext::isAliases(c.type)) continue;
        for (const QPair<QString, QString>& alias : c.values) {
            const QString& name = alias.first;
            if (ExecutionContext::isServiceRecord(name)) continue;
            const QStringList named = ProgramEvents::eventsOf(alias.second);
            QString problem = events.aliasProblem(name, name);
            if (problem.isEmpty() && seen.contains(name)) problem = tr("the alias '%1' is given twice").arg(name);
            else if (problem.isEmpty() && named.size() != 1) problem = tr("the alias '%1' names one event").arg(name);
            else if (problem.isEmpty() && names.contains(named.first())) {
                problem = tr("'%1' is the alias of an alias, '%2'").arg(name, named.first());
            } else if (problem.isEmpty() && described) {
                problem = eventProblem(events, named.first());
                if (!problem.isEmpty()) problem = tr("the alias '%1' of %2").arg(name, problem);
            }
            if (!problem.isEmpty()) report(RULE_ALIAS, SEVERITY_ERROR, c.element, problem);
            else if (!used.contains(name)) {
                report(RULE_ALIAS, SEVERITY_WARNING, c.element, tr("no trigger uses the alias '%1'").arg(name));
            }
            seen << name;
        }
    }
}
