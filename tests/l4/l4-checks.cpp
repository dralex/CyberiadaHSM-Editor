/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The window of the checks: the Diagnostics, the outlines, the marks of the Project dock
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
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QTemporaryDir>
#include <QTreeWidget>

#include "arch_edit.h"
#include "code_editor.h"
#include "cyberiada_constants.h"
#include "cyberiadasm_editor_arch_items.h"
#include "cyberiadasm_editor_scene.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_render.h"
#include "element_library.h"
#include "platform_catalog.h"
#include "plugin_dock.h"
#include "project_view.h"
#include "smeditor_window.h"
#include "text_document.h"

static const char* const FAULTS = "projects/faults/";
static const char* const BOX = "projects/box/";
static const char* const DATA = "projects/data/";

// the columns of the Diagnostics
enum { columnElement = 2, columnLine = 3, columnMessage = 4, columnFile = 5 };

static QString absolute(const QString& file)
{
	return QDir::cleanPath(QFileInfo(file).absoluteFilePath());
}

static bool open(CyberiadaSMEditorWindow& window, const QString& file)
{
	QString error;
	const bool ok = window.openFile(file, &error);
	if (!ok) qWarning() << error;
	return ok;
}

class TestChecks: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void test_check_action();
	void test_outlines();
	void test_outlines_not_exported();
	void test_file_column();
	void test_check_project();
	void test_project_edit();
	void test_data();

private:
	static QTreeWidget* list(CyberiadaSMEditorWindow& window) { return window.pluginDock()->diagnostics(); }
	// the first row of the element in the file, "" for the file of the tab
	static QTreeWidgetItem* row(QTreeWidget* list, const QString& file, const QString& element);
	static QStringList marked(CyberiadaSMEditorWindow& window, const QStringList& ids);
	static bool grey(const QTreeWidgetItem* item) { return item->foreground(columnMessage).color() == QColor(Qt::gray); }
	static QTreeWidgetItem* entry(CyberiadaSMEditorWindow& window, const QString& title);
};

void TestChecks::initTestCase()
{
	// no message box waits for an answer
	qApp->setProperty("batchMode", true);
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
}

QTreeWidgetItem* TestChecks::row(QTreeWidget* list, const QString& file, const QString& element)
{
	for (int i = 0; i < list->topLevelItemCount(); i++) {
		QTreeWidgetItem* item = list->topLevelItem(i);
		if (item->text(columnFile) == file && item->text(columnElement) == element) return item;
	}
	return nullptr;
}

QStringList TestChecks::marked(CyberiadaSMEditorWindow& window, const QStringList& ids)
{
	QStringList found;
	for (const QString& id: ids) {
		if (window.getScene()->checkMarked(id)) found << id;
	}
	return found;
}

QTreeWidgetItem* TestChecks::entry(CyberiadaSMEditorWindow& window, const QString& title)
{
	QTreeWidget* tree = window.findChild<QTreeWidget*>("projectTree");
	QList<QTreeWidgetItem*> found = tree->findItems(title, Qt::MatchStartsWith | Qt::MatchRecursive);
	return found.isEmpty() ? nullptr : found.first();
}

// F7 of an architecture, of an automaton and of a program of a described platform (EDIT-MODE-9)
void TestChecks::test_check_action()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, "diagrams/hierarchy.graphml"));
	QVERIFY(!window.actionCheck->isEnabled());
	QVERIFY(open(window, QString(BOX) + "box.graphml"));
	QVERIFY(window.actionCheck->isEnabled());
	QVERIFY(open(window, QString(FAULTS) + "lapki.graphml"));
	QVERIFY(!window.actionCheck->isEnabled());
	QVERIFY(open(window, QString(FAULTS) + "automaton.graphml"));
	QVERIFY(window.actionCheck->isEnabled());
	QVERIFY(open(window, QString(FAULTS) + "parts-arch.graphml"));
	QVERIFY(window.actionCheck->isEnabled());
	QAction* project = window.findChild<QAction*>("actionCheckProject");
	QVERIFY(project && project->isEnabled());
	QCOMPARE(project->shortcut(), QKeySequence("Shift+F7"));
	QVERIFY(open(window, "diagrams/hierarchy.graphml"));
	QVERIFY(!project->isEnabled());
}

