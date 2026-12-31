/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process plugin window test: the menu, the toolbars, the dialog, the
 * lock and the dock (see docs/TESTING.md, L4)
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
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <sstream>

#include "smeditor_window.h"
#include "cyberiadasm_dump.h"
#include "code_highlighter.h"
#include "gesture_log.h"
#include "plugin_dock.h"
#include "plugin_conditions.h"
#include "plugin_registry.h"
#include "plugin_session.h"
#include "plugin_session_view.h"
#include "cyberiadasm_editor_items.h"
#include "cyberiadasm_render.h"
#include "plugins_menu.h"
#include "settings_manager.h"
#include "dialogs/plugin_manager_dialog.h"
#include "dialogs/plugin_parameter_dialog.h"
#include "dialogs/models_page.h"
#include "dialogs/preferences_dialog.h"

#define RUN_WAIT_MS 20000

class TestPlugins: public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void test_menu_structure();
    void test_toolbars();
    void test_toolbar_rows();
    void test_dialog_widgets();
    void test_dialog_widths();
    void test_click_runs_at_once();
    void test_replace_undo();
    void test_lock();
    void test_result_to_starting_document();
    void test_new_document_tab();
    void test_close_cancels();
    void test_inspection();
    void test_diagnostics_click();
    void test_document_values();
    void test_settings_required();
    void test_machine_dialog();
    void test_manager_switch();
    void test_manager_tools();
    void test_preferences_interpreter();
    void test_secret_absent();
    void test_untitled_save_cancel();
    void test_session_log();
    void test_window_grab();
    void test_translated_texts();
    void test_meta_fill();
    void test_output_tabs();
    void test_output_follows_tail();
    void test_output_tab_reopens();
    void test_output_menu();
    void test_session_window();
    void test_session_questions();
    void test_session_teardown();
    void test_session_grab();
    void test_conditions();
    void test_git_refresh();
    void test_model_dialog();
    void test_model_unfit();
    void test_models_page();

private:
    QTemporaryDir settings;
};

static QString documentDump(CyberiadaSMModel* model)
{
    std::ostringstream os;
    dumpDocument(model, os);
    return QString::fromStdString(os.str());
}

// the result of an asynchronous run, taken when the window applies it
static PluginResult waitFor(CyberiadaSMEditorWindow& win, PluginRunner* run)
{
    PluginResult result;
    bool done = false;
    QMetaObject::Connection c = QObject::connect(&win, &CyberiadaSMEditorWindow::pluginRunFinished,
        [&result, &done, run](PluginRunner* finished) {
            if (finished != run) return;
            result = finished->result();
            done = true;
        });
    QElapsedTimer clock;
    clock.start();
    while (!done && clock.elapsed() < RUN_WAIT_MS) QTest::qWait(20);
    QObject::disconnect(c);
    return result;
}

// a modal dialog the next event loop opens is handled by the callback
static void onModal(std::function<void(QWidget*)> handle)
{
    QTimer::singleShot(50, [handle]() {
        QWidget* modal = QApplication::activeModalWidget();
        if (modal) handle(modal);
    });
}

void TestPlugins::initTestCase()
{
    // settings of its own: the test cases run side by side
    QVERIFY(settings.isValid());
    QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settings.path());
    PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main");
    // a test run alone has no window that would scan first
    PluginRegistry::instance().scan();
    QSettings().remove("plugins");
    QSettings().remove("plugin-interpreters");
}

void TestPlugins::cleanup()
{
    QSettings().remove("plugins");
    QSettings().remove("plugin-interpreters");
    PluginRegistry::instance().setInterpreterPaths(QMap<QString, QString>());
}

// Plugins before Help, a submenu per plugin, the single entries (EDIT-PLUG-5)
void TestPlugins::test_menu_structure()
{
    CyberiadaSMEditorWindow win;
    PluginsMenu* pm = win.pluginsMenu();
    QVERIFY(pm);
    QList<QAction*> bar = win.QMainWindow::menuBar()->actions();
    int plugins = bar.indexOf(pm->menu()->menuAction());
    QVERIFY(plugins >= 0);
    QCOMPARE(bar.at(plugins + 1), win.menuHelp->menuAction());

    // echo: one action and no stored values, a single entry
    QAction* echo = pm->action("echo", "say");
    QVERIFY(echo);
    QVERIFY(pm->menu()->actions().contains(echo));
    // files: a submenu ending with Settings... for its document value
    QAction* files = pm->action("files", "make");
    QVERIFY(files && !pm->menu()->actions().contains(files));
    QVERIFY(pm->settingsAction("files"));
    QVERIFY(!pm->settingsAction("echo"));
    // the labels of the actions with a dialog end with ...
    QVERIFY(files->text().endsWith("..."));

    // the tail entries close the menu
    QList<QAction*> items = pm->menu()->actions();
    QCOMPARE(items.last()->text(), QString("Plugin manager..."));
    QCOMPARE(items.at(items.size() - 2), win.pluginDock()->toggleViewAction());

    // a missing interpreter disables the action with the reason (EDIT-PLUG-4)
    QAction* never = pm->action("nointerp", "run");
    QVERIFY(never && !never->isEnabled());
    QVERIFY(never->toolTip().contains("no-such-interpreter"));
}

// one toolbar per plugin in the row under the main toolbar, hidden and kept (EDIT-PLUG-6)
void TestPlugins::test_toolbars()
{
    CyberiadaSMEditorWindow win;
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    PluginsMenu* pm = win.pluginsMenu();
    QToolBar* checker = pm->toolbar("checker");
    QToolBar* echo = pm->toolbar("echo");
    QVERIFY(checker && echo);
    QVERIFY(!pm->toolbar("edit"));
    QCOMPARE(win.toolBarArea(checker), Qt::TopToolBarArea);
    QVERIFY(checker->actions().contains(pm->action("checker", "check")));
    QVERIFY(!checker->actions().contains(pm->action("checker", "bad")));
    QVERIFY(checker->y() > win.mainToolBar->y());
    QCOMPARE(echo->y(), checker->y());
    QCOMPARE(win.diagramToolBar->y(), win.mainToolBar->y());

    QAction* toggle = checker->toggleViewAction();
    QVERIFY(pm->toolbarsMenu()->actions().contains(toggle));
    toggle->trigger();
    QVERIFY(!checker->isVisible());
    QVERIFY(!SettingsManager::instance().getPluginToolbarVisible("checker"));
    CyberiadaSMEditorWindow second;
    QVERIFY(second.pluginsMenu()->toolbar("checker")->isHidden());
}

// EDIT-UI-11: the Zoom toolbar ends the first row and is never folded, the others fold before it;
// showing it moves neither a toolbar nor the canvas
void TestPlugins::test_toolbar_rows()
{
    CyberiadaSMEditorWindow win;
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QToolBar* zoom = win.findChild<QToolBar*>("zoomOptionsToolBar");
    QVERIFY(zoom);
    QList<QToolBar*> bars = QList<QToolBar*>() << win.mainToolBar << win.diagramToolBar
                                               << win.pluginsMenu()->toolbar("checker");
    const QStringList files = QStringList() << "diagrams/geometry.graphml" << "diagrams/arch-min.graphml";
    for (const QString& file : files) {
        QVERIFY2(win.openFile(file), qPrintable(file));
        for (int width : {1400, 900}) {
            win.actionSelectTool->trigger();
            win.resize(width, win.height());
            QCoreApplication::processEvents();
            const QPoint canvas = win.currentDocument()->view()->mapTo(&win, QPoint());
            QList<QPoint> places;
            for (QToolBar* bar : bars) places << bar->pos();
            win.actionZoomTool->trigger();
            QCoreApplication::processEvents();
            const QByteArray at = qPrintable(QString("%1, %2").arg(file).arg(win.width()));
            QCOMPARE(win.currentDocument()->view()->mapTo(&win, QPoint()), canvas);
            QCOMPARE(bars.first()->pos(), places.first());
            for (QToolBar* bar : bars) QCOMPARE(bar->y(), places.at(bars.indexOf(bar)).y());
            QCOMPARE(zoom->y(), win.mainToolBar->y());
            QVERIFY2(zoom->x() > win.diagramToolBar->x(), at);
            QVERIFY2(win.rect().contains(zoom->geometry()), at);
            for (QAction* a : zoom->actions()) {
                QWidget* widget = zoom->widgetForAction(a);
                QVERIFY2(widget && widget->isVisible() && zoom->rect().contains(widget->geometry()), at);
            }
            // a wide window has the place for all of them
            if (width > 1300) {
                for (QToolBar* bar : bars) {
                    QCOMPARE(bar->pos(), places.at(bars.indexOf(bar)));
                    QVERIFY2(bar->width() >= bar->sizeHint().width(), qPrintable(bar->objectName()));
                }
            }
        }
    }
}

