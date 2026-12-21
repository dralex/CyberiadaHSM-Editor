/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The implicit view of a program and Create Architecture (docs/ARCH.md, The implicit view)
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
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>

#include "arch_edit.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_document.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_model.h"
#include "dialogs/create_architecture_dialog.h"
#include "element_library.h"
#include "execution_context.h"
#include "implicit_architecture.h"
#include "implicit_bar.h"
#include "platform_catalog.h"
#include "project_model.h"
#include "smeditor_window.h"
#include "text_document.h"

static const char* const IMPLICIT = "projects/implicit/";
static const char* const BOX = "projects/box/";
static const char* const VIEW_MARKER = " [arch, implicit]";
// the program of the project, its architecture by the default name
static const char* const PROGRAM = "game.graphml";
static const char* const ARCHITECTURE = "game-arch.graphml";

class TestImplicit: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_actions();
	void test_view();
	void test_made_again();
	void test_unsaved();
	void test_platform_pins();
	void test_create();
	void test_link_in_tab();
	void test_link_read_only();
	void test_link_item_data();
	void test_link_item();
	void test_dialog();

private:
	// a copy of the program-first project, the program with the replacements
	QString makeProject(const QString& name, const QList<QPair<QByteArray, QByteArray>>& changes =
	                    QList<QPair<QByteArray, QByteArray>>());
	static QByteArray read(const QString& path);
	static void write(const QString& path, const QByteArray& bytes);
	static bool open(CyberiadaSMEditorWindow& window, const QString& file);
	// the pins the programs see of the architecture of the tab: "ok.pin=7"
	static QStringList pins(CyberiadaSMEditorWindow& window);
	static QAction* action(CyberiadaSMEditorWindow& window, const char* name) { return window.findChild<QAction*>(name); }
	static QString title(CyberiadaSMEditorWindow& window)
		{ return window.currentTab()->title() + window.currentTab()->modeMarker(); }

	QTemporaryDir home;
};

void TestImplicit::initTestCase()
{
	// no message box waits for an answer
	qApp->setProperty("batchMode", true);
	QVERIFY(home.isValid());
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
}

QByteArray TestImplicit::read(const QString& path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("cannot read ") + path.toUtf8();
}

void TestImplicit::write(const QString& path, const QByteArray& bytes)
{
	QDir().mkpath(QFileInfo(path).absolutePath());
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write(bytes);
}

QString TestImplicit::makeProject(const QString& name, const QList<QPair<QByteArray, QByteArray>>& changes)
{
	const QDir folder(QDir(QFileInfo(home.path()).canonicalFilePath()).filePath(name));
	for (const char* file: { PROJECT_FILE, PROGRAM, "hal/ArduinoUno.json" }) {
		QByteArray bytes = read(QString(IMPLICIT) + file);
		if (QString(file) == PROGRAM) {
			for (const QPair<QByteArray, QByteArray>& change: changes) bytes.replace(change.first, change.second);
		}
		write(folder.filePath(file), bytes);
	}
	return folder.absolutePath();
}

bool TestImplicit::open(CyberiadaSMEditorWindow& window, const QString& file)
{
	QString error;
	const bool ok = window.openFile(file, &error);
	if (!ok) qWarning() << error;
	return ok;
}

QStringList TestImplicit::pins(CyberiadaSMEditorWindow& window)
{
	QStringList list;
	const CyberiadaSMEditorDocument* doc = window.currentDocument();
	const PlatformDescription platform = ExecutionContext::platformOf(doc->model()->rootDocument(), doc->baseFile());
	const ArchLayout layout(doc->model()->rootDocument());
	const ArchNets nets(doc->model()->rootDocument(), layout);
	const ExecutionContext context = ExecutionContext::ofArchitecture(platform, layout, nets);
	for (const ContextInstance& i: context.instances()) {
		for (const QPair<QString, QString>& v: i.values) {
			if (!i.builtin && v.first == "pin") list << i.id + "=" + v.second;
		}
	}
	return list;
}

