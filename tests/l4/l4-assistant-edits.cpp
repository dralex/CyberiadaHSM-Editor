/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process test of the edits a model asks for (see docs/TESTING.md, L4)
 *
 * Copyright (C) 2027 Alexey Fedoseev <aleksey@fedoseev.net>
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
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUndoStack>
#include "assistant_view.h"
#include "cyberiadasm_editor_scene.h"
#include "diff_document.h"
#include "disk_state.h"
#include "document_operations.h"
#include "element_library.h"
#include "llm_profiles.h"
#include "dialogs/plugin_context_box.h"
#include "platform_catalog.h"
#include "plugin_dock.h"
#include "plugin_registry.h"
#include "plugin_session.h"
#include "plugin_session_view.h"
#include "settings_manager.h"
#include "smeditor_window.h"
#include "text_diff_document.h"
#include "text_document.h"

#define WAIT_MS 10000

struct Field {
	Field(const char* fieldName, const QJsonValue& fieldValue): name(fieldName), value(fieldValue) {}
	QString    name;
	QJsonValue value;
};
typedef QList<Field> Fields;

static QJsonObject op(const char* name, const Fields& fields)
{
	QJsonObject o;
	o.insert("op", name);
	for (const Field& f: fields) o.insert(f.name, f.value);
	return o;
}

class TestAssistantEdits: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void cleanup();
	void test_operations();
	void test_refusals_data();
	void test_refusals();
	void test_names();
	void test_places();
	void test_architecture();
	void test_text();
	void test_review();
	void test_direct();
	void test_ask();
	void test_outdated();
	void test_locked();
	void test_limit();
	void test_send_again();
	void test_kept();
	void test_project();
	void test_scope();
	void test_interface();
	void test_create();
	void test_create_direct();
	void test_context_box();
	void test_plugin_edits();

private:
	// the edits of one answer, then "done"
	void profile(const QJsonArray& answers, int requests = 5);
	static QJsonObject call(const char* tool, const QJsonObject& arguments);
	static QJsonObject edit(const QString& document, const QString& revision, const QJsonArray& operations);
	static QJsonObject answer(const QJsonArray& calls);
	static void ask(CyberiadaSMEditorWindow& window, const QString& text);
	static void follow(CyberiadaSMEditorWindow& window, const QString& action);
	static QString shown(CyberiadaSMEditorWindow& window);
	// of the active diagram
	static QString revision(CyberiadaSMEditorWindow& window);
	static const AssistantCall& last(CyberiadaSMEditorWindow& window);
	QTemporaryDir settings;
};

static std::string bufferOf(const QString& path)
{
	QFile f(path);
	if (!f.open(QIODevice::ReadOnly)) return std::string();
	return f.readAll().toStdString();
}

void TestAssistantEdits::initTestCase()
{
	QVERIFY(settings.isValid());
	QSettings::setPath(QSettings::defaultFormat(), QSettings::UserScope, settings.path());
	qputenv("XDG_DATA_HOME", settings.filePath("data").toLocal8Bit());
	qputenv(DATA_HOME_VARIABLE, settings.filePath("data").toLocal8Bit());
	// the cases open the files of the tests: no dialog is kept beside them
	SettingsManager::instance().setKeepDialogs(false);
	ElementLibrary::instance().setCustomPath(QStringList() << "../elements");
	PlatformCatalog::instance().setCustomPath(QStringList() << "platforms/good");
}

void TestAssistantEdits::cleanup()
{
	SettingsManager::instance().setShowAssistant(false);
	QSettings().remove("models");
	QSettings().remove("assistant");
	SettingsManager::instance().setKeepDialogs(false);
}

static void write(const QString& path, const QByteArray& text)
{
	QFile f(path);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write(text);
}

void TestAssistantEdits::profile(const QJsonArray& answers, int requests)
{
	QFile f(settings.filePath("answers.json"));
	if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(answers).toJson());
	LlmProfile p;
	p.name = "answers";
	p.model = "m";
	p.protocol = LLM_PROTOCOL_REPLAY;
	p.url = f.fileName();
	p.requests = requests;
	LlmProfiles::instance().store(QList<LlmProfile>() << p, "answers");
}

QJsonObject TestAssistantEdits::call(const char* tool, const QJsonObject& arguments)
{
	QJsonObject o;
	o.insert("name", tool);
	o.insert("arguments", arguments);
	return o;
}

QJsonObject TestAssistantEdits::edit(const QString& document, const QString& revision, const QJsonArray& operations)
{
	QJsonObject a;
	a.insert("document", document);
	a.insert("revision", revision);
	a.insert("operations", operations);
	return call("edit", a);
}

QJsonObject TestAssistantEdits::answer(const QJsonArray& calls)
{
	QJsonObject o;
	o.insert("calls", calls);
	return o;
}

void TestAssistantEdits::ask(CyberiadaSMEditorWindow& window, const QString& text)
{
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	window.assistantView()->input()->setPlainText(text);
	window.assistantView()->sendButton()->click();
	QVERIFY(!spy.isEmpty() || spy.wait(WAIT_MS));
	QCOMPARE(spy.size(), 1);
}

void TestAssistantEdits::follow(CyberiadaSMEditorWindow& window, const QString& action)
{
	AssistantTranscript* t = window.assistantView()->transcript();
	QVERIFY2(t->toHtml().contains(t->address(action)), qPrintable(action));
	QMetaObject::invokeMethod(t, "anchorClicked", Q_ARG(QUrl, QUrl(t->address(action))));
	QCoreApplication::processEvents();
}

