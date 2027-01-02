/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The canonical document/scene dump for the batch mode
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
#include <string>
#include <vector>

#include <QDir>
#include <QString>
#include <QUndoStack>
#include <QStringList>
#include <QLineF>

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

#include "calibration.h"
#include "cyberiadasm_dump.h"
#include "text_document.h"
#include "data_context.h"
#include "data_description.h"
#include "data_document.h"
#include "data_stores_model.h"
#include "data_table_model.h"
#include "code_editor.h"
#include "code_highlighter.h"
#include "program_events.h"
#include "markdown_importer.h"
#include "markdown_objects.h"
#include "markdown_outline_model.h"
#include "json_text.h"
#include "diff_document.h"
#include "text_diff_document.h"
#include "cyberiadasm_editor_subject_item.h"
#include "plugin_runner.h"
#include <algorithm>
#include "smeditor_window.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_arch_items.h"
#include "editable_text_item.h"
#include "settings_manager.h"
#include "element_library.h"
#include "execution_context.h"
#include "program_interface.h"
#include "platform_catalog.h"
#include "project_model.h"
#include "project_root.h"
#include "record_document.h"
#include "records_document.h"
#include "sync_engine.h"

// an untitled document before its first edit has no root yet
void dumpDocument(CyberiadaSMModel* model, std::ostream& os)
{
	if (!model->rootDocument()) {
		os << "(empty)" << std::endl;
		return;
	}
	os << *model->rootDocument() << std::endl;
}

static const char* elementTypeName(Cyberiada::ElementType t)
{
	switch (t) {
	case Cyberiada::elementRoot:           return "Document";
	case Cyberiada::elementSM:             return "State Machine";
	case Cyberiada::elementSimpleState:    return "Simple State";
	case Cyberiada::elementCompositeState: return "Composite State";
	case Cyberiada::elementComment:        return "Comment";
	case Cyberiada::elementFormalComment:  return "Formal Comment";
	case Cyberiada::elementInitial:        return "Initial";
	case Cyberiada::elementFinal:          return "Final";
	case Cyberiada::elementChoice:         return "Choice";
	case Cyberiada::elementTerminate:      return "Terminate";
	case Cyberiada::elementShallowHistory: return "Shallow History";
	case Cyberiada::elementDeepHistory:    return "Deep History";
	case Cyberiada::elementSubmachineState: return "Submachine State";
	case Cyberiada::elementEntryPoint:     return "Entry Point";
	case Cyberiada::elementExitPoint:      return "Exit Point";
	case Cyberiada::elementTransition:     return "Transition";
	case Cyberiada::elementArchitecture:   return "Architecture";
	case Cyberiada::elementArchElement:    return "Element";
	case Cyberiada::elementPort:           return "Port";
	case Cyberiada::elementJunction:       return "Junction";
	case Cyberiada::elementLevel:          return "Level";
	case Cyberiada::elementConnection:     return "Connection";
	default:                               return "Unknown";
	}
}

// a fixed 2-decimal coordinate, locale-independent, without -0.00. A subject link's
// ends and underline derive from the drawn text layout and jitter sub-pixel across
// font renderers; the batch comparison masks those coordinates, so the dump reports
// the true value and the polygon reads it within its tolerance.
static QString sceneNumber(double v)
{
	double r = v;
	if (r == 0.0) r = 0.0;  // avoid the -0 output
	return QString::number(r, 'f', 2);
}

// the == scene accumulation the dump reader applies: the sum of item->pos() over the
// element and its model ancestors. The children of a composite live in its StateRegion,
// a non-model item offset below the title, which the == scene lines do not show - so a
// nested element's reconstructed origin omits that title-band offset unless the reader
// adds the region of the == document.
static QPointF dumpSceneOrigin(CyberiadaSMEditorScene* scene, const Cyberiada::Element* element)
{
	QPointF o;
	for (const Cyberiada::Element* e = element; e != NULL; e = e->get_parent()) {
		QGraphicsItem* it = scene->getMap().value(e->get_id(), NULL);
		if (it) o += it->pos();
	}
	return o;
}

// a link end comes back in true scene coordinates; the dumped element rects omit the
// StateRegion title-band offset of a nested owner, so bring the end into the same frame
// (subtract that offset) and it lies on the dumped comment/target border (EDIT-EDGE-17/19)
static QPointF inDumpFrame(CyberiadaSMEditorScene* scene, const Cyberiada::Element* owner, const QPointF& p)
{
	if (!owner) return p;
	QGraphicsItem* it = scene->getMap().value(owner->get_id(), NULL);
	if (!it) return p;
	return p - (it->scenePos() - dumpSceneOrigin(scene, owner));
}

static QString escapeText(const QString& text);

// the drawn links of a comment: their target and ends (EDIT-EDGE-6/17), a fragment
// with its underline in the frame of the target (EDIT-EDGE-21)
static void dumpSubjectLinks(CyberiadaSMEditorScene* scene, const Cyberiada::Element* comment,
							 int depth, std::ostream& os)
{
	QList<CyberiadaSMEditorSubjectItem*> links = scene->subjectLinks(comment->get_id());
	for (CyberiadaSMEditorSubjectItem* link : links) {
		if (!link->isVisible()) continue;
		const Cyberiada::Element* target = link->subject().get_element();
		QPointF from = inDumpFrame(scene, comment, link->sourceEnd());
		QPointF to = inDumpFrame(scene, target, link->targetEnd());
		QString fragment;
		if (link->subject().has_fragment()) {
			QString f = escapeText(QString::fromStdString(link->subject().get_fragment()));
			fragment = QString(", fragment: '%1'").arg(f.replace("'", "\\'"));
			QStringList lines;
			for (const QLineF& l : link->underline()) {
				QPointF a = inDumpFrame(scene, target, l.p1()), b = inDumpFrame(scene, target, l.p2());
				lines << QString("(%1; %2; %3)").arg(sceneNumber(a.x()), sceneNumber(a.y()), sceneNumber(b.x()));
			}
			if (!lines.isEmpty()) fragment += ", underline: [" + lines.join(", ") + "]";
		}
		os << std::string(size_t(depth) * 2, ' ') << "Subject Link: {index: " << link->getIndex()
		   << ", target: '" << (target ? target->get_id() : std::string()) << "', "
		   << QString("from: (%1; %2), to: (%3; %4)")
			  .arg(sceneNumber(from.x()), sceneNumber(from.y()), sceneNumber(to.x()), sceneNumber(to.y()))
			  .toStdString()
		   << fragment.toStdString() << "}" << std::endl;
	}
}

