/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process tests of the disk check of the open tabs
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
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QUndoStack>
#include "smeditor_window.h"
#include "cyberiadasm_model.h"
#include "cyberiadasm_editor_document.h"
#include "comparison_document.h"
#include "code_editor.h"
#include "disk_bar.h"
#include "disk_state.h"
#include "markdown_view.h"
#include "text_document.h"

// the disk check (EDIT-DOC-13..18, 20, docs/GIT.md): a file changed under an open tab by
// another program — the tab gets the bar; after a git verb of the editor a clean tab reads it again
class TestDisk: public QObject {
	Q_OBJECT

private slots:
	void init();
	void cleanup();
	void test_state();
	void test_clean_reload();
	void test_touched();
	void test_edited_bar();
	void test_answer_reload();
	void test_answer_compare();
	void test_absent();
	void test_absent_close();
	void test_unreadable();
	void test_save_guard();
	void test_bar_follows_tab();
	void test_text_reload();
	void test_text_reload_undo();
	void test_clean_keep();
	void test_git_follow();
	void test_tab_mark();
	void test_watcher();

private:
	// a copy of a test diagram in the temporary folder, open in a tab
	CyberiadaSMEditorDocument* openCopy(const QString& source, const QString& name);
	// the bytes of a test diagram written over the file, as another program does
	void writeOver(const QString& path, const QString& source);
	static int stateCount(CyberiadaSMModel* model);
	// the button of the pending prompt clicked once it is up
	void answerPrompt(const QString& text);
	// a copy of the Markdown test text open in a tab
	TextDocument* openText(const QString& name);
	static void writeText(const QString& path, const QByteArray& bytes);

	CyberiadaSMEditorWindow* window = nullptr;
	QTemporaryDir* dir = nullptr;
};

void TestDisk::init()
{
	dir = new QTemporaryDir();
	QVERIFY(dir->isValid());
	window = new CyberiadaSMEditorWindow();
	window->resize(1200, 800);
	window->show();
	QVERIFY(QTest::qWaitForWindowExposed(window));
}

void TestDisk::cleanup()
{
	// the prompts of the closing window are not asked: the tabs go as they are
	while (window->documentCount() > 1) window->closeDocument(window->tabAt(0), true);
	delete window;
	window = nullptr;
	delete dir;
	dir = nullptr;
}

CyberiadaSMEditorDocument* TestDisk::openCopy(const QString& source, const QString& name)
{
	QString path = dir->filePath(name);
	QFile::remove(path);
	if (!QFile::copy(source, path)) return nullptr;
	QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
	QString error;
	if (!window->openFile(path, &error)) return nullptr;
	return window->currentDocument();
}

void TestDisk::writeOver(const QString& path, const QString& source)
{
	QFile in(source);
	QVERIFY(in.open(QIODevice::ReadOnly));
	QByteArray bytes = in.readAll();
	QFile out(path);
	QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QCOMPARE(out.write(bytes), qint64(bytes.size()));
	out.close();
}

int TestDisk::stateCount(CyberiadaSMModel* model)
{
	if (!model->rootDocument()) return 0;
	return int(model->rootDocument()->find_elements_by_type(Cyberiada::elementSimpleState).size() +
	           model->rootDocument()->find_elements_by_type(Cyberiada::elementCompositeState).size());
}

TextDocument* TestDisk::openText(const QString& name)
{
	QString path = dir->filePath(name);
	QFile::remove(path);
	if (!QFile::copy("texts/notes.md", path)) return nullptr;
	QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
	QString error;
	if (!window->openFile(path, &error)) return nullptr;
	return window->currentText();
}

void TestDisk::writeText(const QString& path, const QByteArray& bytes)
{
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	QCOMPARE(file.write(bytes), qint64(bytes.size()));
	file.close();
}

void TestDisk::answerPrompt(const QString& text)
{
	QTimer::singleShot(50, [text]() {
		QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
		if (!box) return;
		for (QAbstractButton* button : box->buttons()) {
			if (button->text().remove('&') == text) {
				button->click();
				return;
			}
		}
	});
}

