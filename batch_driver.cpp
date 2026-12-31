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

#include <cstdio>
#include <iostream>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QTextStream>

#include "batch_driver.h"
#include "assistant_loop.h"
#include "batch_assistant.h"
#include "batch_git.h"
#include "main.h"
#include "record_plot.h"
#include "records_document.h"
#include "smeditor_window.h"
#include "sync_engine.h"
#include "calibration.h"
#include "cyberiadasm_dump.h"
#include "data_properties_view.h"
#include "data_stores_model.h"
#include "batch_script.h"
#include "cyberiadasm_render.h"
#include "document_mode.h"
#include "plugin_registry.h"
#include "plugin_runner.h"
#include "batch_plugin.h"
#include "interface_language.h"
#include "element_library.h"
#include "project_model.h"

int runGuiMode(CyberiadaSMEditorApplication& app, const QStringList& files,
			   bool reconstruct, bool reconstruct_sm, bool strict, bool inspect)
{
	// the texts are set as the window is built, so the translators come first;
	// the batch mode installs none (EDIT-UI-2)
	// the texts of the element library follow the interface (ELEMENTS.md)
	ElementLibrary::instance().setLanguage(installUiTranslators(app));
	CyberiadaSMEditorWindow win;
	QString error;
	bool ok = win.openFiles(files, &error, reconstruct, reconstruct_sm, strict, inspect);
	win.show();
	// the failed files are reported once the window is up; the rest are open
	if (!ok) QMessageBox::warning(&win, QObject::tr("Open State Machine"), error);
	return app.exec();
}

// let the pending events run; an assertion thrown by one is caught by
// notify() and reported by the flag
static bool stageFailed(CyberiadaSMEditorApplication& app)
{
	app.processEvents();
	return app.errorReported();
}

// the plugin stage (EDIT-PLUG-27): a usage error stops the run, a failed run is
// reported with the dumps and ends with batchPluginError
static int runPluginStage(CyberiadaSMEditorWindow& win, const BatchOptions& options, BatchPluginRun* run)
{
	QString error;
	if (!findBatchAction(options.plugin, run, &error)) {
		fprintf(stderr, "%s\n", qPrintable(error));
		return batchUsageError;
	}
	QStringList lines;
	if (run->action->session && !options.sessionScript.isEmpty()) {
		QFile file(options.sessionScript);
		if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
			run->result.error = QString("cannot read the session script %1").arg(options.sessionScript);
			fprintf(stderr, "the session script %s failed\n%s\n", qPrintable(options.sessionScript),
					qPrintable(run->result.error));
			return batchPluginError;
		}
		lines = QTextStream(&file).readAll().split('\n');
	}
	const QStringList* session = options.sessionScript.isEmpty() ? nullptr : &lines;
	int code = runBatchAction(win, run, options.pluginParams, session, 1, options.sessionScript,
							  options.dump || options.dumpPlugin, &error);
	if (code != batchOK) fprintf(stderr, "%s\n", qPrintable(error));
	return code;
}