// one widget per type, the text box highlighted, Run waits for the required (EDIT-PLUG-7)
void TestPlugins::test_dialog_widgets()
{
    const PluginEntry* vars = PluginRegistry::instance().find("vars");
    const PluginEntry* request = PluginRegistry::instance().find("request");
    QVERIFY(vars && request);
    QList<const PluginParameter*> params = vars->descriptor.actionParameters(*vars->descriptor.action("all"));
    params += request->descriptor.actionParameters(*request->descriptor.action("read"));
    PluginValues values = pluginDefaultValues(vars->descriptor, *vars->descriptor.action("all"),
                                              PluginDocumentPaths());
    PluginParameterDialog dlg("Variables - All", params, values, "Run");
    QVERIFY(qobject_cast<QCheckBox*>(dlg.editor("flag")));
    QSpinBox* count = qobject_cast<QSpinBox*>(dlg.editor("count"));
    QVERIFY(count);
    QCOMPARE(count->maximum(), 10);
    QCOMPARE(count->value(), 3);
    QVERIFY(qobject_cast<QComboBox*>(dlg.editor("mode")));
    QVERIFY(qobject_cast<QDoubleSpinBox*>(dlg.editor("ratio")));
    QLineEdit* key = qobject_cast<QLineEdit*>(dlg.editor("key"));
    QVERIFY(key && key->validator());
    QPlainTextEdit* prompt = qobject_cast<QPlainTextEdit*>(dlg.editor("prompt"));
    QVERIFY(prompt);
    QVERIFY(prompt->document()->findChild<CodeHighlighter*>());
    // the required prompt is empty
    QVERIFY(!dlg.acceptButton()->isEnabled());
    prompt->setPlainText("a traffic light");
    QVERIFY(dlg.acceptButton()->isEnabled());
    QCOMPARE(dlg.values().value("prompt"), QString("a traffic light"));
    QCOMPARE(dlg.values().value("count"), QString("3"));
    // Settings... saves with the required prompt empty, not with a half-typed key
    PluginParameterDialog settings("Variables - Settings", params, values, "Save", nullptr,
                                   QStringList(), false);
    QVERIFY(settings.acceptButton()->isEnabled());
    QLineEdit* half = qobject_cast<QLineEdit*>(settings.editor("key"));
    QVERIFY(half);
    half->setText("env:");
    QVERIFY(!settings.acceptButton()->isEnabled());
    half->setText("env:KEY");
    QVERIFY(settings.acceptButton()->isEnabled());
}

// the dialogs are as wide as their content, within the screen
void TestPlugins::test_dialog_widths()
{
    const PluginEntry* files = PluginRegistry::instance().find("files");
    QVERIFY(files);
    QList<const PluginParameter*> params = files->descriptor.actionParameters(*files->descriptor.action("make"));
    PluginValues values;
    // a path the screen holds is shown whole in its field
    QString path = "/home/user/light/generated/sources";
    values.insert("dir", path);
    PluginParameterDialog dlg("Files - Make", params, values, "Run");
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QLineEdit* dir = qobject_cast<QLineEdit*>(dlg.editor("dir"));
    QVERIFY(dir);
    QVERIFY(dir->width() > dir->fontMetrics().horizontalAdvance(path));
    // a longer one widens the dialog up to the screen share, not beyond it
    values.insert("dir", path + path + path);
    PluginParameterDialog wide("Files - Make", params, values, "Run");
    wide.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wide));
    QCOMPARE(wide.width(), pluginDialogWidth(&wide, INT_MAX));
    // pictures for review only
    QVERIFY(dlg.grab().save(PLUGIN_TEST_DIR "/../plugins-dialog.png"));

    PluginManagerDialog manager;
    manager.show();
    QVERIFY(QTest::qWaitForWindowExposed(&manager));
    QTreeWidget* list = manager.list();
    int columns = 0;
    for (int c = 0; c < list->columnCount(); c++) {
        int needed = 0;
        for (int i = 0; i < list->topLevelItemCount(); i++) {
            needed = qMax(needed, list->fontMetrics().horizontalAdvance(list->topLevelItem(i)->text(c)));
        }
        // the column shows its longest text
        QVERIFY2(list->header()->sectionSize(c) >= needed, qPrintable(QString::number(c)));
        columns += list->header()->sectionSize(c);
    }
    QVERIFY(manager.width() >= qMin(columns, pluginDialogWidth(&manager, INT_MAX)));
    QVERIFY(manager.grab().save(PLUGIN_TEST_DIR "/../plugins-manager.png"));
}

// an action without run parameters runs at once; the dock comes with the run (EDIT-PLUG-32)
void TestPlugins::test_click_runs_at_once()
{
    CyberiadaSMEditorWindow win;
    win.show();
    QVERIFY(!win.pluginDock()->isVisible());
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    win.slotPluginTriggered("echo", "say");
    QVERIFY(finished.wait(RUN_WAIT_MS) || finished.count() > 0);
    QVERIFY(win.pluginDock()->isVisible());
    QTRY_VERIFY(win.pluginDock()->output("echo")->toPlainText().contains("echo from main"));
    QVERIFY(win.pluginDock()->output("echo")->toPlainText().contains("echo to stderr"));
}

// a replace result is one undo step, its undo restores the document (EDIT-PLUG-12/13)
void TestPlugins::test_replace_undo()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    QString before = documentDump(win.getModel());
    PluginResult r = win.runPluginAndWait("edit", "rename", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY(r.changed);
    QUndoStack* stack = win.getModel()->undoStack();
    QCOMPARE(stack->count(), 1);
    QCOMPARE(stack->undoText(), QString("Plugin: Rename"));
    QVERIFY(documentDump(win.getModel()).contains("Renamed"));
    stack->undo();
    QCOMPARE(documentDump(win.getModel()), before);

    r = win.runPluginAndWait("edit", "same", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY(!r.changed);
    QCOMPARE(stack->count(), 1);
}

// a replace run locks its document only (EDIT-PLUG-21/22)
void TestPlugins::test_lock()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    CyberiadaSMEditorDocument* locked = win.currentDocument();
    PluginRunner* run = win.runPlugin("edit", "wait", PluginValues());
    QVERIFY(run);
    CyberiadaSMModel* model = locked->model();
    QVERIFY(model->isLocked() && model->readOnly());
    QVERIFY(!locked->view()->isInteractive());
    QVERIFY(!win.actionUndo->isEnabled());
    QModelIndex index = model->elementToIndex(model->idToElement("n0"));
    QVERIFY(!model->setData(index, "Changed"));
    // a second run on the document waits, another document runs
    QString error;
    QVERIFY(!win.runPlugin("echo", "say", PluginValues(), &error));
    QVERIFY(!error.isEmpty());
    CyberiadaSMEditorDocument* other = win.newDocument();
    PluginRunner* echo = win.runPlugin("echo", "say", PluginValues(), &error, other);
    QVERIFY2(echo, qPrintable(error));
    QCOMPARE(waitFor(win, echo).state, PluginResult::stateDone);

    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    QPushButton* cancel = win.pluginDock()->cancelButton(run);
    QVERIFY(cancel);
    cancel->click();
    QVERIFY(finished.wait(RUN_WAIT_MS));
    QVERIFY(!model->isLocked());
    QVERIFY(locked->view()->isInteractive());
    QVERIFY(model->setData(index, "Changed"));
}

// the result goes to the document the run started from (EDIT-PLUG-21)
void TestPlugins::test_result_to_starting_document()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    CyberiadaSMEditorDocument* start = win.currentDocument();
    PluginRunner* run = win.runPlugin("edit", "rename-late", PluginValues());
    QVERIFY(run);
    CyberiadaSMEditorDocument* other = win.newDocument();
    win.setCurrentDocument(other);
    PluginResult r = waitFor(win, run);
    QCOMPARE(r.state, PluginResult::stateDone);
    QCOMPARE(start->model()->undoStack()->count(), 1);
    QCOMPARE(other->model()->undoStack()->count(), 0);
    QCOMPARE(win.currentDocument(), other);
}

// a new document becomes the active modified untitled tab (EDIT-PLUG-14)
void TestPlugins::test_new_document_tab()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    CyberiadaSMEditorDocument* source = win.currentDocument();
    PluginResult r = win.runPluginAndWait("maker", "make", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QCOMPARE(win.documentCount(), 2);
    QVERIFY(win.currentDocument() != source);
    QVERIFY(!win.currentDocument()->hasFile());
    QVERIFY(!win.currentDocument()->isClean());
    QVERIFY(source->isClean());
}