// the remembered state against the file: the same, touched, changed, gone
void TestDisk::test_state()
{
	QString path = dir->filePath("state.txt");
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write("one");
	file.close();
	DiskState remembered = DiskState::read(path);
	QVERIFY(remembered.exists);
	QCOMPARE(remembered.size, qint64(3));
	QVERIFY(!remembered.digest.isEmpty());
	DiskState now;
	// read at once after the write, the state is too close to the file's time: the bytes
	// are read again and taken
	QCOMPARE(checkDiskState(remembered, path, &now), DiskCheck::touched);
	QCOMPARE(now.digest, remembered.digest);
	// a state read long after the file's time ends the check at the size and the time
	DiskState settled = remembered;
	settled.checked = remembered.modified.addSecs(60);
	QCOMPARE(checkDiskState(settled, path, &now), DiskCheck::same);

	QVERIFY(file.open(QIODevice::ReadWrite));
	QVERIFY(file.setFileTime(remembered.modified.addSecs(10), QFileDevice::FileModificationTime));
	file.close();
	QCOMPARE(checkDiskState(remembered, path, &now), DiskCheck::touched);
	QCOMPARE(now.digest, remembered.digest);

	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write("two");
	file.close();
	QCOMPARE(checkDiskState(remembered, path, &now), DiskCheck::changed);
	QVERIFY(now.digest != remembered.digest);

	QVERIFY(QFile::remove(path));
	QCOMPARE(checkDiskState(remembered, path, &now), DiskCheck::gone);
	QVERIFY(!now.exists);
}

// EDIT-DOC-14/15: a tab without edits gets the bar, Reload reads the file, its history emptied
void TestDisk::test_clean_reload()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	int before = stateCount(doc->model());
	QVERIFY(before > 0);
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	QCOMPARE(stateCount(doc->model()), before);
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);
	QVERIFY(doc->isClean());
	QCOMPARE(window->diskBar()->text(), QString("h.graphml changed on disk"));
	QCOMPARE(window->diskBar()->keepButton()->text(), QString("Keep"));
	QVERIFY(!window->diskBar()->compareButton()->isHidden());
	QString error;
	QVERIFY2(window->answerDiskBar("reload", &error), qPrintable(error));
	QVERIFY(stateCount(doc->model()) != before);
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
	QVERIFY(doc->isClean());
	QCOMPARE(doc->undoStack()->count(), 0);
	QVERIFY(window->diskBar()->isHidden());
	// the tree shows the document read again
	QVERIFY(window->getModel() == doc->model());
}

// EDIT-DOC-13: a touch, the same bytes at another time, reads nothing
void TestDisk::test_touched()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	const Cyberiada::LocalDocument* root = doc->model()->rootDocument();
	QFile file(doc->filePath());
	QVERIFY(file.open(QIODevice::ReadWrite));
	QDateTime later = doc->diskState().modified.addSecs(10);
	QVERIFY(file.setFileTime(later, QFileDevice::FileModificationTime));
	file.close();
	window->checkDisk();
	QVERIFY(doc->model()->rootDocument() == root);
	QCOMPARE(doc->diskState().modified, later);
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
}

