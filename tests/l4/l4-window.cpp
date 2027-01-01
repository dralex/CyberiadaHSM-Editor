/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process window test: the undo actions and the modified state (see docs/TESTING.md, L4)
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
#include <QScrollBar>
#include <QComboBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QWidgetAction>
#include <QPushButton>
#include <QTreeWidget>
#include <cmath>
#include "smeditor_window.h"
#include "code_highlighter.h"
#include "diff_document.h"
#include "system_terminal.h"
#include "text_document.h"
#include "plugin_dock.h"
#include "settings_manager.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_view.h"
#include "cyberiadasm_editor_scene.h"
#include "element_library.h"
#include "arch_edit.h"
#include "arch_layout.h"
#include "cyberiadasm_editor_arch_items.h"
#include "scheme_sync.h"
#include "dialogs/create_architecture_dialog.h"
#include "dialogs/schemes_dialog.h"

class TestWindow: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_undo_actions();
	void test_modified_state();
	void test_new_resets_title();
	void test_title_platform();
	void test_creation_tools_arm();
	void test_view_roundtrip();
	void test_pan_tool();
	void test_tool_cursors();
	void test_save_enablement();
	void test_open_terminal();
	void test_recent_files();
	void test_menu_refactor();
	void test_edit_action_gating();
	void test_hidden_element();
	void test_zoom_toolbar();
	void test_center_actions();
	void test_delete_component_formal_from_tree();
	void test_pane_toggles();
	void test_pane_persist();
	void test_docks_follow_tab();
	void test_dock_titles_bold();
	void test_dock_sizes_on_switch();
	void test_arch_tools();
	void test_arch_systems();
	void test_arch_schemes();
	void test_sync_schemes();

private:
	CyberiadaSMEditorWindow* window;
	CyberiadaSMModel* model;
};

void TestWindow::initTestCase()
{
	window = new CyberiadaSMEditorWindow();
	model = window->getModel();
	// the viewport restore is deferred until the window is shown with a real size
	window->resize(1200, 800);
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window));
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
}

void TestWindow::test_undo_actions()
{
	// the actions follow the stack: enabled state, text, and effect
	QVERIFY(!window->actionUndo->isEnabled());
	QVERIFY(!window->actionRedo->isEnabled());
	QModelIndex index = model->elementToIndex(model->idToElement("node-0-1"));
	QVERIFY(model->updateTitle(index, "Undone"));
	QVERIFY(window->actionUndo->isEnabled());
	QCOMPARE(window->actionUndo->text(), QString("Undo rename"));
	window->actionUndo->trigger();
	QCOMPARE(QString(model->idToElement("node-0-1")->get_name().c_str()), QString("node 0-1"));
	QVERIFY(!window->actionUndo->isEnabled());
	QVERIFY(window->actionRedo->isEnabled());
	QCOMPARE(window->actionRedo->text(), QString("Redo rename"));
	window->actionRedo->trigger();
	QCOMPARE(QString(model->idToElement("node-0-1")->get_name().c_str()), QString("Undone"));
	// the tree follows the restored document
	QCOMPARE(window->SMView->rootIndex(), model->rootIndex());
}

void TestWindow::test_modified_state()
{
	// the title marker follows the clean state of the stack
	QVERIFY(window->isWindowModified());
	QVERIFY(window->windowTitle().contains("[*]"));
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	model->saveAsDocument(dir.filePath("window.graphml"), Cyberiada::formatCyberiada10);
	QVERIFY(!window->isWindowModified());
	QVERIFY(model->updateTitle(model->elementToIndex(model->idToElement("node-0-1")), "Dirty"));
	QVERIFY(window->isWindowModified());
	model->undoStack()->undo();
	QVERIFY(!window->isWindowModified());
	// a clean document closes without a prompt
	QVERIFY(window->close());
}

void TestWindow::test_new_resets_title()
{
	// opening a file shows its name; File > New clears it to a clean "untitled"
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	QVERIFY(window->windowTitle().contains("geometry"));
	model->undoStack()->setClean();   // a clean document: New needs no prompt
	window->actionNew->trigger();
	QVERIFY(!window->windowTitle().contains("geometry"));
	QVERIFY(window->windowTitle().contains(tr("untitled")));
	QVERIFY(!window->isWindowModified());
	// the new document is a second tab: closing it brings the first one back
	QCOMPARE(window->documentCount(), 2);
	window->actionClose->trigger();
	QCOMPARE(window->documentCount(), 1);
	QCOMPARE(window->getModel(), model);
	QVERIFY(window->windowTitle().contains("geometry"));
}

// the platform of the metainformation in the window title, before the mode marker,
// following an edit and its undo; none for a text tab (EDIT-DOC-19)
void TestWindow::test_title_platform()
{
	// a window of its own: the tabs opened here stay out of the other cases
	CyberiadaSMEditorWindow fresh;
	QVERIFY(fresh.openDocument("diagrams/geometry.graphml"));
	CyberiadaSMModel* m = fresh.getModel();
	QCOMPARE(fresh.windowTitle(), QString("geometry.graphml[*]"));
	QVERIFY(m->updateMetainformation(m->documentIndex(), "platform", "ArduinoUno"));
	QCOMPARE(fresh.windowTitle(), QString("geometry.graphml (ArduinoUno)[*]"));
	fresh.currentTab()->setReadOnlyFlag(true);
	QCOMPARE(fresh.windowTitle(), QString("geometry.graphml (ArduinoUno) [read-only][*]"));
	fresh.currentTab()->setReadOnlyFlag(false);
	// the tab text does not carry it
	QCOMPARE(fresh.tabBar()->tabText(fresh.tabBar()->currentIndex()), QString("geometry.graphml*"));
	m->undoStack()->undo();
	QCOMPARE(fresh.windowTitle(), QString("geometry.graphml[*]"));
	m->undoStack()->redo();
	QCOMPARE(fresh.windowTitle(), QString("geometry.graphml (ArduinoUno)[*]"));

	// an unsaved document titled by its name
	fresh.actionNew->trigger();
	CyberiadaSMModel* blink = fresh.getModel();
	QVERIFY(blink != m);
	QVERIFY(blink->newStateMachine("Blink"));
	QVERIFY(blink->updateTitle(blink->documentIndex(), "blink"));
	QVERIFY(blink->updateMetainformation(blink->documentIndex(), "platform", "MicrobitV1"));
	QCOMPARE(fresh.windowTitle(), QString("[blink] (MicrobitV1)[*]"));

	// a text tab has none
	QVERIFY(fresh.openTextFile("texts/blink.cpp"));
	QVERIFY(!fresh.windowTitle().contains("("));
}

