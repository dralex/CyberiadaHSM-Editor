/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process test of the Assistant dock and menu (see docs/TESTING.md, L4)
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
#include <QAction>
#include <QComboBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include "assistant_view.h"
#include "code_editor.h"
#include "cyberiadasm_editor_scene.h"
#include "llm_profiles.h"
#include "plugin_dock.h"
#include "settings_manager.h"
#include "smeditor_window.h"
#include "text_document.h"

#define WAIT_MS 10000

class TestAssistant: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void cleanup();
	void test_closed_at_first();
	void test_dialog();
	void test_blocks();
	void test_follows_edits();
	void test_summary();
	void test_limit();
	void test_answer_links();
	void test_context();
	void test_tabs();
	void test_selection_of_text();
	void test_finding();
	void test_request_tab();
	void test_server_log();
	void test_permission();
	void test_no_profile();
	void test_kept();

private:
	// a profile that answers from a file, the only one and the default
	void profile(const QStringList& answers, int contextSize = 0);
	static void ask(CyberiadaSMEditorWindow& window, const QString& text);
	static QString shown(CyberiadaSMEditorWindow& window);
	static QStringList titles(CyberiadaSMEditorWindow& window);
	static QAction* action(CyberiadaSMEditorWindow& window, const char* name);
	static void follow(CyberiadaSMEditorWindow& window, const QString& action);
	QTemporaryDir settings;
};

void TestAssistant::initTestCase()
{
	// the profiles and the dialogs must not reach the folders the other cases share
	QVERIFY(settings.isValid());
	QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settings.path());
	qputenv("XDG_DATA_HOME", settings.filePath("data").toLocal8Bit());
}

void TestAssistant::cleanup()
{
	SettingsManager::instance().setShowAssistant(false);
	QSettings().remove("models");
	QSettings().remove("assistant");
}

void TestAssistant::profile(const QStringList& answers, int contextSize)
{
	QFile f(settings.filePath("answers.json"));
	if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(QJsonArray::fromStringList(answers)).toJson());
	LlmProfile p;
	p.name = "answers";
	p.model = "m";
	p.protocol = LLM_PROTOCOL_REPLAY;
	p.url = f.fileName();
	p.contextSize = contextSize;
	LlmProfiles::instance().store(QList<LlmProfile>() << p, "answers");
}

void TestAssistant::ask(CyberiadaSMEditorWindow& window, const QString& text)
{
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	window.assistantView()->input()->setPlainText(text);
	QTest::keyClick(window.assistantView()->input(), Qt::Key_Return);
	QVERIFY(!spy.isEmpty() || spy.wait(WAIT_MS));
}

QString TestAssistant::shown(CyberiadaSMEditorWindow& window)
{
	return window.assistantView()->transcript()->toPlainText();
}

QStringList TestAssistant::titles(CyberiadaSMEditorWindow& window)
{
	QStringList list;
	for (const AssistantItem& i: window.assistant()->dialog().context()) list << i.title;
	return list;
}

QAction* TestAssistant::action(CyberiadaSMEditorWindow& window, const char* name)
{
	return window.findChild<QAction*>(name);
}

// a link of the messages clicked
void TestAssistant::follow(CyberiadaSMEditorWindow& window, const QString& action)
{
	AssistantTranscript* t = window.assistantView()->transcript();
	QVERIFY2(t->toHtml().contains(t->address(action)), qPrintable(action));
	QMetaObject::invokeMethod(t, "anchorClicked", Q_ARG(QUrl, QUrl(t->address(action))));
	QCoreApplication::processEvents();
}

// the dock is closed until it is opened, and stays when the tabs change (EDIT-LLM-4)
void TestAssistant::test_closed_at_first()
{
	profile(QStringList());
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.assistantDock->isHidden());
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	action(window, "actionShowAssistant")->trigger();
	QVERIFY(!window.assistantDock->isHidden());
	QVERIFY(SettingsManager::instance().getShowAssistant());
	// a new dialog has the active document (EDIT-LLM-5)
	QCOMPARE(titles(window), QStringList() << "lift.graphml");
	QCOMPARE(window.assistantView()->profileBox()->currentText(), QString("answers"));
	QVERIFY(window.openFile("texts/notes.md"));
	QVERIFY(!window.assistantDock->isHidden());
	QCOMPARE(titles(window), QStringList() << "lift.graphml");
	window.assistantDock->close();
	QVERIFY(!SettingsManager::instance().getShowAssistant());
}