// an architecture: the virtual ports of an element, the drawn route and the net of a
// connection (docs/ARCH.md, Batch)
static void dumpArchPlaces(CyberiadaSMEditorScene* scene, const Cyberiada::Element* element,
						   int depth, std::ostream& os)
{
	const ArchLayout* layout = scene->archLayout();
	const ArchNets* nets = scene->archNets();
	if (!layout || !nets) return;
	QString id = QString::fromStdString(element->get_id());
	std::string indent(size_t(depth) * 2, ' ');
	// a file of another document as written relative to this one, so the dumps stay comparable
	const QDir folder = QFileInfo(layout->documentFile()).absoluteDir();
	auto relative = [&folder](const QString& file) {
		return QFileInfo(file).isAbsolute() ? folder.relativeFilePath(file) : file;
	};
	if (element->get_type() == Cyberiada::elementArchElement) {
		const ArchElementPlace* place = layout->element(id);
		if (!place) return;
		// of an implementing circuit: the records are drawn from the block diagram (EDIT-ARCH-39)
		if (place->owner) {
			os << indent << "Owner: {file: '" << relative(place->ownerFile).toStdString() << "'";
			if (!place->owner->get_title().empty()) os << ", title: '" << place->owner->get_title() << "'";
			os << "}" << std::endl;
		}
		const ArchElementItem* item = dynamic_cast<const ArchElementItem*>(scene->getMap().value(element->get_id(), NULL));
		for (const ArchLink& link : item ? item->links() : QList<ArchLink>()) {
			QPointF p = link.icon.center();
			os << indent << "Link: {" << (link.kind == ArchLink::Program ? "program" : "architecture")
			   << ": '" << relative(link.file).toStdString() << "', "
			   << QString("icon: (%1; %2)").arg(sceneNumber(p.x()), sceneNumber(p.y())).toStdString()
			   << "}" << std::endl;
		}
		for (const ArchBoardBlock& block : item ? item->boardBlocks() : QList<ArchBoardBlock>()) {
			const QPointF p = block.rect.center();
			const std::string pos = QString("pos: (%1; %2)").arg(sceneNumber(p.x()), sceneNumber(p.y())).toStdString();
			if (block.kind == ArchBoardBlock::NewTimer) {
				os << indent << "New Timer: {" << pos << "}" << std::endl;
				continue;
			}
			// hardware of no component is no part
			if (block.id.isEmpty()) continue;
			os << indent << (block.kind == ArchBoardBlock::Hardware ? "Component" : "Timer") << ": {id: '"
			   << block.id.toStdString() << "', " << (block.used ? "" : "free, ") << pos << "}" << std::endl;
		}
		for (const BoardPart& part : place->parts) {
			if (part.kind != BoardPart::Port) continue;
			os << indent << "Port (board): {id: '" << part.id.toStdString() << "', " << part.type.toStdString() << ", pin: '"
			   << part.pin().toStdString() << "'}" << std::endl;
		}
		const ArchReference& reference = place->reference;
		if (reference.state != ArchReference::None || place->system()) {
			QStringList ports;
			for (const ElementPort& port : reference.ports) {
				ports << port.name + ": " + port.kind + (port.voltage.isEmpty() ? QString() : " " + port.voltage) +
						 " " + port.side;
			}
			os << indent << "Reference: {" << reference.stateName().toStdString();
			if (!reference.name.isEmpty()) os << ", name: '" << reference.name.toStdString() << "'";
			if (!reference.levelText().isEmpty()) os << ", level: '" << reference.levelText().toStdString() << "'";
			if (!ports.isEmpty()) os << ", ports: [" << ports.join(", ").toStdString() << "]";
			os << "}" << std::endl;
		}
		for (const ArchPortPlace& port : place->ports) {
			if (port.port) continue;
			os << indent << "Port (virtual): {name: '" << port.name.toStdString() << "', "
			   << QString("pos: (%1; %2)").arg(sceneNumber(port.pos.x()), sceneNumber(port.pos.y())).toStdString()
			   << "}" << std::endl;
		}
	} else if (element->get_type() == Cyberiada::elementConnection) {
		const ArchWirePlace* wire = layout->wire(id);
		if (!wire) return;
		QStringList points;
		for (const QPointF& p : wire->route) {
			points << QString("(%1; %2)").arg(sceneNumber(p.x()), sceneNumber(p.y()));
		}
		QStringList branches;
		for (const QPointF& p : wire->branches) {
			branches << QString("(%1; %2)").arg(sceneNumber(p.x()), sceneNumber(p.y()));
		}
		QStringList members = nets->members(nets->connectionNet(id));
		os << indent << "Route: {points: [" << points.join(", ").toStdString() << "], "
		   << (wire->stored ? "stored" : "drawn") << (wire->dataLink ? ", data link" : "")
		   << ", net: '" << (members.isEmpty() ? std::string() : members.first().toStdString()) << "'"
		   << (branches.isEmpty() ? std::string() : ", branches: [" + branches.join(", ").toStdString() + "]")
		   << "}" << std::endl;
	}
}

static void dumpSceneElement(CyberiadaSMEditorScene* scene, Cyberiada::Element* element,
							 int depth, std::ostream& os)
{
	Cyberiada::ID id = element->get_id();
	QGraphicsItem* item = scene->getMap().value(id, NULL);
	// what a collapsed state hides is not drawn (EDIT-COLL-14)
	if (item && item->isVisible() && element->get_type() != Cyberiada::elementRoot) {
		QPointF p = item->pos();
		QRectF r = item->boundingRect();
		double v[6] = { p.x(), p.y(), r.x(), r.y(), r.width(), r.height() };
		QString numbers[6];
		for (int j = 0; j < 6; j++) {
			if (v[j] == 0.0) v[j] = 0.0;  // avoid the -0.00 output
			// QString::number is locale-independent, unlike printf which
			// follows LC_NUMERIC set by QApplication from the environment
			numbers[j] = QString::number(v[j], 'f', 2);
		}
		QString geometry = QString("pos: (%1; %2), rect: (%3; %4; %5; %6)")
			.arg(numbers[0], numbers[1], numbers[2], numbers[3], numbers[4], numbers[5]);
		std::string color;
		if (Cyberiada::element_has_color(element)) {
			color = ", color: '" + Cyberiada::element_get_color(element) + "'";
		}
		if (CyberiadaSMModel::isCollapsed(element)) color += ", collapsed: yes";
		os << std::string(size_t(depth) * 2, ' ')
		   << elementTypeName(element->get_type())
		   << ": {id: '" << id << "', " << geometry.toStdString() << color << "}" << std::endl;
		if (Cyberiada::element_is_comment(element)) {
			dumpSubjectLinks(scene, element, depth + 1, os);
		}
		dumpArchPlaces(scene, element, depth + 1, os);
	}
	Cyberiada::ElementCollection* collection = dynamic_cast<Cyberiada::ElementCollection*>(element);
	if (collection) {
		const Cyberiada::ElementList& children = collection->get_children();
		for (Cyberiada::ElementList::const_iterator i = children.begin(); i != children.end(); i++) {
			dumpSceneElement(scene, *i, depth + 1, os);
		}
	}
}

void dumpScene(CyberiadaSMEditorScene* scene, CyberiadaSMModel* model, std::ostream& os)
{
	if (!model->rootDocument()) return;
	dumpSceneElement(scene, model->rootDocument(), 0, os);
}

static const char* fontRoleName(FontRole role)
{
	switch (role) {
	case fontRoleStateTitle:    return "title";
	case fontRoleStateAction:   return "action";
	case fontRoleTransition:    return "transition";
	case fontRoleComment:       return "comment";
	case fontRoleFormalComment: return "formal comment";
	default:                    return "unknown";
	}
}

// the text is one line here, so the reference files stay comparable
static QString escapeText(const QString& text)
{
	QString result = text;
	result.replace("\\", "\\\\");
	result.replace("\n", "\\n");
	return result;
}

// the layout is compared at the pixel: the fractions differ between the
// text engines even when the font file and the point size are the same
static QString roundedNumber(double value)
{
	double rounded = double(qRound(value));
	if (rounded == 0.0) rounded = 0.0;  // avoid the -0 output
	return QString::number(rounded, 'f', 0);
}

