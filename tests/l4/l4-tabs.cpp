/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process window test: the documents and the tab line (see docs/TESTING.md, L4)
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

#include <QtTest>
#include <QTabBar>
#include <QTreeWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QGraphicsItem>
#include "smeditor_window.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_view.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_editor_state_item.h"
#include "comparison_document.h"
#include "data_document.h"
#include "diff_document.h"
#include "record_document.h"
#include "records_document.h"
#include "text_document.h"
#include "text_diff_document.h"
#include "settings_manager.h"
#include "plugin_dock.h"
#include "gesture_log.h"

// the EDIT-DOC laws at the widget level: the tab line, the re-targeting of the
// panels and the actions, the close prompts, the shared clipboard
class TestTabs: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_start_single();
	void test_new_opens_tab();
	void test_open_policy();
	void test_switch_retargets();
	void test_zoom_per_document();
	void test_tool_follows();
	void test_clipboard_shared();
	void test_close_prompt_discard();
	void test_close_last_leaves_untitled();
	void test_exit_activates_dirty();
	void test_log_session_rebinds();
	void test_open_files();
	void test_untitled_named();
	void test_inspection_tab();
	void test_inspect_unsaved();
	void test_read_only_flag();
	void test_open_inspected();
	void test_fa_mode();
	void test_new_fa();
	void test_fa_check();
	void test_fa_symbols();
	void test_actions_return_data();
	void test_actions_return();
	void test_delete_selected();
	void test_delete_tree_only();
	void test_delete_architecture();

private:
	// answer the pending modal prompt with the button once it is up
	void answerPrompt(QMessageBox::StandardButton button);
	static int stateCount(CyberiadaSMModel* model);
	// the named actions of the window that are on
	static QStringList enabledActions(const CyberiadaSMEditorWindow& w);

	CyberiadaSMEditorWindow* window;
	QTemporaryDir logRoot;
};

void TestTabs::answerPrompt(QMessageBox::StandardButton button)
{
	QTimer::singleShot(50, [button]() {
		QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
		if (box) box->button(button)->click();
	});
}

int TestTabs::stateCount(CyberiadaSMModel* model)
{
	if (!model->rootDocument()) return 0;
	return int(model->rootDocument()->find_elements_by_type(Cyberiada::elementSimpleState).size());
}

QStringList TestTabs::enabledActions(const CyberiadaSMEditorWindow& w)
{
	QStringList on;
	for (const QAction* a : w.findChildren<QAction*>()) {
		if (!a->objectName().isEmpty() && a->isEnabled()) on << a->objectName();
	}
	on.sort();
	return on;
}

void TestTabs::initTestCase()
{
	QVERIFY(logRoot.isValid());
	qputenv("CYBERIADA_SESSION_LOG_DIR", logRoot.path().toUtf8());
	window = new CyberiadaSMEditorWindow();
	window->resize(1200, 800);
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window));
}

// EDIT-DOC-1: one untitled document, no tab line
void TestTabs::test_start_single()
{
	QCOMPARE(window->documentCount(), 1);
	QVERIFY(!window->tabBar()->isVisible());
	QVERIFY(window->windowTitle().contains(tr("untitled")));
	QVERIFY(window->currentDocument()->isUntitled());
}

// EDIT-DOC-2: New is a new tab without a prompt; the line appears
void TestTabs::test_new_opens_tab()
{
	CyberiadaSMModel* first = window->getModel();
	window->actionNew->trigger();
	QCOMPARE(window->documentCount(), 2);
	QVERIFY(window->tabBar()->isVisible());
	QVERIFY(window->getModel() != first);
	QVERIFY(window->windowTitle().contains(tr("untitled")));
	// closing the clean new tab needs no prompt and hides the line again
	window->actionClose->trigger();
	QCOMPARE(window->documentCount(), 1);
	QCOMPARE(window->getModel(), first);
	QVERIFY(!window->tabBar()->isVisible());
}