void TestAssistant::test_dialog()
{
	profile(QStringList() << "After **5 s**.\n\n```\nDoorsOpen timer1.TIMEOUT -> Idle\n```" << "second");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	action(window, "actionShowAssistant")->trigger();
	AssistantView* view = window.assistantView();
	QVERIFY(!view->sendButton()->isEnabled() && !view->stopButton()->isEnabled());
	// Shift+Return is a new line, Return sends
	QTest::keyClicks(view->input(), "when do");
	QTest::keyClick(view->input(), Qt::Key_Return, Qt::ShiftModifier);
	QTest::keyClicks(view->input(), "they close");
	QCOMPARE(view->input()->toPlainText(), QString("when do\nthey close"));
	QVERIFY(view->sendButton()->isEnabled());
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	QTest::keyClick(view->input(), Qt::Key_Return);
	QVERIFY(view->stopButton()->isEnabled() && !view->newButton()->isEnabled());
	QVERIFY(spy.wait(WAIT_MS));
	QVERIFY(view->input()->toPlainText().isEmpty());
	const QString text = shown(window);
	// the answer is drawn as Markdown
	QVERIFY(text.contains("After 5 s.") && text.contains("timer1.TIMEOUT -> Idle") && !text.contains("```"));
	QVERIFY(text.contains("[+]") && text.contains("Instructions") && text.contains("lift.graphml"));
	view->updateNext();
	QVERIFY2(view->nextText().startsWith("Next request: 2 part"), qPrintable(view->nextText()));
	// New Dialog starts over
	action(window, "actionDialogDocument")->trigger();
	QVERIFY(window.assistant()->dialog().isEmpty() && shown(window).isEmpty());
}

// a block is closed at first, opened by its [+], with the exact text sent (EDIT-LLM-9)
void TestAssistant::test_blocks()
{
	profile(QStringList() << "A1" << "A2");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	action(window, "actionShowAssistant")->trigger();
	ask(window, "one");
	QVERIFY(!shown(window).contains("sm Lift"));
	follow(window, "block/0/1");
	QVERIFY(shown(window).contains("[-]") && shown(window).contains("sm Lift"));
	follow(window, "block/0/1");
	QVERIFY(!shown(window).contains("sm Lift"));
	ask(window, "two");
	QVERIFY(shown(window).contains("same as before"));
	// an unchanged block shows the text it stands for
	follow(window, "block/2/1");
	QVERIFY(shown(window).contains("sm Lift"));
	window.assistant()->removeItem(window.assistant()->dialog().context().first().key);
	QVERIFY(shown(window).contains("no longer sent"));
	QVERIFY(window.assistantView()->contextLabel()->text().contains("No documents"));
}

// the unsaved edits are sent, of a diagram and of a text (EDIT-LLM-8)
void TestAssistant::test_follows_edits()
{
	profile(QStringList() << "A1" << "A2");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	QString error;
	QVERIFY(window.newAssistant(QStringList(), false, &error));
	QVERIFY(window.addToAssistant("texts/notes.md", &error));
	ask(window, "one");
	Cyberiada::Element* idle = window.getModel()->idToElement("idle");
	QVERIFY(idle && window.getModel()->updateTitle(window.getModel()->elementToIndex(idle), "Waiting"));
	QVERIFY(window.openFile("texts/notes.md"));
	window.currentText()->replaceText("changed\n", "edit");
	ask(window, "two");
	const QList<AssistantBlock>& blocks = window.assistant()->dialog().messages.at(2).blocks;
	QCOMPARE(blocks.at(1).state, AssistantBlock::Changed);
	QVERIFY(blocks.at(1).text.contains("state Waiting"));
	QVERIFY(blocks.at(2).text.contains("changed"));
	QVERIFY(window.closeDocument(window.currentTab(), true));
	// closed without a save: the file again
	const AssistantLoop::Next next = window.assistant()->next();
	QVERIFY(next.blocks.at(2).text.contains("traffic light"));
}