// closing the tab cancels the run; the result is never applied (EDIT-PLUG-23)
void TestPlugins::test_close_cancels()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    win.newDocument();
    CyberiadaSMEditorDocument* doc = win.documentAt(0);
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    QVERIFY(win.runPlugin("edit", "wait", PluginValues(), nullptr, doc));
    QVERIFY(win.closeDocument(doc, true));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(win.documentCount(), 1);
}

// a read-only tab disables replace and refuses a late result (EDIT-PLUG-24)
void TestPlugins::test_inspection()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    QString before = documentDump(win.getModel());
    PluginRunner* run = win.runPlugin("edit", "rename-late", PluginValues());
    QVERIFY(run);
    win.setDocumentReadOnly(win.currentDocument(), true);
    PluginResult r = waitFor(win, run);
    QCOMPARE(r.state, PluginResult::stateFailed);
    QCOMPARE(documentDump(win.getModel()), before);
    QVERIFY(!win.pluginsMenu()->action("edit", "rename")->isEnabled());
    QVERIFY(win.pluginsMenu()->action("checker", "check")->isEnabled());
    QVERIFY(!win.runPlugin("edit", "rename", PluginValues()));

    // an inspection tab, whatever its flag
    win.setDocumentReadOnly(win.currentDocument(), false);
    QVERIFY(win.pluginsMenu()->action("edit", "rename")->isEnabled());
    QVERIFY(win.setDocumentMode(win.currentDocument(), MODE_INSPECTION));
    QCOMPARE(win.currentDocument()->mode(), QString(MODE_INSPECTION));
    QVERIFY(!win.pluginsMenu()->action("edit", "rename")->isEnabled());
    QVERIFY(win.pluginsMenu()->action("checker", "check")->isEnabled());
}

// a finding selects its element, an absent one has no link, both grey later (EDIT-PLUG-15)
void TestPlugins::test_diagnostics_click()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/choice.graphml"));
    PluginResult r = win.runPluginAndWait("checker", "check", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QTreeWidget* list = win.pluginDock()->diagnostics();
    QCOMPARE(list->topLevelItemCount(), 3);
    QTreeWidgetItem* linked = list->topLevelItem(0);
    QTreeWidgetItem* absent = list->topLevelItem(1);
    QVERIFY(absent->text(2).contains("(absent)"));
    QVERIFY(absent->data(2, Qt::UserRole).toString().isEmpty());
    emit list->itemClicked(linked, 0);
    QModelIndexList rows = win.SMView->selectionModel()->selectedRows();
    QCOMPARE(rows.size(), 1);
    const Cyberiada::Element* selected = win.getModel()->indexToElement(rows.first());
    QVERIFY(selected);
    QCOMPARE(QString::fromStdString(selected->get_id()), QString("nMeta"));
    // the document changes: the findings turn grey
    QModelIndex n = win.getModel()->elementToIndex(win.getModel()->idToElement("n1"));
    QVERIFY(win.getModel()->setData(n, "Changed"));
    QCOMPARE(linked->foreground(4).color(), QColor(Qt::gray));
}

// a document value is asked once per document and edited in Settings... (EDIT-PLUG-7/11)
void TestPlugins::test_document_values()
{
    QTemporaryDir dir;
    QString path = dir.filePath("light.graphml");
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", path));
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument(path));
    QString out = dir.filePath("out");
    int dialogs = 0;
    onModal([&dialogs, out](QWidget* w) {
        PluginParameterDialog* d = qobject_cast<PluginParameterDialog*>(w);
        if (!d) return;
        dialogs++;
        qobject_cast<QLineEdit*>(d->editor("dir"))->setText(out);
        d->accept();
    });
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    win.slotPluginTriggered("files", "make");
    QCOMPARE(dialogs, 1);
    QVERIFY(finished.wait(RUN_WAIT_MS) || finished.count() > 0);
    QVERIFY(QFile::exists(out + "/src/main.c"));
    // the value is kept for this document: the next click runs at once
    bool asked = false;
    PluginValues values = win.pluginValues(*PluginRegistry::instance().find("files"),
        PluginRegistry::instance().find("files")->descriptor.parameters.isEmpty() ?
        QList<const PluginParameter*>() :
        QList<const PluginParameter*>() << &PluginRegistry::instance().find("files")->descriptor.parameters.first(),
        win.currentDocument(), &asked);
    QVERIFY(!asked);
    QCOMPARE(values.value("dir"), out);
    QVERIFY(QSettings().childGroups().contains("plugins"));
}

// Settings... saves with a required document value left empty; the action asks for it
// when run (EDIT-PLUG-7)
void TestPlugins::test_settings_required()
{
    QTemporaryDir dir;
    QString path = dir.filePath("light.graphml");
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", path));
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument(path));
    bool enabled = false;
    onModal([&enabled](QWidget* w) {
        PluginParameterDialog* d = qobject_cast<PluginParameterDialog*>(w);
        if (!d) return;
        qobject_cast<QLineEdit*>(d->editor("dir"))->clear();
        enabled = d->acceptButton()->isEnabled();
        d->accept();
    });
    win.slotPluginSettings("files");
    QVERIFY(enabled);
    const PluginEntry* files = PluginRegistry::instance().find("files");
    QVERIFY(files);
    bool found = false;
    QCOMPARE(SettingsManager::instance().getPluginDocumentValue("files", pluginDocumentKey(path),
                                                                "dir", &found), QString());
    QVERIFY(found);
    bool asked = false;
    PluginValues values = win.pluginValues(*files,
        files->descriptor.actionParameters(*files->descriptor.action("make")),
        win.currentDocument(), &asked);
    QVERIFY(asked);
    QVERIFY(values.value("dir").isEmpty());
}

// a machine parameter: the list preset to the current machine, a stale stored name
// asked again, a document with one machine not asked (EDIT-PLUG-66)
void TestPlugins::test_machine_dialog()
{
    QTemporaryDir dir;
    QString path = dir.filePath("two.graphml");
    QVERIFY(QFile::copy("diagrams/two-sm-bordered.graphml", path));
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument(path));
    const PluginEntry* entry = PluginRegistry::instance().find("machines");
    QVERIFY(entry);
    QList<const PluginParameter*> params = entry->descriptor.actionParameters(*entry->descriptor.action("show"));
    // a selection in the second machine makes it current
    win.getScene()->clearSelection();
    QGraphicsItem* worker = win.getScene()->getMap().value("wS");
    QVERIFY(worker);
    worker->setSelected(true);
    QStringList listed;
    QString preset;
    onModal([&listed, &preset](QWidget* w) {
        PluginParameterDialog* d = qobject_cast<PluginParameterDialog*>(w);
        if (!d) return;
        QComboBox* combo = qobject_cast<QComboBox*>(d->editor("main"));
        if (!combo) return;
        for (int i = 0; i < combo->count(); i++) listed.append(combo->itemText(i));
        preset = combo->currentText();
        QVERIFY(combo->isEditable());
        combo->setCurrentText("Orchestrator");
        d->accept();
    });
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    win.slotPluginTriggered("machines", "show");
    QCOMPARE(listed, QStringList() << "Orchestrator" << "Worker");
    QCOMPARE(preset, QString("Worker"));
    QVERIFY(finished.wait(RUN_WAIT_MS) || finished.count() > 0);
    // the choice is kept for the document
    bool asked = true;
    PluginValues values = win.pluginValues(*entry, params, win.currentDocument(), &asked);
    QVERIFY(!asked);
    QCOMPARE(values.value("main"), QString("Orchestrator"));
    // a stored name of no machine is asked again, from the current machine
    SettingsManager::instance().setPluginDocumentValue("machines", pluginDocumentKey(path), "main", "Gone");
    values = win.pluginValues(*entry, params, win.currentDocument(), &asked);
    QVERIFY(asked);
    QCOMPARE(values.value("main"), QString("Worker"));

    // one machine: nothing to ask, the stale name replaced
    QString one = dir.filePath("one.graphml");
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", one));
    QVERIFY(win.openDocument(one));
    PluginDocumentFacts facts = win.currentDocument()->pluginFacts();
    QCOMPARE(facts.machineNames.size(), 1);
    values = win.pluginValues(*entry, params, win.currentDocument(), &asked);
    QVERIFY(!asked);
    QCOMPARE(values.value("main"), facts.machineNames.first());
    SettingsManager::instance().setPluginDocumentValue("machines", pluginDocumentKey(one), "main", "Gone");
    values = win.pluginValues(*entry, params, win.currentDocument(), &asked);
    QVERIFY(!asked);
    QCOMPARE(values.value("main"), facts.machineNames.first());
}

static QStringList actionTexts(const QMenu* menu)
{
    QStringList texts;
    for (const QAction* a: menu->actions()) texts.append(a->text());
    return texts;
}