static void dumpTextElement(CyberiadaSMEditorScene* scene, Cyberiada::Element* element,
							int depth, std::ostream& os)
{
	Cyberiada::ID id = element->get_id();
	QGraphicsItem* item = scene->getMap().value(id, NULL);
	if (item && element->get_type() != Cyberiada::elementRoot) {
		std::vector<EditableTextItem*> texts = textItemsOf(item);
		for (size_t i = 0; i < texts.size(); i++) {
			EditableTextItem* text = texts[i];
			QFont font = text->font();
			QRectF r = text->boundingRect();
			// pos is local to the element; abs is the scene position of the text
			// item, so a checker can probe the ink without re-deriving the layout
			QPointF sp = text->scenePos();
			QString line = QString("{id: '%1', role: %2, font: '%3' %4%5, pos: (%6; %7), abs: (%8; %9), size: (%10; %11), text: '%12'}")
				.arg(QString::fromStdString(id))
				.arg(fontRoleName(text->getFontRole()))
				.arg(font.family())
				.arg(SettingsManager::instance().getFontSize(text->getFontRole()))
				.arg(font.bold() ? " bold" : "")
				.arg(roundedNumber(text->pos().x()), roundedNumber(text->pos().y()))
				.arg(roundedNumber(sp.x()), roundedNumber(sp.y()))
				.arg(roundedNumber(r.width()), roundedNumber(r.height()))
				.arg(escapeText(text->toPlainText()));
			os << std::string(size_t(depth) * 2, ' ')
			   << elementTypeName(element->get_type()) << ": "
			   << line.toStdString() << std::endl;
		}
	}
	Cyberiada::ElementCollection* collection = dynamic_cast<Cyberiada::ElementCollection*>(element);
	if (collection) {
		const Cyberiada::ElementList& children = collection->get_children();
		for (Cyberiada::ElementList::const_iterator i = children.begin(); i != children.end(); i++) {
			dumpTextElement(scene, *i, depth + 1, os);
		}
	}
}

std::vector<EditableTextItem*> textItemsOf(QGraphicsItem* item)
{
	std::vector<EditableTextItem*> texts;
	const QList<QGraphicsItem*>& children = item->childItems();
	for (QList<QGraphicsItem*>::const_iterator i = children.begin(); i != children.end(); i++) {
		EditableTextItem* text = dynamic_cast<EditableTextItem*>(*i);
		// the dump mirrors the render: a hidden title (a rect-less state
		// machine has one but does not draw it) is not listed
		if (text && text->isVisible()) texts.push_back(text);
	}
	// the insertion order of the children is not a part of the contract
	std::sort(texts.begin(), texts.end(), [](EditableTextItem* a, EditableTextItem* b) {
		if (a->getFontRole() != b->getFontRole()) return a->getFontRole() < b->getFontRole();
		if (a->pos().y() != b->pos().y()) return a->pos().y() < b->pos().y();
		return a->pos().x() < b->pos().x();
	});
	return texts;
}

void dumpText(CyberiadaSMEditorScene* scene, CyberiadaSMModel* model, std::ostream& os)
{
	dumpTextElement(scene, model->rootDocument(), 0, os);
}

void dumpStack(CyberiadaSMModel* model, std::ostream& os)
{
	const QUndoStack* stack = model->undoStack();
	os << "count: " << stack->count() << std::endl;
	os << "index: " << stack->index() << std::endl;
	os << "clean: " << (stack->isClean() ? "yes" : "no") << std::endl;
}

void dumpTabs(CyberiadaSMEditorWindow* win, std::ostream& os)
{
	os << "count: " << win->documentCount() << std::endl;
	for (int i = 0; i < win->documentCount(); i++) {
		EditorDocument* doc = win->tabAt(i);
		os << i << " " << doc->title().toStdString() << (doc->isClean() ? "" : "*");
		// the mode and the flag (EDIT-MODE-16)
		os << " " << doc->mode().toStdString()
		   << (doc->isImplicit() ? " implicit" : doc->readOnlyFlag() ? " ro" : "");
		// the bar of a file changed on disk (EDIT-DOC-18)
		if (doc->diskBarShown()) {
			os << " disk " << (doc->diskStatus() == EditorDocument::diskAbsent ? "absent" :
			                   doc->diskStatus() == EditorDocument::diskUnreadable ? "unreadable" : "changed");
		}
		if (doc == win->currentTab()) os << " active";
		os << std::endl;
	}
}

void dumpTextDocument(const TextDocument* doc, std::ostream& os)
{
	os << "mode: " << doc->mode().toStdString() << std::endl;
	os << "file: " << (doc->hasFile() ? QFileInfo(doc->filePath()).fileName().toStdString() : "-")
	   << std::endl;
	os << "modified: " << (doc->isClean() ? "no" : "yes") << std::endl;
	os << "rendered: " << (doc->showsRendered() ? "yes" : "no") << std::endl;
	// only while shown, so the other dumps stay as they were (EDIT-MD-11)
	if (doc->showsPreview()) os << "preview: yes" << std::endl;
	// the check of a JSON tab, of the text as it is now (EDIT-MODE-16/26)
	if (doc->isJson()) {
		JsonCheck check = checkJson(doc->text());
		os << "error: " << (check.ok ? QString("none") : QString("%1:%2 %3").arg(check.line)
		                    .arg(check.column).arg(check.message)).toStdString() << std::endl;
	}
	// the lines as they are, each after a bar so an empty one shows
	const QStringList lines = doc->text().split('\n');
	os << "lines: " << lines.size() << std::endl;
	for (const QString& line : lines) os << "| " << line.toStdString() << std::endl;
}

// a level of the rows of data is indented by two spaces
static const int DATA_DUMP_INDENT = 2;

static void dumpDataRows(const DataTreeModel* model, const QModelIndex& parent, int depth, std::ostream& os)
{
	const QString indent(depth * DATA_DUMP_INDENT, ' ');
	for (int i = 0; i < model->rowCount(parent); i++) {
		const QModelIndex row = model->index(i, 0, parent);
		QStringList cells;
		for (const DataCell& cell : model->row(row)->cells) {
			// some greyed texts have brackets of their own
			const bool bare = cell.grey && !cell.text.isEmpty() && !cell.text.startsWith('(');
			cells << (bare ? "(" + cell.text + ")" : cell.text);
		}
		while (!cells.isEmpty() && cells.last().isEmpty()) cells.removeLast();
		os << (indent + cells.join(" | ")).toStdString() << std::endl;
		const int kind = model->row(row)->kind;
		if ((kind == DataTableModel::rowCode || kind == DataTableModel::rowProgramName) &&
			qobject_cast<const DataTableModel*>(model)) {
			if (kind == DataTableModel::rowProgramName) {
				const DataCell& cell = model->row(row)->cells.at(DataTableModel::columnKind);
				os << (indent + QString(DATA_DUMP_INDENT, ' ') + "choices: " + cell.choices.join(", ")).toStdString()
				   << std::endl;
			}
			const QModelIndex programs = row.sibling(i, DataTableModel::columnPrograms);
			for (const DataProgram& p : programs.data(DataTreeModel::ProgramsRole).value<DataPrograms>()) {
				os << (indent + QString(DATA_DUMP_INDENT, ' ') + "[" + p.text() + "]").toStdString() << std::endl;
			}
		}
		dumpDataRows(model, row, depth + 1, os);
	}
}