// EDIT-DOC-2: a clean untitled tab takes the file, an edited one gets a new
// tab, an open file activates its tab
void TestTabs::test_open_policy()
{
	QVERIFY(window->openFile("diagrams/geometry.graphml"));
	QCOMPARE(window->documentCount(), 1);
	QCOMPARE(window->currentDocument()->title(), QString("geometry.graphml"));
	CyberiadaSMModel* geometry = window->getModel();
	QVERIFY(geometry->updateTitle(geometry->elementToIndex(geometry->idToElement("node-0-1")), "Renamed"));
	QVERIFY(window->openFile("diagrams/hierarchy.graphml"));
	QCOMPARE(window->documentCount(), 2);
	QCOMPARE(window->currentDocument()->title(), QString("hierarchy.graphml"));
	QCOMPARE(window->tabBar()->currentIndex(), 1);
	QVERIFY(window->openFile("diagrams/geometry.graphml"));
	QCOMPARE(window->documentCount(), 2);
	QCOMPARE(window->getModel(), geometry);
	QCOMPARE(window->tabBar()->currentIndex(), 0);
	QCOMPARE(window->tabBar()->tabText(0), QString("geometry.graphml*"));
	QCOMPARE(window->tabBar()->tabText(1), QString("hierarchy.graphml"));
}

// EDIT-DOC-3: the tree, the undo actions and the title follow the active tab
void TestTabs::test_switch_retargets()
{
	CyberiadaSMModel* geometry = window->documentAt(0)->model();
	CyberiadaSMModel* hierarchy = window->documentAt(1)->model();
	QCOMPARE(window->SMView->model(), geometry);
	QVERIFY(window->actionUndo->isEnabled());
	QCOMPARE(window->actionUndo->text(), QString("Undo rename"));
	QVERIFY(window->isWindowModified());

	window->tabBar()->setCurrentIndex(1);
	QCOMPARE(window->getModel(), hierarchy);
	QCOMPARE(window->SMView->model(), hierarchy);
	QCOMPARE(window->SMView->rootIndex(), hierarchy->rootIndex());
	QVERIFY(!window->actionUndo->isEnabled());
	QVERIFY(!window->isWindowModified());
	QVERIFY(window->windowTitle().contains("hierarchy"));
	QCOMPARE(window->sceneView, window->documentAt(1)->view());

	window->tabBar()->setCurrentIndex(0);
	QCOMPARE(window->getModel(), geometry);
	QVERIFY(window->actionUndo->isEnabled());
	QVERIFY(window->isWindowModified());
	// the background document was not touched by the switches
	QCOMPARE(QString(geometry->idToElement("node-0-1")->get_name().c_str()), QString("Renamed"));
}

// EDIT-DOC-3: the zoom is a property of the document view
void TestTabs::test_zoom_per_document()
{
	window->sceneView->setScale(2.0);
	QCOMPARE(window->sceneView->currentScale(), 2.0);
	window->tabBar()->setCurrentIndex(1);
	QVERIFY(window->sceneView->currentScale() != 2.0);
	window->tabBar()->setCurrentIndex(0);
	QCOMPARE(window->sceneView->currentScale(), 2.0);
}

// EDIT-DOC-3: the armed tool reaches the newly active scene
void TestTabs::test_tool_follows()
{
	window->actionNewState->trigger();
	QCOMPARE(window->getScene()->getCurrentTool(), ToolType::NewState);
	window->tabBar()->setCurrentIndex(1);
	QCOMPARE(window->getScene()->getCurrentTool(), ToolType::NewState);
	QVERIFY(window->actionNewState->isChecked());
	window->actionSelectTool->trigger();
	QCOMPARE(window->getScene()->getCurrentTool(), ToolType::Select);
	window->tabBar()->setCurrentIndex(0);
	QCOMPARE(window->getScene()->getCurrentTool(), ToolType::Select);
}

// EDIT-DOC-5: a state copied in one document is pasted into the other
void TestTabs::test_clipboard_shared()
{
	CyberiadaSMModel* geometry = window->documentAt(0)->model();
	CyberiadaSMModel* hierarchy = window->documentAt(1)->model();
	// the load selected the machine through the tree: one selected item only
	window->getScene()->clearSelection();
	QGraphicsItem* state = window->getScene()->getMap().value("node-0-1");
	QVERIFY(state);
	state->setSelected(true);
	QCoreApplication::processEvents();   // the selection reaches the actions
	QVERIFY(window->actionCopy->isEnabled());
	window->actionCopy->trigger();
	QVERIFY(window->hasClipboard());
	int before = stateCount(hierarchy);
	window->tabBar()->setCurrentIndex(1);
	QVERIFY(window->actionPaste->isEnabled());
	window->actionPaste->trigger();
	QCOMPARE(stateCount(hierarchy), before + 1);
	QVERIFY(window->isWindowModified());
	QCOMPARE(window->tabBar()->tabText(1), QString("hierarchy.graphml*"));
}