void TestWindow::test_creation_tools_arm()
{
	// the element creation actions are modal tools now: triggering one arms the
	// matching tool on the scene instead of creating immediately (the drawing
	// and placement themselves are covered by l4-scene)
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	window->actionNewState->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewState));
	window->actionNewStateMachine->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewSM));
	window->actionNewChoise->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewChoice));
	window->actionNewShallowHistory->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewShallowHistory));
	window->actionNewDeepHistory->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewDeepHistory));
	window->actionNewSubmachineState->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewSubmachineState));
	window->actionNewEntryPoint->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewEntryPoint));
	window->actionNewExitPoint->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::NewExitPoint));
	window->actionNewTransition->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::Transition));
	window->actionSelectTool->trigger();
	QCOMPARE(int(window->getScene()->getCurrentTool()), int(ToolType::Select));
}

void TestWindow::test_view_roundtrip()
{
	// the editor view (scale) is saved in the document and restored on reopen
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	window->sceneView->setScale(1.5);
	QString saved = model->editorView();
	QVERIFY(saved.isEmpty());                       // not written until a save
	model->setEditorView(window->sceneView->viewState());
	QVERIFY(model->editorView().startsWith("1.5"));

	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QString path = dir.filePath("view.graphml");
	model->saveAsDocument(path, Cyberiada::formatCyberiada10, true);

	QVERIFY(window->openDocument(path));
	QVERIFY(model->editorView().startsWith("1.5"));  // round-tripped through the file
	// the restore is deferred to after the layout settles: spin the loop for it
	QTest::qWait(20);
	QVERIFY(qAbs(window->sceneView->currentScale() - 1.5) < 0.01);   // applied to the view
}

void TestWindow::test_pan_tool()
{
	// the pan tool scrolls the viewport, even over a selected item's handles
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	QTest::qWait(20);
	// zoom in so the scene overflows the viewport (the scrollbars gain a range)
	window->sceneView->setScale(3.0);
	QApplication::processEvents();
	// select an item so its handles are on the canvas under the drag start
	window->getScene()->clearSelection();
	if (QGraphicsItem* g = window->getScene()->getMap().value("node-0")) g->setSelected(true);

	int h0 = window->sceneView->horizontalScrollBar()->value();
	int v0 = window->sceneView->verticalScrollBar()->value();
	window->getScene()->setCurrentTool(ToolType::Pan);
	window->sceneView->setCurrentTool(ToolType::Pan);

	QWidget* vp = window->sceneView->viewport();
	QPoint c(vp->width() / 2, vp->height() / 2);
	auto post = [&](QEvent::Type t, QPoint p, Qt::MouseButton b, Qt::MouseButtons bs) {
		QMouseEvent me(t, p, vp->mapToGlobal(p), b, bs, Qt::NoModifier);
		QApplication::sendEvent(vp, &me);
	};
	post(QEvent::MouseButtonPress, c, Qt::LeftButton, Qt::LeftButton);
	post(QEvent::MouseMove, c - QPoint(60, 40), Qt::NoButton, Qt::LeftButton);
	post(QEvent::MouseButtonRelease, c - QPoint(60, 40), Qt::LeftButton, Qt::NoButton);
	// dragging up-left scrolls the content, so both scrollbar values increase
	QVERIFY(window->sceneView->horizontalScrollBar()->value() > h0);
	QVERIFY(window->sceneView->verticalScrollBar()->value() > v0);
}

void TestWindow::test_tool_cursors()
{
	// the tool cursor lives on the viewport (a QGraphicsView shows that one)
	window->sceneView->setCurrentTool(ToolType::Pan);
	QCOMPARE(window->sceneView->viewport()->cursor().shape(), Qt::OpenHandCursor);
	window->sceneView->setCurrentTool(ToolType::NewState);
	QCOMPARE(window->sceneView->viewport()->cursor().shape(), Qt::CrossCursor);
	window->sceneView->setCurrentTool(ToolType::Select);
	QCOMPARE(window->sceneView->viewport()->cursor().shape(), Qt::ArrowCursor);
}

void TestWindow::test_save_enablement()
{
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	// a freshly loaded document is clean: Save off, Save As / Export on
	QVERIFY(!window->actionSave->isEnabled());
	QVERIFY(window->actionSaveAs->isEnabled());
	QVERIFY(window->actionExport->isEnabled());
	// an edit makes it modified -> Save on
	QVERIFY(model->updateTitle(model->elementToIndex(model->idToElement("node-0-1")), "Edited"));
	QVERIFY(window->actionSave->isEnabled());
	// saving cleans it -> Save off again
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	model->saveAsDocument(dir.filePath("save.graphml"), Cyberiada::formatCyberiada10);
	QVERIFY(!window->actionSave->isEnabled());
}

// EDIT-DOC-12: Open Terminal after Export, enabled for a tab with a file, started in its folder
void TestWindow::test_open_terminal()
{
	CyberiadaSMEditorWindow w;
	QList<QAction*> tools = w.mainToolBar->actions();
	int at = tools.indexOf(w.actionOpenTerminal);
	QCOMPARE(at, tools.indexOf(w.actionExport) + 1);
	QVERIFY(tools.at(at + 1)->isSeparator());
	QCOMPARE(tools.at(at + 2), w.actionUndo);
	QList<QAction*> file = w.menuFile->actions();
	QCOMPARE(file.indexOf(w.actionOpenTerminal), file.indexOf(w.actionExport) + 1);
	QVERIFY(!w.actionOpenTerminal->icon().isNull());
	// the untitled diagram of a new window has no folder
	QVERIFY(!w.actionOpenTerminal->isEnabled());
	QVERIFY(w.openFile("diagrams/geometry.graphml"));
	QVERIFY(w.actionOpenTerminal->isEnabled());
	CyberiadaSMEditorDocument* source = w.currentDocument();
	DiffOrigin saved;
	saved.kind = DiffOrigin::originSaved;
	saved.tab = source;
	saved.path = source->filePath();
	saved.label = "saved";
	QString error;
	QVERIFY2(w.compareDocument(source, saved, &error), qPrintable(error));
	QVERIFY(!w.actionOpenTerminal->isEnabled());
	// an untitled text gets its folder by Save As, its clean state unchanged
	w.actionNewMarkdown->trigger();
	TextDocument* text = w.currentText();
	QVERIFY(text && text->isUntitled() && !w.actionOpenTerminal->isEnabled());
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QVERIFY2(text->saveAs(dir.filePath("notes.md"), &error), qPrintable(error));
	QVERIFY(w.actionOpenTerminal->isEnabled());
	QVERIFY(!openSystemTerminal(dir.filePath("gone"), &error));
	QVERIFY(!error.isEmpty());
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
	// a stub terminal writes the folder it starts in
	QString out = dir.filePath("terminal.out");
	QFile stub(dir.filePath("terminal.sh"));
	QVERIFY(stub.open(QIODevice::WriteOnly));
	stub.write("#!/bin/sh\npwd -P > \"$TERMINAL_OUT\"\n");
	stub.close();
	QVERIFY(stub.setPermissions(stub.permissions() | QFileDevice::ExeOwner));
	qputenv("TERMINAL", stub.fileName().toLocal8Bit());
	qputenv("TERMINAL_OUT", out.toLocal8Bit());
	w.actionOpenTerminal->trigger();
	QTRY_VERIFY(QFileInfo(out).size() > 0);
	QFile written(out);
	QVERIFY(written.open(QIODevice::ReadOnly));
	QCOMPARE(QString::fromLocal8Bit(written.readAll()).trimmed(), QFileInfo(dir.path()).canonicalFilePath());
	// no terminal at all
	QByteArray path = qgetenv("PATH");
	qunsetenv("TERMINAL");
	qputenv("PATH", dir.filePath("none").toLocal8Bit());
	error.clear();
	QVERIFY(!openSystemTerminal(dir.path(), &error));
	qputenv("PATH", path);
	qunsetenv("TERMINAL_OUT");
	QVERIFY(error.contains("TERMINAL"));
#endif
}