QString TestAssistantEdits::shown(CyberiadaSMEditorWindow& window)
{
	return window.assistantView()->transcript()->toPlainText();
}

QString TestAssistantEdits::revision(CyberiadaSMEditorWindow& window)
{
	AssistantContent content;
	QString error;
	AssistantContext::encode(*window.getModel()->rootDocument(), &content, &error);
	return DocumentEdit::revision(content.text);
}

const AssistantCall& TestAssistantEdits::last(CyberiadaSMEditorWindow& window)
{
	const QList<AssistantMessage>& messages = window.assistant()->dialog().messages;
	for (int i = messages.size() - 1; i >= 0; i--) {
		if (!messages.at(i).calls.isEmpty()) return messages.at(i).calls.last();
	}
	static const AssistantCall none;
	return none;
}

// each operation of a diagram, the names being those of the start (EDIT-LLM-14)
void TestAssistantEdits::test_operations()
{
	const QJsonArray operations = QJsonArray()
		<< op("new-state", Fields() << Field("name", "Broken") << Field("entry", "stop_motor()") << Field("as", "b"))
		<< op("new-transition", Fields() << Field("source", "Moving") << Field("target", "$b") << Field("event", "FAULT")
			  << Field("action", "alarm()") << Field("flag", "propagate"))
		<< op("rename", Fields() << Field("element", "DoorsOpen") << Field("name", "Doors"))
		<< op("set-transition", Fields() << Field("transition", "DoorsOpen TIMEOUT -> Idle") << Field("target", "Broken")
			  << Field("guard", "[n == 1]"))
		<< op("set-transition", Fields() << Field("transition", "DoorsOpen TIMEOUT -> Idle") << Field("event", "LATE"))
		<< op("set-behaviour", Fields() << Field("element", "Idle") << Field("event", "exit") << Field("action", "lamp_on()"))
		<< op("set-behaviour", Fields() << Field("element", "Idle") << Field("event", "TICK") << Field("action", "n += 1"))
		<< op("delete-behaviour", Fields() << Field("element", "Idle") << Field("event", "entry"))
		<< op("new-pseudostate", Fields() << Field("kind", "choice") << Field("parent", "Moving") << Field("name", "where"))
		<< op("move", Fields() << Field("element", "Moving::MovingUp") << Field("parent", "Doors"))
		<< op("delete", Fields() << Field("element", "Moving::MovingDown"))
		<< op("new-comment", Fields() << Field("text", "A new state") << Field("on", QJsonArray() << "Broken") << Field("as", "c"))
		<< op("set-text", Fields() << Field("comment", "$c") << Field("text", "It waits") << Field("on", QJsonArray() << "Idle"))
		<< op("set-meta", Fields() << Field("name", "platformLanguage") << Field("value", "C++"))
		<< op("new-machine", Fields() << Field("name", "Second"));
	DocumentEdit edit;
	QString error;
	const std::string buffer = bufferOf("diagrams/lift.graphml");
	QVERIFY2(DocumentOperations::apply("diagram", buffer, QString(), operations, &edit, &error), qPrintable(error));
	for (const char* line: { "\n  state Broken\n    entry/ stop_motor()", "\n    FAULT propagate -> Broken / alarm()", "\n  state Doors\n",
							 "\n    LATE [n == 1] -> Broken / close_doors()", "\n    exit/ lamp_on()", "\n    TICK / n += 1",
							 "\n    choice where", "\n    state MovingUp", "\n  comment on Idle\n    It waits", "platformLanguage/ C++",
							 "\nsm Second" }) {
		QVERIFY2(edit.after.contains(line), qPrintable(line + edit.after));
	}
	for (const char* line: { "MovingDown", "DoorsOpen", "lamp_off", "A new state" }) QVERIFY2(!edit.after.contains(line), line);
	QVERIFY(edit.before.contains("lamp_off") && edit.lines().contains("- ") && edit.lines().contains("+ "));
	QVERIFY(!edit.elements.isEmpty());
	QVERIFY(DocumentEdit::revision(edit.before) != DocumentEdit::revision(edit.after));
}

// all or none: the reason names the number of the operation (EDIT-LLM-14/16)
void TestAssistantEdits::test_refusals_data()
{
	QTest::addColumn<QJsonObject>("operation");
	QTest::addColumn<QString>("reason");
	QTest::newRow("no element") << op("delete", Fields() << Field("element", "Idel")) << "there is: Idle";
	QTest::newRow("no operation") << op("explode", Fields()) << "no such operation";
	QTest::newRow("no field") << op("rename", Fields() << Field("element", "Idle")) << "\"name\" is missing";
	QTest::newRow("other field") << op("delete", Fields() << Field("element", "Idle") << Field("x", 1)) << "no field \"x\"";
	QTest::newRow("taken name") << op("new-state", Fields() << Field("name", "Idle")) << "already";
	QTest::newRow("second initial") << op("new-pseudostate", Fields() << Field("kind", "initial")) << "only one";
	QTest::newRow("into itself") << op("move", Fields() << Field("element", "Moving") << Field("parent", "Moving::MovingUp")) << "parent";
	QTest::newRow("event") << op("new-transition", Fields() << Field("source", "Idle") << Field("target", "Moving")
									 << Field("event", "a/b[")) << "event";
	QTest::newRow("two reactions") << op("delete-behaviour", Fields() << Field("element", "Idle") << Field("event", "NONE")) << "has no NONE";
	QTest::newRow("standard") << op("set-meta", Fields() << Field("name", "standardVersion") << Field("value", "9")) << "not changed";
	QTest::newRow("order") << op("set-meta", Fields() << Field("name", "transitionOrder") << Field("value", "x")) << "one of";
	QTest::newRow("nothing") << op("rename", Fields() << Field("element", "Idle") << Field("name", "Idle")) << "change";
}