// EDIT-DOC-4: the prompt is about the closing document; Discard drops it
void TestTabs::test_close_prompt_discard()
{
	QCOMPARE(window->documentCount(), 2);
	QCOMPARE(window->currentDocument()->title(), QString("hierarchy.graphml"));
	answerPrompt(QMessageBox::Cancel);
	window->actionClose->trigger();
	QCOMPARE(window->documentCount(), 2);
	answerPrompt(QMessageBox::Discard);
	window->actionClose->trigger();
	QCOMPARE(window->documentCount(), 1);
	QCOMPARE(window->currentDocument()->title(), QString("geometry.graphml"));
	QVERIFY(!window->tabBar()->isVisible());
}

// EDIT-DOC-4: the last tab gives way to a fresh untitled document
void TestTabs::test_close_last_leaves_untitled()
{
	QVERIFY(window->closeDocument(window->currentDocument(), true));
	QCOMPARE(window->documentCount(), 1);
	QVERIFY(window->currentDocument()->isUntitled());
	QVERIFY(window->windowTitle().contains(tr("untitled")));
	QVERIFY(!window->isWindowModified());
	QVERIFY(!window->actionUndo->isEnabled());
}

// EDIT-DOC-4: Exit activates each modified document for its prompt; Cancel keeps the editor
void TestTabs::test_exit_activates_dirty()
{
	QVERIFY(window->openFile("diagrams/geometry.graphml"));
	CyberiadaSMModel* geometry = window->getModel();
	window->actionNew->trigger();
	QCOMPARE(window->tabBar()->currentIndex(), 1);
	// the background document gets dirty
	QVERIFY(geometry->updateTitle(geometry->elementToIndex(geometry->idToElement("node-0-1")), "Dirty"));
	QVERIFY(!window->isWindowModified());
	answerPrompt(QMessageBox::Cancel);
	QVERIFY(!window->close());
	QCOMPARE(window->tabBar()->currentIndex(), 0);
	QVERIFY(window->isWindowModified());
	geometry->undoStack()->setClean();
}

// EDIT-DOC-8: a tab switch while logging starts a new session on the new document
void TestTabs::test_log_session_rebinds()
{
	GestureLog::instance().startSession(window->getModel());
	QVERIFY(GestureLog::instance().isActive());
	QString first = GestureLog::instance().sessionDir();
	window->tabBar()->setCurrentIndex(1);
	QVERIFY(GestureLog::instance().isActive());
	QVERIFY(GestureLog::instance().sessionDir() != first);
	GestureLog::instance().endSession();
}

// EDIT-DOC-7: the command-line files open as tabs, the last one active
void TestTabs::test_open_files()
{
	CyberiadaSMEditorWindow fresh;
	QString error;
	QVERIFY(fresh.openFiles(QStringList() << "diagrams/geometry.graphml" << "diagrams/hierarchy.graphml", &error));
	QCOMPARE(fresh.documentCount(), 2);
	QCOMPARE(fresh.currentDocument()->title(), QString("hierarchy.graphml"));
	// a missing file is reported and skipped, the rest stay open
	QVERIFY(!fresh.openFiles(QStringList() << "diagrams/missing.graphml", &error));
	QVERIFY(error.contains("missing.graphml"));
	QCOMPARE(fresh.documentCount(), 2);
}

// EDIT-DOC-10: an unsaved document is titled by its document name in brackets
void TestTabs::test_untitled_named()
{
	CyberiadaSMEditorWindow fresh;
	CyberiadaSMModel* model = fresh.getModel();
	QCOMPARE(fresh.currentDocument()->title(), tr("untitled"));
	// a machine name is not the document name
	QVERIFY(model->newStateMachine("CoffeeMachine"));
	QCOMPARE(fresh.currentDocument()->title(), tr("untitled"));
	QCOMPARE(fresh.tabBar()->tabText(0), tr("untitled") + "*");
	QVERIFY(model->updateTitle(model->documentIndex(), "CoffeeMachine"));
	QCOMPARE(fresh.currentDocument()->title(), QString("[CoffeeMachine]"));
	QVERIFY(fresh.windowTitle().startsWith("[CoffeeMachine]"));
	QCOMPARE(fresh.tabBar()->tabText(0), QString("[CoffeeMachine]*"));
	model->undoStack()->undo();
	QCOMPARE(fresh.currentDocument()->title(), tr("untitled"));
	model->undoStack()->redo();
	QCOMPARE(fresh.currentDocument()->title(), QString("[CoffeeMachine]"));
	// the file wins once the document has one
	QVERIFY(fresh.openDocument("diagrams/geometry.graphml"));
	QCOMPARE(fresh.currentDocument()->title(), QString("geometry.graphml"));
}