void dumpRecord(RecordDocument* doc, std::ostream& os)
{
	doc->refresh();
	const Record& record = doc->record();
	os << "file: " << QFileInfo(doc->filePath()).fileName().toStdString() << std::endl;
	if (doc->isRecording()) os << "recording: yes" << std::endl;
	for (const char* key : { RECORD_ID, RECORD_BUILD, RECORD_PROJECT, RECORD_PROGRAM, RECORD_ARCHITECTURE, RECORD_DATA,
	                         RECORD_SOURCE, RECORD_STARTED, RECORD_STOPPED, RECORD_NOTE }) {
		const QString value = record.value(key);
		if (!value.isEmpty()) os << key << ": " << value.toStdString() << std::endl;
	}
	for (const RecordConstant& c : record.constants()) os << "constant: " << c.text().toStdString() << std::endl;
	const QList<RecordEntry>& entries = record.entries();
	int table = -1;
	QStringList first, last;
	int summaries = 0, words = 0;
	auto flush = [&]() {
		if (table < 0) return;
		const RecordTable& t = record.tables().at(table);
		os << "table: " << t.rows << " rows, " << summaries << " summaries" << std::endl;
		for (int c = 0; c < t.names.size(); c++) {
			os << "  " << t.names.at(c).toStdString() << " = " << t.columns.at(c).text().toStdString()
			   << " | " << t.title(c).toStdString() << std::endl;
		}
		if (!first.isEmpty()) os << "  first: " << first.join(';').toStdString() << std::endl;
		if (!last.isEmpty()) os << "  last: " << last.join(';').toStdString() << std::endl;
	};
	for (const RecordEntry& e : entries) {
		if (e.kind == RecordEntry::table) {
			flush();
			table++;
			first.clear();
			last.clear();
			summaries = 0;
		} else if (e.kind == RecordEntry::row) {
			if (first.isEmpty()) first = e.fields;
			last = e.fields;
		} else if (e.kind == RecordEntry::summary) {
			summaries++;
		} else {
			words++;
		}
	}
	flush();
	os << "rows: " << record.rows() << std::endl;
	os << "lines: " << words << std::endl;
	for (const QString& file : doc->changes()) os << "changed: " << file.toStdString() << std::endl;
	for (const QString& f : record.findings()) os << "finding: " << f.toStdString() << std::endl;
}

void dumpRecords(RecordsDocument* doc, std::ostream& os)
{
	doc->list()->refresh();
	os << "project: " << doc->title().toStdString() << std::endl;
	for (int row = 0; row < doc->list()->items().size(); row++) {
		const RecordItem& item = doc->list()->items().at(row);
		QStringList cells;
		for (int c = RecordList::columnProgram; c < RecordList::columnsTotal; c++) {
			cells << doc->list()->index(row, c).data().toString();
		}
		os << (item.isDrawn() ? "[x] " : "[ ] ") << item.name().toStdString() << ": " << cells.join(" | ").toStdString();
		if (item.isDrawn()) os << " | color " << item.color;
		if (item.recording) os << " | recording";
		os << std::endl;
		for (const QString& f : item.findings()) os << "  finding: " << f.toStdString() << std::endl;
	}
	os << "== plot" << std::endl;
	const Plot& plot = doc->plot();
	if (plot.series.isEmpty()) {
		os << "none" << std::endl;
		return;
	}
	const bool histogram = plot.options.draw == PlotOptions::histogram;
	os << "draw: " << PlotOptions::drawName(plot.options.draw).toStdString() << std::endl;
	if (!histogram) os << "x: " << plot.x.text().toStdString() << std::endl;
	os << "y: " << plot.y.text().toStdString() << std::endl;
	if (histogram) os << "intervals: from " << plot.start << " by " << plot.width << std::endl;
	for (const PlotSeries& s : plot.series) {
		os << s.id.toStdString() << ": ";
		if (!s.count) {
			os << "no points" << std::endl;
		} else if (histogram) {
			os << s.statistics().toStdString() << ":";
			for (int n : s.counts) os << " " << n;
			os << std::endl;
		} else {
			os << s.count << " points, tables " << s.lines.size() << ", x " << s.min.x() << ".." << s.max.x()
			   << ", y " << s.min.y() << ".." << s.max.y() << std::endl;
		}
	}
}

void dumpCalibration(const CalibrationSource& source, const Calibration* calibration, std::ostream& os)
{
	const QDir folder(QFileInfo(source.description().file).absolutePath());
	if (source.laws().isEmpty()) os << "no laws" << std::endl;
	for (const CalibrationLaw& law : source.laws()) {
		QString place = folder.relativeFilePath(law.law.place.file);
		if (!law.law.place.anchor.isEmpty()) place += "#" + law.law.place.anchor;
		QString says = law.problem;
		if (says.isEmpty()) {
			says = QString("%1 from %2, finds %3 of %4").arg(law.reference, law.observed.join(", "),
															 law.proposed().join(", "), law.measured.join(", "));
		}
		os << (law.problem.isEmpty() ? "law " : "[-] law ") << law.law.tex.toStdString() << " (" << place.toStdString()
		   << "): " << says.toStdString() << std::endl;
	}
	if (!calibration) return;
	const Calibration& c = *calibration;
	os << "calibration: " << c.law.law.tex.toStdString() << std::endl;
	for (auto k = c.known.begin(); k != c.known.end(); ++k) {
		os << "known " << k.key().toStdString() << " = " << k.value() << " " << c.units.value(k.key()).toStdString() << std::endl;
	}
	const std::string unit = c.units.value(c.law.reference).toStdString();
	for (const CalibrationPoint& p : c.points) {
		os << (p.used ? "[x] " : "[ ] ") << p.record.toStdString() << " " << p.table << "." << p.from << "-" << p.to << ":";
		for (auto m = p.observed.begin(); m != p.observed.end(); ++m) {
			os << " " << m.key().toStdString() << " = " << m.value().mean << " +- " << m.value().error() << " of "
			   << m.value().count << ",";
		}
		os << " " << c.law.reference.toStdString() << " = " << p.reference << " " << unit;
		if (p.hasDeviation) os << ", deviation " << p.deviation;
		os << std::endl;
	}
	for (const CalibrationResult& r : c.results) {
		os << r.id.toStdString() << " = " << r.fullText().toStdString() << std::endl;
	}
	for (const QString& n : c.notices()) os << "note: " << n.toStdString() << std::endl;
}

void dumpDataDocument(DataDocument* doc, DataStoresModel* stores, std::ostream& os)
{
	doc->refresh();
	stores->readRecords();
	const JsonCheck& check = doc->data()->error();
	os << "file: " << (doc->hasFile() ? QFileInfo(doc->filePath()).fileName().toStdString() : "-") << std::endl;
	os << "modified: " << (doc->isClean() ? "no" : "yes") << std::endl;
	os << "error: " << (doc->data()->isValid() ? QString("none") : QString("%1:%2 %3").arg(check.line)
	                    .arg(check.column).arg(check.message)).toStdString() << std::endl;
	dumpDataRows(doc->table(), QModelIndex(), 0, os);
	os << "== properties" << std::endl;
	dumpDataRows(stores, QModelIndex(), 0, os);
}

// a level of the outline is indented by two spaces
static const int OUTLINE_DUMP_INDENT = 2;