void TestAssistantEdits::test_refusals()
{
	QFETCH(QJsonObject, operation);
	QFETCH(QString, reason);
	DocumentEdit edit;
	QString error;
	const std::string buffer = bufferOf("diagrams/lift.graphml");
	QJsonArray operations;
	if (reason != "change") operations << op("new-state", Fields() << Field("name", "Fine"));
	operations << operation;
	QVERIFY(!DocumentOperations::apply("diagram", buffer, QString(), operations, &edit, &error));
	QVERIFY2(error.contains(reason), qPrintable(error));
	QVERIFY(reason == "change" || (error.startsWith("operation 2 (") && error.endsWith("Nothing was changed.")));
	QVERIFY(edit.buffer.empty());
}

// a name with a space, quoted or not, and one without its path when only one element has it
void TestAssistantEdits::test_names()
{
	const std::string buffer = bufferOf("diagrams/geometry.graphml");
	for (const char* name: { "\"node 0\"::\"node 0-0\"::\"node 0-0-1\"", "node 0::node 0-0::node 0-0-1", "node 0-0-1" }) {
		DocumentEdit edit;
		QString error;
		const QJsonArray operations = QJsonArray() << op("rename", Fields() << Field("element", name) << Field("name", "First"));
		QVERIFY2(DocumentOperations::apply("diagram", buffer, QString(), operations, &edit, &error), qPrintable(error));
		QVERIFY(edit.after.contains("state First"));
	}
	DocumentEdit edit;
	QString error;
	const QJsonArray operations = QJsonArray() << op("set-transition", Fields() << Field("transition", "node 0-0-1 LABEL -> node 0-0-2")
														 << Field("event", "NEXT"));
	QVERIFY2(DocumentOperations::apply("diagram", buffer, QString(), operations, &edit, &error), qPrintable(error));
	QVERIFY(edit.after.contains("NEXT -> \"node 0-0-2\""));
}

static Cyberiada::Rect onPage(const Cyberiada::Element* e)
{
	Cyberiada::Rect r = static_cast<const Cyberiada::ElementCollection*>(e)->get_geometry_rect();
	for (const Cyberiada::Element* p = e->get_parent(); p; p = p->get_parent()) {
		const Cyberiada::ElementCollection* c = dynamic_cast<const Cyberiada::ElementCollection*>(p);
		if (!c || !c->has_geometry() || p->get_type() == Cyberiada::elementSM) continue;
		r.x += c->get_geometry_rect().x;
		r.y += c->get_geometry_rect().y;
		const Cyberiada::State* state = dynamic_cast<const Cyberiada::State*>(c);
		if (state && state->has_region_geometry()) {
			r.x += state->get_region_geometry_rect().x;
			r.y += state->get_region_geometry_rect().y;
		}
	}
	return r;
}

// the new elements get places, the others keep theirs; a document without geometry stays so (EDIT-LLM-17)
void TestAssistantEdits::test_places()
{
	const QJsonArray operations = QJsonArray() << op("new-state", Fields() << Field("name", "New"))
		<< op("new-transition", Fields() << Field("source", "node 0-1") << Field("target", "New") << Field("event", "GO"));
	DocumentEdit edit;
	QString error;
	CyberiadaSMEditorWindow window;
	QVERIFY(window.openDocument("diagrams/geometry.graphml"));
	const std::string buffer = window.getModel()->snapshot();
	QVERIFY2(DocumentOperations::apply("diagram", buffer, QString(), operations, &edit, &error), qPrintable(error));
	CyberiadaSMModel before(nullptr), after(nullptr);
	before.restoreSnapshot(buffer);
	after.restoreSnapshot(edit.buffer);
	int kept = 0;
	for (Cyberiada::Element* e: before.rootDocument()->get_state_machines().front()->find_elements_by_type(Cyberiada::elementSimpleState)) {
		const Cyberiada::Element* n = after.idToElement(QString::fromStdString(e->get_id()));
		QVERIFY(n);
		// a container may grow: its centre moves then, the places on the page do not
		const Cyberiada::Rect a = onPage(e), b = onPage(n);
		QVERIFY(qAbs(a.x - b.x) < 0.01 && qAbs(a.y - b.y) < 0.01 && qAbs(a.width - b.width) < 0.01 && qAbs(a.height - b.height) < 0.01);
		kept++;
	}
	QVERIFY(kept > 0);
	int made = 0;
	for (const QString& id: edit.elements) made += after.idToElement(id)->has_geometry() ? 1 : 0;
	QCOMPARE(made, 2);
	QVERIFY2(DocumentOperations::apply("diagram", bufferOf("diagrams/lift.graphml"), QString(),
									   QJsonArray() << op("new-state", Fields() << Field("name", "New")), &edit, &error), qPrintable(error));
	after.restoreSnapshot(edit.buffer);
	QVERIFY(!after.rootDocument()->has_geometry());
}