// EDIT-MODE-2/3/6: the inspection of a saved file is a tab of its own, read from the
// file; HSM turns it into an editing tab in place, unless the file is edited already
void TestTabs::test_inspection_tab()
{
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFile("diagrams/geometry.graphml"));
	CyberiadaSMEditorDocument* editing = fresh.currentDocument();
	QVERIFY(fresh.setDocumentMode(editing, MODE_INSPECTION));
	QCOMPARE(fresh.documentCount(), 2);
	CyberiadaSMEditorDocument* inspection = fresh.currentDocument();
	QVERIFY(inspection != editing);
	QCOMPARE(inspection->mode(), QString(MODE_INSPECTION));
	QCOMPARE(editing->mode(), QString(MODE_HSM));
	QCOMPARE(inspection->title(), QString("geometry.graphml"));
	QCOMPARE(fresh.tabBar()->tabText(0), QString("geometry.graphml"));
	QCOMPARE(fresh.tabBar()->tabText(1), QString("geometry.graphml [inspection]"));
	QVERIFY(fresh.windowTitle().startsWith("geometry.graphml [inspection]"));
	QVERIFY(fresh.actionModeInspection->isChecked() && !fresh.actionModeHSM->isChecked());
	// read-only whatever the flag: checked and fixed
	QVERIFY(fresh.actionReadOnly->isChecked() && !fresh.actionReadOnly->isEnabled());
	QVERIFY(!fresh.actionNewState->isEnabled() && !fresh.actionReconstructGeometry->isEnabled());
	QVERIFY(!fresh.menuLanguage->menuAction()->isEnabled());
	// the tool and the new tab stay global
	QVERIFY(fresh.actionNew->isEnabled());
	// the same file again: the inspection tab is activated, from the source as from Open
	fresh.setCurrentDocument(editing);
	QVERIFY(fresh.actionModeHSM->isChecked() && fresh.actionNewState->isEnabled());
	QVERIFY(fresh.inspectDocument(editing) == inspection);
	QVERIFY(fresh.openFile("diagrams/geometry.graphml", nullptr, false, false, false, true));
	QCOMPARE(fresh.currentDocument(), inspection);
	QCOMPARE(fresh.documentCount(), 2);
	// HSM on it shows the editing tab of the file instead of a second one
	QVERIFY(fresh.setDocumentMode(inspection, MODE_HSM));
	QCOMPARE(fresh.currentDocument(), editing);
	QCOMPARE(inspection->mode(), QString(MODE_INSPECTION));
	// with the editing tab closed, the inspection tab becomes the editing one
	QVERIFY(fresh.closeDocument(editing));
	QVERIFY(fresh.setDocumentMode(inspection, MODE_HSM));
	QCOMPARE(fresh.documentCount(), 1);
	QCOMPARE(inspection->mode(), QString(MODE_HSM));
	QCOMPARE(fresh.tabBar()->tabText(0), QString("geometry.graphml"));
	QVERIFY(inspection->isClean() && fresh.actionNewState->isEnabled());
	QVERIFY(!fresh.actionReadOnly->isChecked() && fresh.actionReadOnly->isEnabled());
}

// EDIT-MODE-6: an unsaved document is inspected from its snapshot, titled as its source
void TestTabs::test_inspect_unsaved()
{
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFile("diagrams/geometry.graphml"));
	CyberiadaSMEditorDocument* source = fresh.currentDocument();
	CyberiadaSMModel* m = source->model();
	QVERIFY(m->updateTitle(m->elementToIndex(m->idToElement("node-0-1")), "Renamed"));
	CyberiadaSMEditorDocument* inspection = fresh.inspectDocument(source);
	QVERIFY(inspection && inspection != source);
	QCOMPARE(fresh.documentCount(), 2);
	QVERIFY(!inspection->hasFile() && inspection->isClean());
	QCOMPARE(inspection->title(), QString("geometry.graphml"));
	QCOMPARE(QString::fromStdString(inspection->model()->idToElement("node-0-1")->get_name()),
			 QString("Renamed"));
	QVERIFY(inspection->model()->readOnly());
	// not a tab a new document may take
	QVERIFY(!inspection->isUntitled());
	QVERIFY(!source->isClean());
	// leaving makes it an untitled document of its own
	QVERIFY(fresh.setDocumentMode(inspection, MODE_HSM));
	QCOMPARE(inspection->mode(), QString(MODE_HSM));
	QVERIFY(inspection->title() != QString("geometry.graphml"));
	QVERIFY(!inspection->model()->readOnly());
}