// EDIT-DOC-15: an edited tab keeps its edits under the bar; Keep my edits takes the file
void TestDisk::test_edited_bar()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	CyberiadaSMModel* m = doc->model();
	QVERIFY(m->updateTitle(m->elementToIndex(m->idToElement("n0")), "Edited"));
	int steps = doc->undoStack()->count();
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);
	QVERIFY(doc->diskBarShown());
	QVERIFY(!window->diskBar()->isHidden());
	QCOMPARE(window->diskBar()->text(), QString("h.graphml changed on disk"));
	QVERIFY(!window->diskBar()->reloadButton()->isHidden());
	QCOMPARE(window->diskBar()->keepButton()->text(), QString("Keep my edits"));
	QVERIFY(!window->diskBar()->compareButton()->isHidden());
	QVERIFY(window->diskBar()->closeButton()->isHidden());
	QCOMPARE(doc->undoStack()->count(), steps);
	QCOMPARE(QString::fromStdString(m->idToElement("n0")->get_name()), QString("Edited"));
	// a second check keeps the bar and the edits
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);

	QString error;
	QVERIFY(window->answerDiskBar("keep", &error));
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
	QVERIFY(window->diskBar()->isHidden());
	QCOMPARE(doc->undoStack()->count(), steps);
	// the tab differs from the file: the edits undone leave it modified
	doc->undoStack()->setIndex(0);
	QVERIFY(!doc->isClean());
	doc->undoStack()->setIndex(steps);
	// the file as it is now is the remembered one: a Save asks nothing (EDIT-DOC-17)
	QVERIFY(window->confirmDiskOverwrite(doc, &error));
	// an answer the bar does not offer is refused
	QVERIFY(!window->answerDiskBar("keep", &error));
	QVERIFY(!error.isEmpty());
}

// EDIT-DOC-15: Reload drops the edits and reads the file
void TestDisk::test_answer_reload()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	CyberiadaSMModel* m = doc->model();
	QVERIFY(m->updateTitle(m->elementToIndex(m->idToElement("n0")), "Edited"));
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);
	QString error;
	QVERIFY(!window->answerDiskBar("close", &error));
	QVERIFY(window->answerDiskBar("reload", &error));
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
	QVERIFY(doc->isClean());
	QCOMPARE(doc->undoStack()->count(), 0);
	QVERIFY(!m->idToElement("n0") || m->idToElement("n0")->get_name() != "Edited");
	QVERIFY(window->diskBar()->isHidden());
}

// EDIT-DOC-15: Compare opens a diff tab of the file against the tab, the bar kept
void TestDisk::test_answer_compare()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	CyberiadaSMModel* m = doc->model();
	QVERIFY(m->updateTitle(m->elementToIndex(m->idToElement("n0")), "Edited"));
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	int tabs = window->documentCount();
	QString error;
	QVERIFY2(window->answerDiskBar("compare", &error), qPrintable(error));
	QCOMPARE(window->documentCount(), tabs + 1);
	QVERIFY(window->currentComparison());
	QVERIFY(window->currentComparison()->title().contains("h.graphml"));
	// the diff tab has no bar; the tab of the file keeps its own
	QVERIFY(window->diskBar()->isHidden());
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);
	window->setCurrentDocument(doc);
	QVERIFY(!window->diskBar()->isHidden());
}

// EDIT-DOC-16: a gone file counts as modified; Keep closes the bar, the bytes back
// close it with the modification
void TestDisk::test_absent()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	QString path = doc->filePath();
	QVERIFY(QFile::remove(path));
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskAbsent);
	QVERIFY(!doc->isClean());
	QCOMPARE(window->diskBar()->text(), QString("h.graphml is not on disk"));
	QVERIFY(window->diskBar()->reloadButton()->isHidden());
	QVERIFY(!window->diskBar()->closeButton()->isHidden());
	QVERIFY(window->tabBar()->tabText(window->tabBar()->currentIndex()).endsWith("*"));
	QString error;
	QVERIFY(!window->answerDiskBar("reload", &error));
	QVERIFY(window->answerDiskBar("keep", &error));
	QVERIFY(window->diskBar()->isHidden());
	QVERIFY(!doc->isClean());
	// a further check leaves the dismissed bar closed
	window->checkDisk();
	QVERIFY(window->diskBar()->isHidden());
	// the file back as the tab read it: unmodified again
	QVERIFY(QFile::copy("diagrams/hierarchy.graphml", path));
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
	QVERIFY(doc->isClean());
}

// EDIT-DOC-16: Close closes the tab of a gone file without a question
void TestDisk::test_absent_close()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	QVERIFY(openCopy("diagrams/geometry.graphml", "g.graphml"));
	window->setCurrentDocument(doc);
	int tabs = window->documentCount();
	QVERIFY(QFile::remove(doc->filePath()));
	window->checkDisk();
	QString error;
	QVERIFY(window->answerDiskBar("close", &error));
	QCOMPARE(window->documentCount(), tabs - 1);
}