static void dumpOutlineRow(const MarkdownOutlineModel* outline, const QModelIndex& index, int depth,
                           const QString& baseDir, std::ostream& os)
{
	const OutlineEntry* e = outline->entry(index);
	if (!e) return;
	auto shown = [&baseDir](const QString& path) {
		return baseDir.isEmpty() ? path : QDir(baseDir).relativeFilePath(path);
	};
	QString place = QString::number(e->line) + ":" + QString::number(e->column);
	QString row(depth * OUTLINE_DUMP_INDENT, ' ');
	switch (e->kind) {
	case OutlineEntry::outlineDocument:
		row += "document " + e->title;
		break;
	case OutlineEntry::outlineHeading:
		row += "h" + QString::number(e->level) + " " + QString::number(e->line) + " \"" + e->title +
			"\" #" + e->anchor;
		break;
	case OutlineEntry::outlineImage:
		row += "image " + place + " \"" + e->title + "\" " + e->target;
		break;
	case OutlineEntry::outlineDiagram:
		row += "diagram " + place + " \"" + e->title + "\" " + shown(e->svg) + " " + shown(e->graphml) +
			(e->upToDate ? " up-to-date" : " out-of-date");
		break;
	}
	os << row.toStdString() << std::endl;
	for (int i = 0; i < outline->rowCount(index); i++) {
		dumpOutlineRow(outline, outline->index(i, 0, index), depth + 1, baseDir, os);
	}
}

void dumpOutline(TextDocument* doc, std::ostream& os)
{
	MarkdownOutlineModel* outline = doc ? doc->outline() : nullptr;
	if (!outline) {
		os << "(none)" << std::endl;
		return;
	}
	doc->readOutline();
	dumpOutlineRow(outline, outline->documentIndex(), 0, doc->baseDir(), os);
}

void dumpQuantities(TextDocument* doc, std::ostream& os)
{
	if (!doc || doc->mode() != MODE_MARKDOWN) {
		os << "(none)" << std::endl;
		return;
	}
	const QList<QuantitySymbol>& list = doc->quantities();
	for (const QuantitySymbol& s : list) {
		os << s.tex.toStdString() << std::endl;
		for (const QString& line : s.text.split('\n')) os << "  " << line.toStdString() << std::endl;
	}
	// as the highlighter flags them
	os << "source:" << std::endl;
	for (QTextBlock block = doc->editor()->document()->begin(); block.isValid(); block = block.next()) {
		for (const QTextLayout::FormatRange& range : block.layout()->formats()) {
			if (!range.format.hasProperty(CodeQuantityProperty)) continue;
			const QuantitySymbol& s = list.at(range.format.intProperty(CodeQuantityProperty));
			os << "  " << block.blockNumber() + 1 << ":" << range.start + 1 << " "
			   << block.text().mid(range.start, range.length).toStdString() << " " << s.id.toStdString() << std::endl;
		}
	}
	// as the page draws them, shown or not
	os << "page:" << std::endl;
	if (!SettingsManager::instance().getQuantitiesInView()) return;
	QTextDocument page;
	setMarkdownQuantities(&page, QuantitySymbols::tex(list), Qt::black);
	importMarkdown(&page, doc->text(), doc->baseDir());
	for (int i = 0; i < page.characterCount(); i++) {
		const QVector<MathSymbol> symbols = markdownQuantities(&page, i);
		if (symbols.isEmpty()) continue;
		os << "  " << page.findBlock(i).blockFormat().intProperty(MarkdownSourceLine) << ":";
		for (const MathSymbol& s : symbols) os << " " << list.at(s.symbol).id.toStdString();
		os << std::endl;
	}
}

// the equal rows printed next to a hunk
static const int TEXT_DIFF_DUMP_CONTEXT = 3;

void dumpTextDiffDocument(const TextDiffDocument* doc, std::ostream& os)
{
	TextDiffDocument* diff = const_cast<TextDiffDocument*>(doc);
	const TextDiff::Result& result = doc->result();
	os << "base: " << diff->base().label.toStdString() << std::endl;
	os << "target: " << diff->target().label.toStdString() << std::endl;
	os << "ignore whitespace: " << (doc->ignoreWhitespace() ? "yes" : "no") << std::endl;
	os << "hunks: " << result.hunks.size() << ", added: " << result.added << ", removed: "
	   << result.removed << ", changed: " << result.changed << std::endl;
	os << "current: " << doc->currentChange() + 1 << std::endl;
	auto number = [](int line) { return line < 0 ? std::string(".") : std::to_string(line + 1); };
	int printed = 0;
	for (int h = 0; h < result.hunks.size(); h++) {
		const TextDiff::Hunk& hunk = result.hunks[h];
		os << "@@ " << TextDiffDocument::lineRange(hunk.baseLine, hunk.baseCount).toStdString() << " | "
		   << TextDiffDocument::lineRange(hunk.targetLine, hunk.targetCount).toStdString() << std::endl;
		int end = hunk.lastRow + TEXT_DIFF_DUMP_CONTEXT;
		if (h + 1 < result.hunks.size()) end = std::min(end, result.hunks[h + 1].firstRow);
		end = std::min(end, int(result.rows.size()));
		for (int r = std::max(printed, hunk.firstRow - TEXT_DIFF_DUMP_CONTEXT); r < end; r++) {
			const TextDiff::Row& row = result.rows[r];
			static const char marks[] = { '=', '-', '+', '~' };
			QString text = row.kind == TextDiff::rowAdded ? doc->targetLines()[row.target] :
				doc->baseLines()[row.base];
			if (row.kind == TextDiff::rowChanged) text += " | " + doc->targetLines()[row.target];
			os << number(row.base) << " " << number(row.target) << " " << marks[row.kind] << " "
			   << text.toStdString() << std::endl;
		}
		printed = end;
	}
}

void dumpDiffDocument(const DiffDocument* doc, std::ostream& os)
{
	DiffDocument* diff = const_cast<DiffDocument*>(doc);
	os << "base: " << diff->base().label.toStdString() << std::endl;
	os << "target: " << diff->target().label.toStdString() << std::endl;
	os << "geometry: " << (doc->geometry() ? "yes" : "no") << std::endl;
	if (!doc->error().isEmpty()) os << "error: " << doc->error().toStdString() << std::endl;
	os << "changed: " << doc->changed() << ", added: " << doc->added() << ", removed: "
	   << doc->removed() << std::endl;
	QString machine;
	for (const DiffRow& row : doc->rows()) {
		if (row.machine != machine) {
			machine = row.machine;
			if (!machine.isEmpty()) os << machine.toStdString() << std::endl;
		}
		os << (row.machine.isEmpty() ? "" : "  ") << row.element.toStdString() << ": "
		   << row.change.toStdString() << " ("
		   << (row.first.isEmpty() ? "-" : row.first.toStdString()) << " / "
		   << (row.second.isEmpty() ? "-" : row.second.toStdString()) << ")" << std::endl;
	}
}