// the elements, the owners of the ports and the ends of the wires till the next edit (EDIT-ARCH-15)
void TestChecks::test_outlines()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(FAULTS) + "wires-arch.graphml"));
	const QStringList blocks = QStringList() << "pc" << "battery" << "r1" << "v5" << "v3" << "v9" << "gnd";
	QCOMPARE(marked(window, blocks), QStringList());
	window.actionCheck->trigger();
	QCOMPARE(marked(window, blocks), QStringList() << "pc" << "r1" << "v5" << "v3" << "gnd");
	QTreeWidgetItem* finding = row(list(window), QString(), "w2");
	QVERIFY(finding && !grey(finding));
	// the element of a row is selected
	emit list(window)->itemClicked(finding, 0);
	QCOMPARE(window.getScene()->selectedIds(), QStringList() << "w2");

	QString error;
	ArchEditor editor(window.getModel(), ArchElementItem::metrics());
	QVERIFY2(editor.setTitle("pc", "The computer", &error), qPrintable(error));
	QCOMPARE(marked(window, blocks), QStringList());
	QVERIFY(grey(row(list(window), QString(), "w2")));

	// the port of a type that has none marks its element, an information nothing
	QVERIFY(open(window, QString(FAULTS) + "parts-arch.graphml"));
	window.actionCheck->trigger();
	QCOMPARE(marked(window, QStringList() << "r1" << "fan" << "in1" << "left" << "right"),
	         QStringList() << "r1" << "fan" << "right");
}

void TestChecks::test_outlines_not_exported()
{
	QTemporaryDir folder;
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(FAULTS) + "wires-arch.graphml"));
	QString error;
	const QString before = folder.filePath("before.png"), after = folder.filePath("after.png");
	QVERIFY2(renderScene(window.getScene(), before, &error), qPrintable(error));
	// drawn on the canvas
	auto shown = [&window]() {
		const QRect area = window.getScene()->visibleItemsBoundingRect().toAlignedRect();
		QImage image(area.size(), QImage::Format_ARGB32);
		image.fill(Qt::white);
		QPainter painter(&image);
		window.getScene()->render(&painter, QRectF(), area);
		return image;
	};
	const QImage plain = shown();
	window.actionCheck->trigger();
	QVERIFY(shown() != plain);
	QVERIFY2(renderScene(window.getScene(), after, &error), qPrintable(error));
	QCOMPARE(QImage(after), QImage(before));
	QVERIFY(window.getScene()->checkMarksShown());
}

// the File column is of the findings of other files (EDIT-PLUG-15)
void TestChecks::test_file_column()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(FAULTS) + "events.graphml"));
	window.actionCheck->trigger();
	QVERIFY(list(window)->isColumnHidden(columnFile));
	QVERIFY(row(list(window), QString(), "t2"));

	QVERIFY(open(window, QString(FAULTS) + "parts-arch.graphml"));
	window.actionCheck->trigger();
	QVERIFY(!list(window)->isColumnHidden(columnFile));
	// beside the rule, before the element
	QHeaderView* header = list(window)->header();
	QCOMPARE(header->visualIndex(columnFile) + 1, header->visualIndex(columnElement));
	QTreeWidgetItem* broken = row(list(window), QDir::toNativeSeparators("elements/odd.json"), QString());
	QVERIFY(broken);
	emit list(window)->itemClicked(broken, 0);
	QVERIFY(window.currentText());
	QCOMPARE(absolute(window.currentText()->filePath()), absolute(QString(FAULTS) + "elements/odd.json"));
	QCOMPARE(window.currentText()->editor()->textCursor().blockNumber() + 1, broken->text(columnLine).toInt());
}

// the files of the project, each once; a row opens its file at the element (EDIT-PROJ-6)
void TestChecks::test_check_project()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(FAULTS) + "CYBERIADA.md"));
	QVERIFY(entry(window, "The parts") && entry(window, "The parts")->text(ProjectView::columnMarker).isEmpty());
	window.findChild<QAction*>("actionCheckProject")->trigger();
	QVERIFY(!entry(window, "The parts")->text(ProjectView::columnMarker).isEmpty());
	QVERIFY(!entry(window, "The events")->text(ProjectView::columnMarker).isEmpty());
	QVERIFY(entry(window, "The events")->toolTip(0).contains("'ko'"));
	// an information marks nothing
	QVERIFY(entry(window, "Another language")->text(ProjectView::columnMarker).isEmpty());
	// the program of run/ is in no entry
	QVERIFY(row(list(window), "other.graphml", QString()));

	QTreeWidgetItem* finding = row(list(window), "parts-arch.graphml", "ghost");
	QVERIFY(finding);
	emit list(window)->itemClicked(finding, 0);
	QCOMPARE(absolute(window.getModel()->documentPath()), absolute(QString(FAULTS) + "parts-arch.graphml"));
	QCOMPARE(window.getScene()->selectedIds(), QStringList() << "ghost");
	// the link of no file, in the text
	finding = row(list(window), "CYBERIADA.md", QString());
	QVERIFY(finding);
	emit list(window)->itemClicked(finding, 0);
	QVERIFY(window.currentText());

	// another project has its own marks
	QVERIFY(open(window, QString(BOX) + "CYBERIADA.md"));
	QVERIFY(entry(window, "The box on")->text(ProjectView::columnMarker).isEmpty());
	QVERIFY(open(window, QString(FAULTS) + "CYBERIADA.md"));
	QVERIFY(entry(window, "The parts")->text(ProjectView::columnMarker).isEmpty());
}