void TestAssistantEdits::test_architecture()
{
	const QString file = "projects/box/box-arch.graphml";
	const std::string buffer = bufferOf(file);
	DocumentEdit edit;
	QString error;
	QJsonArray operations = QJsonArray() << op("new-element", Fields() << Field("type", "led") << Field("name", "alarm"))
		<< op("set-title", Fields() << Field("element", "alarm") << Field("text", "The alarm"));
	QVERIFY2(DocumentOperations::apply("architecture", buffer, QFileInfo(file).absoluteFilePath(), operations, &edit, &error), qPrintable(error));
	QVERIFY(edit.after.contains("The alarm") && !edit.before.contains("The alarm"));
	QCOMPARE(edit.elements, QStringList() << "alarm");
	operations = QJsonArray() << op("new-wire", Fields() << Field("source", "nobody.x") << Field("target", "none.y"));
	QVERIFY(!DocumentOperations::apply("architecture", buffer, QFileInfo(file).absoluteFilePath(), operations, &edit, &error));
	QVERIFY2(error.startsWith("operation 1 (new-wire): "), qPrintable(error));
	QVERIFY(!DocumentOperations::apply("architecture", buffer, QString(), QJsonArray() << op("new-state", Fields()), &edit, &error));
	QVERIFY2(error.contains("new-element"), qPrintable(error));
}

void TestAssistantEdits::test_text()
{
	const std::string buffer = "{\n  \"a\": 1,\n  \"b\": 1\n}\n";
	DocumentEdit edit;
	QString error;
	auto apply = [&](const QJsonObject& operation, const char* file = "values.json") {
		edit = DocumentEdit();
		return DocumentOperations::apply("text", buffer, file, QJsonArray() << operation, &edit, &error);
	};
	QVERIFY(apply(op("replace", Fields() << Field("old", "\"a\": 1") << Field("new", "\"a\": 2"))));
	QVERIFY(edit.after.contains("\"a\": 2"));
	QCOMPARE(edit.lines(), QString("-   \"a\": 1,\n+   \"a\": 2,"));
	QVERIFY(apply(op("replace", Fields() << Field("old", ": 1") << Field("new", ": 3") << Field("all", true))));
	QCOMPARE(edit.after.count(": 3"), 2);
	QVERIFY(apply(op("insert", Fields() << Field("text", "  \"c\": 4,") << Field("after", "\"a\""))));
	QCOMPARE(edit.after, QString("{\n  \"a\": 1,\n  \"c\": 4,\n  \"b\": 1\n}\n"));
	QVERIFY(!apply(op("replace", Fields() << Field("old", ": 1") << Field("new", "2"))) && error.contains("more than once"));
	QVERIFY(!apply(op("replace", Fields() << Field("old", "z") << Field("new", "2"))) && error.contains("not in the document"));
	// a file that was JSON stays JSON
	QVERIFY(!apply(op("insert", Fields() << Field("text", "x"))) && error.contains("not JSON"));
	QVERIFY(apply(op("insert", Fields() << Field("text", "x")), "notes.txt"));
	QCOMPARE(edit.after.left(2), QString("x\n"));
	QVERIFY(apply(op("set-text", Fields() << Field("text", "[]"))));
	QCOMPARE(edit.after, QString("[]"));
}

// a proposal changes nothing until it is applied, then is one step of undo (EDIT-LLM-15/19)
void TestAssistantEdits::test_review()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/geometry.graphml"));
	const QString start = revision(window);
	const QJsonArray first = QJsonArray() << edit("geometry.graphml", start, QJsonArray() << op("new-state", Fields() << Field("name", "Old")));
	const QJsonArray second = QJsonArray() << edit("geometry.graphml", start, QJsonArray() << op("new-state", Fields() << Field("name", "New")));
	profile(QJsonArray() << answer(first) << answer(second) << "done" << "well");
	bool ok = false;
	const std::string before = window.getModel()->snapshot(&ok);
	window.showAssistant();
	QCOMPARE(window.assistantView()->modeBox()->currentIndex(), int(AssistantDialog::Review));
	ask(window, "add");
	QVERIFY(window.getModel()->snapshot(&ok) == before);
	const QList<AssistantMessage>& messages = window.assistant()->dialog().messages;
	QCOMPARE(messages.size(), 4);
	QCOMPARE(messages.at(1).calls.first().state, AssistantCall::Replaced);
	QCOMPARE(messages.at(2).calls.first().state, AssistantCall::Proposed);
	// the open proposal is seen, the replaced one closed
	QVERIFY(shown(window).contains("+   state New") && !shown(window).contains("+   state Old"));
	QCOMPARE(shown(window).count("Assistant:"), 1);
	const int tabs = window.documentCount();
	follow(window, "diff/2/0");
	DiffDocument* diff = qobject_cast<DiffDocument*>(window.currentTab());
	QVERIFY(diff && window.documentCount() == tabs + 1);
	QCOMPARE(diff->changes().size(), 1);
	follow(window, "apply/2/0");
	QCOMPARE(window.assistantView()->noteText(), QString());
	QCOMPARE(last(window).state, AssistantCall::Applied);
	QVERIFY(window.openFile("diagrams/geometry.graphml"));
	QVERIFY(revision(window) != start);
	QCOMPARE(last(window).result, revision(window));
	QCOMPARE(window.getScene()->selectedIds().size(), 1);
	QCOMPARE(window.getModel()->undoStack()->undoText(), QString("Assistant: new-state"));
	window.getModel()->undoStack()->undo();
	QVERIFY(window.getModel()->snapshot(&ok) == before);
	QVERIFY(!shown(window).contains("[Apply]"));
	// the next request tells what became of it
	ask(window, "and");
	QVERIFY(window.assistant()->nextRequest("x", new QString).messages.at(4).text.startsWith("Applied."));
}

