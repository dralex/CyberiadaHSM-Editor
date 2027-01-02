/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The projects: CYBERIADA.md, the Project dock and menu, New Project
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
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>

#include <cyberiada/cyberiadamlpp.h>

#include "smeditor_window.h"
#include "arch_edit.h"
#include "code_editor.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_document.h"
#include "cyberiadasm_model.h"
#include "dialogs/new_project_dialog.h"
#include "element_library.h"
#include "git_process.h"
#include "project_maker.h"
#include "project_model.h"
#include "project_service.h"
#include "project_view.h"
#include "settings_manager.h"

static const int WAIT_MS = 10000;
static const char* const BOARD = "arduino-uno-r3";

// the projects (EDIT-PROJ-1..5, docs/PROJECT.md): CYBERIADA.md read, the Project dock and menu,
// Open Project and New Project
class TestProject: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_entries();
	void test_outside();
	void test_service();
	void test_dock();
	void test_markers();
	void test_open_entry();
	void test_menu();
	void test_open_project();
	void test_maker();
	void test_maker_parts();
	void test_maker_problems();
	void test_maker_failure();
	void test_new_project();
	void test_new_dialog();
	void test_renamed_ports();

private:
	// what the next message box asks; answered with the button
	static void answer(QString* told, QMessageBox::StandardButton button);
	void write(const QString& path, const QByteArray& bytes);
	QByteArray read(const QString& path);
	// a project of an architecture, a program, a missing page and an ordinary link
	QString makeProject(const QString& name);
	static QStringList rows(QTreeWidget* tree);
	static QTreeWidgetItem* row(QTreeWidget* tree, const QString& title);
	static QStringList files(const QString& folder);

	QTemporaryDir home;
};

void TestProject::initTestCase()
{
	QVERIFY(home.isValid());
	qputenv("HOME", home.path().toUtf8());
	qputenv("XDG_CONFIG_HOME", home.filePath(".config").toUtf8());
	qputenv("GIT_CONFIG_NOSYSTEM", "1");
	qputenv("GIT_CEILING_DIRECTORIES", home.path().toUtf8());
	SettingsManager::instance().setGitEnabled(true);
	SettingsManager::instance().setGitProgram(QString());
	SettingsManager::instance().setShowProject(true);
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	QVERIFY(ElementLibrary::instance().definition(BOARD));
}

void TestProject::write(const QString& path, const QByteArray& bytes)
{
	QDir().mkpath(QFileInfo(path).absolutePath());
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write(bytes);
}

QByteArray TestProject::read(const QString& path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("cannot read ") + path.toUtf8();
}

QString TestProject::makeProject(const QString& name)
{
	QString folder = QDir(QFileInfo(home.path()).canonicalFilePath()).filePath(name);
	QDir().mkpath(folder);
	for (const char* file : {"box-arch.graphml", "box.graphml", "data.json"}) {
		QString copy = QDir(folder).filePath(file);
		QFile::copy(QString("projects/findings/") + file, copy);
		QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
	}
	write(QDir(folder).filePath("notes.md"), "# Notes\n");
	write(QDir(folder).filePath(PROJECT_FILE),
	      "# The box\n\n"
	      "* [The parts](box-arch.graphml \"architecture\") - the keys\n"
	      "* [The game & more](box.graphml \"program\")\n"
	      "* [The laws](docs/laws.md \"ontology\")\n"
	      "* [The notes](notes.md)\n");
	return folder;
}

// the rows of the dock: the groups and their entries, each with its marker
QStringList TestProject::rows(QTreeWidget* tree)
{
	QStringList list;
	for (int g = 0; g < tree->topLevelItemCount(); g++) {
		QTreeWidgetItem* group = tree->topLevelItem(g);
		list << group->text(ProjectView::columnTitle);
		for (int i = 0; i < group->childCount(); i++) {
			QString marker = group->child(i)->text(ProjectView::columnMarker);
			list << "- " + group->child(i)->text(ProjectView::columnTitle) + (marker.isEmpty() ? marker : ": " + marker);
		}
	}
	return list;
}