// EDIT-MODE-1/2/4: the flag belongs to its tab; the edits stop, the view and copy stay
void TestTabs::test_read_only_flag()
{
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFiles(QStringList() << "diagrams/geometry.graphml" << "diagrams/hierarchy.graphml"));
	CyberiadaSMEditorDocument* geometry = fresh.documentAt(0);
	CyberiadaSMEditorDocument* hierarchy = fresh.documentAt(1);
	fresh.actionReadOnly->trigger();
	QVERIFY(hierarchy->readOnlyFlag() && !geometry->readOnlyFlag());
	QCOMPARE(hierarchy->mode(), QString(MODE_HSM));
	QCOMPARE(fresh.tabBar()->tabText(1), QString("hierarchy.graphml [ro]"));
	QVERIFY(fresh.windowTitle().startsWith("hierarchy.graphml [read-only]"));
	QVERIFY(hierarchy->model()->readOnly());
	QVERIFY(!fresh.actionNewState->isEnabled() && !fresh.actionPaste->isEnabled());
	QVERIFY(!fresh.menuLanguage->menuAction()->isEnabled());
	QVERIFY(!hierarchy->model()->newStateMachine("Another"));
	// the other tab is untouched and editable
	fresh.setCurrentDocument(geometry);
	QVERIFY(!fresh.actionReadOnly->isChecked() && fresh.actionNewState->isEnabled());
	QCOMPARE(fresh.tabBar()->tabText(0), QString("geometry.graphml"));
	fresh.setCurrentDocument(hierarchy);
	QVERIFY(fresh.actionReadOnly->isChecked());
	fresh.actionReadOnly->trigger();
	QVERIFY(!hierarchy->readOnlyFlag() && !hierarchy->model()->readOnly());
	QCOMPARE(fresh.tabBar()->tabText(1), QString("hierarchy.graphml"));
	// an empty read-only tab does not take an opened file
	fresh.setCurrentDocument(fresh.newDocument());
	fresh.setDocumentReadOnly(fresh.currentDocument(), true);
	QVERIFY(!fresh.currentDocument()->isUntitled());
	QVERIFY(fresh.openFile("diagrams/choice.graphml"));
	QCOMPARE(fresh.documentCount(), 4);
}

// EDIT-MODE-6: the files of --inspect and of the inspection box open inspected
void TestTabs::test_open_inspected()
{
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFiles(QStringList() << "diagrams/geometry.graphml", nullptr, false, false, false, true));
	QCOMPARE(fresh.documentCount(), 1);
	QCOMPARE(fresh.currentDocument()->mode(), QString(MODE_INSPECTION));
	QVERIFY(fresh.getModel()->inspected());
	// the editing tab of the same file is a tab of its own
	QVERIFY(fresh.openFile("diagrams/geometry.graphml"));
	QCOMPARE(fresh.documentCount(), 2);
	QCOMPARE(fresh.currentDocument()->mode(), QString(MODE_HSM));
}