void TestWindow::test_recent_files()
{
	// opening a document records it at the front of the recent list, and the
	// File > Open Recent submenu is rebuilt to match
	SettingsManager::instance().clearRecentFiles();
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	QStringList recent = SettingsManager::instance().getRecentFiles();
	QVERIFY(!recent.isEmpty());
	QVERIFY(recent.first().endsWith("geometry.graphml"));
	// re-opening the same file keeps a single, front-most entry (dedup)
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	QCOMPARE(SettingsManager::instance().getRecentFiles().count(recent.first()), 1);
	// the submenu carries a per-file action plus the "Clear list" entry
	QMenu* rm = nullptr;
	for (QMenu* m : window->findChildren<QMenu*>())
		if (m->title() == QString("Open Recent")) rm = m;
	QVERIFY(rm);
	QVERIFY(rm->actions().size() >= 2);
	// clearing empties the list and disables the submenu
	SettingsManager::instance().clearRecentFiles();
	QVERIFY(SettingsManager::instance().getRecentFiles().isEmpty());
	QVERIFY(!rm->isEnabled());
}

void TestWindow::test_menu_refactor()
{
	// #8: the file actions lead the main toolbar, before undo
	QList<QAction*> mt = window->mainToolBar->actions();
	int iNew = mt.indexOf(window->actionNew);
	int iUndo = mt.indexOf(window->actionUndo);
	QVERIFY(iNew >= 0 && iUndo >= 0 && iNew < iUndo);
	QVERIFY(mt.contains(window->actionOpen) && mt.contains(window->actionSave) &&
			mt.contains(window->actionExport));

	// #4/#7/#9: cut/copy/paste sit on the main toolbar right after undo/redo; delete leads
	// the diagram toolbar (EDIT-MD-1)
	int iRedo = mt.indexOf(window->actionRedo);
	int iCut = mt.indexOf(window->actionCut);
	QVERIFY(iRedo >= 0 && iCut > iRedo);
	QVERIFY(mt.contains(window->actionCopy) && mt.contains(window->actionPaste));
	QVERIFY(!mt.contains(window->actionDeleteElement));
	QCOMPARE(window->diagramToolBar->actions().value(0), window->actionDeleteElement);

	// #7: delete has left the tool palette
	QVERIFY(!window->elementToolBar->actions().contains(window->actionDeleteElement));

	// the Edit menu hosts clipboard, delete and the Tools submenu; the Document menu,
	// right after it, the mode, the flag, the choices and the geometry (docs/MODES.md)
	QList<QAction*> em = window->menuEdit->actions();
	QVERIFY(em.contains(window->actionCut) && em.contains(window->actionPaste) &&
			em.contains(window->actionDeleteElement));
	QVERIFY(em.contains(window->menuTools->menuAction()));
	QVERIFY(!em.contains(window->menuLanguage->menuAction()) &&
			!em.contains(window->actionReconstructGeometry));
	QVERIFY(window->menuTools->actions().contains(window->actionNewState));
	QList<QAction*> bar = window->QMainWindow::menuBar()->actions();
	QCOMPARE(bar.indexOf(window->menuDocument->menuAction()),
			 bar.indexOf(window->menuEdit->menuAction()) + 1);
	QList<QAction*> dm = window->menuDocument->actions();
	QVERIFY(dm.contains(window->menuMode->menuAction()) && dm.contains(window->actionReadOnly) &&
			dm.contains(window->menuLanguage->menuAction()) &&
			dm.contains(window->menuMarkup->menuAction()) &&
			dm.contains(window->actionDocumentProperties) &&
			dm.contains(window->actionReconstructGeometry) &&
			dm.contains(window->actionUpdateGeometry) &&
			dm.contains(window->actionRouteAgain));
	// the diagram modes (Architecture: EDIT-ARCH-1), then the text ones: Plain text, Markdown,
	// Code > the languages
	QList<QAction*> modes = window->menuMode->actions();
	QCOMPARE(modes.mid(0, 6),
			 QList<QAction*>() << window->actionModeHSM << window->actionModeInspection
							   << window->actionModeFA << window->actionModeArch
							   << window->actionModeDiff << window->actionModeTextDiff);
	QVERIFY(modes.at(6)->isSeparator());
	QCOMPARE(modes.at(7)->data().toString(), QString(MODE_TEXT));
	QCOMPARE(modes.at(8)->data().toString(), QString(MODE_MARKDOWN));
	QMenu* code = window->menuMode->findChild<QMenu*>("menuModeCode");
	QVERIFY(code && modes.at(9) == code->menuAction());
	// the diff tabs: Compare with..., Geometry, Refresh, the changes (EDIT-MODE-10..12/22/23)
	QVERIFY(dm.contains(window->actionCompare) && dm.contains(window->actionGeometry) &&
			dm.contains(window->actionRefresh) && dm.contains(window->actionNextChange) &&
			dm.contains(window->actionPreviousChange) && dm.contains(window->actionIgnoreWhitespace));
	QStringList languages;
	for (QAction* a : code->actions()) languages << a->data().toString();
	QCOMPARE(languages, CodeStyle::instance().ids());
	QVERIFY(dm.contains(window->actionCheck));
	// File > New: an HSM or an FA diagram, a text file of a mode (EDIT-MODE-5/13)
	QVERIFY(window->menuFile->actions().contains(window->menuNew->menuAction()));
	QList<QAction*> news = window->menuNew->actions();
	QCOMPARE(news.mid(0, 2), QList<QAction*>() << window->actionNew << window->actionNewFA);
	// an architecture after the automaton (EDIT-ARCH-1)
	QAction* architecture = window->findChild<QAction*>("actionNewArchitecture");
	QVERIFY(architecture && news.value(2) == architecture);
	QMenu* newText = window->menuNew->findChild<QMenu*>("menuNewText");
	QVERIFY(newText && news.value(3) == newText->menuAction());
	QCOMPARE(newText->actions().size(), textModes().size());
	QVERIFY(window->menuView->actions().contains(window->actionFASymbols));
}