// the open tabs are checked as edited and outlined; an edit greys the rows of its file alone
void TestChecks::test_project_edit()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, QString(FAULTS) + "wires-arch.graphml"));
	QString error;
	ArchEditor editor(window.getModel(), ArchElementItem::metrics());
	QVERIFY2(editor.remove("w2", &error), qPrintable(error));
	window.findChild<QAction*>("actionCheckProject")->trigger();
	QVERIFY(!row(list(window), "wires-arch.graphml", "w2"));
	QTreeWidgetItem* own = row(list(window), "wires-arch.graphml", "w1");
	QTreeWidgetItem* other = row(list(window), "parts-arch.graphml", "ghost");
	QVERIFY(own && other);
	QCOMPARE(marked(window, QStringList() << "pc" << "v5"), QStringList() << "pc");
	window.getModel()->undoStack()->undo();
	QVERIFY(grey(own));
	QVERIFY(!grey(other));
	QCOMPARE(marked(window, QStringList() << "pc" << "v5"), QStringList());
}

// F7 of a data description (EDIT-DATA-1): the text as edited, the rows of its lines and of the
// programs that differ from it, the texts of the open tabs in the check of the project
void TestChecks::test_data()
{
	CyberiadaSMEditorWindow window;
	QVERIFY(open(window, "texts/settings.json"));
	QVERIFY(!window.actionCheck->isEnabled());
	QVERIFY(open(window, QString(DATA) + "values.json"));
	QVERIFY(window.actionCheck->isEnabled());
	window.actionCheck->trigger();
	QVERIFY(!list(window)->isColumnHidden(columnFile));
	// the order of the two constants out of sync in the program is that of the data
	QTreeWidgetItem* program = row(list(window), "meter.graphml", "cconst");
	QVERIFY(program && program->text(columnMessage).startsWith("R2_OHM/ 22000L"));
	QTreeWidgetItem* own = row(list(window), QString(), QString());
	QVERIFY(own && own->text(columnMessage).startsWith("T: "));
	TextDocument* text = window.currentText();
	emit list(window)->itemClicked(own, 0);
	QCOMPARE(text->editor()->textCursor().blockNumber() + 1, own->text(columnLine).toInt());

	// an edit greys the rows, the next check reads it, the one of the program too
	const QString before = text->text();
	QVERIFY(text->replaceText(QString(before).replace("\"from\": \"R2.R\",\n             \"ontology\"",
	                                                   "\"value\": 22,\n             \"ontology\""), "edit"));
	QVERIFY(text->text() != before);
	QVERIFY(grey(own));
	window.actionCheck->trigger();
	program = row(list(window), "meter.graphml", "cconst");
	QVERIFY(program && program->text(columnMessage).startsWith("L_M "));
	emit list(window)->itemClicked(program, 0);
	QCOMPARE(absolute(window.getModel()->documentPath()), absolute(QString(DATA) + "meter.graphml"));
	QVERIFY(window.actionCheck->isEnabled());
	window.actionCheck->trigger();
	program = row(list(window), QString(), "cconst");
	QVERIFY(program && program->text(columnMessage).startsWith("L_M "));
	window.findChild<QAction*>("actionCheckProject")->trigger();
	program = row(list(window), "meter.graphml", "cconst");
	QVERIFY(program && program->text(columnMessage).startsWith("L_M "));
	QVERIFY(!entry(window, "The values")->text(ProjectView::columnMarker).isEmpty());

	// a broken text is still the data description
	text->undoStack()->undo();
	QVERIFY(open(window, QString(DATA) + "broken.json"));
	QVERIFY(window.actionCheck->isEnabled());
	window.actionCheck->trigger();
	QCOMPARE(list(window)->topLevelItemCount(), 1);
	QCOMPARE(list(window)->topLevelItem(0)->text(columnLine), QString("3"));
}

#include "l4_runner.h"
L4_TEST_MAIN("checks", TestChecks)
#include "l4-checks.moc"