// EDIT-MODE-5/7: HSM <-> FA is the type/ fa of the document, one undo step; an FA tab
// has the automaton tools and says why the others are off
void TestTabs::test_fa_mode()
{
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFile("diagrams/hierarchy.graphml"));
	CyberiadaSMEditorDocument* doc = fresh.currentDocument();
	QVERIFY(fresh.actionNewChoise->isEnabled() && !fresh.actionCheck->isEnabled());
	fresh.actionModeFA->trigger();
	QCOMPARE(doc->mode(), QString(MODE_FA));
	QVERIFY(doc->model()->rootDocument()->is_fa());
	QCOMPARE(fresh.tabBar()->tabText(0), QString("hierarchy.graphml [FA]*"));
	QVERIFY(fresh.actionModeFA->isChecked());
	QVERIFY(fresh.actionNewState->isEnabled() && fresh.actionNewFinal->isEnabled() &&
			fresh.actionNewTransition->isEnabled() && fresh.actionNewComment->isEnabled());
	QVERIFY(!fresh.actionNewChoise->isEnabled() && !fresh.actionNewTerminate->isEnabled() &&
			!fresh.actionNewSubmachineState->isEnabled() && !fresh.actionNewStateMachine->isEnabled() &&
			!fresh.actionNewEntryPoint->isEnabled() && !fresh.actionNewShallowHistory->isEnabled());
	QVERIFY(fresh.actionNewChoise->toolTip().contains("finite automaton"));
	QVERIFY(fresh.actionCheck->isEnabled());
	QVERIFY(!fresh.getScene()->hasTool(ToolType::NewChoice));
	// the undo is the way back, the tools come back with their tooltips
	fresh.actionUndo->trigger();
	QCOMPARE(doc->mode(), QString(MODE_HSM));
	QVERIFY(doc->isClean());
	QCOMPARE(fresh.tabBar()->tabText(0), QString("hierarchy.graphml"));
	QVERIFY(fresh.actionNewChoise->isEnabled() && !fresh.actionCheck->isEnabled());
	QVERIFY(!fresh.actionNewChoise->toolTip().contains("finite automaton"));
	// FA to HSM removes the type
	QVERIFY(fresh.setDocumentMode(doc, MODE_FA));
	QVERIFY(fresh.setDocumentMode(doc, MODE_HSM));
	QVERIFY(!doc->model()->rootDocument()->is_fa());
	// a read-only tab keeps its type
	fresh.setDocumentReadOnly(doc, true);
	QVERIFY(!fresh.setDocumentMode(doc, MODE_FA));
	QCOMPARE(doc->mode(), QString(MODE_HSM));
}

// EDIT-MODE-5: File > New > FA diagram; the first machine brings type/ fa
void TestTabs::test_new_fa()
{
	CyberiadaSMEditorWindow fresh;
	fresh.actionNewFA->trigger();
	QCOMPARE(fresh.documentCount(), 2);
	CyberiadaSMEditorDocument* doc = fresh.currentDocument();
	QCOMPARE(doc->mode(), QString(MODE_FA));
	QVERIFY(doc->isClean() && !doc->model()->rootDocument());
	QCOMPARE(fresh.tabBar()->tabText(1), tr("untitled") + " [FA]");
	QVERIFY(!fresh.actionNewChoise->isEnabled());
	QVERIFY(doc->model()->newStateMachine("Automaton"));
	QVERIFY(doc->model()->rootDocument()->is_fa());
	QCOMPARE(doc->mode(), QString(MODE_FA));
	// its undo leaves an empty FA diagram again
	doc->model()->undoStack()->undo();
	QCOMPARE(doc->mode(), QString(MODE_FA));
	// an opened file says what it is
	QVERIFY(fresh.openFile("diagrams/hierarchy.graphml"));
	QCOMPARE(fresh.currentDocument(), doc);
	QCOMPARE(doc->mode(), QString(MODE_HSM));
}

// EDIT-MODE-9: Check lists the EXT-FA violations in Diagnostics, linked to their elements
void TestTabs::test_fa_check()
{
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFile("diagrams/fa-empty-event.graphml"));
	QCOMPARE(fresh.currentDocument()->mode(), QString(MODE_FA));
	QVERIFY(fresh.actionCheck->isEnabled());
	fresh.actionCheck->trigger();
	QTreeWidget* list = fresh.pluginDock()->diagnostics();
	QVERIFY(list->topLevelItemCount() > 0);
	QVERIFY(!fresh.pluginDock()->isHidden());
	bool rule = false;
	for (int i = 0; i < list->topLevelItemCount(); i++) {
		for (int c = 0; c < list->columnCount(); c++) {
			if (list->topLevelItem(i)->text(c).startsWith("CGML-FA")) rule = true;
		}
	}
	QVERIFY(rule);
}