void TestWindow::test_edit_action_gating()
{
	// #2: cut/copy/paste/delete track the selection (an SM is not copyable but its
	// border can be deleted); paste stays off until something is copied
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	CyberiadaSMEditorScene* scene = window->getScene();
	scene->clearSelection();
	QCoreApplication::processEvents();
	QVERIFY(!window->actionCopy->isEnabled());
	QVERIFY(!window->actionCut->isEnabled());
	QVERIFY(!window->actionDeleteElement->isEnabled());
	QVERIFY(!window->actionPaste->isEnabled());

	// a simple state: copy/cut/delete enabled
	QGraphicsItem* st = scene->getMap().value("node-0-1");
	QVERIFY(st);
	st->setSelected(true);
	QCoreApplication::processEvents();
	QVERIFY(window->actionCopy->isEnabled());
	QVERIFY(window->actionCut->isEnabled());
	QVERIFY(window->actionDeleteElement->isEnabled());

	// the state machine: not copyable, but delete (border clear) is allowed; one without a
	// border has nothing to delete (EDIT-TOOL-19)
	for (bool bordered : {false, true}) {
		if (bordered) QVERIFY(window->openDocument("diagrams/two-sm-bordered.graphml"));
		scene = window->getScene();
		scene->clearSelection();
		Cyberiada::Element* sm = window->getModel()->indexToElement(window->getModel()->firstSMIndex());
		QVERIFY(sm && sm->get_type() == Cyberiada::elementSM);
		QCOMPARE(static_cast<Cyberiada::StateMachine*>(sm)->has_geometry(), bordered);
		QGraphicsItem* smItem = scene->getMap().value(sm->get_id());
		QVERIFY(smItem);
		smItem->setSelected(true);
		QCoreApplication::processEvents();
		QVERIFY(!window->actionCopy->isEnabled());
		QCOMPARE(window->actionDeleteElement->isEnabled(), bordered);
	}
}

// EDIT-COLL-12: an element a collapsed state hides is selected in the tree; it is deleted and
// expanded to from there, not copied
void TestWindow::test_hidden_element()
{
	QVERIFY(window->openDocument("diagrams/collapsed.graphml"));
	CyberiadaSMModel* model = window->getModel();
	QAction* show = window->findChild<QAction*>("actionExpandToShow");
	QVERIFY(show && window->SMView->actions().contains(show));
	window->SMView->setCurrentIndex(model->elementToIndex(model->idToElement("a")));
	QVERIFY(!show->isEnabled());
	QVERIFY(window->actionCopy->isEnabled());
	window->SMView->setCurrentIndex(model->elementToIndex(model->idToElement("c1")));
	QVERIFY(show->isEnabled());
	QVERIFY(window->getScene()->selectedItems().isEmpty());
	QVERIFY(!window->actionCopy->isEnabled() && !window->actionCut->isEnabled());
	QVERIFY(window->actionDeleteElement->isEnabled());
	show->trigger();
	QCOMPARE(window->getScene()->selectedIds(), QStringList("c1"));
	QVERIFY(!show->isEnabled());
	QVERIFY(window->actionCopy->isEnabled());
	model->undoStack()->undo();
	QVERIFY(CyberiadaSMModel::isCollapsed(model->idToElement("c")));
	window->SMView->setCurrentIndex(model->elementToIndex(model->idToElement("c2")));
	window->actionDeleteElement->trigger();
	QVERIFY(!model->idToElement("c2"));
	model->undoStack()->setClean();
}

// EDIT-TOOL-7: the Zoom toolbar is shown at the top with the Zoom tool, in a diagram and in an
// architecture, and zooms the canvas of the tab
void TestWindow::test_zoom_toolbar()
{
	CyberiadaSMEditorWindow w;
	w.show();
	QVERIFY(QTest::qWaitForWindowExposed(&w));
	QToolBar* bar = w.findChild<QToolBar*>("zoomOptionsToolBar");
	QVERIFY(bar);
	QComboBox* scale = bar->findChild<QComboBox*>();
	QVERIFY(scale);
	const QStringList files = QStringList() << "diagrams/hierarchy.graphml" << "diagrams/arch-min.graphml";
	QList<EditorDocument*> tabs;
	for (const QString& file : files) {
		QVERIFY2(w.openFile(file), qPrintable(file));
		tabs << w.currentDocument();
		w.actionSelectTool->trigger();
		QVERIFY2(!bar->isVisible(), qPrintable(file));
		w.actionZoomTool->trigger();
		QVERIFY2(bar->isVisible(), qPrintable(file));
		QCOMPARE(w.toolBarArea(bar), Qt::TopToolBarArea);
		for (QAction* a : bar->actions()) QVERIFY2(a->isEnabled(), qPrintable(file + ", " + a->text()));
		CyberiadaSMGraphicsView* view = w.currentDocument()->view();
		auto shown = [view]() { return QString("%1%").arg(qRound(view->currentScale() * 100.0)); };
		QCOMPARE(scale->currentText(), shown());
		scale->setCurrentText("100%");
		QCOMPARE(view->currentScale(), 1.0);
		w.actionZoomIn->trigger();
		QVERIFY2(view->currentScale() > 1.0, qPrintable(file));
		w.actionZoomOut->trigger();
		QCOMPARE(qRound(view->currentScale() * 100.0), 100);
		const QList<QAction*> fits = QList<QAction*>() << w.actionFitContent << w.actionZoomToSM;
		for (QAction* fit : fits) {
			scale->setCurrentText("25%");
			fit->trigger();
			QVERIFY2(view->currentScale() > 0.25, qPrintable(file + ", " + fit->text()));
			QCOMPARE(scale->currentText(), shown());
		}
	}
	// it goes with a text tab and comes back with a drawing, the tool still on
	for (EditorDocument* tab : tabs) {
		w.actionNewMarkdown->trigger();
		QVERIFY(!bar->isVisible());
		w.setCurrentDocument(tab);
		QVERIFY(w.actionZoomTool->isChecked() && bar->isVisible());
	}
}