void TestAssistantEdits::test_direct()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile("texts/notes.md"));
	const QString text = window.currentText()->text();
	QJsonObject read;
	read.insert("document", "notes.md");
	const QJsonArray operations = QJsonArray() << op("insert", Fields() << Field("text", "First"));
	profile(QJsonArray() << answer(QJsonArray() << edit("notes.md", DocumentEdit::revision(text), operations) << call("read", read)) << "done");
	window.showAssistant();
	window.assistant()->setMode(AssistantDialog::Direct);
	ask(window, "add");
	QVERIFY(window.currentText()->text().startsWith("First\n"));
	// the second call sees the first one done
	QVERIFY(last(window).text.contains("First\n") && last(window).text.contains("revision=\"" + DocumentEdit::revision(window.currentText()->text())));
	window.currentText()->undoStack()->undo();
	QCOMPARE(window.currentText()->text(), text);
}

void TestAssistantEdits::test_ask()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	const QJsonArray operations = QJsonArray() << op("delete", Fields() << Field("element", "Idle"));
	profile(QJsonArray() << answer(QJsonArray() << edit("lift.graphml", revision(window), operations)) << "ok");
	window.showAssistant();
	window.assistantView()->modeBox()->setCurrentIndex(AssistantDialog::Ask);
	emit window.assistantView()->modeBox()->activated(AssistantDialog::Ask);
	QString error;
	const LlmRequest request = window.assistant()->nextRequest("x", &error);
	for (const LlmTool& t: request.tools) QVERIFY(t.name != "edit");
	QVERIFY(!request.system.contains("new-transition"));
	// an edit asked for all the same is refused
	ask(window, "delete");
	QCOMPARE(last(window).state, AssistantCall::Failed);
	QVERIFY(last(window).text.contains("forbidden"));
}

// a proposal of a text that has changed is not applied; undo makes it current again (EDIT-LLM-18)
void TestAssistantEdits::test_outdated()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	const QJsonArray operations = QJsonArray() << op("rename", Fields() << Field("element", "Idle") << Field("name", "Rest"));
	profile(QJsonArray() << answer(QJsonArray() << edit("lift.graphml", revision(window), operations) << edit("lift.graphml", "00000000", operations))
			<< "ok");
	window.showAssistant();
	ask(window, "rename");
	QVERIFY(last(window).state == AssistantCall::Failed && last(window).text.contains("read it again"));
	CyberiadaSMModel* model = window.getModel();
	QVERIFY(model->updateTitle(model->elementToIndex(model->idToElement("moving")), "Going"));
	window.assistantView()->updateNext();
	QVERIFY(window.assistant()->dialog().messages.at(1).calls.first().outdated);
	QVERIFY(shown(window).contains("outdated") && !shown(window).contains("[Apply]") && shown(window).contains("[Reject]"));
	QString error;
	QVERIFY(!window.assistant()->applyEdit(1, 0, &error) && !error.isEmpty());
	model->undoStack()->undo();
	window.assistantView()->updateNext();
	QVERIFY(shown(window).contains("[Apply]"));
	follow(window, "reject/1/0");
	QCOMPARE(window.assistant()->dialog().messages.at(1).calls.first().state, AssistantCall::Rejected);
	QVERIFY(shown(window).contains("rejected"));
}

void TestAssistantEdits::test_locked()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile("texts/notes.md"));
	window.currentText()->setReadOnlyFlag(true);
	const QJsonArray operations = QJsonArray() << op("insert", Fields() << Field("text", "First"));
	profile(QJsonArray() << answer(QJsonArray() << edit("notes.md", DocumentEdit::revision(window.currentText()->text()), operations)) << "ok");
	window.showAssistant();
	ask(window, "add");
	QVERIFY(last(window).state == AssistantCall::Failed && last(window).text.contains("read-only"));
}

// the requests of one message are limited by the profile; the dialog may go on (EDIT-LLM-12)
void TestAssistantEdits::test_limit()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	QJsonObject check;
	check.insert("document", "lift.graphml");
	const QJsonObject round = answer(QJsonArray() << call("check", check));
	profile(QJsonArray() << round << round << "ok", 2);
	window.showAssistant();
	ask(window, "check");
	QCOMPARE(window.assistant()->dialog().requests, 2);
	QVERIFY(shown(window).contains("limit of 2 request"));
	QVERIFY(shown(window).contains("[Send Again]"));
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	follow(window, "again");
	QVERIFY(!spy.isEmpty() || spy.wait(WAIT_MS));
	QCOMPARE(window.assistant()->dialog().messages.last().text, QString("ok"));
	QCOMPARE(window.assistant()->dialog().messages.first().text, QString("check"));
}