static QTreeWidgetItem* managerRow(QTreeWidget* list, const QString& id)
{
    for (int i = 0; i < list->topLevelItemCount(); i++) {
        if (list->topLevelItem(i)->data(0, Qt::UserRole).toString() == id) return list->topLevelItem(i);
    }
    return nullptr;
}

// the assistant gets the tools of a plugin once it is allowed there, not by itself (EDIT-PLUG-72)
void TestPlugins::test_manager_tools()
{
    CyberiadaSMEditorWindow win;
    PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/tools");
    PluginRegistry::instance().scan();
    PluginManagerDialog dlg(&win);
    QTreeWidgetItem* tools = managerRow(dlg.list(), "tools");
    QVERIFY(tools && tools->childCount() == 1);
    QCOMPARE(tools->child(0)->checkState(0), Qt::Unchecked);
    QVERIFY(win.assistantPluginTools().isEmpty());
    tools->child(0)->setCheckState(0, Qt::Checked);
    const QList<LlmTool> given = win.assistantPluginTools();
    QStringList names;
    for (const LlmTool& t: given) names << t.name;
    QCOMPARE(names, QStringList() << "tools-simulate" << "tools-check" << "tools-broken");
    // the secret is not the model's
    QCOMPARE(given.first().parameters.value("properties").toObject().keys(), QStringList() << "document" << "events" << "steps");
    QVERIFY(SettingsManager::instance().getPluginEnabled("tools"));
    SettingsManager::instance().setPluginEnabled("tools", false);
    PluginRegistry::instance().scan();
    QVERIFY(win.assistantPluginTools().isEmpty());
    PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main");
    PluginRegistry::instance().scan();
}

// the switch of the plugin manager is kept and acts at once: a plugin switched off leaves
// the menu and the toolbars, the other toolbars stay where they are (EDIT-PLUG-30)
void TestPlugins::test_manager_switch()
{
    CyberiadaSMEditorWindow win;
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    PluginsMenu* pm = win.pluginsMenu();
    QToolBar* checker = pm->toolbar("checker");
    QVERIFY(checker && pm->toolbar("echo"));
    win.addToolBar(Qt::LeftToolBarArea, checker);
    PluginManagerDialog dlg(&win);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QTreeWidgetItem* echo = managerRow(dlg.list(), "echo");
    QVERIFY(echo);
    dlg.list()->setCurrentItem(echo);
    QScrollBar* scroll = dlg.list()->verticalScrollBar();
    scroll->setValue(scroll->maximum());
    int position = scroll->value();

    // greyed at once, gone with the scan after the click
    echo->setCheckState(0, Qt::Unchecked);
    QVERIFY(!SettingsManager::instance().getPluginEnabled("echo"));
    QAction* say = pm->action("echo", "say");
    QVERIFY(say && !say->isEnabled());
    QVERIFY(say->toolTip().contains("switched off"));
    QString label = say->text();
    QTRY_VERIFY(!pm->action("echo", "say"));
    QVERIFY(!actionTexts(pm->menu()).contains(label));
    QVERIFY(!pm->toolbar("echo"));
    QVERIFY(!actionTexts(pm->toolbarsMenu()).contains("Echo"));
    QCOMPARE(pm->toolbar("checker"), checker);
    QCOMPARE(win.toolBarArea(checker), Qt::LeftToolBarArea);
    QVERIFY(actionTexts(pm->toolbarsMenu()).contains("Checker"));
    // the list was filled again under the click: the row and the scroll stay
    echo = dlg.list()->currentItem();
    QVERIFY(echo && echo->data(0, Qt::UserRole).toString() == "echo");
    QCOMPARE(echo->checkState(0), Qt::Unchecked);
    QCOMPARE(dlg.list()->verticalScrollBar()->value(), position);

    // on again: back with its stored visibility, the last toolbar of the second row (EDIT-UI-11)
    echo->setCheckState(0, Qt::Checked);
    QTRY_VERIFY(pm->action("echo", "say"));
    QVERIFY(pm->action("echo", "say")->isEnabled());
    QToolBar* back = pm->toolbar("echo");
    QVERIFY(back);
    QTRY_VERIFY(back->isVisible());
    QCOMPARE(win.toolBarArea(back), Qt::TopToolBarArea);
    QTRY_VERIFY(back->y() > win.mainToolBar->y());
    for (QToolBar* tb: win.findChildren<QToolBar*>()) {
        if (tb == back || !tb->isVisible() || win.toolBarArea(tb) != Qt::TopToolBarArea) continue;
        QVERIFY2(tb->y() < back->y() || (tb->y() == back->y() && tb->geometry().right() < back->geometry().x()),
                 qPrintable(tb->objectName()));
    }
    QVERIFY(actionTexts(pm->toolbarsMenu()).contains("Echo"));
    QCOMPARE(pm->toolbar("checker"), checker);

    // Rescan rebuilds the same, the toolbars in their places
    dlg.rescan();
    QCOMPARE(pm->toolbar("checker"), checker);
    QCOMPARE(win.toolBarArea(checker), Qt::LeftToolBarArea);
    QCOMPARE(pm->toolbar("echo"), back);
    QVERIFY(pm->action("echo", "say")->isEnabled());
}

// an interpreter set in the Preferences counts at the next scan (EDIT-PLUG-31)
void TestPlugins::test_preferences_interpreter()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(!win.pluginsMenu()->action("interp", "run")->isEnabled());
    SettingsManager::instance().setInterpreterPath("cyb-test-helper", PLUGIN_HELPER);
    QVERIFY(win.pluginsMenu()->action("interp", "run")->isEnabled());
    SettingsManager::instance().setInterpreterPath("cyb-test-helper", QString());
    QVERIFY(!win.pluginsMenu()->action("interp", "run")->isEnabled());
}

// a secret reaches the plugin only (EDIT-PLUG-10)
void TestPlugins::test_secret_absent()
{
    qputenv("PLUGIN_TEST_SECRET", "s3cr3t");
    CyberiadaSMEditorWindow win;
    PluginValues values;
    values.insert("prompt", "a prompt");
    values.insert("key", "env:PLUGIN_TEST_SECRET");
    PluginResult r = win.runPluginAndWait("request", "read", values);
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY(r.stdoutText.contains("PLUGIN_TEST_KEY: ok"));
    QVERIFY(!r.stdoutText.contains("s3cr3t"));
    QVERIFY(!win.pluginDock()->output("request")->toPlainText().contains("s3cr3t"));
    const PluginEntry* request = PluginRegistry::instance().find("request");
    win.storePluginValues(*request, request->descriptor.actionParameters(*request->descriptor.action("read")),
                          win.currentDocument(), values);
    QSettings s;
    s.sync();
    QFile conf(s.fileName());
    QVERIFY(conf.open(QIODevice::ReadOnly));
    QVERIFY(!conf.readAll().contains("s3cr3t"));
    qunsetenv("PLUGIN_TEST_SECRET");
}

// a cwd: document action on an untitled document asks for a name (EDIT-PLUG-25)
void TestPlugins::test_untitled_save_cancel()
{
    CyberiadaSMEditorWindow win;
    onModal([](QWidget* w) { w->close(); });
    QString error;
    QVERIFY(!win.runPlugin("docdir", "look", PluginValues(), &error));
    QVERIFY(error.contains("not saved"));
}