void TestWindow::test_center_actions()
{
	// EDIT-TOOL-18: the centring pair sits before the grid toggle (the diagram toolbar,
	// EDIT-MD-1) and in Edit
	QList<QAction*> mt = window->diagramToolBar->actions();
	int iH = mt.indexOf(window->actionCenterHorizontally);
	int iV = mt.indexOf(window->actionCenterVertically);
	QVERIFY(iH >= 0 && iV == iH + 1 && iV < mt.indexOf(window->actionGridVisibility));
	QList<QAction*> em = window->menuEdit->actions();
	QVERIFY(em.contains(window->actionCenterHorizontally) && em.contains(window->actionCenterVertically));

	// off without a selection and on the top level (node-0 is in a frameless machine)
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	CyberiadaSMEditorScene* scene = window->getScene();
	CyberiadaSMModel* m = window->getModel();
	scene->clearSelection();
	QCoreApplication::processEvents();
	QVERIFY(!window->actionCenterHorizontally->isEnabled());
	QVERIFY(!window->actionCenterVertically->isEnabled());
	scene->getMap().value("node-0")->setSelected(true);
	QCoreApplication::processEvents();
	QVERIFY(!window->actionCenterHorizontally->isEnabled());
	QVERIFY(!window->actionCenterVertically->isEnabled());

	// a nested state moves onto its parent's axis, the other coordinate kept,
	// and the sibling it lands on is moved clear - all in one undo step
	scene->clearSelection();
	scene->getMap().value("node-0-0-2")->setSelected(true);
	QCoreApplication::processEvents();
	QVERIFY(window->actionCenterHorizontally->isEnabled());
	QVERIFY(window->actionCenterVertically->isEnabled());
	Cyberiada::Rect before, after, sibling;
	QVERIFY(CyberiadaSMModel::elementRect(m->idToElement("node-0-0-2"), before));
	int steps = m->undoStack()->count();
	window->actionCenterHorizontally->trigger();
	QVERIFY(CyberiadaSMModel::elementRect(m->idToElement("node-0-0-2"), after));
	QCOMPARE(after.x, 0.0);
	QCOMPARE(after.y, before.y);
	QVERIFY(CyberiadaSMModel::elementRect(m->idToElement("node-0-0-1"), sibling));
	QVERIFY(std::fabs(after.x - sibling.x) * 2.0 >= after.width + sibling.width ||
			std::fabs(after.y - sibling.y) * 2.0 >= after.height + sibling.height);
	QCOMPARE(m->undoStack()->count(), steps + 1);
	window->actionUndo->trigger();
	QVERIFY(CyberiadaSMModel::elementRect(m->idToElement("node-0-0-2"), after));
	QVERIFY(after.almost_equal(before));

	// a read-only tab is not centred
	scene->clearSelection();
	scene->getMap().value("node-0-0-2")->setSelected(true);
	QCoreApplication::processEvents();
	window->setDocumentReadOnly(window->currentDocument(), true);
	QCoreApplication::processEvents();
	QVERIFY(!window->actionCenterHorizontally->isEnabled());
	QVERIFY(!window->actionCenterVertically->isEnabled());
	window->setDocumentReadOnly(window->currentDocument(), false);
	QCoreApplication::processEvents();
}

void TestWindow::test_delete_component_formal_from_tree()
{
	// a CGML_COMPONENT formal comment without geometry has no scene item, yet it
	// is shown in the tree and must be deletable there with Del (the window slot
	// falls back to the tree's current index)
	QVERIFY(window->openDocument("diagrams/geometry.graphml"));
	CyberiadaSMEditorScene* scene = window->getScene();
	scene->clearSelection();

	Cyberiada::Element* smEl = model->indexToElement(model->firstSMIndex());
	Cyberiada::ElementCollection* sm = dynamic_cast<Cyberiada::ElementCollection*>(smEl);
	QVERIFY(sm);
	Cyberiada::Comment* comp = model->newFormalComment(sm, "c1/ Motor");
	QVERIFY(comp);
	comp->set_name("CGML_COMPONENT c1");            // a component descriptor, no geometry
	QVERIFY(CyberiadaSMModel::isComponentComment(comp));
	QVERIFY(!comp->has_geometry());
	Cyberiada::ID id = comp->get_id();

	// it is hidden from the scene: no graphics item exists for it
	QVERIFY(!scene->getMap().value(id));

	// selecting it in the tree enables Delete even with no scene selection
	window->SMView->setCurrentIndex(model->elementToIndex(comp));
	QCoreApplication::processEvents();
	QVERIFY(scene->selectedItems().isEmpty());
	QVERIFY(window->actionDeleteElement->isEnabled());

	// Del removes it from the model
	window->actionDeleteElement->trigger();
	QCoreApplication::processEvents();
	QVERIFY(!model->idToElement(QString::fromStdString(id)));
}

// EDIT-UI-6: the tree and the properties docks follow their View entries and
// their close buttons; a hidden tree still relays the canvas selection
void TestWindow::test_pane_toggles()
{
	// an earlier case closed the window: the docks are visible with it only
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window));
	QVERIFY(window->treeDock->isVisible());
	QVERIFY(window->propertiesDock->isVisible());
	QVERIFY(window->actionStructureTree->isChecked());
	QVERIFY(window->actionProperties->isChecked());
	QList<QAction*> view = window->menuView->actions();
	QVERIFY(view.indexOf(window->actionStructureTree) < view.indexOf(window->actionTransitionText));
	QVERIFY(view.indexOf(window->actionProperties) < view.indexOf(window->actionTransitionText));
	QVERIFY(view.indexOf(window->actionChanges) < view.indexOf(window->actionTransitionText));
	SettingsManager& sm = SettingsManager::instance();

	window->actionStructureTree->trigger();
	QVERIFY(!window->treeDock->isVisible());
	QVERIFY(!sm.getShowStructureTree());
	// the canvas selection reaches the hidden tree and the properties panel
	CyberiadaSMEditorScene* scene = window->getScene();
	scene->clearSelection();
	QGraphicsItem* item = scene->getMap().value("node-0");
	QVERIFY(item);
	item->setSelected(true);
	QCoreApplication::processEvents();
	QVERIFY(window->SMView->selectionModel()->isSelected(window->getModel()->elementToIndex(
	            window->getModel()->idToElement("node-0"))));
	QVERIFY(!window->propertiesWidget->properties().isEmpty());
	window->actionStructureTree->trigger();
	QVERIFY(window->treeDock->isVisible());
	QVERIFY(sm.getShowStructureTree());

	// the close button of a dock unchecks its entry and stores the choice
	window->propertiesDock->close();
	QVERIFY(!window->propertiesDock->isVisible());
	QVERIFY(!window->actionProperties->isChecked());
	QVERIFY(!sm.getShowProperties());
	window->actionProperties->trigger();
	QVERIFY(window->propertiesDock->isVisible());
	QVERIFY(sm.getShowProperties());
}

// EDIT-UI-6: the stored choice opens the next window the same way
void TestWindow::test_pane_persist()
{
	SettingsManager& sm = SettingsManager::instance();
	sm.setShowStructureTree(false);
	sm.setShowProperties(true);
	{
		CyberiadaSMEditorWindow second;
		second.show();
		QVERIFY(QTest::qWaitForWindowExposed(&second));
		QVERIFY(second.treeDock->isHidden());
		QVERIFY(second.propertiesDock->isVisible());
		QVERIFY(!second.actionStructureTree->isChecked());
	}
	// the l4 binaries share one config: the defaults are back for the others
	sm.setShowStructureTree(true);
	QVERIFY(sm.getShowStructureTree() && sm.getShowProperties());
	QVERIFY(window->treeDock->isVisible());
}