// EDIT-DOC-14: a file that cannot be read keeps the tab as it was, under the bar
void TestDisk::test_unreadable()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	int before = stateCount(doc->model());
	QFile file(doc->filePath());
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write("not a diagram");
	file.close();
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);
	QString error;
	QVERIFY(!window->answerDiskBar("reload", &error));
	QVERIFY(!error.isEmpty());
	QCOMPARE(doc->diskStatus(), EditorDocument::diskUnreadable);
	QCOMPARE(stateCount(doc->model()), before);
	QCOMPARE(window->diskBar()->text(), QString("h.graphml changed on disk and cannot be read"));
	QVERIFY(window->diskBar()->compareButton()->isHidden());
	// a readable file again: the bar offers it, Reload reads it
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	QCOMPARE(doc->diskStatus(), EditorDocument::diskChanged);
	QCOMPARE(stateCount(doc->model()), before);
	QVERIFY2(window->answerDiskBar("reload", &error), qPrintable(error));
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
	QVERIFY(stateCount(doc->model()) != before);
	// a git verb of the editor reading a file that cannot be read: the bar says so
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write("not a diagram");
	file.close();
	window->checkDisk(nullptr, true);
	QCOMPARE(doc->diskStatus(), EditorDocument::diskUnreadable);
}

// EDIT-DOC-17: a Save over a file changed since the read asks first, the batch refuses
void TestDisk::test_save_guard()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	CyberiadaSMModel* m = doc->model();
	QVERIFY(m->updateTitle(m->elementToIndex(m->idToElement("n0")), "Edited"));
	QString error;
	QVERIFY(window->confirmDiskOverwrite(doc, &error));
	// the change not seen yet counts too
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	qApp->setProperty("batchMode", true);
	QVERIFY(!window->confirmDiskOverwrite(doc, &error));
	qApp->setProperty("batchMode", QVariant());
	QVERIFY(error.contains("changed on disk"));
	answerPrompt(tr("Cancel"));
	QVERIFY(!window->confirmDiskOverwrite(doc, nullptr));
	answerPrompt(tr("Overwrite"));
	QVERIFY(window->confirmDiskOverwrite(doc, nullptr));
	// Save asks, writes, and the file written is the remembered one
	answerPrompt(tr("Overwrite"));
	window->actionSave->trigger();
	QVERIFY(doc->isClean());
	DiskCheck saved = checkDiskState(doc->diskState(), doc->filePath(), nullptr);
	QVERIFY(saved == DiskCheck::same || saved == DiskCheck::touched);
}