void dumpPlugins(const QList<PluginEntry>& entries, std::ostream& os)
{
	for (const PluginEntry& e: entries) {
		QString version = e.descriptor.version.isEmpty() ? QString("-") : e.descriptor.version;
		os << e.name().toStdString() << " " << version.toStdString() << " "
		   << PluginEntry::statusName(e.status).toStdString() << " " << e.origin.toStdString();
		if (!e.reason.isEmpty()) os << ": " << e.reason.simplified().toStdString();
		os << std::endl;
		for (const QString& w: e.descriptor.warnings) {
			os << "  warning: " << w.toStdString() << std::endl;
		}
		// the languages the plugin brings (EDIT-PLUG-60)
		if (!e.languages.isEmpty()) os << "  languages: " << e.languages.join(", ").toStdString() << std::endl;
		// the actions off by their requires, in the descriptor order (EDIT-PLUG-54)
		for (const PluginAction& a: e.descriptor.actions) {
			if (!e.unavailable.contains(a.id)) continue;
			os << "  unavailable: " << a.id.toStdString() << ": "
			   << e.unavailable.value(a.id).simplified().toStdString() << std::endl;
		}
		// the session actions and the one-shot actions they hide (EDIT-PLUG-36)
		for (const PluginAction& a: e.descriptor.actions) {
			if (!a.session) continue;
			os << "  session: " << a.id.toStdString();
			if (!a.replaces.isEmpty()) os << " replaces " << a.replaces.join(',').toStdString();
			os << std::endl;
		}
	}
}

// the machine paths of a run are printed by name, longest first (EDIT-PLUG-28)
static QString normalizePaths(QString text, const PluginResult& result)
{
	QList<QPair<QString, QString> > names;
	if (!result.runDir.isEmpty()) names.append(qMakePair(result.runDir, QString("<rundir>")));
	if (!result.pluginDir.isEmpty()) names.append(qMakePair(result.pluginDir, QString("<plugin_dir>")));
	if (!result.documentDir.isEmpty()) names.append(qMakePair(result.documentDir, QString("<document_dir>")));
	// a checkout reached through a symlink resolves to another real path, which a plugin
	// that reports its working directory (getcwd) or a canonical path prints; map it too
	for (int i = 0, n = names.size(); i < n; i++) {
		QString real = QFileInfo(names.at(i).first).canonicalFilePath();
		if (!real.isEmpty() && real != names.at(i).first) names.append(qMakePair(real, names.at(i).second));
	}
	// a Windows program prints them with its own separators too
	for (int i = 0, n = names.size(); i < n; i++) {
		QString native = QDir::toNativeSeparators(names.at(i).first);
		if (native != names.at(i).first) names.append(qMakePair(native, names.at(i).second));
	}
	std::sort(names.begin(), names.end(), [](const QPair<QString, QString>& a, const QPair<QString, QString>& b) {
		return a.first.size() > b.first.size();
	});
	for (const QPair<QString, QString>& n: names) text.replace(n.first, n.second);
	return text;
}

// a document of an open result: under the outdir by it, else by a known directory, else
// by its file name (EDIT-PLUG-65)
static QString openedPath(const QString& path, const PluginResult& result)
{
	if (!result.outdir.isEmpty() && result.outdir != result.runDir) {
		if (path == result.outdir) return "<outdir>";
		if (path.startsWith(result.outdir + "/")) return "<outdir>/" + path.mid(result.outdir.size() + 1);
	}
	QString named = normalizePaths(path, result);
	return named != path ? named : QFileInfo(path).fileName();
}

void dumpPluginRun(const PluginEntry& plugin, const PluginAction& action,
				   const PluginResult& result, std::ostream& os)
{
	static const char* const states[] = { "done", "failed", "cancelled" };
	os << "action: " << plugin.descriptor.id.toStdString() << ":" << action.id.toStdString() << std::endl;
	os << "result: " << action.resultId().toStdString() << std::endl;
	static const char* const metaKinds[] = { "set", "kept", "skipped", "written", "not written" };
	for (const PluginMetaNote& note: result.metaNotes) {
		const bool constant = note.kind == PluginMetaNote::constantWritten || note.kind == PluginMetaNote::constantSkipped;
		if (constant) {
			os << "constant: " << metaKinds[note.kind] << " " << note.key.toStdString() << "/ " << note.value.toStdString()
			   << std::endl;
			continue;
		}
		os << "meta: " << metaKinds[note.kind] << " " << note.key.toStdString();
		if (note.kind != PluginMetaNote::metaSkipped) os << " " << note.value.toStdString();
		os << std::endl;
	}
	os << "state: " << states[result.state] << std::endl;
	os << "exit: ";
	if (result.exitCode < 0) os << "-";
	else os << result.exitCode;
	os << std::endl;
	for (const LlmUsageRow& u: result.usage) {
		os << "usage: " << u.model.toStdString() << " at " << u.server.toStdString() << ", requests " << u.spent.requests
		   << ", tokens in " << u.spent.input << ", cached " << u.spent.cached << ", out " << u.spent.output << std::endl;
	}
	if (result.state == PluginResult::stateDone) {
		if (action.result == PluginAction::resultReplace) {
			os << "changes: " << (result.changed ? "yes" : "no") << std::endl;
		} else if (action.result == PluginAction::resultNewDocument || action.result == PluginAction::resultDiff) {
			os << "tab: " << result.tab << std::endl;
		} else if (action.result == PluginAction::resultFiles && !result.files.isEmpty()) {
			os << "files:" << std::endl;
			for (const PluginFileChange& f: result.files) {
				os << "  " << (f.isNew ? "new " : "changed ") << f.path.toStdString() << std::endl;
			}
		} else if (action.result == PluginAction::resultOpen && result.tab >= 0) {
			os << "tab: " << result.tab << std::endl;
		}
	} else {
		os << "error: " << normalizePaths(result.error, result).toStdString() << std::endl;
	}
	if (action.result == PluginAction::resultOpen && !result.openFiles.isEmpty()) {
		os << "open:" << std::endl;
		for (const PluginOpenFile& f: result.openFiles) {
			QString path = openedPath(f.path, result);
			if (f.tab >= 0) os << "  " << f.tab << " " << path.toStdString() << std::endl;
			else os << "  - " << path.toStdString() << ": "
					<< normalizePaths(f.error, result).toStdString() << std::endl;
		}
	}
	if (!result.stdoutText.isEmpty()) {
		os << "stdout:" << std::endl;
		QString text = normalizePaths(result.stdoutText, result);
		for (const QString& line: text.split('\n')) {
			if (line.isEmpty()) continue;
			os << "  " << line.toStdString() << std::endl;
		}
	}
}

void dumpDiagnostics(const PluginResult& result, std::ostream& os)
{
	os << "count: " << result.diagnostics.size() << std::endl;
	for (const PluginDiagnostic& d: result.diagnostics) {
		os << d.severity.toStdString() << " " << (d.rule.isEmpty() ? std::string("-") : d.rule.toStdString())
		   << " " << (d.element.isEmpty() ? std::string("-") : d.element.toStdString());
		if (!d.element.isEmpty() && !d.linked) os << " (absent)";
		if (d.line > 0) os << " line " << d.line;
		os << ": " << d.message.toStdString() << std::endl;
	}
}

// a JSON value written as JSON, on one line
static QString compactJson(const QJsonValue& value)
{
	QJsonArray item;
	item.append(value);
	QString text = QString::fromUtf8(QJsonDocument(item).toJson(QJsonDocument::Compact));
	return text.mid(1, text.length() - 2);
}

static QString quotedText(const QString& text)
{
	return "\"" + escapeText(text) + "\"";
}