int runBatchMode(CyberiadaSMEditorApplication& app, const BatchOptions& options)
{
	CyberiadaSMEditorWindow win;
	win.show();

	// the plugins found, before anything else; no document needed
	if (options.listPlugins) {
		std::cout << "== plugins" << std::endl;
		dumpPlugins(PluginRegistry::instance().entries(), std::cout);
	}

	QString error;
	// a from-scratch session has no start document: the script's first verb
	// (new-sm) bootstraps it
	if (!options.fileName.isEmpty() &&
		!win.openDocument(options.fileName, &error, options.reconstruct, options.reconstruct_sm,
						  options.strict, options.inspect)) {
		fprintf(stderr, "cannot load %s\n%s\n", qPrintable(options.fileName), qPrintable(error));
		return batchLoadError;
	}

	if (!win.setPluginContext(options.pluginContext, options.pluginEdits, &error)) {
		fprintf(stderr, "%s\n", qPrintable(error));
		return batchUsageError;
	}

	// the plugin verbs of the script (EDIT-PLUG-61): a failed run ends the batch with 6
	BatchPluginRuns scriptRuns;
	scriptRuns.dumping = options.dump || options.dumpPlugin;
	if (!options.script.isEmpty()) {
		// the scene follows the model through its signals
		setBatchDiagramFont(options.exportFont);
		if (!runEditScript(&win, options.script, &error, &scriptRuns)) {
			fprintf(stderr, "script %s failed\n%s\n", qPrintable(options.script), qPrintable(error));
			return batchScriptError;
		}
	}

	// the assertions of every stage are caught by notify(); the flag says so
	if (stageFailed(app)) return batchInternalError;

	int pluginCode = scriptRuns.failed() ? batchPluginError : batchOK;
	BatchPluginRun stage;
	bool staged = false;
	if (!options.plugin.isEmpty()) {
		int code = runPluginStage(win, options, &stage);
		if (code == batchUsageError) return code;
		if (stageFailed(app)) return batchInternalError;
		staged = true;
		if (code != batchOK) pluginCode = code;
	}

	if (options.dumpTabsLine) {
		std::cout << "== tabs" << std::endl;
		dumpTabs(&win, std::cout);
	}
	// read from the text as it is after the script (EDIT-MD-17)
	if (options.dumpOutline) {
		std::cout << "== outline" << std::endl;
		dumpOutline(win.currentText(), std::cout);
	}
	if (options.dumpQuantities) {
		std::cout << "== quantities" << std::endl;
		win.updateProject();
		dumpQuantities(win.currentText(), std::cout);
	}
	if (options.dumpElements) {
		std::cout << "== elements" << std::endl;
		dumpElements(win.currentTab(), std::cout);
	}
	if (options.dumpPlatforms) {
		std::cout << "== platforms" << std::endl;
		dumpPlatforms(win.currentTab(), std::cout);
	}
	if (options.dumpContext) {
		std::cout << "== context" << std::endl;
		dumpContext(win.currentTab(), win.runPrograms(), std::cout);
	}
	if (options.dumpProject) {
		std::cout << "== project" << std::endl;
		win.updateProject();
		dumpProject(win.project(), win.syncRows(), std::cout);
	}
	if (options.dumpCalibration) {
		QString calibration_error;
		const QSharedPointer<CalibrationSource> source = win.calibrationSource(&calibration_error);
		std::cout << "== calibration" << std::endl;
		if (source) dumpCalibration(*source, win.calibration().data(), std::cout);
		else std::cout << calibration_error.toStdString() << std::endl;
	}
	if (options.dumpRepository) {
		std::cout << "== repository" << std::endl;
		dumpRepository(&win, std::cout);
	}
	if (options.dumpHistory) {
		std::cout << "== history" << std::endl;
		dumpHistory(&win, std::cout);
	}
	if (options.dumpAssistant) {
		std::cout << "== assistant" << std::endl;
		dumpAssistant(&win, std::cout);
	}
	if (options.dumpServerLog) {
		std::cout << "== server log" << std::endl << win.assistant()->serverLog(0, false).toStdString();
	}

	// after the sections of the active tab: the actions on it (EDIT-PLUG-63), the runs
	// of the script (EDIT-PLUG-64), then the run of the plugin stage
	bool dumpingPlugins = options.dump || options.dumpPlugin;
	auto dumpPluginSections = [&]() {
		if (options.dumpActions) {
			std::cout << "== actions" << std::endl;
			dumpActions(win, std::cout);
		}
		dumpPluginRuns(scriptRuns, dumpingPlugins, options.dump || options.dumpSession, std::cout);
		if (!staged || !dumpingPlugins) return;
		std::cout << "== plugin" << std::endl;
		dumpPluginRun(*stage.plugin, *stage.action, stage.result, std::cout);
		std::cout << "== diagnostics" << std::endl;
		dumpDiagnostics(stage.result, std::cout);
	};

	// a record has its rows, read-only
	if (RecordDocument* record = win.currentRecord()) {
		if (options.dump || options.dumpRecord) {
			std::cout << "== record" << std::endl;
			dumpRecord(record, std::cout);
		}
		dumpPluginSections();
		if (!options.exportImage.isEmpty() || !options.save.isEmpty()) {
			fprintf(stderr, "the active tab is a record\n");
			return batchUsageError;
		}
		return pluginCode;
	}
	// the list of the records and their plot, which is exported as a picture
	if (RecordsDocument* records = win.currentRecords()) {
		if (options.dump || options.dumpRecord) {
			std::cout << "== records" << std::endl;
			dumpRecords(records, std::cout);
		}
		dumpPluginSections();
		if (!options.save.isEmpty()) {
			fprintf(stderr, "the active tab is a list of records\n");
			return batchUsageError;
		}
		QString plot_error;
		if (!options.exportImage.isEmpty() &&
			!records->plotView()->save(options.exportImage, options.exportDpi, &plot_error)) {
			fprintf(stderr, "cannot export %s\n%s\n", qPrintable(options.exportImage), qPrintable(plot_error));
			return batchInternalError;
		}
		return pluginCode;
	}
	if (options.dumpRecord) {
		fprintf(stderr, "the active tab is no record\n");
		return batchUsageError;
	}

	// a diff tab dumps its comparison and has nothing to draw or save (EDIT-MODE-16/25)
	if (ComparisonDocument* comparison = win.currentComparison()) {
		if (options.dump) {
			if (DiffDocument* diff = win.currentDiff()) {
				std::cout << "== diff" << std::endl;
				dumpDiffDocument(diff, std::cout);
			} else {
				std::cout << "== text diff" << std::endl;
				dumpTextDiffDocument(win.currentTextDiff(), std::cout);
			}
		}
		Q_UNUSED(comparison);
		dumpPluginSections();
		if (!options.exportImage.isEmpty() || options.dumpAudit || options.dumpTextMetrics ||
			options.dumpUndoStack || !options.save.isEmpty()) {
			fprintf(stderr, "the active tab is a diff tab\n");
			return batchUsageError;
		}
		return pluginCode;
	}

	// a text tab has its text and no diagram to dump, draw or save as one (EDIT-MODE-16), a table
	// of data its rows
	if (TextDocument* text = win.currentFileText()) {
		if (options.dump && win.currentData()) {
			std::cout << "== data" << std::endl;
			dumpDataDocument(win.currentData(), win.dataProperties()->stores(), std::cout);
		} else if (options.dump) {
			std::cout << "== text" << std::endl;
			dumpTextDocument(text, std::cout);
		}
		dumpPluginSections();
		// a Markdown text exports its rendered PDF, nothing else (EDIT-MODE-18)
		bool pdf = text->mode() == MODE_MARKDOWN &&
				   QFileInfo(options.exportImage).suffix().toLower() == "pdf";
		if (!options.exportImage.isEmpty() && !pdf && text->mode() == MODE_MARKDOWN) {
			fprintf(stderr, "a Markdown text exports to PDF only\n");
			return batchUsageError;
		}
		// the diagram-oriented dump flags do not apply to a text tab and are
		// skipped silently, as --dump already emits == text in place of == document:
		// --dump-audit (the scene orphan audit), --dump-stack (the diagram undo
		// stack) and --dump-text (the canvas glyph metrics) have no text-tab form.
		// A uniform diagram-shaped dump request (the batch tester's --dump
		// --dump-audit --dump-stack --dump-text) therefore still succeeds on a text
		// tab, giving == text (EDIT-MODE-16); only a raster/vector export, which
		// needs a scene, is still an error here
		if (!options.exportImage.isEmpty() && !pdf) {
			fprintf(stderr, "the active tab holds no diagram\n");
			return batchUsageError;
		}
		if (pdf) {
			QString pdf_error;
			if (!text->exportPdf(options.exportImage, &pdf_error)) {
				fprintf(stderr, "cannot export %s\n%s\n", qPrintable(options.exportImage),
						qPrintable(pdf_error));
				return batchInternalError;
			}
		}
		if (!options.save.isEmpty()) {
			QString save_error;
			if (!text->saveAs(options.save, &save_error)) {
				fprintf(stderr, "cannot save %s\n%s\n", qPrintable(options.save), qPrintable(save_error));
				return batchInternalError;
			}
		}
		return pluginCode;
	}

	if (options.dump) {
		std::cout << "== document" << std::endl;
		dumpDocument(win.getModel(), std::cout);
		std::cout << "== scene" << std::endl;
		dumpScene(win.getScene(), win.getModel(), std::cout);
		if (stageFailed(app)) return batchInternalError;
	}

	if (options.dumpAudit) {
		std::cout << "== audit" << std::endl;
		for (const QString& line : win.getScene()->auditOrphans()) {
			std::cout << line.toStdString() << std::endl;
		}
	}

	dumpPluginSections();
	// the messages of a session both ways (EDIT-PLUG-48)
	if (staged && stage.action->session && (options.dump || options.dumpSession)) {
		std::cout << "== session" << std::endl;
		for (const QString& line: stage.sessionDump) std::cout << line.toStdString() << std::endl;
	}

	if (options.dumpTextMetrics) {
		std::cout << "== text" << std::endl;
		dumpText(win.getScene(), win.getModel(), std::cout);
		if (stageFailed(app)) return batchInternalError;
	}

	if (options.dumpUndoStack) {
		std::cout << "== stack" << std::endl;
		dumpStack(win.getModel(), std::cout);
	}

	if (!options.exportImage.isEmpty()) {
		QString render_error;
		// the SVG records the saved file it is drawn from (EDIT-IO-8)
		QString source, title;
		if (options.svgMetadata) {
			CyberiadaSMEditorDocument* doc = win.currentDocument();
			if (QFileInfo(options.exportImage).suffix().toLower() != "svg" || !doc || !doc->hasFile() ||
				!doc->isClean()) {
				fprintf(stderr, "--svg-metadata needs an SVG export of a saved, unmodified diagram\n");
				return batchUsageError;
			}
			source = doc->filePath();
			title = doc->documentName().isEmpty() ? QFileInfo(source).completeBaseName() : doc->documentName();
		}
		if (!renderScene(win.getScene(), options.exportImage, &render_error, options.exportDpi,
						 options.exportFont, source, title)) {
			fprintf(stderr, "cannot export %s\n%s\n", qPrintable(options.exportImage),
					qPrintable(render_error));
			return batchInternalError;
		}
		if (stageFailed(app)) return batchInternalError;
	}

	if (!options.save.isEmpty()) {
		try {
			// rounded geometry keeps the written floats stable for the good files
			win.getModel()->saveAsDocument(options.save, options.saveFormat, true, false, false,
										   false, false);
		} catch (const Cyberiada::Exception& e) {
			fprintf(stderr, "cannot save %s\n%s\n", qPrintable(options.save), e.str().c_str());
			return batchInternalError;
		}
		if (stageFailed(app)) return batchInternalError;
	}
	return pluginCode;
}
