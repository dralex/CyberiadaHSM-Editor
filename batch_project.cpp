/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The batch verbs of a project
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

#include <cstdio>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

#include "batch_plugin.h"
#include "batch_project.h"
#include "batch_session.h"
#include "calibration.h"
#include "cyberiadasm_editor_document.h"
#include "ontology_symbols.h"
#include "plugin_runner.h"
#include "project_files.h"
#include "project_maker.h"
#include "record_request.h"
#include "recorder.h"
#include "records_document.h"
#include "smeditor_window.h"
#include "sync_engine.h"
#include "tex_symbol.h"

bool isProjectVerb(const QString& cmd)
{
	return cmd == "project" || cmd == "plot" || cmd == "calibrate";
}

// project new <dir> [title=...] [platform=<id>] [board=<type>] [without=<part>,...]
static bool runNewProject(CyberiadaSMEditorWindow* win, const QStringList& items, QString* error)
{
	if (items.isEmpty()) { *error = "project new needs a folder"; return false; }
	NewProject what;
	QFileInfo folder(QDir::cleanPath(QDir(items.first()).absolutePath()));
	what.folder = folder.path();
	what.name = folder.fileName();
	what.git = NewProject::gitByDefault(what.folder);
	for (const QString& item : items.mid(1)) {
		int eq = item.indexOf('=');
		QString key = item.left(eq);
		QString value = item.mid(eq + 1);
		if (eq > 0 && key == "title") what.title = value;
		else if (eq > 0 && key == "platform") what.platform = value;
		else if (eq > 0 && key == "board") what.board = value;
		else if (eq > 0 && key == "without") {
			for (const QString& part : value.split(',')) {
				if (what.leaveOut(part)) continue;
				*error = "unknown part " + part + ": architecture, program, data, ontology, git or gitignore";
				return false;
			}
		} else {
			*error = "project new takes title=, platform=, board= and without=, not " + item;
			return false;
		}
	}
	QString notice;
	if (!win->newProject(what, error, &notice)) return false;
	if (!notice.isEmpty()) fprintf(stderr, "%s\n", qPrintable(notice));
	return true;
}

void printFindings(const QList<PluginDiagnostic>& findings, const QString& folder)
{
	printf("== check\n");
	if (findings.isEmpty()) printf("none\n");
	for (const PluginDiagnostic& f : findings) {
		QString place = f.file.isEmpty() ? QString() : QDir(folder).relativeFilePath(f.file);
		if (f.line > 0) place += (place.isEmpty() ? "" : ":") + QString::number(f.line) + (f.column > 0 ? ":" + QString::number(f.column) : QString());
		if (!place.isEmpty()) place += ": ";
		printf("%s[%s] %s %s %s\n", qPrintable(place), qPrintable(f.element), qPrintable(f.severity),
			   qPrintable(f.rule), qPrintable(f.message));
	}
	fflush(stdout);
}

// "[x] <program> <component> <parameter>: <now> -> <new> (<source>)", [ ] not ticked, [-] a row
// that cannot be applied, with its reason
static void printSyncRows(const QList<SyncRow>& rows)
{
	printf("== sync\n");
	if (rows.isEmpty()) printf("none\n");
	for (const SyncRow& r : rows) {
		printf("[%s] %s %s %s: %s -> %s (%s)\n", r.ticked() ? "x" : r.problem.isEmpty() ? " " : "-",
			   qPrintable(r.label), qPrintable(r.component), qPrintable(r.parameterText()),
			   r.now.isEmpty() ? "-" : qPrintable(r.now), r.next.isEmpty() ? "-" : qPrintable(r.next),
			   qPrintable(r.problem.isEmpty() ? r.source : r.problem));
	}
	fflush(stdout);
}

static bool runSync(CyberiadaSMEditorWindow* win, const QStringList& items, QString* error)
{
	const bool dry = items.value(0) == "dry-run";
	if (items.size() > (dry ? 1 : 0)) { *error = "project sync takes dry-run only"; return false; }
	if (!win->project().isValid()) { *error = "project sync needs a file of a project"; return false; }
	const QList<SyncRow> rows = win->syncRows();
	printSyncRows(rows);
	if (dry) return true;
	QList<SyncRow> chosen;
	for (const SyncRow& r : rows) {
		if (r.ticked()) chosen << r;
	}
	return win->applySync(chosen, error);
}