// the log records a comment and goes on from the new document (EDIT-PLUG-29)
void TestPlugins::test_session_log()
{
    QTemporaryDir logRoot;
    qputenv("CYBERIADA_SESSION_LOG_DIR", logRoot.path().toUtf8());
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    GestureLog::instance().startSession(win.getModel());
    QString first = GestureLog::instance().sessionDir();
    PluginResult r = win.runPluginAndWait("edit", "rename", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QString second = GestureLog::instance().sessionDir();
    GestureLog::instance().endSession();
    qunsetenv("CYBERIADA_SESSION_LOG_DIR");
    QVERIFY(first != second);
    QFile f(QDir(first).filePath("session.script"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.readAll().contains("# plugin edit:rename"));
    QVERIFY(QFile::exists(QDir(second).filePath("start.graphml")));
}

// a picture of the window with the menu, the toolbars and the dock, for review only
void TestPlugins::test_window_grab()
{
    CyberiadaSMEditorWindow win;
    win.resize(1200, 800);
    win.show();
    QVERIFY(win.openDocument("diagrams/choice.graphml"));
    QCOMPARE(win.runPluginAndWait("checker", "check", PluginValues()).state, PluginResult::stateDone);
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::qWait(100);
    QVERIFY(win.grab().save(PLUGIN_TEST_DIR "/../plugins-window.png"));
}

// the plugin texts follow the language, the values and the run get it (EDIT-UI-4/PLUG-33)
void TestPlugins::test_translated_texts()
{
    PluginRegistry::instance().setLanguage("ru");
    CyberiadaSMEditorWindow win;
    QAction* all = win.pluginsMenu()->action("vars", "all");
    QVERIFY(all);
    QCOMPARE(all->text(), QString::fromUtf8("Все"));
    bool titled = false;
    for (QAction* a: win.pluginsMenu()->menu()->actions()) {
        if (a->menu() && a->text() == QString::fromUtf8("Переменные")) titled = true;
    }
    QVERIFY(titled);
    // an untranslated text stays as written
    QCOMPARE(win.pluginsMenu()->action("echo", "say")->text(), QString("Say"));

    const PluginEntry* vars = PluginRegistry::instance().find("vars");
    QList<const PluginParameter*> params = vars->descriptor.actionParameters(*vars->descriptor.action("all"));
    PluginValues values = pluginDefaultValues(vars->descriptor, *vars->descriptor.action("all"),
                                              PluginDocumentPaths());
    PluginParameterDialog dlg("vars", params, values, "Run");
    QComboBox* mode = qobject_cast<QComboBox*>(dlg.editor("mode"));
    QVERIFY(mode);
    QCOMPARE(mode->itemText(0), QString::fromUtf8("быстро"));
    mode->setCurrentIndex(1);
    QCOMPARE(dlg.values().value("mode"), QString("slow"));

    // the run and a ${language} default get the language
    const PluginAction& language = *vars->descriptor.action("language");
    PluginResult r = win.runPluginAndWait("vars", "language",
        pluginDefaultValues(vars->descriptor, language, PluginDocumentPaths()));
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY2(r.stdoutText.contains("arg1: ru\narg2: ru"), qPrintable(r.stdoutText));
    PluginRegistry::instance().setLanguage(QString());
    PluginRegistry::instance().scan();
}

// the declared platform language fills an absent one, one undo step (EDIT-PLUG-34)
void TestPlugins::test_meta_fill()
{
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    QVERIFY(win.getScene()->codeLanguageName().isEmpty());
    PluginResult r = win.runPluginAndWait("vars", "fill", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QCOMPARE(r.metaNotes.size(), 1);
    QCOMPARE(r.metaNotes.first().kind, PluginMetaNote::metaSet);
    // the highlighting and Edit > Language follow the new value
    QCOMPARE(win.getScene()->codeLanguageName(), QString("Python"));
    QVERIFY(r.stdoutText.contains("arg1: Python"));
    QUndoStack* stack = win.getModel()->undoStack();
    QCOMPARE(stack->count(), 1);
    stack->undo();
    QVERIFY(win.getScene()->codeLanguageName().isEmpty());

    // another name of the same language is no conflict
    QVERIFY(win.getModel()->setPlatformLanguage("python3"));
    int steps = stack->count();
    r = win.runPluginAndWait("vars", "fill", PluginValues());
    QCOMPARE(r.state, PluginResult::stateDone);
    QVERIFY(r.metaNotes.isEmpty());
    QCOMPARE(stack->count(), steps);
}

// the close button of a tab, on the side the style puts it
static QWidget* closeButton(QTabWidget* tabs, int index)
{
    QWidget* button = tabs->tabBar()->tabButton(index, QTabBar::RightSide);
    return button ? button : tabs->tabBar()->tabButton(index, QTabBar::LeftSide);
}

// an output tab per plugin, titled "<name> output", the run header names the document
// (EDIT-PLUG-17)
void TestPlugins::test_output_tabs()
{
    CyberiadaSMEditorWindow win;
    win.show();
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    QCOMPARE(win.runPluginAndWait("echo", "say", PluginValues()).state, PluginResult::stateDone);
    PluginValues values;
    values.insert("prompt", "a prompt");
    QCOMPARE(win.runPluginAndWait("request", "read", values).state, PluginResult::stateDone);

    PluginDock* dock = win.pluginDock();
    QTabWidget* tabs = dock->tabs();
    QCOMPARE(tabs->count(), 3);
    QCOMPARE(tabs->widget(0), static_cast<QWidget*>(dock->diagnostics()));
    QVERIFY(!closeButton(tabs, 0));
    int echo = tabs->indexOf(dock->output("echo"));
    int request = tabs->indexOf(dock->output("request"));
    QCOMPARE(tabs->tabText(echo), QString("Echo output"));
    QCOMPARE(tabs->tabText(request), QString("Request output"));
    QCOMPARE(tabs->tabToolTip(echo), QString("echo"));
    QVERIFY(closeButton(tabs, echo) && closeButton(tabs, request));
    // the last run's tab is current; each tab holds its own plugin's lines
    QCOMPARE(tabs->currentIndex(), request);
    QString text = dock->output("echo")->toPlainText();
    QVERIFY(text.startsWith("== Echo: "));
    QVERIFY(text.contains(" - hierarchy.graphml\n"));
    QVERIFY(text.contains("echo from main"));
    QVERIFY(!dock->output("request")->toPlainText().contains("echo from main"));
    // the rows of the finished runs and their room go with the next event loop
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::sendPostedEvents();
    QVERIFY(dock->grab().save(PLUGIN_TEST_DIR "/../plugins-dock.png"));
}

// new text scrolls the output to its tail, wherever the user clicked or scrolled, in a hidden
// tab too, and a resize keeps the tail in view; the user's selection stays (EDIT-PLUG-17)
void TestPlugins::test_output_follows_tail()
{
    CyberiadaSMEditorWindow win;
    win.resize(1200, 1000);
    win.show();
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    PluginDock* dock = win.pluginDock();
    QStringList lines;
    for (int i = 0; i < 200; i++) lines << QString("line %1").arg(i);
    // the first text comes with the dock still hidden
    QVERIFY(!dock->isVisible());
    dock->appendTool("checker", "Diagram checker", lines.join('\n'), false);
    QPlainTextEdit* text = dock->output("checker");
    QScrollBar* scroll = text->verticalScrollBar();
    QTRY_VERIFY(text->isVisible() && scroll->maximum() > 0);
    QTRY_COMPARE(scroll->value(), scroll->maximum());
    // room to shrink: the docks at the right leave a short window the dock at its least height
    QVERIFY(dock->height() > dock->minimumSizeHint().height());
    int shown = scroll->maximum();
    win.resizeDocks(QList<QDockWidget*>() << dock, QList<int>() << dock->height() / 2, Qt::Vertical);
    QTRY_VERIFY(scroll->maximum() > shown);
    QCOMPARE(scroll->value(), scroll->maximum());

    // a selection at the top, the view scrolled there
    scroll->setValue(0);
    QTest::mouseDClick(text->viewport(), Qt::LeftButton, Qt::NoModifier, text->cursorRect().center());
    QString selected = text->textCursor().selectedText();
    QVERIFY(!selected.isEmpty());
    QCOMPARE(scroll->value(), 0);
    dock->appendTool("checker", "Diagram checker", "one more", false);
    QTRY_COMPARE(scroll->value(), scroll->maximum());
    QCOMPARE(text->textCursor().selectedText(), selected);

    // the findings of a run cover its output
    scroll->setValue(0);
    QCOMPARE(win.runPluginAndWait("checker", "check", PluginValues()).state, PluginResult::stateDone);
    QCOMPARE(dock->tabs()->currentWidget(), static_cast<QWidget*>(dock->diagnostics()));
    dock->tabs()->setCurrentWidget(text);
    QTRY_VERIFY(text->isVisible());
    QTRY_COMPARE(scroll->value(), scroll->maximum());
}

// a closed tab drops its text and comes back empty with the next output (EDIT-PLUG-35)
void TestPlugins::test_output_tab_reopens()
{
    CyberiadaSMEditorWindow win;
    win.show();
    for (int i = 0; i < 2; i++) {
        QCOMPARE(win.runPluginAndWait("echo", "say", PluginValues()).state, PluginResult::stateDone);
    }
    PluginDock* dock = win.pluginDock();
    QCOMPARE(dock->output("echo")->toPlainText().count("== Echo: "), 2);
    QTabWidget* tabs = dock->tabs();
    QWidget* button = closeButton(tabs, tabs->indexOf(dock->output("echo")));
    QVERIFY(button);
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(!dock->output("echo"));
    QCOMPARE(tabs->count(), 1);

    QCOMPARE(win.runPluginAndWait("echo", "say", PluginValues()).state, PluginResult::stateDone);
    QVERIFY(dock->output("echo"));
    QCOMPARE(tabs->count(), 2);
    QString text = dock->output("echo")->toPlainText();
    QCOMPARE(text.count("== Echo: "), 1);
    QVERIFY(text.startsWith("== Echo: "));
    QVERIFY(text.contains("echo from main"));
}

// the menu of an output tab: Clear asks first, Save to File writes the text (EDIT-PLUG-35)
void TestPlugins::test_output_menu()
{
    CyberiadaSMEditorWindow win;
    win.show();
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    QCOMPARE(win.runPluginAndWait("echo", "say", PluginValues()).state, PluginResult::stateDone);
    PluginDock* dock = win.pluginDock();
    QVERIFY(!dock->createOutputMenu("request"));
    QScopedPointer<QMenu> menu(dock->createOutputMenu("echo"));
    QVERIFY(menu);
    QList<QAction*> actions = menu->actions();
    QVERIFY(actions.size() > 2);
    QAction* save = actions.at(actions.size() - 2);
    QAction* clear = actions.last();
    QCOMPARE(save->text(), QString("Save to File..."));
    QCOMPARE(clear->text(), QString("Clear..."));
    QVERIFY(save->isEnabled() && clear->isEnabled());

    // the save dialog proposes <plugin id>-output.txt in the document folder
    QString proposed;
    onModal([&proposed](QWidget* modal) {
        QFileDialog* dialog = qobject_cast<QFileDialog*>(modal);
        if (!dialog) return;
        proposed = dialog->selectedFiles().value(0);
        dialog->reject();
    });
    save->trigger();
    QCOMPARE(QFileInfo(proposed).fileName(), QString("echo-output.txt"));
    QCOMPARE(QFileInfo(proposed).absolutePath(), QFileInfo("diagrams/hierarchy.graphml").absolutePath());

    QTemporaryDir dir;
    QString path = dir.filePath("echo-output.txt");
    QString text = dock->output("echo")->toPlainText();
    QVERIFY(dock->saveOutput("echo", path));
    QFile file(path);
    // a text file: \r\n on Windows
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QCOMPARE(QString::fromUtf8(file.readAll()), text + "\n");
    QString error;
    QVERIFY(!dock->saveOutput("echo", dir.filePath("absent/echo-output.txt"), &error));
    QVERIFY(error.contains("absent"));

    // No keeps the text, Yes clears it
    onModal([](QWidget* modal) {
        QMessageBox* box = qobject_cast<QMessageBox*>(modal);
        if (box) box->button(QMessageBox::No)->click();
    });
    clear->trigger();
    QCOMPARE(dock->output("echo")->toPlainText(), text);
    onModal([](QWidget* modal) {
        QMessageBox* box = qobject_cast<QMessageBox*>(modal);
        if (box) box->button(QMessageBox::Yes)->click();
    });
    clear->trigger();
    QVERIFY(dock->output("echo")->toPlainText().isEmpty());
}

// the when tokens follow the document: an edit greys out a saved action, an undo
// back to the saved state brings it back, a later edit refreshes the content tokens;
// the plugin manager lists the actions off by their requires (EDIT-PLUG-50..54)
void TestPlugins::test_conditions()
{
    // the conditions set for this case only
    struct Restore {
        ~Restore() {
            PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main");
            PluginRegistry::instance().scan();
        }
    } restore;
    qunsetenv("CYBERIADA_TEST_TOKEN");
    PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/conditions");
    PluginRegistry::instance().scan();
    QTemporaryDir dir;
    QString path = dir.filePath("hierarchy.graphml");
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", path));
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument(path));
    PluginsMenu* pm = win.pluginsMenu();
    QAction* saved = pm->action("actions", "saved");
    QAction* fa = pm->action("actions", "fa");
    QAction* selection = pm->action("actions", "selection");
    QAction* tool = pm->action("actions", "tool");
    QVERIFY(saved && fa && selection && tool);
    QVERIFY(saved->isEnabled());
    // the state machine selected on open is in ${selection}
    QVERIFY(selection->isEnabled());
    QVERIFY(pm->action("actions", "sm")->isEnabled());
    QVERIFY(pm->action("actions", "python-fill")->isEnabled());
    QVERIFY(!pm->action("actions", "python")->isEnabled());
    QVERIFY(!pm->action("actions", "future")->isEnabled());
    QCOMPARE(pm->action("actions", "future")->toolTip(), QString("the condition 'future-token' needs a newer editor"));
    QVERIFY(!fa->isEnabled());
    QCOMPARE(fa->toolTip(), QString("Open a finite automaton"));
    QVERIFY(!tool->isEnabled());
    QCOMPARE(tool->toolTip(), QString("the program 'no-such-tool' is not found"));
    QVERIFY(pm->action("actions", "helper")->isEnabled());
    QVERIFY(!pm->action("chain", "run")->isEnabled());
    QCOMPARE(pm->action("chain", "run")->toolTip(), QString("the plugin 'needs-disabled' is unavailable"));

    QModelIndex n = win.getModel()->elementToIndex(win.getModel()->idToElement("n1"));
    QVERIFY(win.getModel()->setData(n, "Changed"));
    QVERIFY(!saved->isEnabled());
    QCOMPARE(saved->toolTip(), QString("the document is not saved"));
    QVERIFY(!win.runPlugin("actions", "saved", PluginValues()));
    win.getModel()->undoStack()->undo();
    QVERIFY(saved->isEnabled());

    // a second edit of a modified document refreshes the content tokens; the undo
    // rebuilt the indexes
    n = win.getModel()->elementToIndex(win.getModel()->idToElement("n1"));
    QVERIFY(win.getModel()->setData(n, "Changed"));
    QAction* python = pm->action("actions", "python");
    QVERIFY(!python->isEnabled());
    QVERIFY(win.getModel()->setPlatformLanguage("Python"));
    QVERIFY(python->isEnabled());
    QVERIFY(pm->action("actions", "not-fa")->isEnabled());

    win.getScene()->clearSelection();
    QVERIFY(!selection->isEnabled());
    QCOMPARE(selection->toolTip(), QString("nothing is selected"));
    QGraphicsItem* item = win.getScene()->getMap().value("n1");
    QVERIFY(item);
    item->setSelected(true);
    QVERIFY(selection->isEnabled());

    PluginManagerDialog manager(&win);
    QTreeWidgetItem* actions = nullptr;
    for (int i = 0; i < manager.list()->topLevelItemCount(); i++) {
        QTreeWidgetItem* item = manager.list()->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toString() == "actions") actions = item;
    }
    QVERIFY(actions);
    QStringList rows;
    for (int i = 0; i < actions->childCount(); i++) {
        rows << actions->child(i)->text(0) + " " + actions->child(i)->text(2);
    }
    QCOMPARE(rows, QStringList()
             << "Tool unavailable: the program 'no-such-tool' is not found"
             << "Variable unavailable: the environment variable 'CYBERIADA_TEST_TOKEN' is not set"
             << "Newer unavailable: the requirement 'licence' needs a newer editor"
             << "Too old unavailable: the plugin 'actions' is older than 9");
}

// the git token follows the file: a Save As into a work tree, a .git made after
// the open counted at the next save and at a scan (EDIT-PLUG-55)
void TestPlugins::test_git_refresh()
{
    struct Restore {
        ~Restore() {
            PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main");
            PluginRegistry::instance().scan();
        }
    } restore;
    PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/git");
    PluginRegistry::instance().scan();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir root(dir.path());
    if (PluginConditions::readGit(root.filePath("probe.graphml"))) {
        QSKIP("the temporary directory is inside a git work tree");
    }
    QString path = root.filePath("hierarchy.graphml");
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", path));
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument(path));
    QAction* in = win.pluginsMenu()->action("git", "in");
    QVERIFY(in);
    QVERIFY(!in->isEnabled());
    QCOMPARE(in->toolTip(), QString("the document is not in a git repository"));

    // a Save As of the unmodified document into a work tree
    QVERIFY(root.mkpath("repo/.git"));
    QString error;
    QVERIFY(win.currentDocument()->saveAs(root.filePath("repo/hierarchy.graphml"), Cyberiada::formatCyberiada10,
                                          false, false, false, false, false, &error));
    QVERIFY(in->isEnabled());

    // a .git made after the open: kept for the path until the save
    QString second = root.filePath("second/hierarchy.graphml");
    QVERIFY(root.mkpath("second"));
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", second));
    QVERIFY(win.openDocument(second));
    QVERIFY(!in->isEnabled());
    QVERIFY(root.mkpath("second/.git"));
    QModelIndex n = win.getModel()->elementToIndex(win.getModel()->idToElement("n1"));
    QVERIFY(win.getModel()->setData(n, "Changed"));
    QVERIFY(!in->isEnabled());
    QVERIFY(win.currentDocument()->save(&error));
    QVERIFY(in->isEnabled());

    // and until a scan
    QString third = root.filePath("third/hierarchy.graphml");
    QVERIFY(root.mkpath("third"));
    QVERIFY(QFile::copy("diagrams/hierarchy.graphml", third));
    QVERIFY(win.openDocument(third));
    QVERIFY(!in->isEnabled());
    QVERIFY(root.mkpath("third/.git"));
    PluginRegistry::instance().scan();
    QVERIFY(win.pluginsMenu()->action("git", "in")->isEnabled());
}