void TestAssistant::test_summary()
{
	profile(QStringList() << "A1" << "A2" << "A3" << "agreed");
	CyberiadaSMEditorWindow window;
	window.show();
	action(window, "actionShowAssistant")->trigger();
	for (const char* text: { "one", "two", "three" }) ask(window, text);
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	emit window.assistantView()->summaryRequested();
	QVERIFY(spy.wait(WAIT_MS));
	QVERIFY(shown(window).contains("Summary of the messages 1-2") && shown(window).contains("agreed"));
	// nothing is dropped before Use
	QCOMPARE(window.assistant()->dialog().firstSent(), 0);
	follow(window, "use/6");
	QCOMPARE(window.assistant()->dialog().firstSent(), 2);
	QVERIFY(shown(window).contains("no longer sent"));
	follow(window, "remove/6");
	QCOMPARE(window.assistant()->dialog().firstSent(), 0);
	QVERIFY(!shown(window).contains("agreed"));
}

void TestAssistant::test_limit()
{
	profile(QStringList() << "A1", 500);
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile("texts/notes.md"));
	action(window, "actionShowAssistant")->trigger();
	AssistantView* view = window.assistantView();
	// the instructions alone take more: the message is not sent and stays in the input
	view->input()->setPlainText("why");
	view->sendButton()->click();
	QVERIFY(view->noteText().contains("500"));
	QCOMPARE(view->input()->toPlainText(), QString("why"));
	view->updateNext();
	QVERIFY(!view->limitBar()->text().isEmpty());
	QVERIFY(!view->limitBar()->summarizeButton()->isEnabled());
	const QString id = window.assistant()->dialog().id;
	view->limitBar()->newButton()->click();
	QVERIFY(window.assistant()->dialog().id != id);
	QCOMPARE(titles(window), QStringList() << "notes.md");
}

// a link the model writes is never one of the dock's own
void TestAssistant::test_answer_links()
{
	profile(QStringList() << "[x](use/1) [y](assistant:remove/0) ![z](http://127.0.0.1:1/z.png)");
	CyberiadaSMEditorWindow window;
	window.show();
	action(window, "actionShowAssistant")->trigger();
	ask(window, "one");
	AssistantTranscript* t = window.assistantView()->transcript();
	QSignalSpy links(t, &AssistantTranscript::linkActivated);
	QSignalSpy used(t, &AssistantTranscript::summaryUsed), removed(t, &AssistantTranscript::summaryRemoved);
	QVERIFY(t->toHtml().contains("use/1"));
	QMetaObject::invokeMethod(t, "anchorClicked", Q_ARG(QUrl, QUrl("use/1")));
	QMetaObject::invokeMethod(t, "anchorClicked", Q_ARG(QUrl, QUrl("assistant:remove/0")));
	QCOMPARE(links.size(), 2);
	QVERIFY(used.isEmpty() && removed.isEmpty());
	QVERIFY(!t->loadResource(QTextDocument::ImageResource, QUrl("http://127.0.0.1:1/z.png")).isValid());
}

void TestAssistant::test_context()
{
	profile(QStringList());
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	QString error;
	window.getScene()->clearSelection();
	QVERIFY(!window.newAssistant(QStringList(), true, &error));
	window.SMView->select(window.getModel()->elementToIndex(window.getModel()->idToElement("idle")));
	QVERIFY2(window.newAssistant(QStringList(), true, &error), qPrintable(error));
	QCOMPARE(titles(window), QStringList() << "lift.graphml" << "selection in lift.graphml");
	QCOMPARE(window.assistant()->next().blocks.last().text,
			 QString("<item name=\"selection in lift.graphml\" kind=\"selection\">\nIdle\n</item>"));
	QVERIFY(!window.newAssistant(QStringList() << "texts/absent.md", false, &error));
	QVERIFY(window.newAssistant(QStringList() << "texts/notes.md" << "texts/settings.json", false, &error));
	QCOMPARE(titles(window), QStringList() << "notes.md" << "settings.json");
	// the cross after a name takes it out
	const QString key = QString::number(window.assistant()->dialog().context().first().key);
	QMetaObject::invokeMethod(window.assistantView()->contextLabel(), "linkActivated", Q_ARG(QString, key));
	QCOMPARE(titles(window), QStringList() << "settings.json");
	QVERIFY(window.removeFromAssistant("texts/settings.json", &error));
	QVERIFY(!window.removeFromAssistant("texts/settings.json", &error));
}

