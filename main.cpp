/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The State Machine Application
 *
 * Copyright (C) 2024 Alexey Fedoseev <aleksey@fedoseev.net>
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

#include <clocale>
#include <QCommandLineParser>
#include <QIcon>
#include "main.h"
#include "cyberiada_constants.h"
#include "settings_manager.h"
#include "fontmanager.h"
#include "batch_driver.h"
#include "batch_mcp.h"
#include "element_library.h"
#include "platform_catalog.h"
#include "llm_profiles.h"
#include "plugin_registry.h"
#include "cyberiadasm_render.h"
#include "version.h"

int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
	// a server of tools has no window and may have no display (EDIT-LLM-27)
	for (int i = 1; i < argc; i++) {
		if (qstrcmp(argv[i], "--mcp") == 0 && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
			qputenv("QT_QPA_PLATFORM", "offscreen");
		}
	}
#endif
	CyberiadaSMEditorApplication app(argc, argv);
	// name the application so QSettings stores under Cyberiada/<app>, not bare
	// ~/.config; must precede the first SettingsManager (QSettings) access
	QCoreApplication::setOrganizationName(CYBERIADA_VENDOR);
	QCoreApplication::setApplicationName(CYBERIADA_APP_NAME);
	QCoreApplication::setApplicationVersion(CYBERIADA_VERSION);
	// the desktop entry of the window, its app id on Wayland (X11 matches StartupWMClass)
	QGuiApplication::setDesktopFileName(CYBERIADA_PACKAGE);
	// the icon in every size a system asks for (images/make-icons.py): the 256 px
	// picture shrunk by the system loses the thin lines of the logo
	static const int iconSizes[] = { 16, 20, 24, 32, 40, 48, 64, 96, 128 };
	QIcon appIcon(":/Icons/images/cyberiada.png");
	for (int size : iconSizes) {
		appIcon.addFile(QString(":/Icons/images/cyberiada-%1.png").arg(size), QSize(size, size));
	}
	QApplication::setWindowIcon(appIcon);
	// the preferences of the pre-release name move over once (EDIT-UI-5)
	SettingsManager::adoptLegacySettings(CYBERIADA_LEGACY_APP_NAME);
	// QApplication adopts the user's locale; keep the printf-family numeric
	// formatting locale-independent - the graphml writer depends on it
	setlocale(LC_NUMERIC, "C");

	// pin the bundled font so the text metrics and the rendering do not
	// depend on the font environment of the machine
	FontManager::instance().loadBundledFont();

	QCommandLineParser parser;
	parser.setApplicationDescription(CYBERIADA_APP_NAME ", the Cyberiada state machine editor");
	parser.addHelpOption();
	QCommandLineOption batchOption("batch", "Batch mode: open the document and exit (see docs/TESTING.md).");
	parser.addOption(batchOption);
	QCommandLineOption dumpOption("dump", "Print the canonical document/scene dump in batch mode.");
	parser.addOption(dumpOption);
	QCommandLineOption scriptOption("script", "Run the edit script in batch mode.", "file");
	parser.addOption(scriptOption);
	QCommandLineOption saveOption("save", "Save the document in batch mode after the edits.", "file");
	parser.addOption(saveOption);
	QCommandLineOption exportOption("export", "Export the scene image in batch mode.", "file");
	parser.addOption(exportOption);
	QCommandLineOption dpiOption("dpi", "Raster export resolution (96 = 1:1, default 96).", "n", "96");
	parser.addOption(dpiOption);
	QCommandLineOption fontOption("font", "Font family the exported image text is drawn with.", "family");
	parser.addOption(fontOption);
	QCommandLineOption svgMetadataOption("svg-metadata", "The exported SVG records its source diagram (a saved, unmodified one).");
	parser.addOption(svgMetadataOption);
	QCommandLineOption noTextOption("no-text", "Hide the text elements in batch mode (font-independent output).");
	parser.addOption(noTextOption);
	QCommandLineOption textOption("text", "Show the text elements in batch mode, overriding --no-text.");
	parser.addOption(textOption);
	QCommandLineOption dumpTextOption("dump-text", "Dump the font and the layout of the text elements.");
	parser.addOption(dumpTextOption);
	QCommandLineOption dumpStackOption("dump-stack", "Dump the undo stack: the step count, the index and the clean state.");
	parser.addOption(dumpStackOption);
	QCommandLineOption dumpAuditOption("dump-audit", "Dump the scene-graph audit: the graphics items no live owner tracks.");
	parser.addOption(dumpAuditOption);
	QCommandLineOption dumpTabsOption("dump-tabs", "Dump the tab line: the open documents and the active one.");
	parser.addOption(dumpTabsOption);
	QCommandLineOption dumpOutlineOption("dump-outline", "Dump the outline of the active Markdown tab: its headings and images.");
	parser.addOption(dumpOutlineOption);
	QCommandLineOption dumpQuantitiesOption("dump-quantities", "Dump the quantities of the project and their symbols framed in the active Markdown tab.");
	parser.addOption(dumpQuantitiesOption);
	QCommandLineOption dumpElementsOption("dump-elements", "Dump the element library of the active tab's file: the folders, the definitions and their findings.");
	parser.addOption(dumpElementsOption);
	QCommandLineOption dumpPlatformsOption("dump-platforms", "Dump the platform descriptions with the project HAL of the active tab's file and their findings.");
	parser.addOption(dumpPlatformsOption);
	QCommandLineOption dumpContextOption("dump-context", "Dump what the active program or the programs of the active architecture see: the modules and the instances of their platform.");
	parser.addOption(dumpContextOption);
	QCommandLineOption dumpProjectOption("dump-project", "Dump the project of the active tab's file: the entries of its CYBERIADA.md by role and their findings.");
	parser.addOption(dumpProjectOption);
	QCommandLineOption dumpRecordOption("dump-record", "Dump the record of the active tab: its header, its tables with the quantities of the columns, its findings; of a Records tab the list and the plot.");
	parser.addOption(dumpRecordOption);
	QCommandLineOption dumpCalibrationOption("dump-calibration", "Dump the laws of the ontology a calibration may use with the reasons of the others, then the calibration applied last: its points and its result.");
	parser.addOption(dumpCalibrationOption);
	QCommandLineOption dumpRepositoryOption("dump-repository", "Dump the git repository of the active tab: the branch and the files with their status.");
	parser.addOption(dumpRepositoryOption);
	QCommandLineOption dumpHistoryOption("dump-history", "Dump the History dock: the commits of the file or the repository asked.");
	parser.addOption(dumpHistoryOption);
	QCommandLineOption dumpAssistantOption("dump-assistant", "Dump the dialog of the assistant: its context, messages and blocks.");
	parser.addOption(dumpAssistantOption);
	QCommandLineOption dumpServerLogOption("dump-server-log", "Dump the requests of the assistant and the answers of the server.");
	parser.addOption(dumpServerLogOption);
	QCommandLineOption reconstructOption("reconstruct", "Reconstruct absent or malformed geometry on load.");
	parser.addOption(reconstructOption);
	QCommandLineOption reconstructSMOption("reconstruct-sm", "Reconstruct the absent state machine border too (with --reconstruct).");
	parser.addOption(reconstructSMOption);
	QCommandLineOption strictOption("strict", "Check the standard requirements strictly on load.");
	parser.addOption(strictOption);
	QCommandLineOption inspectOption("inspect", "Open the documents in inspection tabs: read-only, as the files store them.");
	parser.addOption(inspectOption);
	QCommandLineOption serviceOption("service", "Draw the service objects: the region borders and the coordinate origins.");
	parser.addOption(serviceOption);
	QCommandLineOption showComponentsOption("show-components", "Draw the CGML_COMPONENT formal comments on the scene.");
	parser.addOption(showComponentsOption);
	QCommandLineOption snapOption("snap", "Snap the gestures to the grid in batch mode (off by default).");
	parser.addOption(snapOption);
	QCommandLineOption renderMarkdownOption("render-markdown", "Draw the Markdown comment bodies rendered for the run.");
	parser.addOption(renderMarkdownOption);
	QCommandLineOption gridOption("grid", "The grid spacing in batch mode.", "n",
								  QString::number(GRID_SPACING_DEFAULT));
	parser.addOption(gridOption);
	QCommandLineOption saveFormatOption("save-format",
										"The format of the saved document: cyberiada (default), "
										"yed-ostranna, yed-berloga or lapki.", "format", "cyberiada");
	parser.addOption(saveFormatOption);
	QCommandLineOption compareOption("compare", "Compare two image files with tolerance and exit.");
	parser.addOption(compareOption);
	QCommandLineOption epsilonOption("epsilon", "Comparison per-channel tolerance (0-255, default 8).", "n", "8");
	parser.addOption(epsilonOption);
	QCommandLineOption maxDiffOption("max-diff", "Comparison allowed differing pixel fraction (default 0).", "f", "0");
	parser.addOption(maxDiffOption);
	// not "plugin": QGuiApplication takes -plugin for its own generic plugins
	QCommandLineOption pluginOption("run-plugin", "Run a plugin action after the script in batch mode.",
									"id[:action]");
	parser.addOption(pluginOption);
	QCommandLineOption pluginParamOption("plugin-param",
										 "A plugin parameter value in batch mode (@file reads it).",
										 "name=value");
	parser.addOption(pluginParamOption);
	QCommandLineOption pluginContextOption("plugin-context",
										   "A document for a plugin action with a context in batch mode, or 'project'.",
										   "file");
	parser.addOption(pluginContextOption);
	QCommandLineOption pluginEditsOption("plugin-edits",
										 "The edits of a plugin session in batch mode: ask, review (default) or direct.",
										 "mode", "review");
	parser.addOption(pluginEditsOption);
	QCommandLineOption llmProfileOption("llm-profile", "The model profile of the assistant and of a plugin in batch mode, a JSON file.",
										"file");
	parser.addOption(llmProfileOption);
	QCommandLineOption pluginPathOption("plugin-path", "Look for the plugins in the folder only.", "dir");
	parser.addOption(pluginPathOption);
	QCommandLineOption elementPathOption("element-path", "Look for the elements in the folder, after the project's only.", "dir");
	parser.addOption(elementPathOption);
	QCommandLineOption platformPathOption("platform-path", "Look for the platform descriptions in the folder only.", "dir");
	parser.addOption(platformPathOption);
	QCommandLineOption listPluginsOption("list-plugins", "Print the plugins found (the == plugins section).");
	parser.addOption(listPluginsOption);
	QCommandLineOption dumpPluginOption("dump-plugin", "Print the == plugin and == diagnostics sections only.");
	parser.addOption(dumpPluginOption);
	QCommandLineOption sessionScriptOption("session-script", "Drive a plugin session action with the verbs of the file.",
										   "file");
	parser.addOption(sessionScriptOption);
	QCommandLineOption dumpSessionOption("dump-session", "Print the == session section: the messages of a session.");
	parser.addOption(dumpSessionOption);
	QCommandLineOption dumpActionsOption("dump-actions",
										 "Print the == actions section: the plugin actions on the active tab.");
	parser.addOption(dumpActionsOption);
	QCommandLineOption mcpOption("mcp", "Serve the tools of the assistant over the standard streams (Model Context Protocol) "
								 "for the documents or for the project of a CYBERIADA.md.");
	parser.addOption(mcpOption);
	QCommandLineOption mcpEditsOption("mcp-edits", "With --mcp: allow the edits, written to the files at once.");
	parser.addOption(mcpEditsOption);
	parser.addPositionalArgument("files", "The CyberiadaML documents to open (one in batch mode).", "[files...]");
	parser.process(app);

	const bool mcp = parser.isSet(mcpOption);
	bool batch = parser.isSet(batchOption) || mcp;
	app.setBatchMode(batch);
	if (parser.isSet(noTextOption)) {
		// font metrics differ across Qt versions even with the pinned font;
		// the tests hide all text so the output is identical everywhere
		SettingsManager::instance().setShowText(false);
	}
	if (parser.isSet(textOption)) {
		// the tests hide the text by default, the text cases ask it back
		SettingsManager::instance().setShowText(true);
	}
	if (parser.isSet(serviceOption)) {
		SettingsManager::instance().overrideShowServiceObjects(true);
	}
	if (parser.isSet(showComponentsOption)) {
		SettingsManager::instance().overrideShowComponentComments(true);
	}
	// a batch run never inherits the GUI preference either (EDIT-TEXT-14)
	if (batch || parser.isSet(renderMarkdownOption)) {
		SettingsManager::instance().overrideRenderMarkdownComments(parser.isSet(renderMarkdownOption));
	}
	if (batch) {
		// a batch run never inherits the GUI snap state (EDIT-TOOL-14)
		bool ok = false;
		int spacing = parser.value(gridOption).toInt(&ok);
		if (!ok || spacing <= 0) {
			fprintf(stderr, "invalid grid spacing %s\n", qPrintable(parser.value(gridOption)));
			return batchUsageError;
		}
		SettingsManager::instance().overrideSnapMode(parser.isSet(snapOption));
		SettingsManager::instance().overrideGridSpacing(spacing);
		// nor the stored text width of the fill (EDIT-MD-22)
		SettingsManager::instance().overrideTextWidth(TEXT_WIDTH_DEFAULT);
		// the indent too: 4 columns of spaces unless indent-width and indent-with set it (EDIT-INDENT-9)
		SettingsManager::instance().overrideIndentWidth(INDENT_WIDTH_DEFAULT);
		SettingsManager::instance().overrideIndentTabs(false);
	}

    try {
		if (parser.isSet(compareOption)) {
			QStringList args = parser.positionalArguments();
			if (args.size() != 2) {
				fprintf(stderr, "image comparison requires exactly two image files\n");
				return batchUsageError;
			}
			QString report;
			int res = compareImages(args.at(0), args.at(1),
									parser.value(epsilonOption).toInt(),
									parser.value(maxDiffOption).toDouble(), &report);
			fprintf(stderr, "%s\n", qPrintable(report));
			if (res < 0) return batchInternalError;
			return res == 0 ? batchOK : batchImageMismatch;
		}
		// --plugin-path replaces the plugin search path in both modes (EDIT-PLUG-1)
		PluginRegistry::instance().setSearchPath(parser.values(pluginPathOption));
		// --element-path replaces all but the project's folder (EDIT-PROJ-8)
		ElementLibrary::instance().setCustomPath(parser.values(elementPathOption));
		// --platform-path replaces the others and the plugins' (EDIT-PROJ-10)
		PlatformCatalog::instance().setCustomPath(parser.values(platformPathOption));
		if (mcp) {
			LlmProfiles::instance().useOnly(nullptr);
			return runMcpMode(app, parser.positionalArguments(), parser.isSet(mcpEditsOption));
		}
		if (batch) {
			QStringList args = parser.positionalArguments();
			// a document file is required unless a script bootstraps the
			// document from scratch (a from-scratch recorded session, whose
			// first verb is new-sm)
			// a plugin run starts from an empty document, a listing needs none
			if (args.size() > 1 ||
				(args.size() == 0 && !parser.isSet(scriptOption) && !parser.isSet(pluginOption) &&
				 !parser.isSet(listPluginsOption))) {
				fprintf(stderr, "batch mode requires one document file, or a --script, --run-plugin or "
						"--list-plugins with no file\n");
				return batchUsageError;
			}
			// the profiles of the user are not read in batch mode (EDIT-LLM-22)
			LlmProfile profile;
			const bool profileGiven = parser.isSet(llmProfileOption);
			if (profileGiven) {
				QFile file(parser.value(llmProfileOption));
				QString profileError = "the file cannot be read";
				if (!file.open(QIODevice::ReadOnly) || !LlmProfile::parse(file.readAll(), &profile, &profileError)) {
					fprintf(stderr, "cannot use the model profile %s\n%s\n", qPrintable(file.fileName()),
							qPrintable(profileError));
					return batchUsageError;
				}
			}
			LlmProfiles::instance().useOnly(profileGiven ? &profile : nullptr);
			BatchOptions options;
			options.fileName = args.isEmpty() ? QString() : args.first();
			QString format_str = parser.value(saveFormatOption);
			if (format_str == "yed-ostranna") {
				options.saveFormat = Cyberiada::formatLegacyYEDOstranna;
			} else if (format_str == "yed-berloga") {
				options.saveFormat = Cyberiada::formatLegacyYEDBerloga16;
			} else if (format_str == "lapki") {
				options.saveFormat = Cyberiada::formatLapki;
			} else if (format_str != "cyberiada") {
				fprintf(stderr, "unknown save format %s\n", qPrintable(format_str));
				return batchUsageError;
			}
			options.dump = parser.isSet(dumpOption);
			options.script = parser.value(scriptOption);
			options.save = parser.value(saveOption);
			options.exportImage = parser.value(exportOption);
			options.reconstruct = parser.isSet(reconstructOption);
			options.reconstruct_sm = parser.isSet(reconstructSMOption);
			options.strict = parser.isSet(strictOption);
			options.inspect = parser.isSet(inspectOption);
			options.dumpTextMetrics = parser.isSet(dumpTextOption);
			options.dumpUndoStack = parser.isSet(dumpStackOption);
			options.dumpAudit = parser.isSet(dumpAuditOption);
			options.exportDpi = parser.value(dpiOption).toInt();
			options.exportFont = parser.value(fontOption);
			options.svgMetadata = parser.isSet(svgMetadataOption);
			options.dumpTabsLine = parser.isSet(dumpTabsOption);
			options.dumpOutline = parser.isSet(dumpOutlineOption);
			options.dumpQuantities = parser.isSet(dumpQuantitiesOption);
			options.dumpElements = parser.isSet(dumpElementsOption);
			options.dumpPlatforms = parser.isSet(dumpPlatformsOption);
			options.dumpContext = parser.isSet(dumpContextOption);
			options.dumpProject = parser.isSet(dumpProjectOption);
			options.dumpRecord = parser.isSet(dumpRecordOption);
			options.dumpCalibration = parser.isSet(dumpCalibrationOption);
			options.dumpRepository = parser.isSet(dumpRepositoryOption);
			options.dumpHistory = parser.isSet(dumpHistoryOption);
			options.dumpAssistant = parser.isSet(dumpAssistantOption);
			options.dumpServerLog = parser.isSet(dumpServerLogOption);
			options.plugin = parser.value(pluginOption);
			options.pluginParams = parser.values(pluginParamOption);
			options.pluginContext = parser.values(pluginContextOption);
			options.pluginEdits = parser.value(pluginEditsOption);
			options.listPlugins = parser.isSet(listPluginsOption);
			options.dumpPlugin = parser.isSet(dumpPluginOption);
			options.sessionScript = parser.value(sessionScriptOption);
			options.dumpSession = parser.isSet(dumpSessionOption);
			options.dumpActions = parser.isSet(dumpActionsOption);
			return runBatchMode(app, options);
		}
		return runGuiMode(app, parser.positionalArguments(), parser.isSet(reconstructOption),
						  parser.isSet(reconstructSMOption), parser.isSet(strictOption),
						  parser.isSet(inspectOption));
	} catch(const QString& error) {
		app.printMessage(error);
	} catch(...) {
		app.printMessage();
	}
	return app.batchMode() ? batchInternalError : 1;
}