// == data from the ontology: the rows of Update Data..., x ticked, - one that cannot be applied,
// with its reason, else the section
static void printOntologyRows(const QList<OntologyRow>& rows, const QString& notice)
{
	auto shown = [](const QString& text) { return text.isEmpty() ? QString("-") : text; };
	printf("== data from the ontology\n");
	if (!notice.isEmpty()) printf("%s\n", qPrintable(notice));
	if (rows.isEmpty()) printf("none\n");
	for (const OntologyRow& r : rows) {
		if (r.change == OntologyRow::added) {
			printf("[ ] new %s: %s %s %s %s (%s)\n", qPrintable(r.tex), qPrintable(r.id), qPrintable(shown(r.kind)),
				   qPrintable(shown(r.number)), qPrintable(shown(r.unit)), qPrintable(r.sectionText()));
			continue;
		}
		printf("[%s] %s %s %s: %s -> %s (%s)\n", r.ticked() ? "x" : r.problem.isEmpty() ? " " : "-",
			   qPrintable(r.label), qPrintable(r.id), qPrintable(r.changeText()), qPrintable(shown(r.now)),
			   qPrintable(shown(r.next)), qPrintable(r.problem.isEmpty() ? r.sectionText() : r.problem));
	}
	fflush(stdout);
}

// project update-data [dry-run] [<quantity>...]
static bool runUpdateData(CyberiadaSMEditorWindow* win, QStringList items, QString* error)
{
	const bool dry = items.value(0) == "dry-run";
	if (dry) items.removeFirst();
	if (!win->project().isValid()) { *error = "project update-data needs a file of a project"; return false; }
	QString notice;
	const QList<OntologyRow> rows = win->ontologyRows(&notice);
	printOntologyRows(rows, notice);
	QList<OntologyRow> chosen;
	QStringList unknown = items;
	for (const OntologyRow& r : rows) {
		if (r.change == OntologyRow::added) continue;
		const bool named = items.contains(r.id);
		if (named && !r.problem.isEmpty()) { *error = r.id + ": " + r.problem; return false; }
		unknown.removeAll(r.id);
		if (named || (items.isEmpty() && r.ticked())) chosen << r;
	}
	if (!unknown.isEmpty()) { *error = "the ontology changes nothing of " + unknown.join(", "); return false; }
	return dry || win->applyOntology(chosen, error);
}

// project add-quantity <symbol> [kind=] [unit=] [value=] [id=] [title=] [to=<data description>]
static bool runAddQuantity(CyberiadaSMEditorWindow* win, const QStringList& items, QString* error)
{
	if (!win->project().isValid()) { *error = "project add-quantity needs a file of a project"; return false; }
	if (items.isEmpty()) { *error = "project add-quantity needs a symbol of the ontology"; return false; }
	for (OntologyRow row : win->ontologyRows()) {
		if (row.change != OntologyRow::added || texSymbolKey(row.tex) != texSymbolKey(items.first())) continue;
		bool valued = false;
		for (const QString& item : items.mid(1)) {
			const int eq = item.indexOf('=');
			const QString key = item.left(eq), value = item.mid(eq + 1);
			if (eq > 0 && key == "kind") row.kind = value;
			else if (eq > 0 && key == "unit") row.unit = value;
			else if (eq > 0 && key == "value") { row.number = value; valued = true; }
			else if (eq > 0 && key == "id") row.id = value;
			else if (eq > 0 && key == "title") row.title = value;
			else if (eq > 0 && key == "to") row.file = ProjectFiles::clean(value);
			else { *error = "project add-quantity takes kind=, unit=, value=, id=, title= and to=, not " + item; return false; }
		}
		// the value the text gives a constant
		if (DataQuantity::isComputed(row.kind) && !valued) row.number.clear();
		*error = OntologySymbols::missing(row);
		return error->isEmpty() && win->applyOntology(QList<OntologyRow>() << row, error);
	}
	*error = "the ontology introduces no " + items.first() + " without a quantity";
	return false;
}

// the recording told by the request; waits for its end
static bool runRecording(CyberiadaSMEditorWindow* win, const RecordRequest& request, QString* error)
{
	bool ended = false;
	QString reason;
	QMetaObject::Connection end = QObject::connect(win, &CyberiadaSMEditorWindow::recordingEnded, [&](const QString& why) {
		ended = true;
		reason = why;
	});
	bool ok = win->startRecording(request, error);
	// as long as the program goes on
	int before = -1;
	while (ok && !ended) {
		const int now = win->recorder()->received();
		if (now == before) {
			*error = "the recording stands still";
			win->stopRecording();
			ok = waitFor([&]() { return ended; }, SESSION_WAIT_S);
			break;
		}
		before = now;
		waitFor([&]() { return ended; }, SESSION_WAIT_S);
	}
	QObject::disconnect(end);
	if (!ok || !reason.isEmpty()) {
		if (!reason.isEmpty()) *error = reason;
		return false;
	}
	return true;
}