// EDIT-UI-6: a dock is shown in the tabs that have it, as View chose; elsewhere it is hidden
// with its entry greyed and the choice kept
void TestWindow::test_docks_follow_tab()
{
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window));
	SettingsManager& sm = SettingsManager::instance();
	QVERIFY(window->getModel());
	EditorDocument* diagram = window->currentTab();
	// a diagram: the tree and the properties, the changes greyed
	QVERIFY(window->treeDock->isVisible() && window->propertiesDock->isVisible());
	QVERIFY(window->changesDock->isHidden() && !window->actionChanges->isEnabled());
	QVERIFY(window->actionStructureTree->isEnabled() && window->actionProperties->isEnabled());

	// a text tab: none, the entries greyed, the choices untouched
	QVERIFY(window->openFile("texts/notes.md"));
	EditorDocument* text = window->currentTab();
	QVERIFY(window->treeDock->isHidden() && window->propertiesDock->isHidden() &&
	        window->changesDock->isHidden());
	QVERIFY(!window->actionStructureTree->isEnabled() && !window->actionProperties->isEnabled() &&
	        !window->actionChanges->isEnabled());
	QVERIFY(sm.getShowStructureTree() && sm.getShowProperties() && sm.getShowChanges());

	// the tree hidden by View in a diagram stays hidden after the text tab and back
	window->setCurrentDocument(diagram);
	QVERIFY(window->treeDock->isVisible() && window->propertiesDock->isVisible());
	window->actionStructureTree->trigger();
	QVERIFY(window->treeDock->isHidden() && !sm.getShowStructureTree());
	window->setCurrentDocument(text);
	window->setCurrentDocument(diagram);
	QVERIFY(window->treeDock->isHidden() && window->propertiesDock->isVisible());
	QVERIFY(window->actionStructureTree->isEnabled() && !window->actionStructureTree->isChecked());
	window->actionStructureTree->trigger();
	QVERIFY(window->treeDock->isVisible() && sm.getShowStructureTree());
	QVERIFY(window->closeDocument(text, true));
}

// EDIT-UI-6: every dock title is bold, its contents are not
void TestWindow::test_dock_titles_bold()
{
	QList<QDockWidget*> docks = QList<QDockWidget*>() << window->treeDock << window->propertiesDock
	                                                  << window->changesDock << window->pluginDock();
	for (QDockWidget* dock : docks) {
		QVERIFY2(dock->font().bold(), qPrintable(dock->objectName()));
		QVERIFY2(!dock->widget()->font().bold(), qPrintable(dock->objectName()));
		QCOMPARE(dock->font().family(), window->font().family());
		QCOMPARE(dock->font().pointSizeF(), window->font().pointSizeF());
	}
	QVERIFY(!window->SMView->font().bold());
	QVERIFY(!window->propertiesWidget->font().bold());
}

// EDIT-UI-6: a tab switch keeps the dock sizes (the element toolbar comes and goes),
// the tree widens to fit once
void TestWindow::test_dock_sizes_on_switch()
{
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window));
	QVERIFY(window->getModel());
	EditorDocument* first = window->currentTab();
	QVERIFY(window->openFile("diagrams/hierarchy.graphml"));
	EditorDocument* second = window->currentTab();
	QVERIFY(window->openFile("texts/notes.md"));
	EditorDocument* text = window->currentTab();
	QVERIFY(first != second && second != text && !window->getModel());
	// a text tab has no side docks (EDIT-UI-6)
	QVERIFY(window->treeDock->isHidden() && window->propertiesDock->isHidden());
	QVERIFY(!window->actionStructureTree->isEnabled() && !window->actionProperties->isEnabled());
	// a narrow tree: the next diagram activation widens it
	window->resizeDocks(QList<QDockWidget*>() << window->treeDock, QList<int>() << 120, Qt::Horizontal);
	QTest::qWait(50);
	const QList<EditorDocument*> tabs = QList<EditorDocument*>() << first << second << text;
	QList<QList<int>> rounds;
	QString log;
	for (int round = 0; round < 6; round++) {
		QList<int> sizes;
		for (EditorDocument* doc : tabs) {
			window->setCurrentDocument(doc);
			QTest::qWait(50);
			sizes << window->treeDock->width() << window->propertiesDock->width()
			      << window->centralWidget()->width();
		}
		rounds << sizes;
		for (int size : sizes) log += QString::number(size) + " ";
		log += "| ";
	}
	QVERIFY2(rounds.first().first() > 120, qPrintable(log));
	for (int round = 1; round < rounds.size(); round++) {
		QVERIFY2(rounds.at(round) == rounds.first(), qPrintable(log));
	}
	window->setCurrentDocument(first);
	QVERIFY(window->closeDocument(text, true));
	QVERIFY(window->closeDocument(second, true));
}

void TestWindow::test_arch_systems()
{
	// the levels of a system on diagrams of their own (EDIT-ARCH-18/19)
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	EditorDocument* first = window->currentTab();
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	QVERIFY(QFile::copy("diagrams/arch-systems.graphml", dir.filePath("outer.graphml")));
	QVERIFY(QFile::copy("diagrams/arch-instrument.graphml", dir.filePath("arch-instrument.graphml")));
	QVERIFY(window->openFile(dir.filePath("outer.graphml")));
	EditorDocument* outer = window->currentTab();
	CyberiadaSMEditorScene* scene = window->getScene();
	CyberiadaSMModel* outerModel = window->getModel();

	// the System tool asks for the file, then places the block in one undo step
	QAction* system = window->findChild<QAction*>("actionArchElement-system");
	QAction* boundary = window->findChild<QAction*>("actionArchElement-boundary");
	QVERIFY(system && boundary && system->isEnabled() && !system->icon().isNull());
	system->trigger();
	QString chosen = dir.filePath("arch-instrument.graphml");
	bool asked = false;
	auto answer = [&asked, &chosen]() {
		QFileDialog* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
		if (!dialog) return;
		asked = true;
		if (chosen.isEmpty()) {
			dialog->reject();
			return;
		}
		QLineEdit* name = dialog->findChild<QLineEdit*>("fileNameEdit");
		QVERIFY(name);
		name->setText(chosen);
		QMetaObject::invokeMethod(dialog, "accept");
	};
	QPointF at(350, 400);
	window->sceneView->centerOn(at);
	QTest::mouseClick(window->sceneView->viewport(), Qt::LeftButton, Qt::NoModifier, window->sceneView->mapFromScene(at));
	// the click asks the window by a queued call: the dialog runs in it
	QTimer::singleShot(0, window, answer);
	QTRY_VERIFY(asked);
	QTRY_VERIFY(outerModel->idToElement("system1"));
	QCOMPARE(outerModel->undoStack()->count(), 1);
	QCOMPARE(scene->selectedIds(), QStringList() << "system1");
	QCOMPARE(scene->archLayout()->element("system1")->reference.state, ArchReference::Read);
	// Cancel places nothing
	asked = false;
	chosen.clear();
	at = QPointF(350, 600);
	window->sceneView->centerOn(at);
	QTest::mouseClick(window->sceneView->viewport(), Qt::LeftButton, Qt::NoModifier, window->sceneView->mapFromScene(at));
	QTimer::singleShot(0, window, answer);
	QTRY_VERIFY(asked);
	QCoreApplication::processEvents();
	QVERIFY(!outerModel->idToElement("system2"));
	QCOMPARE(outerModel->undoStack()->count(), 1);

	// the icon of the block opens its architecture in a tab
	window->actionSelectTool->trigger();
	ArchElementItem* left = dynamic_cast<ArchElementItem*>(scene->getMap().value("left"));
	QVERIFY(left);
	QPointF icon = left->mapToScene(left->links().first().icon.center());
	window->sceneView->centerOn(icon);
	QTest::mouseClick(window->sceneView->viewport(), Qt::LeftButton, Qt::NoModifier, window->sceneView->mapFromScene(icon));
	QTRY_VERIFY(window->currentTab() != outer);
	EditorDocument* inner = window->currentTab();
	QCOMPARE(QFileInfo(inner->filePath()).fileName(), QString("arch-instrument.graphml"));
	// its edit is seen outside once it is saved, when the tab is back
	QString error;
	ArchEditor editor(window->getModel(), ArchElementItem::metrics());
	QVERIFY(editor.renameElement("probe", "voltage", &error));
	window->setCurrentDocument(outer);
	QVERIFY(scene->archLayout()->port("left", "probe"));
	window->setCurrentDocument(inner);
	window->getModel()->saveDocument();
	window->setCurrentDocument(outer);
	QVERIFY(scene->archLayout()->port("left", "voltage") && !scene->archLayout()->port("left", "probe"));
	window->setCurrentDocument(first);
	QVERIFY(window->closeDocument(inner, true));
	QVERIFY(window->closeDocument(outer, true));
}