// a tab without a file: saved, its file goes on; closed, it leaves the dialog
void TestAssistant::test_tabs()
{
	profile(QStringList() << "A1");
	QTemporaryDir dir;
	CyberiadaSMEditorWindow window;
	window.show();
	TextDocument* first = window.newTextDocument("text");
	window.setCurrentDocument(first);
	first->replaceText("first", "edit");
	QString error;
	QVERIFY(window.newAssistant(QStringList(), false, &error));
	TextDocument* second = window.newTextDocument("text");
	window.setCurrentDocument(second);
	second->replaceText("second", "edit");
	emit action(window, "actionAddDocument")->triggered();
	QCOMPARE(titles(window).size(), 2);
	QVERIFY(first->saveAs(dir.filePath("first.txt"), &error));
	ask(window, "one");
	QCOMPARE(titles(window).first(), QString("first.txt"));
	QVERIFY(window.closeDocument(first, true) && window.closeDocument(second, true));
	QCOMPARE(titles(window), QStringList() << "first.txt");
	QCOMPARE(window.assistant()->next().error, QString());
}

void TestAssistant::test_selection_of_text()
{
	profile(QStringList());
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile("texts/notes.md"));
	QTextCursor cursor = window.currentText()->editor()->textCursor();
	cursor.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor, 2);
	cursor.movePosition(QTextCursor::EndOfLine, QTextCursor::KeepAnchor);
	window.currentText()->editor()->setTextCursor(cursor);
	action(window, "actionAskSelection")->trigger();
	QCOMPARE(titles(window), QStringList() << "notes.md" << "lines 1-3 of notes.md");
	QVERIFY(window.assistant()->next().blocks.last().text.contains("# The traffic light\n\nThe light"));
	QVERIFY(!window.assistantDock->isHidden());
}

void TestAssistant::test_finding()
{
	profile(QStringList());
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	PluginDiagnostic d;
	d.rule = "SEM-1";
	d.element = "idle";
	d.linked = true;
	d.message = "no way out";
	PluginDock* dock = window.findChild<PluginDock*>();
	dock->showDiagnostics(QList<PluginDiagnostic>() << d, window.currentTab());
	dock->diagnostics()->setCurrentItem(dock->diagnostics()->topLevelItem(0));
	action(window, "actionExplainFinding")->trigger();
	QCOMPARE(titles(window), QStringList() << "lift.graphml" << "finding");
	QVERIFY(window.assistant()->next().blocks.last().text.contains("Message: no way out"));
	// the message is proposed, not sent (EDIT-LLM-3)
	QVERIFY(!window.assistantView()->input()->toPlainText().isEmpty());
	QVERIFY(window.assistant()->dialog().isEmpty());
}

// the next request as a read-only text (EDIT-LLM-10)
void TestAssistant::test_request_tab()
{
	profile(QStringList());
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	action(window, "actionShowAssistant")->trigger();
	window.assistantView()->input()->setPlainText("why");
	window.assistantView()->requestButton()->click();
	TextDocument* text = window.currentText();
	QVERIFY(text && text->isReadOnly() && text->isClean());
	QCOMPARE(text->title(), QString("request"));
	QVERIFY(text->text().contains("# Role") && text->text().contains("sm Lift") && text->text().endsWith("why\n"));
	QVERIFY(window.assistant()->dialog().isEmpty());
}