// EDIT-DOC-15: the bar is the active tab's
void TestDisk::test_bar_follows_tab()
{
	CyberiadaSMEditorDocument* first = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(first);
	CyberiadaSMModel* m = first->model();
	QVERIFY(m->updateTitle(m->elementToIndex(m->idToElement("n0")), "Edited"));
	CyberiadaSMEditorDocument* second = openCopy("diagrams/geometry.graphml", "g.graphml");
	QVERIFY(second && second != first);
	writeOver(first->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	QVERIFY(window->diskBar()->isHidden());
	window->setCurrentDocument(first);
	QVERIFY(!window->diskBar()->isHidden());
	window->setCurrentDocument(second);
	QVERIFY(window->diskBar()->isHidden());
}

// EDIT-DOC-14/15: a text tab gets the bar, Reload reads its file, the cursor kept
void TestDisk::test_text_reload()
{
	TextDocument* text = openText("notes.md");
	QVERIFY(text);
	QString path = text->filePath();
	QString old = text->text();
	QTextCursor cursor = text->editor()->textCursor();
	cursor.setPosition(2);
	text->editor()->setTextCursor(cursor);
	writeText(path, "# Rewritten\n\nby another program\n");
	window->checkDisk();
	QCOMPARE(text->text(), old);
	QCOMPARE(text->diskStatus(), EditorDocument::diskChanged);
	QCOMPARE(window->diskBar()->text(), QString("notes.md changed on disk"));
	QString error;
	QVERIFY2(window->answerDiskBar("reload", &error), qPrintable(error));
	QCOMPARE(text->text(), QString("# Rewritten\n\nby another program\n"));
	QCOMPARE(text->editor()->textCursor().position(), 2);
	QVERIFY(text->isClean());
	QVERIFY(window->diskBar()->isHidden());
	// an edited text gets the bar
	text->editor()->insertPlainText("x");
	QVERIFY(!text->isClean());
	writeText(path, "third\n");
	window->checkDisk();
	QCOMPARE(text->diskStatus(), EditorDocument::diskChanged);
	QVERIFY(text->text().contains("x"));
}

// EDIT-DOC-14: a text reload is one undo step: Undo brings the old text back, modified;
// a Markdown page rendered read-only shows the text read
void TestDisk::test_text_reload_undo()
{
	TextDocument* text = openText("notes.md");
	QVERIFY(text);
	QString old = text->text();
	window->actionReadOnly->trigger();
	QVERIFY(text->showsRendered());
	writeText(text->filePath(), "# Rewritten\n");
	window->checkDisk();
	QString error;
	QVERIFY2(window->answerDiskBar("reload", &error), qPrintable(error));
	QCOMPARE(text->text(), QString("# Rewritten\n"));
	MarkdownView* view = text->page()->findChild<MarkdownView*>();
	QVERIFY(view);
	QCOMPARE(view->toPlainText().trimmed(), QString("Rewritten"));
	QVERIFY(text->isClean());
	QCOMPARE(text->undoStack()->count(), 1);
	QCOMPARE(text->undoStack()->undoText(), QString("reload from disk"));
	text->undoStack()->undo();
	QCOMPARE(text->text(), old);
	QVERIFY(!text->isClean());
	text->undoStack()->redo();
	QCOMPARE(text->text(), QString("# Rewritten\n"));
	QVERIFY(text->isClean());
}

// EDIT-DOC-15: Keep in a tab without edits makes it modified; a Save then asks nothing
void TestDisk::test_clean_keep()
{
	TextDocument* text = openText("notes.md");
	QVERIFY(text);
	QString old = text->text();
	writeText(text->filePath(), "another\n");
	window->checkDisk();
	QCOMPARE(text->diskStatus(), EditorDocument::diskChanged);
	QString error;
	QVERIFY(window->answerDiskBar("keep", &error));
	QCOMPARE(text->text(), old);
	QCOMPARE(text->diskStatus(), EditorDocument::diskOk);
	QVERIFY(!text->isClean());
	QVERIFY(window->tabBar()->tabText(window->tabBar()->currentIndex()).endsWith("*"));
	QVERIFY(window->diskBar()->isHidden());
	qApp->setProperty("batchMode", true);
	bool asked = !window->confirmDiskOverwrite(text, &error);
	qApp->setProperty("batchMode", QVariant());
	QVERIFY(!asked);
	window->actionSave->trigger();
	QVERIFY(text->isClean());
	QFile file(text->filePath());
	QVERIFY(file.open(QIODevice::ReadOnly));
	QCOMPARE(QString::fromUtf8(file.readAll()), old);
}

// EDIT-DOC-14: after a git verb of the editor a clean tab reads its file without the bar, an
// edited one gets it
void TestDisk::test_git_follow()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	int before = stateCount(doc->model());
	TextDocument* text = openText("notes.md");
	QVERIFY(text);
	QString old = text->text();
	text->editor()->insertPlainText("x");
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	writeText(text->filePath(), "switched\n");
	window->checkDisk(nullptr, true);
	QVERIFY(stateCount(doc->model()) != before);
	QCOMPARE(doc->diskStatus(), EditorDocument::diskOk);
	QVERIFY(doc->isClean());
	QCOMPARE(text->diskStatus(), EditorDocument::diskChanged);
	QVERIFY(text->text().contains("x"));
	// a clean text follows as one undo step
	window->closeDocument(text, true);
	text = openText("notes.md");
	QVERIFY(text);
	writeText(text->filePath(), "switched\n");
	window->checkDisk(nullptr, true);
	QCOMPARE(text->text(), QString("switched\n"));
	QCOMPARE(text->diskStatus(), EditorDocument::diskOk);
	QCOMPARE(text->undoStack()->count(), 1);
	QVERIFY(window->diskBar()->isHidden());
	text->undoStack()->undo();
	QCOMPARE(text->text(), old);
}

