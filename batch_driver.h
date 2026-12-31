/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The batch (console) mode driver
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

#ifndef CYBERIADA_SM_BATCH_DRIVER
#define CYBERIADA_SM_BATCH_DRIVER

#include <QString>
#include <QStringList>
#include <cyberiadamlpp.h>

class CyberiadaSMEditorApplication;

// exit codes of the batch mode (see docs/TESTING.md)
enum BatchExitCode {
	batchOK = 0,
	batchUsageError = 1,
	batchLoadError = 2,
	batchInternalError = 3,
	batchScriptError = 4,
	batchImageMismatch = 5,
	batchPluginError = 6
};

// the editor window is built here, so its generated form stays inside the
// library and no other target has to find a copy of it
// the files open as tabs in order, the last one active (EDIT-DOC-7)
int runGuiMode(CyberiadaSMEditorApplication& app, const QStringList& files = QStringList(),
			   bool reconstruct = false, bool reconstruct_sm = false, bool strict = false,
			   bool inspect = false);

// the options of a batch run, set from the command line (see docs/TESTING.md)
struct BatchOptions {
	QString fileName;
	bool dump = false;
	QString script;
	QString save;
	QString exportImage;
	bool reconstruct = false;
	bool reconstruct_sm = false;
	bool strict = false;
	// the document opens in an inspection tab (EDIT-MODE-6)
	bool inspect = false;
	Cyberiada::DocumentFormat saveFormat = Cyberiada::formatCyberiada10;
	bool dumpTextMetrics = false;
	bool dumpUndoStack = false;
	bool dumpAudit = false;
	int exportDpi = 96;
	QString exportFont;
	// the SVG export records its source diagram (EDIT-IO-8)
	bool svgMetadata = false;
	bool dumpTabsLine = false;
	// == outline: the outline of the active Markdown tab (EDIT-MD-17)
	bool dumpOutline = false;
	// == quantities: the symbols framed in the active Markdown tab (EDIT-DATA-2)
	bool dumpQuantities = false;
	// == elements: the element library of the active tab's file (EDIT-PROJ-11)
	bool dumpElements = false;
	// == platforms, == context: the platform descriptions, what the programs see (EDIT-PROJ-10/13)
	bool dumpPlatforms = false;
	bool dumpContext = false;
	bool dumpProject = false;
	bool dumpRecord = false;
	bool dumpCalibration = false;
	// the repository of the active tab and the History dock (EDIT-GIT-22)
	bool dumpRepository = false;
	bool dumpHistory = false;
	// == assistant: the dialog with the model (EDIT-LLM-22)
	bool dumpAssistant = false;
	// == server log: its HTTP requests and answers, without the times (EDIT-LLM-26)
	bool dumpServerLog = false;
	// the plugin stage (docs/TESTING.md, Plugins): id[:action] and name=value items
	QString plugin;
	QStringList pluginParams;
	// the documents of an action with a context: files or "project"; what its edits do (EDIT-PLUG-70)
	QStringList pluginContext;
	QString pluginEdits;
	bool listPlugins = false;
	bool dumpPlugin = false;
	// a session action runs from this script (EDIT-PLUG-47), the == session dump
	QString sessionScript;
	bool dumpSession = false;
	// == actions: the plugin actions on the active tab (EDIT-PLUG-63)
	bool dumpActions = false;
};

int runBatchMode(CyberiadaSMEditorApplication& app, const BatchOptions& options);

#endif