// after a failure the edits made before it are not repeated
void TestAssistantEdits::test_send_again()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	QJsonObject failure;
	failure.insert("error", "no connection");
	const QJsonArray operations = QJsonArray() << op("new-state", Fields() << Field("name", "New"));
	profile(QJsonArray() << answer(QJsonArray() << edit("lift.graphml", revision(window), operations)) << failure << "ok");
	window.showAssistant();
	window.assistant()->setMode(AssistantDialog::Direct);
	ask(window, "add");
	QVERIFY(shown(window).contains("no connection"));
	QString error;
	QSignalSpy spy(window.assistant(), &AssistantLoop::finished);
	QVERIFY2(window.assistant()->askAgain(&error), qPrintable(error));
	QVERIFY(!spy.isEmpty() || spy.wait(WAIT_MS));
	QCOMPARE(window.assistant()->dialog().messages.size(), 3);
	QCOMPARE(window.assistant()->dialog().messages.at(1).calls.first().state, AssistantCall::Applied);
	QCOMPARE(window.getModel()->undoStack()->count(), 1);
}

// a proposal of a dialog opened from History is applied as well
void TestAssistantEdits::test_kept()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	const QJsonArray operations = QJsonArray() << op("new-state", Fields() << Field("name", "New"));
	profile(QJsonArray() << answer(QJsonArray() << edit("lift.graphml", revision(window), operations)) << "ok");
	window.showAssistant();
	ask(window, "add");
	AssistantDialog kept;
	QVERIFY(AssistantDialog::fromJson(window.assistant()->dialog().toJson(), &kept));
	QCOMPARE(kept.mode, AssistantDialog::Review);
	QVERIFY(kept.toMarkdown().contains("+   state New"));
	window.newAssistant(QStringList(), false, new QString);
	window.assistant()->setDialog(kept);
	QString error;
	QVERIFY2(window.assistant()->applyEdit(1, 0, &error), qPrintable(error));
	QVERIFY(window.getModel()->rootDocument()->encode_text().find("state New") != std::string::npos);
}

// a new text is named by the model, made on Apply and saved by the user; a file that is there is never
// written over (EDIT-LLM-28)
void TestAssistantEdits::test_create()
{
	QTemporaryDir dir, outside;
	write(dir.filePath("CYBERIADA.md"), "# P\n\n* [notes](notes.md \"ontology\")\n");
	write(dir.filePath("notes.md"), "notes\n");
	QVERIFY(QFile::link(outside.path(), dir.filePath("link")));
	auto make = [](const QString& name, const QString& text = "# Lift\n\nText.\n") {
		QJsonObject o;
		o.insert("document", name);
		o.insert("text", text);
		return call("create", o);
	};
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile(dir.filePath("CYBERIADA.md")));
	// the names refused, each with its reason
	const QList<QPair<QString, QString>> refused = QList<QPair<QString, QString>>()
		<< qMakePair(QString("notes.md"), QString("exists already")) << qMakePair(QString("../out.md"), QString("inside the folder"))
		<< qMakePair(outside.filePath("out.md"), QString("inside the folder")) << qMakePair(QString("link/out.md"), QString("inside the folder"))
		<< qMakePair(QString(".git/x.md"), QString("inside the folder")) << qMakePair(QString("a:b.md"), QString("inside the folder"))
		<< qMakePair(QString("lift.graphml"), QString("not a text document")) << qMakePair(QString("run.exe"), QString("not a text document"))
		<< qMakePair(QString("notes.md/x.md"), QString("inside the folder"));
	QJsonArray calls;
	for (const QPair<QString, QString>& r: refused) calls << make(r.first);
	calls << make("empty.md", " ");
	profile(QJsonArray() << answer(calls) << "no" << answer(QJsonArray() << make("docs/lift.md")) << "made"
			<< answer(QJsonArray() << make("late.md")) << "late");
	window.showAssistant();
	window.assistantView()->projectButton()->click();
	ask(window, "refused");
	const QList<AssistantCall> answers = window.assistant()->dialog().messages.at(1).calls;
	for (int i = 0; i < refused.size(); i++) {
		QVERIFY2(answers.at(i).state == AssistantCall::Failed && answers.at(i).text.contains(refused.at(i).second),
				 qPrintable(refused.at(i).first + ": " + answers.at(i).text));
	}
	QVERIFY(answers.last().text.contains("empty"));

	// a proposal: nothing yet, then a tab not saved, then the file with its folder
	ask(window, "describe the lift");
	QCOMPARE(last(window).state, AssistantCall::Proposed);
	QCOMPARE(last(window).title, QString("docs/lift.md"));
	QCOMPARE(window.documentCount(), 1);
	QString error;
	const int message = window.assistant()->dialog().messages.size() - 2;
	QVERIFY(window.showAssistantDiff(message, 0, &error));
	QVERIFY2(window.assistant()->applyEdit(message, 0, &error), qPrintable(error));
	TextDocument* text = window.currentText();
	const QString path = QFileInfo(dir.path()).canonicalFilePath() + "/docs/lift.md";
	QVERIFY(text && QFileInfo(text->filePath()).fileName() == "lift.md");
	QCOMPARE(text->mode(), QString(MODE_MARKDOWN));
	QCOMPARE(text->text(), QString("# Lift\n\nText.\n"));
	QVERIFY(!text->isClean() && !QFileInfo(path).exists() && !QFileInfo(dir.filePath("docs")).exists());
	// the dialog knows it
	QCOMPARE(window.assistant()->dialog().context().last().title, QString("lift.md"));
	QVERIFY2(text->save(&error), qPrintable(error));
	QVERIFY(text->isClean() && QFileInfo(path).exists());

	// the file came while the proposal waited: it is outdated and not applied
	ask(window, "one more");
	QCOMPARE(last(window).state, AssistantCall::Proposed);
	write(dir.filePath("late.md"), "of the user\n");
	window.assistant()->refreshEdits();
	QVERIFY(last(window).outdated);
	QVERIFY(!window.assistant()->applyEdit(window.assistant()->dialog().messages.size() - 2, 0, &error));
	QVERIFY2(error.contains("exists already"), qPrintable(error));
}