// EDIT-DOC-20: a tab with a bar carries the warning icon and the status in its tooltip
void TestDisk::test_tab_mark()
{
	CyberiadaSMEditorDocument* first = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(first);
	TextDocument* second = openText("notes.md");
	QVERIFY(second);
	int a = window->tabBar()->currentIndex() == 0 ? 1 : 0;
	int b = 1 - a;
	QVERIFY(window->tabBar()->tabIcon(a).isNull());
	QCOMPARE(window->tabBar()->tabToolTip(a), first->filePath());
	writeOver(first->filePath(), "diagrams/geometry.graphml");
	window->checkDisk();
	QVERIFY(window->diskBar()->isHidden());
	QVERIFY(!window->tabBar()->tabIcon(a).isNull());
	QCOMPARE(window->tabBar()->tabToolTip(a), first->filePath() + "\nchanged on disk");
	QVERIFY(window->tabBar()->tabIcon(b).isNull());
	QVERIFY(QFile::remove(second->filePath()));
	window->checkDisk();
	QCOMPARE(window->tabBar()->tabToolTip(b), second->filePath() + "\nnot on disk");
	QString error;
	QVERIFY(window->answerDiskBar("keep", &error));
	QVERIFY(window->tabBar()->tabIcon(b).isNull());
	QCOMPARE(window->tabBar()->tabToolTip(b), second->filePath());
	window->setCurrentDocument(first);
	QVERIFY(window->answerDiskBar("reload", &error));
	QVERIFY(window->tabBar()->tabIcon(a).isNull());
	QCOMPARE(window->tabBar()->tabToolTip(a), first->filePath());
}

// EDIT-DOC-13: the watcher checks a file changed while the editor runs, a file
// replaced by a rename too
void TestDisk::test_watcher()
{
	CyberiadaSMEditorDocument* doc = openCopy("diagrams/hierarchy.graphml", "h.graphml");
	QVERIFY(doc);
	int before = stateCount(doc->model());
	QString error;
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	QTRY_COMPARE_WITH_TIMEOUT(doc->diskStatus(), EditorDocument::diskChanged, 5000);
	QVERIFY(!window->diskBar()->isHidden());
	QVERIFY2(window->answerDiskBar("reload", &error), qPrintable(error));
	int after = stateCount(doc->model());
	QVERIFY(after != before);
	// the way git and a save replace a file: a new file renamed over the old one
	QFile in("diagrams/hierarchy.graphml");
	QVERIFY(in.open(QIODevice::ReadOnly));
	QSaveFile out(doc->filePath());
	QVERIFY(out.open(QIODevice::WriteOnly));
	out.write(in.readAll());
	QVERIFY(out.commit());
	QTRY_COMPARE_WITH_TIMEOUT(doc->diskStatus(), EditorDocument::diskChanged, 5000);
	QVERIFY2(window->answerDiskBar("reload", &error), qPrintable(error));
	QCOMPARE(stateCount(doc->model()), before);
	// and the replaced file is watched again
	writeOver(doc->filePath(), "diagrams/geometry.graphml");
	QTRY_COMPARE_WITH_TIMEOUT(doc->diskStatus(), EditorDocument::diskChanged, 5000);
}

#include "l4_runner.h"
L4_TEST_MAIN("disk", TestDisk)
#include "l4-disk.moc"