// EDIT-MODE-8: View > FA symbols draws an FA entry action as its behaviour alone
void TestTabs::test_fa_symbols()
{
	SettingsManager::instance().setShowFASymbols(false);
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openFile("diagrams/fa-turnstile.graphml"));
	CyberiadaSMModel* m = fresh.getModel();
	Cyberiada::Element* first = nullptr;
	std::vector<Cyberiada::Element*> states = m->rootDocument()->find_elements_by_type(Cyberiada::elementSimpleState);
	QVERIFY(!states.empty());
	first = states.front();
	QVERIFY(m->newAction(m->elementToIndex(first), Cyberiada::actionEntry, "entry", "", "unlock"));
	auto entryText = [&fresh, first]() {
		QGraphicsItem* item = fresh.getScene()->getMap().value(first->get_id());
		for (QGraphicsItem* child : item ? item->childItems() : QList<QGraphicsItem*>()) {
			if (StateAction* a = dynamic_cast<StateAction*>(child)) return a->toPlainText();
		}
		return QString();
	};
	QVERIFY(entryText().startsWith("entry"));
	QVERIFY(!fresh.actionFASymbols->isChecked());
	fresh.actionFASymbols->trigger();
	QVERIFY(SettingsManager::instance().getShowFASymbols());
	QCOMPARE(entryText(), QString("unlock"));
	// an HSM document keeps its prefix, whatever the option
	QVERIFY(fresh.setDocumentMode(fresh.currentDocument(), MODE_HSM));
	QVERIFY(entryText().startsWith("entry"));
	QVERIFY(fresh.setDocumentMode(fresh.currentDocument(), MODE_FA));
	QCOMPARE(entryText(), QString("unlock"));
	fresh.actionFASymbols->trigger();
	QVERIFY(entryText().startsWith("entry"));
}

void TestTabs::test_actions_return_data()
{
	QTest::addColumn<QString>("diagram");
	QTest::addColumn<QString>("other");
	for (const char* diagram : {"diagrams/hierarchy.graphml", "diagrams/arch-min.graphml"}) {
		for (const char* other : {"markdown", "text", "diff", "text diff", "table", "record", "records"}) {
			QTest::newRow(qPrintable(QString("%1, %2").arg(diagram, other))) << diagram << other;
		}
	}
}

// EDIT-DOC-3: a tab of another kind turns the commands of a diagram off, its own tab has them
// again: the view tools too (EDIT-INSPECT-1)
void TestTabs::test_actions_return()
{
	QFETCH(QString, diagram);
	QFETCH(QString, other);
	CyberiadaSMEditorWindow w;
	QString error;
	// the diagram first: its state is the one of a window that had no other tab
	QVERIFY2(w.openFile(diagram, &error), qPrintable(error));
	CyberiadaSMEditorDocument* doc = w.currentDocument();
	const QList<QAction*> view = QList<QAction*>() << w.actionSelectTool << w.actionPan << w.actionZoomTool;
	for (const QAction* tool : view) QVERIFY2(tool->isEnabled(), qPrintable(tool->objectName()));
	const QStringList before = enabledActions(w);

	DiffOrigin base;
	base.kind = DiffOrigin::originFile;
	bool opened = true;
	if (other == "markdown") {
		opened = w.openFile("projects/plots/CYBERIADA.md", &error);
	} else if (other == "text") {
		opened = w.openFile("texts/settings.json", &error);
	} else if (other == "diff") {
		base.path = diagram;
		// an architecture has no diagram diff
		if (doc->model()->isArchitecture()) return;
		opened = w.compareDocument(doc, base, &error) != nullptr;
	} else if (other == "text diff") {
		opened = w.openFile("texts/notes.md", &error);
		base.path = "texts/outline.md";
		QVERIFY(opened && w.compareText(w.currentText(), base, &error));
	} else if (other == "table") {
		opened = w.openTable("projects/plots/data.json", &error);
	} else if (other == "record") {
		opened = w.openRecord("projects/plots/data/probe-2026-01-02-100000.csv", &error);
	} else {
		opened = w.openFile("projects/plots/CYBERIADA.md", &error) && w.openRecords(&error);
	}
	QVERIFY2(opened, qPrintable(error));
	QVERIFY(!w.currentDocument());
	for (const QAction* tool : view) QVERIFY2(!tool->isEnabled(), qPrintable(tool->objectName()));

	w.setCurrentDocument(doc);
	QCOMPARE(w.currentDocument(), doc);
	for (const QAction* tool : view) QVERIFY2(tool->isEnabled(), qPrintable(tool->objectName()));
	// but for the list of the tabs, and the project of the other tab
	const QStringList after = enabledActions(w);
	for (const QString& name : before) QVERIFY2(after.contains(name), qPrintable(name));
	w.actionPan->trigger();
	QCOMPARE(w.getScene()->getCurrentTool(), ToolType::Pan);
}