// the requests of an answer and of the dialog, the wait for the first word (EDIT-LLM-26)
void TestAssistant::test_server_log()
{
	profile(QStringList() << "A1" << "A2");
	CyberiadaSMEditorWindow window;
	window.show();
	action(window, "actionShowAssistant")->trigger();
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	window.assistantView()->input()->setPlainText("one");
	window.assistantView()->sendButton()->click();
	QVERIFY(shown(window).contains("Waiting for the answer"));
	QVERIFY(spy.wait(WAIT_MS));
	QVERIFY(!shown(window).contains("Waiting for the answer"));
	ask(window, "two");
	const AssistantDialog& d = window.assistant()->dialog();
	QVERIFY(d.messages.at(1).log && d.messages.at(3).log);
	QCOMPARE(d.uncounted, 2);
	follow(window, QString("log/%1").arg(d.messages.at(1).log));
	QVERIFY(window.currentText() && window.currentText()->isReadOnly());
	QCOMPARE(window.currentText()->title(), QString("server log"));
	QVERIFY(window.currentText()->text().contains("===== request 1 =====") && !window.currentText()->text().contains("request 2"));
	action(window, "actionServerLog")->trigger();
	QVERIFY(window.currentText()->text().contains("===== answer 2 =====\n") && window.currentText()->text().contains("A2"));
	// another dialog starts a log of its own
	QString error;
	QVERIFY(window.newAssistant(QStringList() << "texts/notes.md", false, &error));
	QVERIFY(window.assistant()->serverLog().isEmpty());
}

// asked once per project, profile and server; a local server never (EDIT-LLM-3)
void TestAssistant::test_permission()
{
	LlmProfile p;
	p.name = p.model = "far";
	p.url = "https://api.example.com/v1";
	LlmProfile local = p;
	local.name = "near";
	local.url = "http://localhost:8080/v1";
	LlmProfiles::instance().store(QList<LlmProfile>() << p << local, "far");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	QString error;
	QVERIFY(window.newAssistant(QStringList(), false, &error));
	QVERIFY(!window.isAssistantAllowed());
	window.allowAssistant();
	QVERIFY(window.isAssistantAllowed());
	QVERIFY(window.addToAssistant("projects/names/meter.graphml", &error));
	QVERIFY(!window.isAssistantAllowed());
	window.allowAssistant();
	QVERIFY(window.isAssistantAllowed());
	p.url = "https://api.example.org/v1";
	LlmProfiles::instance().store(QList<LlmProfile>() << p << local, "far");
	window.updateAssistantProfile();
	QVERIFY(!window.isAssistantAllowed());
	emit window.assistantView()->profileChosen("near");
	QVERIFY(window.isAssistantAllowed());
}

void TestAssistant::test_no_profile()
{
	QSettings().setValue("models/profiles/size", 0);
	CyberiadaSMEditorWindow window;
	window.show();
	action(window, "actionShowAssistant")->trigger();
	AssistantView* view = window.assistantView();
	QVERIFY(view->contextLabel()->text().contains("No model is set up"));
	view->input()->setPlainText("why");
	QVERIFY(!view->sendButton()->isEnabled());
}

// a dialog is kept with its first message and goes on after a restart (EDIT-LLM-4)
void TestAssistant::test_kept()
{
	profile(QStringList() << "A1");
	QString id, folder;
	{
		CyberiadaSMEditorWindow window;
		window.show();
		QVERIFY(window.openFile("texts/notes.md"));
		action(window, "actionShowAssistant")->trigger();
		folder = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("assistant");
		id = window.assistant()->dialog().id;
		QVERIFY(!QFile::exists(folder + "/" + id + ".json"));
		ask(window, "a kept question");
		QVERIFY(QFile::exists(folder + "/" + id + ".json"));
	}
	AssistantDialog dialog;
	QVERIFY(AssistantStore(folder).load(id, &dialog));
	CyberiadaSMEditorWindow window;
	window.assistant()->setDialog(dialog);
	QVERIFY(shown(window).contains("a kept question") && shown(window).contains("A1"));
	QCOMPARE(window.assistant()->next().blocks.last().state, AssistantBlock::Same);
}

#include "l4_runner.h"
L4_TEST_MAIN("assistant", TestAssistant)
#include "l4-assistant.moc"