QTreeWidgetItem* TestProject::row(QTreeWidget* tree, const QString& title)
{
	QList<QTreeWidgetItem*> found = tree->findItems(title, Qt::MatchExactly | Qt::MatchRecursive);
	for (QTreeWidgetItem* item : found) if (item->parent()) return item;
	return nullptr;
}

QStringList TestProject::files(const QString& folder)
{
	QStringList list;
	QDirIterator it(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
	while (it.hasNext()) {
		QString file = QDir(folder).relativeFilePath(it.next());
		if (!file.startsWith(".git/")) list << file;
	}
	list.sort();
	return list;
}

// EDIT-PROJ-1: the entries by the roles, the text of an item as its description
void TestProject::test_entries()
{
	QString folder = makeProject("entries");
	ProjectModel project = ProjectModel::read(folder);
	QVERIFY(project.isValid());
	QCOMPARE(project.title(), QString("The box"));
	QCOMPARE(project.folder(), folder);
	QCOMPARE(project.entries().size(), 3);
	const ProjectEntry parts = project.entries().first();
	QCOMPARE(parts.role, ProjectRole::architecture);
	QCOMPARE(parts.title, QString("The parts"));
	QCOMPARE(parts.description, QString("the keys"));
	QCOMPARE(parts.file, QDir(folder).filePath("box-arch.graphml"));
	QVERIFY(!parts.missing);
	QCOMPARE(project.entries(ProjectRole::ontology).size(), 1);
	QVERIFY(project.entries(ProjectRole::ontology).first().missing);
	QCOMPARE(project.findings().size(), 1);
	QCOMPARE(project.findings().first().rule, QString("PROJ-2"));
	// without a heading the folder gives the title; no file, no project
	QCOMPARE(ProjectModel::parse("a text\n", folder).title(), QString("entries"));
	QVERIFY(!ProjectModel::read(home.path()).isValid());
}

// PROJ-4: a file shared by the projects of one work tree is right, one outside of it is not
void TestProject::test_outside()
{
	QString course = QDir(QFileInfo(home.path()).canonicalFilePath()).filePath("course");
	QString folder = QDir(course).filePath("first");
	write(QDir(course).filePath("shared/laws.md"), "# The laws\n");
	const QString text = "[The laws](../shared/laws.md \"ontology\")\n";
	write(QDir(folder).filePath(PROJECT_FILE), text.toUtf8());
	ProjectModel alone = ProjectModel::read(folder);
	QCOMPARE(alone.findings().size(), 1);
	QCOMPARE(alone.findings().first().rule, QString("PROJ-4"));
	QDir().mkpath(QDir(course).filePath(".git"));
	ProjectModel inside = ProjectModel::read(folder);
	QCOMPARE(inside.findings().size(), 0);
	QCOMPARE(inside.entries().first().file, QDir(course).filePath("shared/laws.md"));
}

// EDIT-PROJ-1: the project is read again when its files change on the disk
void TestProject::test_service()
{
	QString folder = makeProject("service");
	ProjectService service;
	QSignalSpy changed(&service, &ProjectService::changed);
	service.setFile(QDir(folder).filePath("box.graphml"));
	QCOMPARE(changed.count(), 1);
	QCOMPARE(service.project().title(), QString("The box"));
	// the same project for another file of it
	service.setFile(QDir(folder).filePath("box-arch.graphml"));
	QCOMPARE(changed.count(), 1);
	service.setWatching(true);
	write(QDir(folder).filePath(PROJECT_FILE), "# Another box\n\n* [The laws](docs/laws.md \"ontology\")\n");
	QTRY_COMPARE_WITH_TIMEOUT(service.project().title(), QString("Another box"), WAIT_MS);
	QVERIFY(service.project().entries().first().missing);
	// the folder of the missing page is made with it
	write(QDir(folder).filePath("docs/laws.md"), "# The laws\n");
	QTRY_VERIFY_WITH_TIMEOUT(!service.project().entries().first().missing, WAIT_MS);
	QVERIFY(QFile::remove(QDir(folder).filePath("docs/laws.md")));
	QTRY_VERIFY_WITH_TIMEOUT(service.project().entries().first().missing, WAIT_MS);
	service.setFile(QString());
	QVERIFY(!service.project().isValid());
}

// EDIT-PROJ-2: the dock is there while the tab's file is in a project, by the choice of the user
void TestProject::test_dock()
{
	QString folder = makeProject("dock");
	CyberiadaSMEditorWindow window;
	window.resize(1200, 900);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	QVERIFY(window.projectDock->isHidden());
	QVERIFY(!window.actionProject->isEnabled());
	QString error;
	QVERIFY(window.openFile(QDir(folder).filePath("box.graphml"), &error));
	QVERIFY(!window.projectDock->isHidden());
	QVERIFY(window.actionProject->isEnabled());
	QCOMPARE(window.dockWidgetArea(window.projectDock), Qt::RightDockWidgetArea);
	QTest::qWait(50);
	QVERIFY(window.projectDock->geometry().bottom() < window.repositoryDock->geometry().top());
	// it opens with every row in view
	QTreeWidget* tree = window.projectView()->tree();
	QTreeWidgetItem* last = tree->topLevelItem(tree->topLevelItemCount() - 1);
	QVERIFY(tree->viewport()->rect().contains(tree->visualItemRect(last->child(last->childCount() - 1))));
	QVERIFY(window.grab().save(QT_TESTCASE_BUILDDIR "/tests/project-dock.png"));
	EditorDocument* inside = window.currentTab();
	QVERIFY(window.openFile("texts/notes.md", &error));
	QVERIFY(window.projectDock->isHidden());
	window.setCurrentDocument(inside);
	QVERIFY(!window.projectDock->isHidden());
	// View > Project and the button of the title are one stored choice
	window.actionProject->trigger();
	QVERIFY(window.projectDock->isHidden());
	QVERIFY(!SettingsManager::instance().getShowProject());
	window.actionProject->trigger();
	QVERIFY(!window.projectDock->isHidden());
	window.projectDock->close();
	QVERIFY(!SettingsManager::instance().getShowProject());
	SettingsManager::instance().setShowProject(true);
	QVERIFY(!window.projectDock->isHidden());
}

// EDIT-PROJ-2: the entries by role, the missing and the wrong marked, the open files bold
void TestProject::test_markers()
{
	QString folder = makeProject("markers");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	QString error;
	QVERIFY(window.openFile(QDir(folder).filePath("box.graphml"), &error));
	ProjectView* view = window.projectView();
	QTreeWidget* tree = view->tree();
	QCOMPARE(view->heading(), QString("The box"));
	QCOMPARE(view->overviewButton()->text(), QString(PROJECT_FILE));
	QVERIFY(view->overviewButton()->icon().isNull());
	QCOMPARE(rows(tree), QStringList() << "Ontology" << "- The laws: missing" << "Architecture" << "- The parts"
	                                   << "Programs" << "- The game & more");
	QTreeWidgetItem* parts = row(tree, "The parts");
	QTreeWidgetItem* game = row(tree, "The game & more");
	QCOMPARE(parts->toolTip(0), QString("The parts\nbox-arch.graphml\nthe keys"));
	QVERIFY(row(tree, "The laws")->toolTip(1).contains("file not found: docs/laws.md"));
	QVERIFY(game->font(0).bold() && !parts->font(0).bold());
	QCOMPARE(tree->currentItem(), game);
	// an unsaved edit has its mark
	QVERIFY(window.openFile(QDir(folder).filePath(PROJECT_FILE), &error));
	QVERIFY(!tree->currentItem());
	window.currentText()->setText(window.currentText()->text() + "* [Wrong](box.graphml \"architecture\")\n"
	                              "* [Who](notes.md \"journal\")\n* [The notes](notes.md \"ontology\")\n");
	QCOMPARE(rows(tree).size(), 6);
	// the saved text is the project
	QVERIFY(window.currentTab()->save(&error));
	QTRY_COMPARE_WITH_TIMEOUT(rows(tree).size(), 8, WAIT_MS);
	QCOMPARE(row(tree, "Wrong")->text(ProjectView::columnMarker), QString("findings"));
	QVERIFY(!view->overviewButton()->icon().isNull());
	QVERIFY(view->overviewButton()->toolTip().contains("unknown role \"journal\""));
	QVERIFY(window.openFile(QDir(folder).filePath("notes.md"), &error));
	QCOMPARE(tree->currentItem(), row(tree, "The notes"));
	window.currentText()->insertBlock("a line", false, "edit");
	QCOMPARE(tree->currentItem()->text(0), QString("The notes *"));
	// a group closed by the user stays closed when the project is read again
	tree->topLevelItem(0)->setExpanded(false);
	write(QDir(folder).filePath("docs/laws.md"), "# The laws\n");
	QTRY_COMPARE_WITH_TIMEOUT(rows(tree).at(1), QString("- The laws"), WAIT_MS);
	QVERIFY(!tree->topLevelItem(0)->isExpanded());
	QVERIFY(tree->topLevelItem(1)->isExpanded());
	QVERIFY(!tree->currentItem());
	tree->topLevelItem(0)->setExpanded(true);
	QCOMPARE(tree->currentItem()->text(0), QString("The notes *"));
	window.currentTab()->undoStack()->undo();
}

// EDIT-PROJ-2: an entry opens in its mode, the one of a missing file tells its finding
void TestProject::test_open_entry()
{
	QString folder = makeProject("open");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	QString error;
	QVERIFY(window.openFile(QDir(folder).filePath("box.graphml"), &error));
	QTreeWidget* tree = window.projectView()->tree();
	emit tree->itemActivated(row(tree, "The parts"), 0);
	QTRY_COMPARE(window.currentTab()->filePath(), QDir(folder).filePath("box-arch.graphml"));
	QCOMPARE(window.currentTab()->mode(), QString(MODE_ARCH));
	window.projectView()->overviewButton()->click();
	QTRY_COMPARE(window.currentTab()->filePath(), QDir(folder).filePath(PROJECT_FILE));
	// an open file comes in front, no second tab
	emit tree->itemActivated(row(tree, "The game & more"), 0);
	QTRY_COMPARE(window.currentTab()->filePath(), QDir(folder).filePath("box.graphml"));
	QCOMPARE(window.documentCount(), 3);
	QString told;
	QTimer::singleShot(100, [&told]() {
		QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
		if (!box) return;
		told = box->text();
		box->accept();
	});
	emit tree->itemActivated(row(tree, "The laws"), 0);
	QTRY_COMPARE(told, QString("file not found: docs/laws.md"));
	QCOMPARE(window.documentCount(), 3);
	// a group is no entry
	emit tree->itemActivated(tree->topLevelItem(0), 0);
	QTest::qWait(50);
	QCOMPARE(window.documentCount(), 3);
}

// EDIT-PROJ-3: the menu, only New and Open outside a project
void TestProject::test_menu()
{
	QString folder = makeProject("menu");
	CyberiadaSMEditorWindow window;
	QMenu* menu = window.findChild<QMenu*>("menuProject");
	QVERIFY(menu);
	auto state = [menu]() {
		QStringList list;
		for (QAction* action : menu->actions()) {
			if (!action->isSeparator()) list << (action->isEnabled() ? action->text() : "(" + action->text() + ")");
		}
		return list;
	};
	QCOMPARE(state(), QStringList() << "New Project..." << "Open Project..." << "(Overview)" << "(Architecture)"
	                                << "(Data Description)" << "(Records)" << "(Programs)" << "(Create Architecture...)"
	                                << "(Update Data...)" << "(Sync Configuration...)" << "(Record Measurements...)"
	                                << "(Check Project)");
	QString error;
	QVERIFY(window.openFile(QDir(folder).filePath("notes.md"), &error));
	QCOMPARE(state(), QStringList() << "New Project..." << "Open Project..." << "Overview" << "Architecture"
	                                << "(Data Description)" << "Records" << "Programs" << "(Create Architecture...)"
	                                << "(Update Data...)" << "Sync Configuration..."
	                                << "Record Measurements..." << "Check Project");
	QMenu* programs = window.findChild<QMenu*>("menuPrograms");
	QVERIFY(programs);
	QCOMPARE(programs->actions().size(), 1);
	QCOMPARE(programs->actions().first()->text(), QString("The game && more"));
	programs->actions().first()->trigger();
	QTRY_COMPARE(window.currentTab()->filePath(), QDir(folder).filePath("box.graphml"));
	window.findChild<QAction*>("actionProjectOverview")->trigger();
	QCOMPARE(window.currentTab()->filePath(), QDir(folder).filePath(PROJECT_FILE));
	window.findChild<QAction*>("actionProjectArchitecture")->trigger();
	QCOMPARE(window.currentTab()->filePath(), QDir(folder).filePath("box-arch.graphml"));
}

// EDIT-PROJ-5
void TestProject::test_open_project()
{
	QString folder = makeProject("opened");
	CyberiadaSMEditorWindow window;
	QString error;
	QVERIFY(window.openProject(folder, &error));
	QCOMPARE(window.currentTab()->filePath(), QDir(folder).filePath(PROJECT_FILE));
	QVERIFY(window.project().isValid());
	QVERIFY(window.openProject(QDir(folder).filePath(PROJECT_FILE), &error));
	QCOMPARE(window.documentCount(), 1);
	QVERIFY(!window.openProject(QDir(folder).filePath("notes.md"), &error));
	QVERIFY(error.contains("is not a folder or a CYBERIADA.md"));
	QVERIFY(!window.openProject(home.path(), &error));
	QVERIFY(error.contains("it has no CYBERIADA.md"));
	QCOMPARE(window.documentCount(), 1);
}

// EDIT-PROJ-4: the files of a new project, a project with no finding
void TestProject::test_maker()
{
	NewProject what;
	what.folder = QDir(QFileInfo(home.path()).canonicalFilePath()).filePath("new/course");
	what.name = "volt meter#1";
	what.title = " The  voltmeter ";
	what.platform = "ArduinoUno";
	what.board = BOARD;
	what.git = NewProject::gitByDefault(what.folder);
	QCOMPARE(what.git, !GitProcess::program().isEmpty());
	ProjectMaker maker(what);
	QCOMPARE(maker.problem(), QString());
	QString error;
	QVERIFY2(maker.make(&error), qPrintable(error));
	QCOMPARE(maker.notice(), QString());
	QString folder = what.path();
	QCOMPARE(folder, what.folder + "/volt meter#1");
	QCOMPARE(files(folder), QStringList() << ".gitignore" << "CYBERIADA.md" << "data.json" << "docs/ontology.md"
	                                      << "volt meter#1-arch.graphml" << "volt meter#1.graphml");
	QCOMPARE(QFileInfo(QDir(folder).filePath(".git")).isDir(), what.git);
	QCOMPARE(QString::fromUtf8(read(maker.overview())),
	         QString("# The voltmeter\n\n* [Ontology](docs/ontology.md \"ontology\")\n"
	                 "* [Architecture](<volt meter%231-arch.graphml> \"architecture\")\n"
	                 "* [Program](<volt meter%231.graphml> \"program\")\n* [Data](data.json \"data\")\n"));
	QCOMPARE(read(QDir(folder).filePath("docs/ontology.md")), QByteArray("# The voltmeter\n"));
	ProjectModel project = ProjectModel::read(folder);
	QCOMPARE(project.entries().size(), projectRoles().size());
	QCOMPARE(project.findings().size(), 0);
	QVERIFY(read(maker.architecture()).contains("run/ volt meter#1.graphml"));
	// a block diagram: the circuit implements it (EDIT-ARCH-43)
	QVERIFY(read(maker.architecture()).contains("scheme/ block"));
	// both diagrams pass the strict reading of the library
	for (const char* suffix : {".graphml", "-arch.graphml"}) {
		Cyberiada::LocalDocument document;
		QString file = folder + "/volt meter#1" + suffix;
		try {
			document.open(file.toStdString(), Cyberiada::formatDetect, Cyberiada::geometryFormatQt, false, false,
			              false, false, false, true, true);
		} catch (const Cyberiada::Exception& e) {
			QFAIL(e.str().c_str());
		}
		QCOMPARE(document.meta().get_string(METAINFORMATION_KEY_PLATFORM), std::string("ArduinoUno"));
	}
	// the folder is in a work tree now: no repository inside by itself
	if (what.git) QVERIFY(!NewProject::gitByDefault(folder));
	QVERIFY(ProjectMaker(what).problem().contains("exists and is not empty"));
}

void TestProject::test_maker_parts()
{
	NewProject what;
	what.folder = home.filePath("parts");
	what.name = "bare";
	for (const char* part : {"architecture", "program", "data", "ontology", "git", "gitignore"}) QVERIFY(what.leaveOut(part));
	QVERIFY(!what.leaveOut("journal"));
	ProjectMaker bare(what);
	QString error;
	QVERIFY2(bare.make(&error), qPrintable(error));
	QCOMPARE(files(what.path()), QStringList() << "CYBERIADA.md");
	QCOMPARE(read(bare.overview()), QByteArray("# bare\n"));
	QCOMPARE(bare.architecture(), QString());
	// a board without a program runs nothing; no board, an empty architecture
	what.name = "boards";
	what.architecture = true;
	what.board = BOARD;
	ProjectMaker board(what);
	QVERIFY2(board.make(&error), qPrintable(error));
	QVERIFY(read(board.architecture()).contains(BOARD) && !read(board.architecture()).contains("run/"));
	what.name = "empty";
	what.board.clear();
	what.program = true;
	ProjectMaker empty(what);
	QVERIFY2(empty.make(&error), qPrintable(error));
	QVERIFY(!read(empty.architecture()).contains("<rect"));
	QCOMPARE(ProjectModel::read(what.path()).findings().size(), 0);
}

void TestProject::test_maker_problems()
{
	NewProject what;
	what.folder = home.path();
	auto problem = [&what](const QString& name) {
		what.name = name;
		return ProjectMaker(what).problem();
	};
	QCOMPARE(problem("a name"), QString());
	QCOMPARE(problem(""), QString("the name is empty"));
	QCOMPARE(problem("  "), QString("the name is empty"));
	for (const char* name : {".", "..", "a.", " a", "a "}) QVERIFY(problem(name).contains("is not a folder name"));
	for (const char* name : {"a/b", "a\\b", "a:b", "a*b", "a?b", "a\"b", "a<b", "a>b", "a|b", "a\nb"}) {
		QVERIFY2(problem(name).contains("holds one of"), name);
	}
	write(home.filePath("plain"), "a\n");
	QVERIFY(problem("plain").endsWith("is a file"));
	what.board = "resistor";
	QCOMPARE(problem("a name"), QString("'resistor' is not a board of the element library"));
	what.board = "no-such";
	QCOMPARE(problem("a name"), QString("'no-such' is not a board of the element library"));
	what.board.clear();
	what.folder = " ";
	QCOMPARE(problem("a name"), QString("the folder is empty"));
	QString error;
	QVERIFY(!ProjectMaker(what).make(&error));
	QCOMPARE(error, QString("the folder is empty"));
}

// a failure in the middle leaves nothing, a failed git init leaves the project
void TestProject::test_maker_failure()
{
	NewProject what;
	what.folder = home.filePath("failed/deep");
	// the folder can have the name, the file with its suffix cannot
	const int longest = 250;
	what.name = QString(longest, 'a');
	QString error;
	QVERIFY(!ProjectMaker(what).make(&error));
	QVERIFY2(error.startsWith("cannot write"), qPrintable(error));
	QVERIFY(!QFileInfo::exists(home.filePath("failed")));
	// an empty folder that was there stays
	QDir().mkpath(what.path());
	QVERIFY(!ProjectMaker(what).make(&error));
	QVERIFY(QFileInfo(what.path()).isDir());
	QVERIFY(files(what.path()).isEmpty());
	if (GitProcess::program().isEmpty()) return;
	what.name = "no-repository";
	// no git of any version makes a repository under a plain file
	write(home.filePath("no-folder"), "a\n");
	qputenv("GIT_DIR", home.filePath("no-folder/git").toUtf8());
	ProjectMaker maker(what);
	bool made = maker.make(&error);
	qunsetenv("GIT_DIR");
	QVERIFY(made);
	QVERIFY2(maker.notice().contains("git init failed"), qPrintable(maker.notice()));
	QVERIFY(QFileInfo::exists(maker.overview()));
}

// the architecture opens and the overview in front of it
void TestProject::test_new_project()
{
	CyberiadaSMEditorWindow window;
	NewProject what;
	what.folder = QFileInfo(home.path()).canonicalFilePath();
	what.name = "made";
	what.board = BOARD;
	QString error;
	QVERIFY2(window.newProject(what, &error), qPrintable(error));
	QCOMPARE(window.currentTab()->filePath(), what.path() + "/" + PROJECT_FILE);
	QCOMPARE(window.documentCount(), 2);
	QCOMPARE(window.project().title(), QString("made"));
	QVERIFY(!window.newProject(what, &error));
	QVERIFY(error.contains("exists and is not empty"));
	QCOMPARE(window.documentCount(), 2);
}

// EDIT-PROJ-4: the dialog tells the folder or why Create waits
void TestProject::test_new_dialog()
{
	const QString folder = QFileInfo(home.path()).canonicalFilePath();
	NewProjectDialog dialog(folder);
	dialog.boards()->addItem("The board", BOARD);
	QLineEdit* name = dialog.findChild<QLineEdit*>("projectName");
	QLineEdit* title = dialog.findChild<QLineEdit*>("projectTitle");
	QLabel* line = dialog.findChild<QLabel*>("projectLine");
	QPushButton* create = dialog.findChild<QPushButton*>("projectCreate");
	QCheckBox* git = dialog.findChild<QCheckBox*>("projectGit");
	QCheckBox* architecture = dialog.findChild<QCheckBox*>("projectArchitecture");
	QVERIFY(name && title && line && create && git && architecture);
	const bool haveGit = !GitProcess::program().isEmpty();
	QVERIFY(!create->isEnabled());
	QCOMPARE(line->text(), QString());
	name->setText("box");
	QVERIFY(create->isEnabled());
	QCOMPARE(line->text(), QDir::toNativeSeparators(folder + "/box"));
	QCOMPARE(title->placeholderText(), QString("box"));
	name->setText("a:b");
	QVERIFY(!create->isEnabled());
	QVERIFY(line->text().contains("holds one of"));
	name->setText("box");
	QCOMPARE(git->isEnabled(), haveGit);
	QCOMPARE(git->isChecked(), haveGit);
	// the work tree of the folder turns the repository off, the user may turn it on again
	QLineEdit* where = dialog.findChild<QLineEdit*>("projectFolder");
	QDir().mkpath(folder + "/tree/.git");
	where->setText(QDir::toNativeSeparators(folder + "/tree/inner/deep"));
	QVERIFY(!git->isChecked());
	QCOMPARE(git->isEnabled(), haveGit);
	QVERIFY(!haveGit || git->toolTip().contains("is in the work tree"));
	if (haveGit) {
		git->click();
		name->setText("box2");
		QVERIFY(git->isChecked());
	}
	dialog.boards()->setCurrentIndex(1);
	QCOMPARE(dialog.project().board, QString(BOARD));
	QCOMPARE(dialog.project().git, haveGit);
	architecture->setChecked(false);
	QVERIFY(!dialog.boards()->isEnabled());
	QCOMPARE(dialog.project().board, QString());
	QVERIFY(!dialog.project().architecture && dialog.project().program);
	architecture->setChecked(true);
	title->setText("The box");
	dialog.resize(dialog.sizeHint());
	QVERIFY(dialog.grab().save(QT_TESTCASE_BUILDDIR "/tests/new-project-dialog.png"));
}

void TestProject::answer(QString* told, QMessageBox::StandardButton button)
{
	QTimer::singleShot(100, [told, button]() {
		QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
		if (!box) return;
		*told = box->text();
		box->button(button)->click();
	});
}

// EDIT-ARCH-26: a system saved with a renamed port, the diagrams around follow when the user agrees
void TestProject::test_renamed_ports()
{
	const QDir folder(QDir(QFileInfo(home.path()).canonicalFilePath()).filePath("bench"));
	for (const char* file : {"arch-systems.graphml", "arch-instrument.graphml"}) {
		write(folder.filePath(file), read(QString("diagrams/") + file));
	}
	write(folder.filePath(PROJECT_FILE), "# The bench\n\n* [Two](arch-systems.graphml \"architecture\")\n"
	                                     "* [The instrument](arch-instrument.graphml \"architecture\")\n");
	const QString outer = folder.filePath("arch-systems.graphml");
	auto stored = [&](const char* name) { return read(outer).contains(QByteArray("source=\"left:") + name + "\""); };
	QVERIFY(stored("usb"));
	CyberiadaSMEditorWindow window;
	QString error, told;
	QVERIFY2(window.openFile(folder.filePath("arch-instrument.graphml"), &error), qPrintable(error));
	CyberiadaSMEditorDocument* inner = window.documentAt(window.documentCount() - 1);
	ArchEditor editor(inner->model(), ArchElementItem::metrics());
	auto rename = [&](const char* from, const char* to) {
		return editor.renameElement(from, to, &error) && inner->save(&error);
	};
	// refused: the outer diagram is left as it is
	answer(&told, QMessageBox::No);
	QVERIFY2(rename("usb", "link"), qPrintable(error));
	QCOMPARE(told, QString("The ports of arch-instrument.graphml have other names now: usb -> link. "
	                       "Rename them in arch-systems.graphml too?"));
	QVERIFY(stored("usb"));
	// back: nothing refers to the other name, nothing is asked
	told.clear();
	inner->model()->undoStack()->undo();
	QVERIFY(inner->save(&error));
	QVERIFY(told.isEmpty());
	// a diagram of no tab is edited on the disk
	answer(&told, QMessageBox::Yes);
	QVERIFY2(rename("usb", "link"), qPrintable(error));
	QVERIFY(!told.isEmpty());
	QVERIFY(stored("link"));
	// a tab of no other edits: one undo step, saved
	QVERIFY2(window.openFile(outer, &error), qPrintable(error));
	CyberiadaSMEditorDocument* tab = window.documentAt(window.documentCount() - 1);
	QCOMPARE(tab->filePath(), outer);
	answer(&told, QMessageBox::Yes);
	QVERIFY2(rename("link", "serial"), qPrintable(error));
	QVERIFY(stored("serial"));
	QVERIFY(tab->isClean());
	QCOMPARE(tab->undoStack()->count(), 1);
	// a tab with an edit of its own waits for the save of the user
	ArchEditor outerEditor(tab->model(), ArchElementItem::metrics());
	QVERIFY2(outerEditor.setTitle("left", "The first", &error), qPrintable(error));
	answer(&told, QMessageBox::Yes);
	QVERIFY2(rename("serial", "usb"), qPrintable(error));
	QVERIFY(stored("serial"));
	QVERIFY(!tab->isClean());
	QCOMPARE(tab->undoStack()->count(), 3);
	QVERIFY(tab->save(&error));
	QVERIFY(stored("usb"));
	// a port of a new name is no rename
	told.clear();
	QVERIFY2(editor.remove("probe", &error), qPrintable(error));
	QVERIFY(inner->save(&error));
	QVERIFY(told.isEmpty());
}

#include "l4_runner.h"
L4_TEST_MAIN("project", TestProject)
#include "l4-project.moc"