// the program of the active tab, else the first of the project
static QString recordedProgram(CyberiadaSMEditorWindow* win)
{
	const ProjectModel& project = win->project();
	const QString active = win->currentDocument() ? ProjectFiles::clean(win->currentDocument()->filePath()) : QString();
	ProjectFiles files;
	files.read(project);
	if (files.program(active)) return active;
	return files.programs().isEmpty() ? QString() : files.programs().first().file;
}

// project record --simulator <scenario> [--store <id>] [--note <text>]
// project import-record <file> [--build <revision>] [--store <id>] [--note <text>]
static bool runRecord(CyberiadaSMEditorWindow* win, const QStringList& items, bool import, QString* error)
{
	const QString usage = import ? "project import-record takes a file, --build, --store and --note"
								 : "project record takes --simulator <scenario>, --store and --note";
	RecordRequest request;
	request.source = import ? RecordRequest::sourceImport : RecordRequest::sourceSimulator;
	for (int i = 0; i < items.size(); i++) {
		const QString& item = items.at(i);
		const bool last = i + 1 == items.size();
		if (import && !item.startsWith("--") && request.file.isEmpty()) request.file = item;
		else if (last) { *error = usage; return false; }
		else if (!import && item == "--simulator") request.file = items.at(++i);
		else if (import && item == "--build") request.build = items.at(++i);
		else if (item == "--store") request.store = items.at(++i);
		else if (item == "--note") request.note = items.at(++i);
		else { *error = usage; return false; }
	}
	if (request.file.isEmpty()) { *error = usage; return false; }
	if (!win->project().isValid()) { *error = "a recording needs a file of a project"; return false; }
	request.file = QDir::cleanPath(QFileInfo(request.file).absoluteFilePath());
	request.program = recordedProgram(win);
	if (request.program.isEmpty()) { *error = "the project has no program"; return false; }
	return runRecording(win, request, error);
}

// plot [x=<quantity>|row] [y=<quantity>] [draw=lines|points|histogram] [[<store>/]<record id>...]
static bool runPlot(CyberiadaSMEditorWindow* win, const QStringList& items, QString* error)
{
	RecordsDocument* doc = win->currentRecords();
	if (!doc) { *error = "plot needs a Records tab: project records opens it"; return false; }
	PlotOptions options = doc->plot().options;
	QStringList names;
	bool x = false, y = false;
	for (const QString& item : items) {
		const int eq = item.indexOf('=');
		const QString key = item.left(eq), value = item.mid(eq + 1);
		if (eq < 0) names << item;
		else if (key == "x") { options.x = value == PLOT_ROW ? QString() : value; x = true; }
		else if (key == "y") { options.y = value; y = true; }
		else if (key == "draw" && PlotOptions::readDraw(value, &options.draw)) continue;
		else {
			*error = "plot takes x=, y=, draw=lines|points|histogram and records, not " + item;
			return false;
		}
	}
	if (!names.isEmpty()) {
		doc->list()->clearDrawn();
		for (const QString& name : names) {
			const int row = doc->list()->find(name);
			if (row < 0) { *error = "no record " + name; return false; }
			if (!doc->list()->setDrawn(row, true, error)) return false;
		}
		// those left out follow the records
		if (!x) options.x = doc->plot().options.x;
		if (!y) options.y = doc->plot().options.y;
	}
	return doc->setOptions(options, error);
}