void dumpProject(const ProjectModel& project, const QList<SyncRow>& sync, std::ostream& os)
{
	if (!project.isValid()) {
		os << "none" << std::endl;
		return;
	}
	const QDir folder(project.folder());
	os << "project " << folder.dirName().toStdString() << " " << quotedText(project.title()).toStdString() << std::endl;
	for (const ProjectEntry& e: project.entries()) {
		QString target = e.file.isEmpty() ? e.target : folder.relativeFilePath(e.file);
		if (!e.fragment.isEmpty()) target += "#" + e.fragment;
		// joined, not formatted: a file name may hold a %1
		QString row = projectRoleName(e.role) + " " + target + " " + QString::number(e.line) + ":" +
			QString::number(e.column) + " " + quotedText(e.title);
		os << row.toStdString() << std::endl;
		if (!e.description.isEmpty()) os << "  description " << quotedText(e.description).toStdString() << std::endl;
	}
	for (const ProjectFinding& f: project.findings()) {
		QString row = QString("finding %1 %2 %3:%4 ").arg(f.rule, f.severity).arg(f.line).arg(f.column) +
			escapeText(f.message);
		os << row.toStdString() << std::endl;
	}
	// the rows of a program follow each other; a new part it does not use is no difference
	QStringList programs;
	QHash<QString, int> counts;
	for (const SyncRow& r: sync) {
		if (!r.used) continue;
		if (!counts.contains(r.label)) programs << r.label;
		counts[r.label]++;
	}
	for (const QString& program: programs) {
		os << "sync " << program.toStdString() << " " << counts.value(program) << std::endl;
	}
}

void dumpElements(EditorDocument* doc, std::ostream& os)
{
	ElementLibrary& library = ElementLibrary::instance();
	library.setProjectFolder(projectRoot(doc ? doc->baseFile() : QString()));
	const QDir current = QDir::current();
	for (const ElementFolder& folder: library.searchPath()) {
		os << "folder " << folder.origin.toStdString() << " "
		   << current.relativeFilePath(folder.path).toStdString() << std::endl;
	}
	for (const QString& id: library.ids()) {
		const ElementDefinition* def = library.definition(id);
		if (!def) continue;
		QString row = "element " + id + " " +
			(def->readable ? def->kind + " " + quotedText(def->title) : QString("unreadable")) +
			" " + def->folder.origin + " " + current.relativeFilePath(def->file);
		os << row.toStdString() << std::endl;
		if (!def->description.isEmpty()) os << "  description " << quotedText(def->description).toStdString() << std::endl;
		if (!def->symbol.isEmpty()) os << "  symbol " << def->symbol.toStdString() << std::endl;
		for (const ElementPort& port: def->ports) {
			row = "  port " + port.name + " " + port.kind;
			if (!port.side.isEmpty()) row += " " + port.side;
			if (port.number >= 0) row += " number " + QString::number(port.number);
			if (!port.alias.isEmpty()) row += " alias " + quotedText(port.alias);
			if (!port.capabilities.isEmpty()) row += " capabilities " + port.capabilities.join(",");
			if (!port.requires.isEmpty()) row += " requires " + port.requires;
			if (port.shared) row += " shared";
			if (port.block) row += " block";
			if (!port.voltage.isEmpty()) row += " voltage " + quotedText(port.voltage);
			if (!port.title.isEmpty()) row += " " + quotedText(port.title);
			os << row.toStdString() << std::endl;
		}
		if (!def->series.isEmpty()) os << "  series " << def->series.join(" ").toStdString() << std::endl;
		for (const ElementParameter& parameter: def->parameters) {
			row = "  parameter " + parameter.name;
			if (!parameter.unit.isEmpty()) row += " unit " + parameter.unit;
			if (!parameter.defaultValue.isUndefined()) row += " default " + compactJson(parameter.defaultValue);
			if (parameter.required) row += " required";
			if (parameter.show) row += " show";
			if (!parameter.choices.isEmpty()) row += " choices " + parameter.choices.join("|");
			if (parameter.hasMin) row += " min " + QString::number(parameter.min);
			if (parameter.hasMax) row += " max " + QString::number(parameter.max);
			if (!parameter.title.isEmpty()) row += " " + quotedText(parameter.title);
			os << row.toStdString() << std::endl;
		}
		for (const ElementHeader& header: def->headers) {
			row = "  header " + header.name + " " + (header.side.isEmpty() ? QString("-") : header.side);
			if (!header.pins.isEmpty()) row += " " + header.pins.join(" ");
			os << row.toStdString() << std::endl;
		}
		for (const ElementInternal& hardware: def->internal) {
			row = "  internal " + hardware.name + " " + quotedText(hardware.title);
			if (!hardware.element.isEmpty()) row += " element " + hardware.element;
			if (!hardware.ports.isEmpty()) row += " ports " + hardware.ports.join(" ");
			for (const auto& value: hardware.parameters) row += " " + value.first + "=" + compactJson(value.second);
			os << row.toStdString() << std::endl;
		}
		for (const ElementFinding& finding: def->findings) {
			os << "  finding " << finding.severity.toStdString() << " " << finding.rule.toStdString() << " "
			   << finding.line << " " << escapeText(finding.message).toStdString() << std::endl;
		}
		for (const ElementFile& file: library.shadowed(id)) {
			os << "  shadowed " << file.folder.origin.toStdString() << " "
			   << current.relativeFilePath(file.file).toStdString() << std::endl;
		}
	}
}

// aliases=START uses=2 of a name in the programs; of an architecture each with its program, aliases=lamp:START
static QString usesText(const QList<ProgramInterface>& programs, const QString& name)
{
	QStringList aliases, counts;
	int own = 0;
	for (const ProgramInterface& program: programs) {
		const InterfaceRow* row = program.row(name);
		if (!row) continue;
		for (const InterfaceUse& use: row->uses) {
			const QString prefix = use.program.isEmpty() ? QString() : use.program + ":";
			for (const QString& alias: use.aliases) aliases << prefix + alias;
			if (prefix.isEmpty()) own += use.elements.size();
			else if (!use.elements.isEmpty()) counts << prefix + QString::number(use.elements.size());
		}
	}
	if (own) counts << QString::number(own);
	return (aliases.isEmpty() ? QString() : " aliases=" + aliases.join(",")) +
		(counts.isEmpty() ? QString() : " uses=" + counts.join(","));
}

static void dumpComponent(const PlatformComponent& c, const QString& indent, const QString& owner, std::ostream& os,
						  const QList<ProgramInterface>& programs = QList<ProgramInterface>())
{
	for (const PlatformEvent& e: c.events) {
		const QString pin = e.pin.isEmpty() ? QString() : " pin " + e.pin;
		os << QString(indent + "event " + owner + e.name + pin + usesText(programs, owner + e.name)).toStdString() << std::endl;
	}
	for (const PlatformMethod& m: c.methods) {
		const QString prefix = owner.isEmpty() && m.object ? c.name + "." : owner;
		QString row = indent + "method " + prefix + m.signature();
		if (!m.returns.isEmpty()) row += " -> " + m.returns;
		os << QString(row + usesText(programs, prefix + m.name)).toStdString() << std::endl;
	}
}

static void dumpParameters(const PlatformComponent& c, std::ostream& os)
{
	for (const PlatformParameter& p: c.parameters) {
		QString row = "    parameter " + p.name;
		if (!p.type.isEmpty()) row += " " + quotedText(p.type);
		if (!p.choices.isEmpty()) row += " choices " + p.choices.join("|");
		if (p.hasDefault) row += " default " + quotedText(p.defaultValue);
		if (p.optional) row += " optional";
		if (!p.ports.isEmpty()) row += " port " + p.ports.join("|");
		for (const PlatformWiring& w: p.wiring) {
			row += " wiring";
			if (!w.pin.isEmpty()) row += " pin:" + w.pin;
			if (!w.power.isEmpty()) row += " power:" + w.power;
			if (!w.ground.isEmpty()) row += " ground:" + w.ground;
			row += "=" + w.value;
		}
		if (p.shared) row += " shared";
		if (!p.capability.isEmpty()) row += " capability " + p.capability;
		os << row.toStdString() << std::endl;
	}
}