// a block diagram and its circuit (EDIT-ARCH-39): Document > Open the Circuit and Open the Block
// Diagram; a line of the block diagram opens the circuit, the parts its net passes selected, else
// its wires
void TestWindow::test_arch_schemes()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	EditorDocument* first = window->currentTab();
	QVERIFY(window->openFile("projects/blocks/box-blocks.graphml"));
	EditorDocument* blocks = window->currentTab();
	QAction* openCircuit = window->findChild<QAction*>("actionOpenCircuit");
	QAction* openBlocks = window->findChild<QAction*>("actionOpenBlockDiagram");
	QVERIFY(openCircuit && openBlocks);
	QAction* sync = window->findChild<QAction*>("actionSyncSchemes");
	QAction* createCircuit = window->findChild<QAction*>("actionCreateCircuit");
	QAction* createBlocks = window->findChild<QAction*>("actionCreateBlockDiagram");
	QVERIFY(sync && createCircuit && createBlocks);
	emit window->menuDocument->aboutToShow();
	QVERIFY(openCircuit->isEnabled() && !openBlocks->isEnabled());
	// a pair: synced, none made
	QVERIFY(sync->isEnabled() && !createCircuit->isEnabled() && !createBlocks->isEnabled());
	auto lineAt = [this](const std::string& id) {
		for (const ArchWirePlace& wire : window->getScene()->archLayout()->wires()) {
			if (wire.connection->get_id() == id) return (wire.route.at(wire.route.size() - 2) + wire.route.last()) / 2;
		}
		return QPointF();
	};
	auto doubleClick = [this](const QPointF& at) {
		window->actionSelectTool->trigger();
		window->sceneView->centerOn(at);
		QTest::mouseDClick(window->sceneView->viewport(), Qt::LeftButton, Qt::NoModifier,
		                   window->sceneView->mapFromScene(at));
	};
	// the lamp is behind R1 in the circuit
	doubleClick(lineAt("w3"));
	QTRY_VERIFY(window->currentTab() != blocks);
	EditorDocument* circuit = window->currentTab();
	QCOMPARE(QFileInfo(circuit->filePath()).fileName(), QString("box-circuit.graphml"));
	QCOMPARE(window->getScene()->selectedIds(), QStringList() << "R1");
	emit window->menuDocument->aboutToShow();
	QVERIFY(!openCircuit->isEnabled() && openBlocks->isEnabled());
	QVERIFY(sync->isEnabled() && !createCircuit->isEnabled() && !createBlocks->isEnabled());
	openBlocks->trigger();
	QCOMPARE(window->currentTab(), blocks);
	// the button is wired straight
	doubleClick(lineAt("w1"));
	QTRY_COMPARE(window->currentTab(), circuit);
	QCOMPARE(window->getScene()->selectedIds(), QStringList() << "w1");
	window->setCurrentDocument(first);
	QVERIFY(window->closeDocument(circuit, true));
	QVERIFY(window->closeDocument(blocks, true));
}

void TestWindow::test_sync_schemes()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	EditorDocument* first = window->currentTab();
	QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString blocksFile = dir.filePath("pair-blocks.graphml");
	QVERIFY(QFile::copy("projects/pair/pair-blocks.graphml", blocksFile));
	QAction* sync = window->findChild<QAction*>("actionSyncSchemes");
	QAction* createCircuit = window->findChild<QAction*>("actionCreateCircuit");
	QAction* createBlocks = window->findChild<QAction*>("actionCreateBlockDiagram");
	// a block diagram alone: its circuit made, linked nowhere out of a project
	QVERIFY(window->openFile(blocksFile));
	EditorDocument* blocks = window->currentTab();
	emit window->menuDocument->aboutToShow();
	QVERIFY(!sync->isEnabled() && createCircuit->isEnabled() && !createBlocks->isEnabled());
	CreateArchitectureDialog dialog("Create Circuit", "Block diagram:", blocksFile,
	                                SchemeSync::defaultFile(blocksFile, ArchScheme::Circuit), QString());
	QCOMPARE(dialog.findChild<QLineEdit*>("architectureFile")->text(), QString("pair-circuit.graphml"));
	QVERIFY(!dialog.link());
	QString error, notice;
	QVERIFY2(window->createScheme(ArchScheme::Circuit, dialog.file(), dialog.link(), &error, &notice), qPrintable(error));
	QVERIFY2(notice.isEmpty(), qPrintable(notice));
	EditorDocument* circuit = window->currentTab();
	QCOMPARE(QFileInfo(circuit->filePath()).fileName(), QString("pair-circuit.graphml"));
	QVERIFY(QFileInfo::exists(dir.filePath("pair-circuit.graphml")));
	emit window->menuDocument->aboutToShow();
	QVERIFY(sync->isEnabled() && !createCircuit->isEnabled() && !createBlocks->isEnabled());
	QVERIFY(!window->createScheme(ArchScheme::Circuit, QString(), false, &error, &notice));
	// an element of each: the rows ticked, Apply while one is
	window->setCurrentDocument(blocks);
	CyberiadaSMModel* blocksModel = window->getModel();
	ArchEditor editor(blocksModel, ArchElementItem::metrics());
	QVERIFY2(editor.newElement("button", "start", nullptr, &error), qPrintable(error));
	error.clear();
	QList<SchemeRow> rows = window->schemeRows(&error);
	QVERIFY2(error.isEmpty(), qPrintable(error));
	QCOMPARE(rows.size(), 1);
	QCOMPARE(rows.first().element, QString("start"));
	QVERIFY(rows.first().ticked() && !rows.first().toBlocks);
	SchemesDialog schemes(rows);
	QTreeWidget* table = schemes.findChild<QTreeWidget*>("schemesTable");
	QPushButton* apply = schemes.findChild<QPushButton*>("schemesApply");
	QVERIFY(table && apply);
	QCOMPARE(table->topLevelItemCount(), 1);
	QCOMPARE(table->topLevelItem(0)->text(SchemesDialog::columnWhat), QString("(new)"));
	QVERIFY(apply->isEnabled());
	table->topLevelItem(0)->setCheckState(0, Qt::Unchecked);
	QVERIFY(!apply->isEnabled() && schemes.chosen().isEmpty());
	table->topLevelItem(0)->setCheckState(0, Qt::Checked);
	QCOMPARE(schemes.chosen().size(), 1);
	// the circuit tab gets it, the tab asked in stays in front
	QVERIFY2(window->applySchemes(schemes.chosen(), &error), qPrintable(error));
	QCOMPARE(window->currentTab(), blocks);
	error.clear();
	QVERIFY(window->schemeRows(&error).isEmpty() && error.isEmpty());
	window->setCurrentDocument(first);
	QVERIFY(window->closeDocument(circuit, true));
	QVERIFY(window->closeDocument(blocks, true));
}