// calibrate law=<tex> [find=<id>,...] <record>:[<table>.]<from>-<to>=<reference>[:check] ...
static bool runCalibrate(CyberiadaSMEditorWindow* win, const QStringList& items, QString* error)
{
	const QSharedPointer<CalibrationSource> source = win->calibrationSource(error);
	if (!source) return false;
	static const QRegularExpression pointForm("\\A(.+):(?:(\\d+)\\.)?(\\d+)-(\\d+)=([^:]+)(:check)?\\z");
	int law = -1;
	QStringList found;
	QList<CalibrationPoint> points;
	for (const QString& item : items) {
		const QString value = item.mid(item.indexOf('=') + 1);
		const QRegularExpressionMatch m = pointForm.match(item);
		if (item.startsWith("law=")) {
			law = source->law(value);
			if (law < 0) { *error = "the ontology has no such law, or several: " + value; return false; }
		} else if (item.startsWith("find=")) {
			found = value.split(',');
		} else if (m.hasMatch()) {
			CalibrationPoint p;
			p.record = m.captured(1);
			if (!m.captured(2).isEmpty()) p.table = m.captured(2).toInt();
			p.from = m.captured(3).toInt();
			p.to = m.captured(4).toInt();
			p.used = m.captured(6).isEmpty();
			p.hasReference = Record::number(m.captured(5), &p.reference);
			if (!p.hasReference) { *error = "not a number: " + m.captured(5); return false; }
			points << p;
		} else {
			*error = "calibrate takes law=, find= and <record>:[<table>.]<from>-<to>=<reference>[:check], not " + item;
			return false;
		}
	}
	if (law < 0) { *error = "calibrate needs law="; return false; }
	Calibration calibration(source->laws().at(law), source->description().model);
	if (!calibration.law.problem.isEmpty()) { *error = calibration.law.problem; return false; }
	if (!found.isEmpty()) {
		for (const QString& id : found) {
			if (calibration.law.measured.contains(id)) continue;
			*error = "the law has no measured quantity " + id;
			return false;
		}
		calibration.found = found;
	}
	for (CalibrationPoint& p : points) {
		if (!source->measure(calibration.law, &p, error)) return false;
	}
	calibration.points = points;
	if (!calibration.fit()) { *error = calibration.problem(); return false; }
	return win->applyCalibration(*source, calibration, calibration.found, error);
}

bool runProjectVerb(CyberiadaSMEditorWindow* win, const QString& line, QString* error)
{
	QStringList items;
	if (!splitPluginItems(line, &items, error)) return false;
	if (items.value(0) == "plot") return runPlot(win, items.mid(1), error);
	if (items.value(0) == "calibrate") return runCalibrate(win, items.mid(1), error);
	QString verb = items.value(1);
	if (verb == "open") {
		if (items.size() != 3) { *error = "project open needs a folder or a CYBERIADA.md"; return false; }
		return win->openProject(items.at(2), error);
	}
	if (verb == "new") return runNewProject(win, items.mid(2), error);
	if (verb == "check") {
		if (items.size() != 2) { *error = "project check takes no argument"; return false; }
		if (!win->project().isValid()) { *error = "project check needs a file of a project"; return false; }
		printFindings(win->checkProject(), win->project().folder());
		return true;
	}
	if (verb == "update-data") return runUpdateData(win, items.mid(2), error);
	if (verb == "add-quantity") return runAddQuantity(win, items.mid(2), error);
	if (verb == "sync") return runSync(win, items.mid(2), error);
	if (verb == "record" || verb == "import-record") return runRecord(win, items.mid(2), verb == "import-record", error);
	if (verb == "records") {
		if (items.size() != 2) { *error = "project records takes no argument"; return false; }
		return win->openRecords(error);
	}
	if (verb == "architecture") {
		if (items.size() != 2) { *error = "project architecture takes no argument"; return false; }
		return win->openArchitecture(error);
	}
	if (verb == "write-constants") {
		if (items.size() != 2) { *error = "project write-constants takes no argument"; return false; }
		CyberiadaSMEditorDocument* doc = win->currentDocument();
		if (!doc || doc->isImplicit() || doc->filePath().isEmpty()) {
			*error = "project write-constants needs a saved program";
			return false;
		}
		const QList<PluginMetaNote> notes = win->writeConstants(doc);
		printf("== constants\n");
		if (notes.isEmpty()) printf("none\n");
		for (const PluginMetaNote& n : notes) {
			printf("%s %s/ %s (%s)\n", n.kind == PluginMetaNote::constantWritten ? "written" : "not written, read-only",
				   qPrintable(n.key), qPrintable(n.value), qPrintable(n.declared));
		}
		return true;
	}
	if (verb == "create-architecture") {
		QString file;
		bool link = true;
		for (const QString& item : items.mid(2)) {
			if (item == "link=no") link = false;
			else if (file.isEmpty() && !item.contains('=')) file = QDir::cleanPath(QFileInfo(item).absoluteFilePath());
			else { *error = "project create-architecture takes a file and link=no, not " + item; return false; }
		}
		QString notice;
		if (!win->createArchitecture(file, link, error, &notice)) return false;
		if (!notice.isEmpty()) fprintf(stderr, "%s\n", qPrintable(notice));
		return true;
	}
	*error = "project needs open, new, check, update-data, add-quantity, sync, write-constants, record, import-record, records, "
			 "architecture or create-architecture";
	return false;
}