// the two items of the menu by the tab (EDIT-PROJ-3)
void TestImplicit::test_actions()
{
	CyberiadaSMEditorWindow window;
	QAction* architecture = action(window, "actionProjectArchitecture");
	QAction* create = action(window, "actionCreateArchitecture");
	QVERIFY(architecture && create);
	QVERIFY(!architecture->isEnabled() && !create->isEnabled());
	// no platform, no project
	QVERIFY(open(window, "diagrams/hierarchy.graphml"));
	QVERIFY(!architecture->isEnabled() && !create->isEnabled());
	// a program of a board outside a project
	const QString lone = makeProject("lone");
	QVERIFY(QFile::remove(QDir(lone).filePath(PROJECT_FILE)));
	QVERIFY(open(window, QDir(lone).filePath(PROGRAM)));
	QVERIFY(architecture->isEnabled() && create->isEnabled());
	// the overview of a project with an architecture
	QVERIFY(open(window, QString(BOX) + PROJECT_FILE));
	QVERIFY(architecture->isEnabled() && !create->isEnabled());
	QVERIFY(open(window, QString(BOX) + "box.graphml"));
	QVERIFY(architecture->isEnabled() && create->isEnabled());
	architecture->trigger();
	QCOMPARE(title(window), QString("box-arch.graphml [arch]"));
	QVERIFY(architecture->isEnabled() && !create->isEnabled());
	// no platform now: the edit turns the items off
	QVERIFY(open(window, QDir(lone).filePath(PROGRAM)));
	QVERIFY(window.getModel()->updateMetainformation(window.getModel()->documentIndex(), "platform", ""));
	QVERIFY(!create->isEnabled());
}

// EDIT-ARCH-16: what it shows, what it does not, and that it takes no edit
void TestImplicit::test_view()
{
	CyberiadaSMEditorWindow window;
	const QDir folder(makeProject("view"));
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	QVERIFY(window.implicitBar()->isHidden());
	action(window, "actionProjectArchitecture")->trigger();
	QCOMPARE(window.documentCount(), 2);
	QCOMPARE(title(window), QString(PROGRAM) + VIEW_MARKER);
	QVERIFY(!window.currentTab()->hasFile());
	QCOMPARE(pins(window), QStringList() << "ok=7" << "board=2" << "level=15");
	const CyberiadaSMEditorDocument* view = window.currentDocument();
	QStringList missing;
	for (const ImplicitArchitecture::Missing& m: view->missing()) missing << m.part;
	QCOMPARE(missing, QStringList() << "probe.1" << "loud" << "fan" << "second.address");
	QVERIFY(!window.implicitBar()->isHidden());
	QVERIFY(window.implicitBar()->text().contains(PROGRAM));
	QVERIFY(window.implicitBar()->text().contains("probe.1, loud, fan, second.address"));
	// read-only for good, never saved as a file
	QVERIFY(!view->isEditable());
	QVERIFY(!action(window, "actionReadOnly")->isEnabled());
	window.setDocumentReadOnly(window.currentTab(), false);
	QVERIFY(!view->isEditable());
	QVERIFY(!action(window, "actionSave")->isEnabled() && !action(window, "actionSaveAs")->isEnabled());
	QString error;
	QVERIFY(!ArchEditor(window.getModel(), ArchElementItem::metrics()).renameElement("ok", "other", &error));
	QVERIFY(window.currentTab()->isClean());
	// the project and the links are the program's
	QCOMPARE(window.project().folder(), folder.absolutePath());
	window.getScene()->requestOpenFile(PROGRAM);
	QTRY_COMPARE(window.currentTab()->filePath(), folder.filePath(PROGRAM));
	QVERIFY(window.implicitBar()->isHidden());
	QCOMPARE(window.documentCount(), 2);
}

// the menu item makes the view again in its tab: of the program as edited, or of its file
void TestImplicit::test_made_again()
{
	CyberiadaSMEditorWindow window;
	const QDir folder(makeProject("again"));
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	CyberiadaSMEditorDocument* program = window.currentDocument();
	QAction* architecture = action(window, "actionProjectArchitecture");
	architecture->trigger();
	EditorDocument* view = window.currentTab();
	window.setCurrentDocument(program);
	const QModelIndex ok = program->model()->elementToIndex(program->model()->idToElement("c1"));
	QVERIFY(ok.isValid());
	QVERIFY(program->model()->updateCommentBody(ok, "type/ button\n\npin/ 8"));
	architecture->trigger();
	QCOMPARE(window.currentTab(), view);
	QCOMPARE(window.documentCount(), 2);
	QCOMPARE(pins(window).first(), QString("ok=8"));
	// from the view itself, its program closed without a save
	QVERIFY(window.closeDocument(program, true));
	QCOMPARE(window.currentTab(), view);
	architecture->trigger();
	QCOMPARE(window.currentTab(), view);
	QCOMPARE(pins(window).first(), QString("ok=7"));
	QVERIFY(!view->undoStack()->canUndo());
}