#include "l4_runner.h"
L4_TEST_MAIN("plugins", TestPlugins)
// the session test plugins beside the main ones, for one test
struct SessionPlugins {
    SessionPlugins()
    {
        PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main"
                                                               << PLUGIN_TEST_DIR "/session");
        PluginRegistry::instance().scan();
    }
    ~SessionPlugins()
    {
        PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main");
        PluginRegistry::instance().scan();
    }
};

static CyberiadaSMEditorAbstractItem* sceneItem(CyberiadaSMEditorDocument* doc, const char* id)
{
    return dynamic_cast<CyberiadaSMEditorAbstractItem*>(doc->scene()->getMap().value(id, nullptr));
}

static QAction* menuEntry(QMenu* menu, const QString& text)
{
    for (QAction* a: menu->actions()) {
        if (a->text() == text) return a;
    }
    return nullptr;
}

// a session: the marks, the lock with the view interactive, the controls, the tab,
// the Session menu, the export without marks, Stop (EDIT-PLUG-36..46)
void TestPlugins::test_session_window()
{
    SessionPlugins plugins;
    CyberiadaSMEditorWindow win;
    // the one-shot action a session replaces leaves the menu (EDIT-PLUG-36)
    QVERIFY(!win.pluginsMenu()->action("stepper", "run"));
    QVERIFY(win.pluginsMenu()->action("stepper", "step"));
    QVERIFY(win.openDocument("diagrams/lift.graphml"));
    CyberiadaSMEditorDocument* doc = win.currentDocument();
    QAction* step = menuEntry(win.pluginSessionMenu(), "Step");
    QVERIFY(step && !step->isEnabled());
    PluginRunner* run = win.runPlugin("stepper", "step", PluginValues());
    QVERIFY(run && run->session());
    PluginSession* session = run->session();
    QTRY_VERIFY_WITH_TIMEOUT(session->stateCount() > 0, RUN_WAIT_MS);
    // the marks, apart from the selection (EDIT-PLUG-40)
    QTRY_COMPARE_WITH_TIMEOUT(doc->scene()->runActive(), QStringList() << "idle", RUN_WAIT_MS);
    QCOMPARE(sceneItem(doc, "idle")->runMark(), CyberiadaSMEditorAbstractItem::runMarkActive);
    QCOMPARE(sceneItem(doc, "t0")->runMark(), CyberiadaSMEditorAbstractItem::runMarkFired);
    QCOMPARE(sceneItem(doc, "doors")->runMark(), CyberiadaSMEditorAbstractItem::runMarkNone);
    // the lock keeps the view: select, but no edits (EDIT-PLUG-41)
    QVERIFY(doc->model()->isLocked());
    QVERIFY(doc->view()->isInteractive());
    QVERIFY(!sceneItem(doc, "idle")->isEditable());
    QVERIFY(!win.actionUndo->isEnabled());
    QModelIndex index = doc->model()->elementToIndex(doc->model()->idToElement("idle"));
    QVERIFY(!doc->model()->setData(index, "Changed"));
    // the controls follow the model and the status (EDIT-PLUG-39, EDIT-PLUG-46)
    PluginSessionControls* controls = win.pluginDock()->sessionControls(run);
    QVERIFY(controls);
    QVERIFY(controls->stepButton()->isEnabled());
    QVERIFY(step->isEnabled());
    QVERIFY(menuEntry(win.pluginSessionMenu(), "Load Stream...")->isEnabled());
    QVERIFY(!menuEntry(win.pluginSessionMenu(), "Pause")->isEnabled());
    // the session tab (EDIT-PLUG-42)
    PluginSessionTab* tab = win.pluginDock()->sessionTab(run);
    QVERIFY(tab);
    QTabWidget* tabs = win.pluginDock()->tabs();
    QCOMPARE(tabs->tabText(tabs->indexOf(tab)), QString("lift.graphml session"));
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget*>(tab));
    // an event from the line, a step from the menu (EDIT-PLUG-44)
    tab->eventLine()->setEditText("CALL_UP floor=3");
    QTest::keyClick(tab->eventLine()->lineEdit(), Qt::Key_Return);
    step->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(doc->scene()->runActive(), QStringList() << "moving" << "up", RUN_WAIT_MS);
    QTRY_COMPARE_WITH_TIMEOUT(tab->historyList()->topLevelItemCount(), 1, RUN_WAIT_MS);
    QTreeWidgetItem* row = tab->historyList()->topLevelItem(0);
    QCOMPARE(row->text(1), QString("CALL_UP floor=3"));
    QCOMPARE(row->text(4), QString("Idle -> MovingUp"));
    // a click on the row selects the fired transition in the locked document
    emit tab->historyList()->itemClicked(row, 4);
    QVERIFY(sceneItem(doc, "t1")->isSelected());
    // a running session keeps its tab
    tabs->tabCloseRequested(tabs->indexOf(tab));
    QVERIFY(tabs->indexOf(tab) >= 0);
    // the export draws no marks and leaves them on the canvas (EDIT-PLUG-40)
    QTemporaryDir dir;
    QString svg = dir.filePath("lift.svg");
    QString error;
    QVERIFY2(renderScene(doc->scene(), svg, &error, 96, QString()), qPrintable(error));
    QFile image(svg);
    QVERIFY(image.open(QIODevice::ReadOnly));
    QVERIFY(!image.readAll().contains(QByteArray(RUN_ACTIVE_COLOR)));
    QCOMPARE(doc->scene()->runActive(), QStringList() << "moving" << "up");
    // Stop: the marks and the lock go with the session (EDIT-PLUG-45)
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    win.pluginDock()->cancelButton(run)->click();
    QVERIFY(finished.wait(RUN_WAIT_MS));
    QVERIFY(doc->scene()->runActive().isEmpty());
    QCOMPARE(sceneItem(doc, "moving")->runMark(), CyberiadaSMEditorAbstractItem::runMarkNone);
    QVERIFY(!doc->model()->isLocked());
    QVERIFY(!step->isEnabled());
    // the tab stays with its history, and closes now
    QCOMPARE(tab->historyList()->topLevelItemCount(), 1);
    tabs->tabCloseRequested(tabs->indexOf(tab));
    QCOMPARE(tabs->indexOf(tab), -1);
}