// EDIT-TOOL-19: Delete follows the selection of the canvas; with none it is off, and an element
// clicked in the tree before stays
void TestTabs::test_delete_selected()
{
	CyberiadaSMEditorWindow w;
	QVERIFY(w.openFile("diagrams/hierarchy.graphml"));
	CyberiadaSMModel* m = w.getModel();
	CyberiadaSMEditorScene* scene = w.getScene();
	scene->clearSelection();
	QVERIFY(!w.actionDeleteElement->isEnabled());
	const std::vector<Cyberiada::Element*> vertices = m->rootDocument()->find_elements_by_type(Cyberiada::elementSimpleState);
	QVERIFY(vertices.size() >= 2);
	const QString first = QString::fromStdString(vertices[0]->get_id());
	const QString second = QString::fromStdString(vertices[1]->get_id());
	// one in the tree, the other on the canvas, then none
	w.SMView->setCurrentIndex(m->elementToIndex(vertices[0]));
	QVERIFY(w.actionDeleteElement->isEnabled());
	scene->clearSelection();
	scene->getMap().value(second.toStdString())->setSelected(true);
	QVERIFY(w.actionDeleteElement->isEnabled());
	scene->clearSelection();
	QVERIFY(!w.actionDeleteElement->isEnabled());
	w.slotDeleteElement();
	QVERIFY(m->idToElement(first));
	QVERIFY(m->idToElement(second));
	// the row the canvas selected is the current one; a click on it selects it on the canvas again
	const QModelIndex row = m->elementToIndex(vertices[1]);
	QCOMPARE(w.SMView->currentIndex(), row);
	w.SMView->scrollTo(row);
	QTest::mouseClick(w.SMView->viewport(), Qt::LeftButton, Qt::NoModifier, w.SMView->visualRect(row).center());
	QCOMPARE(scene->selectedItems().size(), 1);
	QVERIFY(w.actionDeleteElement->isEnabled());
	// a machine without a border has nothing to delete (its border is what Delete removes)
	w.SMView->setCurrentIndex(m->firstSMIndex());
	QVERIFY(!w.actionDeleteElement->isEnabled());
	CyberiadaSMEditorWindow bordered;
	QVERIFY(bordered.openFile("diagrams/two-sm-bordered.graphml"));
	bordered.SMView->setCurrentIndex(bordered.getModel()->firstSMIndex());
	QVERIFY(bordered.actionDeleteElement->isEnabled());
}

// EDIT-TOOL-19: an element only the tree shows is deleted from there
void TestTabs::test_delete_tree_only()
{
	SettingsManager::instance().overrideShowComponentComments(false);
	CyberiadaSMEditorWindow w;
	QVERIFY(w.openFile("diagrams/components.graphml"));
	CyberiadaSMModel* m = w.getModel();
	QVERIFY(!w.getScene()->getMap().contains("nComp"));
	w.SMView->setCurrentIndex(m->elementToIndex(m->idToElement("nComp")));
	QVERIFY(w.actionDeleteElement->isEnabled());
	// an element of the canvas selected after it is the one deleted
	w.getScene()->getMap().value("n0")->setSelected(true);
	w.getScene()->clearSelection();
	QVERIFY(!w.actionDeleteElement->isEnabled());
	w.SMView->select(m->elementToIndex(m->idToElement("nComp")));
	QVERIFY(w.actionDeleteElement->isEnabled());
	w.actionDeleteElement->trigger();
	QVERIFY(!m->idToElement("nComp"));
	QVERIFY(m->idToElement("n0"));
	// the metainformation stays: the document refers to it (EDIT-META-2)
	const QModelIndex meta = m->elementToIndex(m->idToElement("nMeta"));
	w.SMView->setCurrentIndex(meta);
	QVERIFY(!w.actionDeleteElement->isEnabled());
	const int steps = m->undoStack()->count();
	QVERIFY(!m->deleteElement(meta));
	QCOMPARE(m->undoStack()->count(), steps);
	QVERIFY(m->idToElement("nMeta"));
}

// EDIT-TOOL-19 in an architecture
void TestTabs::test_delete_architecture()
{
	CyberiadaSMEditorWindow w;
	QVERIFY(w.openFile("diagrams/arch-min.graphml"));
	CyberiadaSMModel* m = w.getModel();
	w.getScene()->clearSelection();
	QVERIFY(!w.actionDeleteElement->isEnabled());
	w.SMView->setCurrentIndex(m->elementToIndex(m->idToElement("uno")));
	QVERIFY(w.actionDeleteElement->isEnabled());
	w.getScene()->clearSelection();
	QVERIFY(!w.actionDeleteElement->isEnabled());
}

#include "l4_runner.h"
L4_TEST_MAIN("tabs", TestTabs)
#include "l4-tabs.moc"