// Direct makes the tab at once, beside the first document; a file that came before the save is asked about
void TestAssistantEdits::test_create_direct()
{
	QTemporaryDir dir;
	write(dir.filePath("notes.md"), "notes\n");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile(dir.filePath("notes.md")));
	QJsonObject o, read;
	o.insert("document", "new.md");
	o.insert("text", "new\n");
	read.insert("document", "new.md");
	profile(QJsonArray() << answer(QJsonArray() << call("create", o) << call("create", o) << call("read", read)) << "ok");
	window.showAssistant();
	window.assistant()->setMode(AssistantDialog::Direct);
	ask(window, "make it");
	const QList<AssistantCall> calls = window.assistant()->dialog().messages.at(1).calls;
	QCOMPARE(calls.at(0).state, AssistantCall::Applied);
	QVERIFY(calls.at(1).state == AssistantCall::Failed && calls.at(1).text.contains("exists already"));
	QVERIFY2(calls.at(2).state == AssistantCall::Done && calls.at(2).text.contains("new\n"), qPrintable(calls.at(2).text));
	TextDocument* text = window.currentText();
	QCOMPARE(text->text(), QString("new\n"));
	QCOMPARE(text->diskStatus(), EditorDocument::diskOk);
	write(dir.filePath("new.md"), "of the user\n");
	QCOMPARE(checkDiskState(text->diskState(), text->filePath(), nullptr), DiskCheck::changed);
}

// the project as the context: its description, the list and any file of it (EDIT-LLM-6/7)
void TestAssistantEdits::test_project()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("projects/box/box.graphml"));
	QJsonObject arch, out;
	arch.insert("document", "box-arch.graphml");
	out.insert("document", "../findings/CYBERIADA.md");
	profile(QJsonArray() << answer(QJsonArray() << call("list", QJsonObject()) << call("read", arch) << call("read", out)) << "ok");
	window.showAssistant();
	QVERIFY(window.assistantView()->projectButton()->isVisibleTo(window.assistantView()));
	window.assistantView()->projectButton()->click();
	QVERIFY(!window.assistantView()->projectButton()->isVisibleTo(window.assistantView()));
	QCOMPARE(window.assistant()->dialog().context().size(), 3);
	const QString list = window.assistant()->next().blocks.last().text;
	QVERIFY2(list.contains("kind=\"project\"") && list.contains("\nprogram:\n  box.graphml - "), qPrintable(list));
	ask(window, "tell");
	const QList<AssistantCall>& calls = window.assistant()->dialog().messages.at(1).calls;
	QVERIFY(calls.at(0).text.contains("architecture:\n  box-arch.graphml"));
	QVERIFY2(calls.at(1).text.startsWith("<item name=\"box-arch.graphml\" kind=\"architecture\""), qPrintable(calls.at(1).text));
	QVERIFY(calls.at(2).state == AssistantCall::Failed && calls.at(2).text.contains("no document"));
	// the files read are not opened
	QCOMPARE(window.documentCount(), 1);
	QString error;
	QVERIFY2(window.newProjectAssistant(&error), qPrintable(error));
	QCOMPARE(window.assistant()->dialog().context().first().title, QString("CYBERIADA.md"));
	QVERIFY(!window.extendAssistant(&error));
}

// a link out of the project is not followed; an edit of a file opens it and saves nothing
void TestAssistantEdits::test_scope()
{
	QTemporaryDir dir, outside;
	write(outside.filePath("secret.md"), "secret\n");
	write(dir.filePath("notes.md"), "notes\n");
	write(dir.filePath("CYBERIADA.md"), "# P\n\n* [notes](notes.md \"ontology\")\n* [link](link.md \"ontology\")\n");
	QVERIFY(QFile::link(outside.filePath("secret.md"), dir.filePath("link.md")));
	QJsonObject link;
	link.insert("document", "link.md");
	const QJsonArray operations = QJsonArray() << op("insert", Fields() << Field("text", "First"));
	profile(QJsonArray() << answer(QJsonArray() << call("read", link) << edit("notes.md", DocumentEdit::revision("notes\n"), operations)) << "ok");
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openFile(dir.filePath("CYBERIADA.md")));
	QString error;
	QVERIFY2(window.newProjectAssistant(&error), qPrintable(error));
	window.showAssistant();
	QVERIFY(!window.assistant()->next().blocks.last().text.contains("link.md"));
	ask(window, "tell");
	const QList<AssistantCall>& calls = window.assistant()->dialog().messages.at(1).calls;
	QCOMPARE(calls.at(0).state, AssistantCall::Failed);
	QVERIFY(!calls.at(0).text.contains("secret"));
	QCOMPARE(calls.at(1).state, AssistantCall::Proposed);
	QCOMPARE(window.documentCount(), 1);
	QVERIFY2(window.assistant()->applyEdit(1, 1, &error), qPrintable(error));
	QCOMPARE(window.documentCount(), 2);
	TextDocument* notes = window.currentText();
	QVERIFY(notes && notes->text() == "First\nnotes\n" && !notes->isClean());
	QCOMPARE(bufferOf(dir.filePath("notes.md")), std::string("notes\n"));
}