#include "l4_runner.h"
L4_TEST_MAIN("window", TestWindow)
// the tools of an architecture instead of the HSM ones, an element tool, Esc, Delete, File >
// New > Architecture... (EDIT-ARCH-1/3, docs/ARCH.md, Editing)
void TestWindow::test_arch_tools()
{
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	EditorDocument* first = window->currentTab();
	QVERIFY(window->openFile("diagrams/arch-min.graphml"));
	EditorDocument* arch = window->currentTab();
	QAction* wire = window->findChild<QAction*>("actionArchWire");
	QAction* led = window->findChild<QAction*>("actionArchElement-led");
	QAction* board = window->findChild<QAction*>("actionArchElement-arduino-uno-r3");
	QAction* more = window->findChild<QAction*>("actionArchMore");
	QVERIFY(wire && led && board && more);
	QVERIFY(wire->isVisible() && wire->isEnabled() && led->isVisible() && led->isEnabled() && more->isVisible());
	QVERIFY(!window->actionNewState->isVisible() && !window->actionNewTransition->isVisible());
	QVERIFY(!window->actionNewFormalComment->isVisible());
	QVERIFY(window->actionNewComment->isVisible() && window->actionNewComment->isEnabled());
	QVERIFY(!window->actionPaste->isEnabled());
	// More... lists the readable types of the library
	int entries = 0;
	for (QAction* a : more->menu()->actions()) {
		if (!qobject_cast<QWidgetAction*>(a)) entries++;
	}
	QCOMPARE(entries, ElementLibrary::instance().ids().size());
	// an element tool arms the scene with its type; a click places it selected, the tool stays
	CyberiadaSMEditorScene* scene = window->getScene();
	led->trigger();
	QCOMPARE(scene->getCurrentTool(), ToolType::ArchElement);
	QCOMPARE(scene->archToolElementType(), QString("led"));
	QPoint at = window->sceneView->mapFromScene(QPointF(100, 300));
	QTest::mouseClick(window->sceneView->viewport(), Qt::LeftButton, Qt::NoModifier, at);
	QVERIFY(window->getModel()->idToElement("led1"));
	QCOMPARE(scene->selectedIds(), QStringList() << "led1");
	QCOMPARE(scene->getCurrentTool(), ToolType::ArchElement);
	// Esc: back to Select
	window->sceneView->setFocus();
	QTest::keyClick(window->sceneView->viewport(), Qt::Key_Escape);
	QCOMPARE(scene->getCurrentTool(), ToolType::Select);
	QVERIFY(window->actionSelectTool->isChecked());
	// Delete: the selection through ArchEditor, R1 with its wires in one undo step
	int steps = window->getModel()->undoStack()->count();
	QTest::mouseClick(window->sceneView->viewport(), Qt::LeftButton, Qt::NoModifier,
	                  window->sceneView->mapFromScene(QPointF(160, 115)));
	QCOMPARE(scene->selectedIds(), QStringList() << "R1");
	window->actionDeleteElement->trigger();
	QVERIFY(!window->getModel()->idToElement("R1") && !window->getModel()->idToElement("w1"));
	QVERIFY(window->getModel()->idToElement("led1"));
	QCOMPARE(window->getModel()->undoStack()->count(), steps + 1);
	// Route Again: on for a selected wire of stored bends (EDIT-ARCH-29)
	QVERIFY(!window->actionRouteAgain->isEnabled());
	QVERIFY(window->openFile("diagrams/arch-semaphore.graphml"));
	EditorDocument* lights = window->currentTab();
	window->getScene()->archSelect(QStringList() << "R1");
	QVERIFY(!window->actionRouteAgain->isEnabled());
	window->getScene()->archSelect(QStringList() << "R3:2-board:D4");
	QVERIFY(window->actionRouteAgain->isEnabled());
	window->actionRouteAgain->trigger();
	QVERIFY(!static_cast<const Cyberiada::Connection*>(window->getModel()->idToElement("R3:2-board:D4"))->has_polyline());
	QCOMPARE(window->getScene()->selectedIds(), QStringList() << "R3:2-board:D4");
	QVERIFY(!window->actionRouteAgain->isEnabled());
	QVERIFY(window->closeDocument(lights, true));
	// a diagram tab: the HSM tools back
	window->setCurrentDocument(first);
	QVERIFY(!window->actionRouteAgain->isEnabled());
	QVERIFY(window->actionNewState->isVisible() && !wire->isVisible() && !led->isVisible() && !more->isVisible());
	QVERIFY(window->closeDocument(arch, true));
	// File > New > Architecture...: the platform and the board asked, the board placed
	QTimer::singleShot(0, window, []() {
		QWidget* dialog = QApplication::activeModalWidget();
		QVERIFY(dialog);
		QComboBox* platform = dialog->findChild<QComboBox*>("archPlatform");
		QComboBox* boards = dialog->findChild<QComboBox*>("archBoard");
		QComboBox* scheme = dialog->findChild<QComboBox*>("archScheme");
		QVERIFY(platform && boards && scheme);
		// the block diagram first (EDIT-ARCH-43)
		QCOMPARE(scheme->count(), 2);
		QCOMPARE(scheme->currentData().toInt(), static_cast<int>(ArchScheme::Block));
		// the line under the platforms only when none is described
		QCOMPARE(dialog->findChild<QLabel*>("archNoPlatforms") != nullptr, platform->count() == 0);
		QVERIFY(dialog->grab().save(QT_TESTCASE_BUILDDIR "/tests/new-architecture.png"));
		platform->setEditText("ArduinoUno");
		boards->setCurrentIndex(boards->findData("arduino-uno-r3"));
		QMetaObject::invokeMethod(dialog, "accept");
	});
	window->findChild<QAction*>("actionNewArchitecture")->trigger();
	EditorDocument* created = window->currentTab();
	QVERIFY(created != first && window->getModel()->isArchitecture());
	const Cyberiada::Element* placed = window->getModel()->idToElement("board");
	QVERIFY(placed && placed->get_type() == Cyberiada::elementArchElement);
	QVERIFY(archSchemeOf(window->getModel()->rootDocument()) == ArchScheme::Block);
	window->setCurrentDocument(first);
	QVERIFY(window->closeDocument(created, true));
}

#include "l4-window.moc"
