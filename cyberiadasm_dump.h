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

#ifndef CYBERIADA_SM_DUMP
#define CYBERIADA_SM_DUMP

#include <ostream>
#include <QList>
#include <vector>

class QGraphicsItem;
class EditableTextItem;

class CyberiadaSMModel;
class CyberiadaSMEditorScene;
class CyberiadaSMEditorWindow;
struct PluginEntry;
struct PluginAction;
struct PluginResult;

// the document part reuses the libcyberiadamlpp dump verbatim
void dumpDocument(CyberiadaSMModel* model, std::ostream& os);
// the scene part lists the items in document order with fixed 2-decimal geometry
void dumpScene(CyberiadaSMEditorScene* scene, CyberiadaSMModel* model, std::ostream& os);
// the text part lists the font and the layout of every text item, rounded to
// the pixel: the metrics are compared instead of the glyphs (see docs/TESTING.md)
void dumpText(CyberiadaSMEditorScene* scene, CyberiadaSMModel* model, std::ostream& os);

// the undo stack: the step count, the current index and the clean state
void dumpStack(CyberiadaSMModel* model, std::ostream& os);

// the tab line: the count, then one line per tab with the index, the title with
// the modified marker, the mode, the read-only flag and the active mark
void dumpTabs(CyberiadaSMEditorWindow* win, std::ostream& os);

class TextDocument;
class DataDocument;
class DataStoresModel;
// the active text tab: its mode, its file, its state and its lines (EDIT-MODE-16)
void dumpTextDocument(const TextDocument* doc, std::ostream& os);
// the table of a data description and its Properties, read now: a row per line with its cells,
// the greyed ones in brackets, under a code name its programs (docs/DATA.md)
void dumpDataDocument(DataDocument* doc, DataStoresModel* stores, std::ostream& os);
// the outline of a Markdown tab read now, a row per line indented by its level; (none) for
// another tab or none (EDIT-MD-17)
void dumpOutline(TextDocument* doc, std::ostream& os);
// the quantities of a Markdown tab and the symbols framed in its source and in its formulas
void dumpQuantities(TextDocument* doc, std::ostream& os);

class EditorDocument;
class ProjectModel;
struct ProjectProgram;
struct SyncRow;
// the element library of the tab's file (EDIT-PROJ-11): the folders of the search path, then
// every definition by the id with its ports, parameters, headers, internal hardware, findings
// and the files it shadows; the paths relative to the current folder
void dumpElements(EditorDocument* doc, std::ostream& os);
// --dump-platforms: the folders, then every platform by the id with the project HAL of the tab's
// file (EDIT-PROJ-10)
void dumpPlatforms(EditorDocument* doc, std::ostream& os);
// --dump-context: the platform, then its modules and the instances of every machine or of the
// architecture; (none) for another tab or a platform without a description (EDIT-PROJ-13);
// programs: those the architecture runs, whose uses it tells (EDIT-PROJ-18)
void dumpContext(EditorDocument* doc, const QList<ProjectProgram>& programs, std::ostream& os);
// --dump-project: the entries and the findings of the project, none for an invalid one (EDIT-PROJ-9)
// sync: the rows of Sync Configuration...
void dumpProject(const ProjectModel& project, const QList<SyncRow>& sync, std::ostream& os);

// --dump-record and --dump of a record tab: the header, the tables with the quantities of their
// columns, the first and the last row, the findings (EDIT-DATA-8)
class RecordDocument;
void dumpRecord(RecordDocument* doc, std::ostream& os);
// the same of a Records tab: the list, [x] for a record drawn, then the plot: the axes and what is
// drawn of each record
class RecordsDocument;
void dumpRecords(RecordsDocument* doc, std::ostream& os);

// --dump-calibration: the laws with what each finds or why it cannot be used, then the points and
// the result of the calibration, if any (EDIT-DATA-19)
class Calibration;
class CalibrationSource;
void dumpCalibration(const CalibrationSource& source, const Calibration* calibration, std::ostream& os);

class DiffDocument;
// the active diff tab: its sides, the geometry option, the counts and the rows
// by state machine, each with its change and the ids of its sides (EDIT-MODE-16)
void dumpDiffDocument(const DiffDocument* doc, std::ostream& os);

class TextDiffDocument;
// the active text diff tab: its sides, the whitespace option, the counts, the current
// hunk and the hunks with their rows and the equal rows next to them (EDIT-MODE-25)
void dumpTextDiffDocument(const TextDiffDocument* doc, std::ostream& os);

// the plugins found, one line per plugin folder: the id, the version, the state,
// the origin and the reason, then the warnings (EDIT-PLUG-28)
void dumpPlugins(const QList<PluginEntry>& entries, std::ostream& os);
// a plugin run: the action, the result, the state, the exit code, the outcome,
// the error and the stdout; the run, plugin and document dirs by name only
void dumpPluginRun(const PluginEntry& plugin, const PluginAction& action,
                   const PluginResult& result, std::ostream& os);
// the findings of a run: the count, then one line per finding
void dumpDiagnostics(const PluginResult& result, std::ostream& os);

// the visible text items of a scene item sorted by role, y, x: the dump
// lists them and the script addresses them in this order
std::vector<EditableTextItem*> textItemsOf(QGraphicsItem* item);

#endif