void TestAssistantEdits::test_interface()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("projects/box/box.graphml"));
	QJsonObject box;
	box.insert("document", "box.graphml");
	const QJsonArray operations = QJsonArray() << op("new-state", Fields() << Field("name", "New"))
		<< op("new-transition", Fields() << Field("source", "New") << Field("target", "New") << Field("event", "nobody.PRESSED"));
	profile(QJsonArray() << answer(QJsonArray() << call("interface", box) << call("check", box)
								   << edit("box.graphml", revision(window), operations)) << "ok");
	window.showAssistant();
	ask(window, "tell");
	const QList<AssistantCall>& calls = window.assistant()->dialog().messages.at(1).calls;
	QVERIFY2(calls.at(0).state == AssistantCall::Done, qPrintable(calls.at(0).text));
	QVERIFY2(calls.at(0).text.contains("event ") && calls.at(0).text.contains("method "), qPrintable(calls.at(0).text));
	QCOMPARE(calls.at(1).state, AssistantCall::Done);
	// what the edit breaks is told with it
	QVERIFY2(calls.at(2).text.contains("New problems:") && calls.at(2).text.contains("nobody.PRESSED"), qPrintable(calls.at(2).text));
}

// the documents of a plugin run are chosen in its dialog (EDIT-PLUG-70)
void TestAssistantEdits::test_context_box()
{
	AssistantItem lift, notes;
	lift.title = "lift.graphml";
	lift.path = "/a/lift.graphml";
	notes.title = "notes.md";
	notes.path = "/a/notes.md";
	PluginContextChoice choice;
	choice.items << lift;
	PluginContextBox box(choice, "/a", "The lift", true);
	QCOMPARE(box.choice().mode, AssistantDialog::Review);
	QVERIFY(box.choice().project.isEmpty());
	box.addItems(QList<AssistantItem>() << lift << notes);
	QCOMPARE(box.list()->count(), 2);
	box.projectBox()->setChecked(true);
	box.modeBox()->setCurrentIndex(AssistantDialog::Direct);
	QCOMPARE(box.choice().project, QString("/a"));
	QCOMPARE(box.choice().mode, AssistantDialog::Direct);
	box.list()->setCurrentRow(0);
	for (QPushButton* b: box.findChildren<QPushButton*>()) {
		if (b->text() == "Take Out") b->click();
	}
	QCOMPARE(box.choice().items.size(), 1);
	QCOMPARE(box.choice().items.first().title, QString("notes.md"));
	// an action without edits and without a project
	PluginContextBox plain(choice, QString(), QString(), false);
	QVERIFY(!plain.projectBox() && !plain.modeBox());
}

// a session that edits: the document stays free, the edit waits in the dock with its diff (EDIT-PLUG-71)
void TestAssistantEdits::test_plugin_edits()
{
	PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/context");
	PluginRegistry::instance().scan();
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	CyberiadaSMEditorDocument* lift = window.currentDocument();
	QSignalSpy finished(&window, &CyberiadaSMEditorWindow::pluginRunFinished);
	QString error;
	PluginRunner* run = window.runPlugin("context", "edit", PluginValues(), &error);
	QVERIFY2(run, qPrintable(error));
	QVERIFY(lift->isEditable());
	PluginSession* session = run->session();
	QTRY_VERIFY_WITH_TIMEOUT(session->questions().size() == 1 && session->questions().first().id == QJsonValue(4), WAIT_MS);
	PluginSessionControls* controls = window.pluginDock()->sessionControls(run);
	QVERIFY(controls->answerBar()->isVisibleTo(controls) && !controls->answerEdit()->isVisibleTo(controls));
	QMap<QString, QPushButton*> buttons;
	for (QPushButton* b: controls->answerBar()->findChildren<QPushButton*>()) {
		if (b->isVisibleTo(controls)) buttons.insert(b->text(), b);
	}
	QCOMPARE(QStringList(buttons.keys()), QStringList() << "Apply" << "Reject" << "Show Diff");
	const int tabs = window.documentCount();
	buttons.value("Show Diff")->click();
	DiffDocument* diff = qobject_cast<DiffDocument*>(window.currentTab());
	QVERIFY(diff && window.documentCount() == tabs + 1);
	QCOMPARE(diff->changes().size(), 1);
	// a line is not an answer to an edit
	QVERIFY(!session->answer("yes"));
	buttons.value("Apply")->click();
	QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(), WAIT_MS);
	QVERIFY(lift->model()->rootDocument()->encode_text().find("state New") != std::string::npos);
	QCOMPARE(lift->model()->undoStack()->undoText(), QString("Assistant: new-state"));
	PluginRegistry::instance().setSearchPath(QStringList());
}

#include "l4_runner.h"
L4_TEST_MAIN("assistant-edits", TestAssistantEdits)
#include "l4-assistant-edits.moc"