// a program of no file has the view, not the document
void TestImplicit::test_unsaved()
{
	CyberiadaSMEditorWindow window;
	const QDir folder(makeProject("unsaved"));
	window.getModel()->restoreSnapshot(read(folder.filePath(PROGRAM)).toStdString());
	QString error, notice;
	QVERIFY2(window.openArchitecture(&error), qPrintable(error));
	QCOMPARE(window.documentCount(), 2);
	QVERIFY(pins(window).contains("ok=7"));
	const Cyberiada::ArchElement* board = dynamic_cast<const Cyberiada::ArchElement*>(
		window.getModel()->idToElement("board2"));
	QVERIFY(board && board->get_run().empty());
	QVERIFY(!window.createArchitecture(QString(), true, &error, &notice));
	QVERIFY(error.contains("Save the program first"));
	// and made again for the same tab
	QVERIFY(window.openArchitecture(&error));
	QCOMPARE(window.documentCount(), 2);
}

// the numbers of the HAL go before those of the board
void TestImplicit::test_platform_pins()
{
	typedef QPair<QByteArray, QByteArray> Change;
	CyberiadaSMEditorWindow window;
	const QDir folder(makeProject("pins", QList<Change>() << Change("ArduinoUno", "MicrobitV1") << Change("pin/ 7", "pin/ 100")));
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	QString error;
	QVERIFY2(window.openArchitecture(&error), qPrintable(error));
	QVERIFY(pins(window).contains("ok=100"));
	QVERIFY(window.getModel()->idToElement("board2:P0"));
}

// EDIT-ARCH-16: the file, its link before the item of the program, the view gives way
void TestImplicit::test_create()
{
	CyberiadaSMEditorWindow window;
	const QDir folder(makeProject("create"));
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	QString error, notice;
	QVERIFY(window.openArchitecture(&error));
	QVERIFY2(window.createArchitecture(QString(), true, &error, &notice), qPrintable(error));
	QVERIFY2(notice.isEmpty(), qPrintable(notice));
	QCOMPARE(title(window), QString(ARCHITECTURE) + " [arch, block]");
	QCOMPARE(window.documentCount(), 2);
	QVERIFY(window.implicitBar()->isHidden());
	QVERIFY(window.currentTab()->isClean() && window.currentDocument()->isEditable());
	QCOMPARE(pins(window), QStringList() << "ok=7" << "board=2" << "level=15");
	const QStringList lines = QString::fromUtf8(read(folder.filePath(PROJECT_FILE))).split('\n');
	const int program = lines.indexOf("2. [The siren](game.graphml \"program\") - sounds when the button is pressed");
	QCOMPARE(lines.value(program - 1), QString("2. [Siren](game-arch.graphml \"architecture\")"));
	QCOMPARE(window.project().entries(ProjectRole::architecture).size(), 1);
	// it obeys the dialect to the letter
	Cyberiada::LocalDocument strict;
	strict.open(folder.filePath(ARCHITECTURE).toStdString(), Cyberiada::formatDetect, Cyberiada::geometryFormatQt,
	            false, false, false, false, false, true, true);
	QVERIFY(strict.is_architecture());
	// the program has its architecture now; no file is written over
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	QVERIFY(window.openArchitecture(&error));
	QCOMPARE(title(window), QString(ARCHITECTURE) + " [arch, block]");
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	QVERIFY(!window.createArchitecture(QString(), true, &error, &notice));
	QVERIFY(error.endsWith("game-arch.graphml exists"));
}

// CYBERIADA.md open in a tab takes the link there, the edits of the user wait for their save
void TestImplicit::test_link_in_tab()
{
	const QString link = "[Siren](game-arch.graphml \"architecture\")";
	for (bool edited: { false, true }) {
		CyberiadaSMEditorWindow window;
		const QDir folder(makeProject(edited ? "link-edited" : "link-clean"));
		const QString overview = folder.filePath(PROJECT_FILE);
		const QByteArray before = read(overview);
		QVERIFY(open(window, overview));
		TextDocument* text = window.currentText();
		if (edited) QVERIFY(text->replaceRange(0, 0, "note\n\n", "typing"));
		const int steps = text->undoStack()->count();
		QVERIFY(open(window, folder.filePath(PROGRAM)));
		QString error, notice;
		QVERIFY2(window.createArchitecture(QString(), true, &error, &notice), qPrintable(error));
		QVERIFY2(notice.isEmpty(), qPrintable(notice));
		QVERIFY(text->text().contains(link));
		QCOMPARE(text->undoStack()->count(), steps + 1);
		QCOMPARE(text->isClean(), !edited);
		QCOMPARE(read(overview) == before, edited);
		QCOMPARE(text->diskStatus(), EditorDocument::diskOk);
	}
}