static void dumpComponents(const QString& kind, const QList<PlatformComponent>& list, std::ostream& os)
{
	for (const PlatformComponent& c: list) {
		QString row = "  " + kind + " " + c.name;
		if (c.project) row += " project";
		if (c.inputEvents) row += " input-events";
		if (c.software) row += " software";
		if (c.limit) row += " limit " + QString::number(c.limit);
		if (c.limitGroup != c.name) row += " group " + c.limitGroup;
		for (const QString& setting: c.settings) row += " setting " + setting;
		os << row.toStdString() << std::endl;
		dumpParameters(c, os);
		dumpComponent(c, "    ", QString(), os);
	}
}

static QString valuesText(const QList<QPair<QString, QString>>& values)
{
	QString text;
	for (const auto& value: values) text += " " + value.first + "=" + quotedText(value.second);
	return text;
}

void dumpPlatforms(EditorDocument* doc, std::ostream& os)
{
	PlatformCatalog& catalog = PlatformCatalog::instance();
	const QDir current = QDir::current();
	for (const PlatformFolder& folder: catalog.searchPath()) {
		os << QString("folder " + folder.origin + " " + current.relativeFilePath(folder.path)).toStdString() << std::endl;
	}
	for (const QString& id: catalog.ids()) {
		const PlatformDescription p = catalog.forFile(id, doc ? doc->baseFile() : QString());
		QString row = "platform " + id + " " + (p.readable ? p.language : QString("unreadable")) + " " +
			p.folder.origin + " " + current.relativeFilePath(p.file);
		os << row.toStdString() << std::endl;
		if (!p.hal.isEmpty()) os << "  hal " << current.relativeFilePath(p.hal).toStdString() << std::endl;
		if (!p.board.isEmpty()) {
			row = "  board " + p.board;
			for (const auto& builtin: p.builtins) row += " " + builtin.first + "=" + builtin.second;
			for (auto i = p.pins.begin(); i != p.pins.end(); ++i) row += " " + i.key() + "=" + QString::number(i.value());
			os << row.toStdString() << std::endl;
		}
		if (p.inputEvents) os << "  input-events" << std::endl;
		dumpComponents("module", p.modules, os);
		dumpComponents("driver", p.drivers, os);
		for (const PlatformInstance& i: p.instances) {
			os << QString("  instance " + i.id + " " + i.type + valuesText(i.values)).toStdString() << std::endl;
		}
		if (!p.types.isEmpty()) {
			row = "  types";
			for (auto i = p.types.begin(); i != p.types.end(); ++i) row += " " + i.key() + "=" + QString::number(i.value());
			os << row.toStdString() << std::endl;
		}
		if (!p.ignore.isEmpty()) os << "  ignore " << p.ignore.join(" ").toStdString() << std::endl;
		for (const PlatformFinding& f: p.findings) {
			row = QString("  finding platform-json %1:%2 ").arg(f.line).arg(f.column) +
				current.relativeFilePath(f.file) + ": " + escapeText(f.message);
			os << row.toStdString() << std::endl;
		}
	}
}

static void dumpInstances(const ExecutionContext& context, const QList<ProgramInterface>& programs, std::ostream& os)
{
	for (const ContextInstance& i: context.instances()) {
		QString row = QString(i.builtin ? "builtin " : "instance ") + i.id + " " + i.type;
		if (!i.title.isEmpty()) row += " " + quotedText(i.title);
		os << QString(row + valuesText(i.values)).toStdString() << std::endl;
		dumpComponent(i.driver, "  ", i.id + ".", os, programs);
	}
}

// the rows of a group: the aliases with their events, the unknown names with the nearest ones
static void dumpRows(const ProgramInterface& program, InterfaceGroup::Kind kind, const QString& head, const QString& event,
					 std::ostream& os)
{
	for (const InterfaceGroup& group: program.groups()) {
		if (group.kind != kind) continue;
		for (const InterfaceRow& row: group.rows) {
			QString text = head + row.name;
			if (!row.event.isEmpty()) text += event + row.event;
			for (const InterfaceUse& use: row.uses) text += " uses=" + QString::number(use.elements.size());
			os << text.toStdString() << std::endl;
		}
	}
}

void dumpContext(EditorDocument* doc, const QList<ProjectProgram>& runs, std::ostream& os)
{
	CyberiadaSMEditorDocument* diagram = qobject_cast<CyberiadaSMEditorDocument*>(doc);
	const Cyberiada::LocalDocument* document = diagram ? diagram->model()->rootDocument() : nullptr;
	const PlatformDescription platform = document ?
		ExecutionContext::platformOf(document, diagram->baseFile()) : PlatformDescription();
	if (!platform.readable) os << "(none)" << std::endl;
	if (!document) return;
	const bool architecture = document->is_architecture();
	if (architecture && !platform.readable) return;
	const Cyberiada::ConstStateMachineList machines = architecture ? Cyberiada::ConstStateMachineList()
																   : document->get_state_machines();
	const CodeLanguage* language = CodeStyle::instance().find(
		QString::fromStdString(document->meta().get_string(METAINFORMATION_KEY_PLATFORM_LANGUAGE)));
	QList<ProgramInterface> programs;
	for (const Cyberiada::StateMachine* machine: machines) {
		programs << ProgramInterface::ofProgram(platform, machine, language);
	}
	const ArchLayout* layout = architecture ? diagram->scene()->archLayout() : nullptr;
	const ArchNets* nets = architecture ? diagram->scene()->archNets() : nullptr;
	if (layout && nets) programs << ProgramInterface::ofArchitecture(platform, *layout, *nets, runs);
	if (platform.readable) {
		os << QString("platform " + platform.id + " " + platform.language).toStdString() << std::endl;
		QStringList typed;
		for (const Cyberiada::StateMachine* machine: machines) typed += ProgramEvents(platform, machine).typed();
		typed.removeDuplicates();
		for (const PlatformComponent& module: platform.modules) {
			os << QString("module " + module.name + (module.inputEvents ? " input-events" : "")).toStdString() << std::endl;
			dumpComponent(module, "  ", QString(), os, programs);
			if (!module.inputEvents) continue;
			for (const QString& name: typed) {
				os << QString("  typed " + name + usesText(programs, name)).toStdString() << std::endl;
			}
		}
	}
	if (architecture) {
		if (layout && nets) dumpInstances(ExecutionContext::ofArchitecture(platform, *layout, *nets), programs, os);
		return;
	}
	int i = 0;
	for (const Cyberiada::StateMachine* machine: machines) {
		const QList<ProgramInterface> program = programs.mid(i++, 1);
		if (machines.size() > 1) {
			os << "machine " << machine->get_id() << " "
			   << quotedText(QString::fromStdString(machine->get_name())).toStdString() << std::endl;
		}
		dumpRows(program.first(), InterfaceGroup::Aliases, "alias ", " ", os);
		if (platform.readable) dumpInstances(ExecutionContext::ofProgram(platform, machine), program, os);
		dumpRows(program.first(), InterfaceGroup::Unknown, "unknown ", " nearest=", os);
	}
}