// the questions of a session in the answer bar, the findings it sends; the plugin
// ends the session itself (EDIT-PLUG-43, EDIT-PLUG-49)
void TestPlugins::test_session_questions()
{
    SessionPlugins plugins;
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/lift.graphml"));
    PluginRunner* run = win.runPlugin("asker", "run", PluginValues());
    QVERIFY(run && run->session());
    PluginSession* session = run->session();
    PluginSessionControls* controls = win.pluginDock()->sessionControls(run);
    QTRY_VERIFY_WITH_TIMEOUT(!controls->answerBar()->isHidden(), RUN_WAIT_MS);
    QCOMPARE(session->questions().size(), 1);
    // the choices are buttons; the answer line answers too
    QList<QPushButton*> buttons = controls->answerBar()->findChildren<QPushButton*>();
    QStringList texts;
    for (QPushButton* b: buttons) texts << b->text();
    QVERIFY(texts.contains("yes") && texts.contains("no") && texts.contains("Decline"));
    controls->answerEdit()->setText("yes");
    QTest::keyClick(controls->answerEdit(), Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(win.pluginDock()->diagnostics()->topLevelItemCount(), 1, RUN_WAIT_MS);
    QTRY_COMPARE_WITH_TIMEOUT(session->questions().size(), 1, RUN_WAIT_MS);
    QCOMPARE(session->questions().first().text, QString("Why?"));
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    for (QPushButton* b: controls->answerBar()->findChildren<QPushButton*>()) {
        if (b->text() == "Decline") b->click();
    }
    QVERIFY(finished.wait(RUN_WAIT_MS));
    QCOMPARE(finished.first().first().value<PluginRunner*>()->result().state, PluginResult::stateDone);
}

// a window closed with a session running stops it first (EDIT-PLUG-45)
void TestPlugins::test_session_teardown()
{
    SessionPlugins plugins;
    CyberiadaSMEditorWindow* win = new CyberiadaSMEditorWindow();
    QVERIFY(win->openDocument("diagrams/lift.graphml"));
    PluginRunner* run = win->runPlugin("stepper", "step", PluginValues());
    QVERIFY(run && run->session());
    QTRY_VERIFY_WITH_TIMEOUT(run->session()->stateCount() > 0, RUN_WAIT_MS);
    delete win;
}

// a picture of a session for the review: the marks, the controls, the history
void TestPlugins::test_session_grab()
{
    SessionPlugins plugins;
    CyberiadaSMEditorWindow win;
    win.resize(1200, 800);
    win.show();
    // the lift has no geometry of its own: laid out for the picture
    QVERIFY(win.openDocument("diagrams/lift.graphml", nullptr, true));
    PluginRunner* run = win.runPlugin("stepper", "step", PluginValues());
    QVERIFY(run && run->session());
    QTRY_VERIFY_WITH_TIMEOUT(run->session()->stateCount() > 0, RUN_WAIT_MS);
    run->session()->post("CALL_UP floor=3");
    run->session()->step();
    QTRY_COMPARE_WITH_TIMEOUT(win.currentDocument()->scene()->runActive(), QStringList() << "moving" << "up",
                              RUN_WAIT_MS);
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::qWait(200);
    QVERIFY(win.grab().save(PLUGIN_TEST_DIR "/../plugins-session.png"));
    run->session()->stop();
}

namespace {

// the plugins of plugins/llm and no profile for one test
class LlmPlugins {
public:
    LlmPlugins()
    {
        PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/llm");
        PluginRegistry::instance().scan();
        QSettings().remove("models");
    }
    ~LlmPlugins()
    {
        PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/main");
        PluginRegistry::instance().scan();
        QSettings().remove("models");
    }
};

LlmProfile localProfile(const QString& name)
{
    LlmProfile p;
    p.name = name;
    p.model = name + "-model";
    p.url = "http://localhost:8080/v1";
    return p;
}

} // namespace

// one list in place of the server, the model and the key; the choice is kept, the own
// values of the plugin stay (EDIT-LLM-21/25)
void TestPlugins::test_model_dialog()
{
    LlmPlugins plugins;
    SettingsManager::instance().setPluginValue("ask", "name", "my-model");
    CyberiadaSMEditorWindow win;
    QVERIFY(win.openDocument("diagrams/hierarchy.graphml"));
    int dialogs = 0;
    onModal([&dialogs](QWidget* w) {
        PluginParameterDialog* d = qobject_cast<PluginParameterDialog*>(w);
        if (!d || !d->modelBox()) return;
        dialogs++;
        // the first profile is made from the values of the plugin
        QCOMPARE(d->modelBox()->count(), 1);
        QCOMPARE(d->modelBox()->currentText(), QString("my-model (default)"));
        QVERIFY(d->editor("question"));
        for (const char* id: {"name", "server", "protocol", "key"}) QVERIFY(!d->editor(id));
        QVERIFY(d->acceptButton()->isEnabled());
        // Models... adds one, an interpreter set there scans the plugins anew
        onModal([](QWidget* page) {
            PreferencesDialog* preferences = qobject_cast<PreferencesDialog*>(page);
            if (!preferences) return;
            LlmProfiles& profiles = LlmProfiles::instance();
            preferences->accept();
            profiles.store(profiles.list() << localProfile("local"), profiles.defaultName());
            SettingsManager::instance().setInterpreterPath("some", "/bin/some");
        });
        d->findChild<QPushButton*>("modelsButton")->click();
        QCOMPARE(d->modelBox()->count(), 2);
        d->modelBox()->setCurrentIndex(1);
        QVERIFY(d->grab().save(PLUGIN_TEST_DIR "/../plugins-model.png"));
        d->accept();
    });
    QSignalSpy finished(&win, &CyberiadaSMEditorWindow::pluginRunFinished);
    win.slotPluginTriggered("ask", "send");
    QCOMPARE(dialogs, 1);
    QVERIFY(finished.wait(RUN_WAIT_MS) || finished.count() > 0);
    const QString output = win.pluginDock()->output("ask")->toPlainText();
    QVERIFY2(output.contains("\"profile\": \"local\""), qPrintable(output));
    QVERIFY(output.contains("\"name\": \"local-model\""));
    QCOMPARE(LlmProfiles::instance().choice("ask"), QString("local"));
    bool found = false;
    QCOMPARE(SettingsManager::instance().getPluginValue("ask", "name", &found), QString("my-model"));
}

// a profile the plugin cannot take: the dialog tells why and waits
void TestPlugins::test_model_unfit()
{
    LlmPlugins plugins;
    LlmProfile other = localProfile("other");
    other.protocol = "messages";
    LlmProfile empty = localProfile("empty");
    empty.model.clear();
    LlmProfiles::instance().store(QList<LlmProfile>() << localProfile("local") << other << empty, "local");
    CyberiadaSMEditorWindow win;
    const PluginDescriptor& ask = PluginRegistry::instance().find("ask")->descriptor;
    QList<const PluginParameter*> parameters = ask.actionParameters(*ask.action("send"));
    PluginParameterDialog dlg("Ask", parameters, win.pluginValues(*PluginRegistry::instance().find("ask"), parameters,
                              nullptr), "Run", nullptr, QStringList(), true, win.pluginModels(ask));
    QLabel* note = dlg.findChild<QLabel*>("modelNote");
    QVERIFY(note && note->isHidden() && dlg.acceptButton()->isEnabled());
    dlg.modelBox()->setCurrentIndex(1);
    QVERIFY(!dlg.acceptButton()->isEnabled());
    QVERIFY(!note->isHidden() && note->text().contains("messages"));
    dlg.modelBox()->setCurrentIndex(2);
    QVERIFY(!dlg.acceptButton()->isEnabled() && !note->isHidden());
    // no profile: the parameters of the plugin as before
    LlmProfiles::instance().store(QList<LlmProfile>(), QString());
    PluginParameterDialog own("Ask", parameters, PluginValues(), "Run", nullptr, QStringList(), true,
                              win.pluginModels(ask));
    QVERIFY(!own.modelBox() && own.editor("server") && own.editor("key"));
}

// Preferences > Models: add, rename, the default, delete; Reset keeps them (EDIT-LLM-1)
void TestPlugins::test_models_page()
{
    LlmPlugins plugins;
    LlmProfiles& profiles = LlmProfiles::instance();
    profiles.store(QList<LlmProfile>() << localProfile("first") << localProfile("second"), "first");
    profiles.setChoice("ask", "second");
    PreferencesDialog dialog;
    dialog.showModels();
    ModelsPage* page = dialog.modelsPage();
    QListWidget* list = page->findChild<QListWidget*>("modelsList");
    QLineEdit* name = page->findChild<QLineEdit*>("modelNameEdit");
    QLineEdit* key = page->findChild<QLineEdit*>("modelKeyEdit");
    QLabel* note = page->findChild<QLabel*>("modelKeyNote");
    QVERIFY(list && name && key && note);
    QCOMPARE(list->count(), 2);
    QCOMPARE(list->item(0)->text(), QString("first (default)"));
    // the name typed letter by letter, the list follows
    list->setCurrentRow(1);
    name->clear();
    QTest::keyClicks(name, "renamed");
    QCOMPARE(list->item(1)->text(), QString("renamed"));
    QCOMPARE(list->currentRow(), 1);
    page->findChild<QPushButton*>("modelDefaultButton")->click();
    QCOMPARE(list->item(1)->text(), QString("renamed (default)"));
    // a key cannot be typed, its reference can
    QTest::keyClicks(key, "sk-1");
    QVERIFY(key->text().isEmpty());
    qputenv("PLUGIN_TEST_SECRET", "s3cr3t");
    QTest::keyClicks(key, "env:PLUGIN_TEST_SECRET");
    QCOMPARE(note->text(), QString("the variable is set"));
    qunsetenv("PLUGIN_TEST_SECRET");
    page->findChild<QPushButton*>("modelAddButton")->click();
    QCOMPARE(list->count(), 3);
    dialog.resize(760, 480);
    list->setCurrentRow(1);
    page->findChild<QToolButton*>("modelLimitsButton")->setChecked(true);
    QComboBox* language = page->findChild<QComboBox*>("modelInstructionsBox");
    page->findChild<QSpinBox*>("modelContextBox")->setValue(65536);
    language->setCurrentIndex(language->findData("ru"));
    QVERIFY(dialog.grab().save(PLUGIN_TEST_DIR "/../models-page.png"));
    // nothing is stored before OK or Apply
    QCOMPARE(profiles.list().size(), 2);
    list->setCurrentRow(0);
    page->findChild<QPushButton*>("modelDeleteButton")->click();
    page->apply();
    QCOMPARE(profiles.list().size(), 2);
    QCOMPARE(profiles.defaultName(), QString("renamed"));
    QCOMPARE(profiles.choice("ask"), QString("renamed"));
    QCOMPARE(profiles.list().first().key, QString("env:PLUGIN_TEST_SECRET"));
    QCOMPARE(profiles.list().first().contextSize, 65536);
    QCOMPARE(profiles.list().first().instructions, QString("ru"));
    QVERIFY(QMetaObject::invokeMethod(&dialog, "slotResetSettings"));
    QCOMPARE(profiles.list().size(), 2);
}

#include "l4-plugins.moc"