void TestImplicit::test_link_read_only()
{
	CyberiadaSMEditorWindow window;
	const QDir folder(makeProject("link-read-only"));
	QVERIFY(open(window, folder.filePath(PROJECT_FILE)));
	window.setDocumentReadOnly(window.currentTab(), true);
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	QString error, notice;
	QVERIFY2(window.createArchitecture(QString(), true, &error, &notice), qPrintable(error));
	QVERIFY(notice.contains(PROJECT_FILE));
	QCOMPARE(title(window), QString(ARCHITECTURE) + " [arch, block]");
	// a file out of the folder of the project is not linked either
	QVERIFY(QFile::remove(folder.filePath(ARCHITECTURE)));
	QVERIFY(open(window, folder.filePath(PROGRAM)));
	notice.clear();
	QVERIFY(window.createArchitecture(QDir(home.path()).filePath("out-arch.graphml"), true, &error, &notice));
	QVERIFY(!notice.isEmpty());
}

void TestImplicit::test_link_item_data()
{
	QTest::addColumn<QString>("text");
	QTest::addColumn<int>("entry");
	QTest::addColumn<QString>("expected");
	QTest::newRow("item") << "* a\n* [p](p.graphml \"program\")\n" << 0 << "* a\n* LINK\n* [p](p.graphml \"program\")\n";
	QTest::newRow("marker") << "  -   [p](p.graphml \"program\") x" << 0 << "  -   LINK\n  -   [p](p.graphml \"program\") x";
	QTest::newRow("second line") << "* the\n  [p](p.graphml \"program\")\n" << 0 << "* LINK\n* the\n  [p](p.graphml \"program\")\n";
	QTest::newRow("paragraph") << "The [p](p.graphml \"program\")\n\n* a\n" << 0
	                           << "The [p](p.graphml \"program\")\n\n* a\n\n* LINK\n";
	QTest::newRow("after the last") << "* [o](o.md \"ontology\") a\n  b\n* c\n" << -1
	                                << "* [o](o.md \"ontology\") a\n  b\n* LINK\n* c\n";
	QTest::newRow("no end of line") << "* [o](o.md \"ontology\")" << -1 << "* [o](o.md \"ontology\")\n* LINK";
	QTest::newRow("no entry") << "# T" << -1 << "# T\n\n* LINK\n";
	QTest::newRow("empty") << "" << -1 << "* LINK\n";
}

void TestImplicit::test_link_item()
{
	QFETCH(QString, text);
	QFETCH(int, entry);
	QFETCH(QString, expected);
	const ProjectModel project = ProjectModel::parse(text, home.path());
	int position = 0;
	const QString item = project.linkItem(text, "LINK", entry, &position);
	QCOMPARE(QString(text).insert(position, item), expected);
}

void TestImplicit::test_dialog()
{
	const QDir folder(makeProject("dialog"));
	CreateArchitectureDialog dialog(folder.filePath(PROGRAM), "ArduinoUno", folder.absolutePath());
	QLineEdit* file = dialog.findChild<QLineEdit*>("architectureFile");
	QCheckBox* link = dialog.findChild<QCheckBox*>("architectureLink");
	QPushButton* create = dialog.findChild<QPushButton*>("architectureCreate");
	QLabel* line = dialog.findChild<QLabel*>("architectureLine");
	QCOMPARE(file->text(), QString(ARCHITECTURE));
	QCOMPARE(dialog.file(), folder.filePath(ARCHITECTURE));
	QVERIFY(create->isEnabled() && dialog.link() && line->text().isEmpty());
	file->setText(PROGRAM);
	QVERIFY(!create->isEnabled());
	QVERIFY(line->text().contains("exists"));
	file->setText("none/a.graphml");
	QVERIFY(!create->isEnabled());
	file->setText("a.txt");
	QVERIFY(!create->isEnabled());
	file->setText(" ");
	QVERIFY(!create->isEnabled());
	file->setText("../a.graphml");
	QVERIFY(create->isEnabled() && !link->isEnabled() && !dialog.link());
	file->setText("b.graphml");
	QVERIFY(dialog.link());
	link->setChecked(false);
	QVERIFY(!dialog.link());
	CreateArchitectureDialog lone(folder.filePath(PROGRAM), "ArduinoUno", QString());
	QVERIFY(!lone.findChild<QCheckBox*>("architectureLink")->isEnabled() && !lone.link());
}

#include "l4_runner.h"
L4_TEST_MAIN("implicit", TestImplicit)
#include "l4-implicit.moc"
