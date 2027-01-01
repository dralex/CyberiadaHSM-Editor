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
#include <QDialogButtonBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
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
#include "dialogs/assistant_answer_dialog.h"
#include "dialogs/plugin_context_box.h"
#include "dialogs/plugin_parameter_dialog.h"
#include "platform_catalog.h"
#include "plugin_dock.h"
#include "plugin_registry.h"
#include "plugin_session.h"
#include "plugin_session_view.h"
#include "settings_manager.h"
#include "smeditor_window.h"
#include "text_diff_document.h"
#include "text_document.h"

#define DIALOG_DELAY_MS 200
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
	void test_names_as_read();
	void test_places();
	void test_architecture();
	void test_text();
	void test_review();
	void test_draft();
	void test_draft_problems();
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
	void test_interface_offered();
	void test_create();
	void test_create_direct();
	void test_create_diagram();
	void test_layout();
	void test_picture_places();
	void test_context_box();
	void test_plugin_edits();
	void test_card();
	void test_card_questions();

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

// a line of the text names its element, a transition without its guard the only one it may be (EDIT-LLM-32)
void TestAssistantEdits::test_names_as_read()
{
	const std::string buffer = bufferOf("diagrams/lift.graphml");
	DocumentEdit edit;
	QString error;
	auto change = [&](const char* name, const std::string& from) {
		return DocumentOperations::apply("diagram", from, QString(), QJsonArray() << op("set-transition", Fields()
			<< Field("transition", name) << Field("action", "changed()")), &edit, &error);
	};
	for (const char* name: { "initial init -> Idle", "initial init -> Idle / floor = 1" }) {
		QVERIFY2(change(name, buffer), qPrintable(error));
		QVERIFY2(edit.after.contains("initial init -> Idle / changed()"), qPrintable(edit.after));
	}
	for (const char* name: { "Moving FLOOR_SENSOR -> DoorsOpen", "state Moving FLOOR_SENSOR -> DoorsOpen",
							 "Moving FLOOR_SENSOR [floor == target] -> DoorsOpen / stop_motor()" }) {
		QVERIFY2(change(name, buffer), qPrintable(error));
		QVERIFY2(edit.after.contains("FLOOR_SENSOR [floor == target] -> DoorsOpen / changed()"), qPrintable(edit.after));
	}
	// several with the same ends and event: the guards are told
	const QJsonArray two = QJsonArray() << op("new-transition", Fields() << Field("source", "Idle") << Field("target", "DoorsOpen")
												 << Field("event", "CALL") << Field("guard", "alarm"));
	QVERIFY2(DocumentOperations::apply("diagram", buffer, QString(), two, &edit, &error), qPrintable(error));
	const std::string both = edit.buffer;
	QVERIFY(!change("Idle CALL -> DoorsOpen", both));
	QVERIFY2(error.contains("write the guard") && error.contains("[alarm]") && error.contains("[call_floor == floor]"), qPrintable(error));
	// without a name, in its container too
	const QJsonArray inner = QJsonArray() << op("new-pseudostate", Fields() << Field("kind", "initial") << Field("parent", "Moving"));
	QVERIFY2(DocumentOperations::apply("diagram", buffer, QString(), inner, &edit, &error), qPrintable(error));
	for (const char* name: { "Moving::initial", "initial", "Moving::#initial" }) {
		const std::string start = edit.buffer;
		DocumentEdit next;
		QVERIFY2(DocumentOperations::apply("diagram", start, QString(), QJsonArray() << op("new-transition", Fields() << Field("source", name)
											   << Field("target", "MovingUp")), &next, &error), qPrintable(error));
		QVERIFY2(next.after.contains("    initial -> MovingUp"), qPrintable(next.after));
	}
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

// the new elements get places, the others keep theirs; a document without geometry is laid out (EDIT-LLM-17, 33)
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
	QVERIFY(edit.laidOut && after.rootDocument()->has_geometry());
	for (const Cyberiada::Element* e: after.rootDocument()->get_state_machines().front()->find_elements_by_type(Cyberiada::elementSimpleState)) {
		QVERIFY(e->has_geometry());
	}
	// an edit that makes nothing leaves it so
	QVERIFY2(DocumentOperations::apply("diagram", bufferOf("diagrams/lift.graphml"), QString(),
									   QJsonArray() << op("rename", Fields() << Field("element", "Idle") << Field("name", "Rest")), &edit, &error), qPrintable(error));
	after.restoreSnapshot(edit.buffer);
	QVERIFY(!edit.laidOut && !after.rootDocument()->has_geometry());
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
	const QJsonArray second = QJsonArray() << edit("geometry.graphml", start, QJsonArray() << op("new-state", Fields() << Field("name", "New")));
	profile(QJsonArray() << "I look" << answer(second) << "done" << "well");
	bool ok = false;
	const std::string before = window.getModel()->snapshot(&ok);
	window.showAssistant();
	QCOMPARE(window.assistantView()->modeBox()->currentIndex(), int(AssistantDialog::Review));
	ask(window, "look");
	ask(window, "add");
	QVERIFY(window.getModel()->snapshot(&ok) == before);
	const QList<AssistantMessage>& messages = window.assistant()->dialog().messages;
	QCOMPARE(messages.size(), 5);
	QCOMPARE(messages.at(3).calls.first().state, AssistantCall::Proposed);
	QVERIFY(shown(window).contains("+   state New"));
	QCOMPARE(shown(window).count("Assistant:"), 2);
	const int tabs = window.documentCount();
	follow(window, "diff/3/0");
	DiffDocument* diff = qobject_cast<DiffDocument*>(window.currentTab());
	QVERIFY(diff && window.documentCount() == tabs + 1);
	QCOMPARE(diff->changes().size(), 1);
	follow(window, "apply/3/0");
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

// the revision the edits make of the active diagram
static QString drafted(CyberiadaSMEditorWindow& window, const QList<QJsonArray>& edits)
{
	DocumentEdit edit;
	QString error;
	if (!DocumentOperations::apply("diagram", window.getModel()->snapshot(), QString(), edits, false, &edit, &error)) return error;
	return DocumentEdit::revision(edit.after);
}

// the edits of a document add up: one diff, one step, all of it rejected (EDIT-LLM-31)
void TestAssistantEdits::test_draft()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/geometry.graphml"));
	const QString start = revision(window), name = "geometry.graphml";
	const QJsonArray one = QJsonArray() << op("new-state", Fields() << Field("name", "One"));
	const QJsonArray two = QJsonArray() << op("new-transition", Fields() << Field("source", "One") << Field("target", "node 0-1") << Field("event", "GO"))
		<< op("rename", Fields() << Field("element", "One") << Field("name", "First"));
	const QString r1 = drafted(window, QList<QJsonArray>() << one), r2 = drafted(window, QList<QJsonArray>() << one << two);
	QVERIFY2(r1.size() == r2.size() && r1 != r2, qPrintable(r2));
	QJsonObject read;
	read.insert("document", name);
	profile(QJsonArray() << answer(QJsonArray() << edit(name, start, one) << edit(name, start, two) << call("read", read) << call("check", read))
			<< answer(QJsonArray() << edit(name, r1, two)) << "done" << "well" << answer(QJsonArray() << edit(name, start, one)) << "again", 9);
	bool ok = false;
	const std::string before = window.getModel()->snapshot(&ok);
	window.showAssistant();
	ask(window, "add");
	QVERIFY(window.getModel()->snapshot(&ok) == before);
	const QList<AssistantMessage>& messages = window.assistant()->dialog().messages;
	const QList<AssistantCall> calls = messages.at(1).calls;
	QCOMPARE(calls.at(0).state, AssistantCall::Joined);
	QVERIFY(calls.at(0).sentText().contains(r1));
	QVERIFY2(calls.at(1).state == AssistantCall::Failed && calls.at(1).text.contains("draft at the revision " + r1), qPrintable(calls.at(1).text));
	QVERIFY(calls.at(2).text.contains("revision=\"" + r1) && calls.at(2).text.contains("state One") && calls.at(2).text.startsWith("Of the draft"));
	QVERIFY(calls.at(3).text.startsWith("Of the draft"));
	const AssistantCall open = last(window);
	QCOMPARE(open.state, AssistantCall::Proposed);
	QCOMPARE(open.revision, start);
	QCOMPARE(open.result, r2);
	QCOMPARE(open.earlier.size(), 1);
	// the lines of this edit for the model, the whole difference for the user
	QVERIFY(open.text.contains("+   state First") && open.text.contains("-   state One"));
	QVERIFY(shown(window).contains("2 edit") && shown(window).contains("in the draft") && shown(window).count("[Apply]") == 1);
	AssistantDocument document;
	DocumentEdit edit;
	QString error;
	QVERIFY2(window.assistant()->previewEdit(2, 0, &document, &edit, &error), qPrintable(error));
	QVERIFY(edit.lines().contains("+   state First") && !edit.lines().contains("One") && !edit.lines().contains("\n- "));
	// it is kept with its edits
	AssistantDialog kept;
	QVERIFY(AssistantDialog::fromJson(window.assistant()->dialog().toJson(), &kept));
	QVERIFY(kept.messages.at(2).calls.first().earlier == open.earlier && kept.messages.at(1).calls.first().state == AssistantCall::Joined);
	follow(window, "apply/2/0");
	QVERIFY2(window.openFile("diagrams/geometry.graphml"), "the diagram");
	QCOMPARE(revision(window), r2);
	QCOMPARE(window.getModel()->undoStack()->count(), 1);
	window.getModel()->undoStack()->undo();
	QVERIFY(window.getModel()->snapshot(&ok) == before);
	// after the decision the next one begins from the document
	ask(window, "and");
	ask(window, "once more");
	QVERIFY(last(window).state == AssistantCall::Proposed && last(window).earlier.isEmpty());
	follow(window, QString("reject/%1/0").arg(messages.size() - 2));
	QCOMPARE(last(window).state, AssistantCall::Rejected);
	QVERIFY(window.getModel()->snapshot(&ok) == before);
}

// what the draft has wrong is on its card, what a later edit of it corrected is not (EDIT-LLM-36)
void TestAssistantEdits::test_draft_problems()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	// two completion transitions that do not exclude each other
	const QJsonArray wrong = QJsonArray() << op("new-transition", Fields() << Field("source", "Idle") << Field("target", "Moving"))
		<< op("new-transition", Fields() << Field("source", "Idle") << Field("target", "DoorsOpen"));
	const QJsonArray right = QJsonArray() << op("set-transition", Fields() << Field("transition", "Idle -> Moving") << Field("event", "GO"));
	const QString r1 = drafted(window, QList<QJsonArray>() << wrong);
	profile(QJsonArray() << answer(QJsonArray() << edit("lift.graphml", revision(window), wrong)) << "done"
			<< answer(QJsonArray() << edit("lift.graphml", r1, right)) << "corrected");
	window.showAssistant();
	ask(window, "add");
	QVERIFY2(last(window).problems > 0 && last(window).text.contains("New problems"), qPrintable(last(window).text));
	QVERIFY(shown(window).contains("new problem(s)"));
	ask(window, "correct");
	QVERIFY2(last(window).state == AssistantCall::Proposed && last(window).problems == 0, qPrintable(last(window).text));
	QVERIFY(!shown(window).contains("new problem(s)"));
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
	QVERIFY(last(window).state == AssistantCall::Failed && last(window).text.contains("go on from it"));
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
		<< qMakePair(QString("lift.graphml"), QString("made by `operations`")) << qMakePair(QString("run.exe"), QString("not a document of the editor"))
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

static QString strictly(const QString& path)
{
	CyberiadaSMModel model(nullptr);
	return model.loadDocument(path, false, false, true) ? QString() : model.loadError();
}

// a new diagram by its operations, in a draft and at once, saved by the user in a folder of its own (EDIT-LLM-34)
void TestAssistantEdits::test_create_diagram()
{
	const QJsonArray draw = QJsonArray() << op("set-meta", Fields() << Field("name", "platformLanguage") << Field("value", "C"))
		<< op("new-machine", Fields() << Field("name", "Lamp"))
		<< op("new-state", Fields() << Field("name", "Off") << Field("entry", "lamp_off();"))
		<< op("new-state", Fields() << Field("name", "On") << Field("entry", "lamp_on();"))
		<< op("new-pseudostate", Fields() << Field("kind", "initial"))
		<< op("new-transition", Fields() << Field("source", "initial") << Field("target", "Off"));
	const QJsonArray more = QJsonArray() << op("new-transition", Fields() << Field("source", "Off") << Field("target", "On") << Field("event", "BUTTON"))
		<< op("new-transition", Fields() << Field("source", "On") << Field("target", "Off") << Field("event", "BUTTON"));
	QTemporaryDir dir;
	write(dir.filePath("notes.md"), "notes\n");
	const QString file = QFileInfo(dir.path()).absoluteFilePath() + "/hsm/lamp.graphml";
	DocumentEdit made;
	QString error;
	QVERIFY2(DocumentOperations::apply("diagram", std::string(), file, draw, &made, &error), qPrintable(error));
	QVERIFY2(made.before.isEmpty() && made.after.contains("sm Lamp\n") && made.after.count("sm ") == 1, qPrintable(made.after));
	QJsonObject o, read;
	o.insert("document", "hsm/lamp.graphml");
	o.insert("operations", draw);
	read.insert("document", "hsm/lamp.graphml");
	for (const AssistantDialog::Mode mode: { AssistantDialog::Review, AssistantDialog::Direct }) {
		CyberiadaSMEditorWindow window;
		window.show();
		QVERIFY(window.openFile(dir.filePath("notes.md")));
		profile(QJsonArray() << answer(QJsonArray() << call("create", o) << call("read", read) << call("check", read))
				<< answer(QJsonArray() << edit("hsm/lamp.graphml", DocumentEdit::revision(made.after), more)) << "drawn");
		window.showAssistant();
		window.assistant()->setMode(mode);
		ask(window, "draw a lamp");
		const QList<AssistantMessage>& messages = window.assistant()->dialog().messages;
		QVERIFY2(messages.at(1).calls.at(1).text.contains("sm Lamp"), qPrintable(messages.at(1).calls.at(0).text + messages.at(1).calls.at(1).text));
		QCOMPARE(messages.at(1).calls.at(2).state, AssistantCall::Done);
		if (mode == AssistantDialog::Review) {
			QVERIFY2(last(window).state == AssistantCall::Proposed && last(window).fresh, qPrintable(last(window).text));
			QCOMPARE(window.documentCount(), 1);
			QVERIFY2(window.showAssistantDiff(2, 0, &error), qPrintable(error));
			QVERIFY2(window.assistant()->applyEdit(2, 0, &error), qPrintable(error));
		}
		QVERIFY2(last(window).state == AssistantCall::Applied, qPrintable(last(window).text));
		CyberiadaSMEditorDocument* diagram = window.currentDocument();
		QVERIFY(diagram && diagram->filePath() == file && !diagram->isClean() && !QFileInfo(file).exists());
		const QString text = QString::fromStdString(diagram->model()->rootDocument()->encode_text());
		QVERIFY2(text.contains("platformLanguage/ C") && text.count("BUTTON") == 2, qPrintable(text));
		// each element has a place, no two states the same
		const Cyberiada::StateMachine* sm = diagram->model()->rootDocument()->get_state_machines().front();
		const Cyberiada::ConstElementList states = sm->find_elements_by_type(Cyberiada::elementSimpleState);
		QCOMPARE(int(states.size()), 2);
		const Cyberiada::Rect a = onPage(states.front()), b = onPage(states.back());
		QVERIFY(a.valid && b.valid && (qAbs(a.x - b.x) > a.width / 2 || qAbs(a.y - b.y) > a.height / 2));
		QVERIFY2(diagram->save(&error), qPrintable(error));
		QCOMPARE(strictly(file), QString());
		QVERIFY(QFile::remove(file));
		// the next window opens with no dialog of its empty diagram
		SettingsManager::instance().setShowAssistant(false);
	}
}

// a drawn diagram is laid out anew only by its operation, one step of undo (EDIT-LLM-33)
void TestAssistantEdits::test_layout()
{
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/geometry.graphml"));
	profile(QJsonArray() << answer(QJsonArray() << edit("geometry.graphml", revision(window), QJsonArray() << op("lay-out", Fields()))) << "done");
	bool ok = false;
	const std::string before = window.getModel()->snapshot(&ok);
	window.showAssistant();
	ask(window, "lay it out");
	QCOMPARE(last(window).state, AssistantCall::Proposed);
	QVERIFY2(last(window).text.contains("laid out anew"), qPrintable(last(window).text));
	follow(window, "apply/1/0");
	QVERIFY(window.openFile("diagrams/geometry.graphml"));
	QVERIFY(window.getModel()->snapshot(&ok) != before);
	window.getModel()->undoStack()->undo();
	QVERIFY(window.getModel()->snapshot(&ok) == before);
}

// the boxes of a picture give the order of the elements; a bad one is left to the layout (EDIT-LLM-35)
void TestAssistantEdits::test_picture_places()
{
	auto box = [](double l, double t, double r, double b) { return QJsonValue(QJsonArray() << l << t << r << b); };
	// B is drawn left of A, C under both: the flow alone would say otherwise
	const QJsonArray draw = QJsonArray()
		<< op("new-state", Fields() << Field("name", "A") << Field("at", box(300, 20, 400, 80)))
		<< op("new-state", Fields() << Field("name", "B") << Field("at", box(20, 20, 120, 80)))
		<< op("new-state", Fields() << Field("name", "C") << Field("at", box(160, 200, 260, 260)))
		<< op("new-state", Fields() << Field("name", "D") << Field("at", QJsonArray() << 1 << "x"))
		<< op("new-pseudostate", Fields() << Field("kind", "initial") << Field("at", box(345, 0, 355, 8)))
		<< op("new-transition", Fields() << Field("source", "initial") << Field("target", "A"))
		<< op("new-transition", Fields() << Field("source", "A") << Field("target", "B") << Field("event", "X"))
		<< op("new-transition", Fields() << Field("source", "B") << Field("target", "C") << Field("event", "Y"))
		<< op("new-transition", Fields() << Field("source", "C") << Field("target", "D") << Field("event", "Z"));
	DocumentEdit edit;
	QString error;
	QVERIFY2(DocumentOperations::apply("diagram", std::string(), "p.graphml", draw, &edit, &error), qPrintable(error));
	QVERIFY(edit.arranged);
	CyberiadaSMModel model(nullptr);
	model.restoreSnapshot(edit.buffer);
	QMap<QString, Cyberiada::Rect> places;
	for (const Cyberiada::Element* e: model.rootDocument()->get_state_machines().front()->find_elements_by_type(Cyberiada::elementSimpleState)) {
		places.insert(QString::fromStdString(e->get_name()), onPage(e));
	}
	QCOMPARE(places.size(), 4);
	QVERIFY(places.value("B").x < places.value("A").x);
	QVERIFY(places.value("C").y > places.value("A").y && places.value("C").y > places.value("B").y);
	QVERIFY(places.value("D").valid);
	// a state around others is where they are without a box of its own
	QJsonArray nested = QJsonArray() << op("new-state", Fields() << Field("name", "Out"));
	for (const QJsonValue& v: draw) {
		QJsonObject o = v.toObject();
		if (o.contains("name") && o.value("name").toString() != "C") o.insert("parent", "Out");
		nested << o;
	}
	DocumentEdit inner;
	QVERIFY2(DocumentOperations::apply("diagram", std::string(), "p.graphml", nested, &inner, &error), qPrintable(error));
	model.restoreSnapshot(inner.buffer);
	QMap<QString, Cyberiada::Rect> around;
	for (const Cyberiada::ElementType t: { Cyberiada::elementSimpleState, Cyberiada::elementCompositeState }) {
		for (const Cyberiada::Element* e: model.rootDocument()->get_state_machines().front()->find_elements_by_type(t)) {
			around.insert(QString::fromStdString(e->get_name()), onPage(e));
		}
	}
	QVERIFY(around.value("B").x < around.value("A").x && around.value("C").y > around.value("Out").y);
	// the boxes may come after the elements, in the next edit of the draft
	QJsonArray plain, boxes;
	for (const QJsonValue& v: draw) {
		QJsonObject o = v.toObject();
		if (o.contains("at") && o.contains("name") && o.value("name").toString() != "D") {
			boxes << op("place", Fields() << Field("element", o.value("name")) << Field("at", o.value("at")));
		}
		o.remove("at");
		plain << o;
	}
	DocumentEdit later;
	QVERIFY2(DocumentOperations::apply("diagram", std::string(), "p.graphml", QList<QJsonArray>() << plain << boxes, false, &later, &error),
			 qPrintable(error));
	QVERIFY(later.arranged && later.after == edit.after);
	QVERIFY(!DocumentOperations::apply("diagram", std::string(), "p.graphml", QJsonArray() << op("new-state", Fields() << Field("name", "A"))
		<< op("place", Fields() << Field("element", "A") << Field("at", "here")), &later, &error) && error.contains("numbers"));
	// a drawn diagram has its places
	QVERIFY(!DocumentOperations::apply("diagram", edit.buffer, "p.graphml", QJsonArray()
		<< op("new-state", Fields() << Field("name", "E") << Field("at", box(0, 0, 10, 10))), &edit, &error));
	QVERIFY2(error.contains("leave it out"), qPrintable(error));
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

// without a platform there is no interface to ask for (EDIT-LLM-37)
void TestAssistantEdits::test_interface_offered()
{
	const QStringList files = QStringList() << "projects/box/box.graphml" << "diagrams/lift.graphml";
	for (const QString& file: files) {
		CyberiadaSMEditorWindow window;
		window.show();
		QVERIFY(window.openDocument(file));
		profile(QJsonArray() << answer(QJsonArray() << edit(QFileInfo(file).fileName(), revision(window),
			QJsonArray() << op("new-comment", Fields() << Field("text", "x")))) << "ok");
		window.showAssistant();
		QString error;
		const LlmRequest request = window.assistant()->nextRequest("x", &error);
		int offered = 0;
		for (const LlmTool& t: request.tools) offered += t.name == "interface";
		QCOMPARE(offered, file.contains("box") ? 1 : 0);
		// the result of Check comes with the edit
		ask(window, "note it");
		QVERIFY2(last(window).text.endsWith("Checked: no new problems."), qPrintable(last(window).text));
		// the next window begins without the dock
		SettingsManager::instance().setShowAssistant(false);
	}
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

static QJsonObject cardCall(const QString& action, const QString& events = QString())
{
	QJsonObject a, o;
	a.insert("document", "lift.graphml");
	if (!events.isEmpty()) a.insert("events", events);
	o.insert("name", "cards-" + action);
	o.insert("arguments", a);
	return o;
}

// the plugins of the cards, allowed for the assistant
static void allowCards(bool on)
{
	PluginRegistry::instance().setSearchPath(on ? QStringList() << PLUGIN_TEST_DIR "/cards" : QStringList());
	PluginRegistry::instance().scan();
	SettingsManager::instance().setPluginTools("cards", on);
}

// the run of a card is started by the user in the dialog of the plugin, its outcome waits for the next
// message (EDIT-LLM-38..40)
void TestAssistantEdits::test_card()
{
	allowCards(true);
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	profile(QJsonArray() << answer(QJsonArray() << edit("lift.graphml", revision(window),
		QJsonArray() << op("new-state", Fields() << Field("name", "New"))) << cardCall("simulate", "CALL")) << "ok" << "fine");
	window.showAssistant();
	QString error;
	// a proposal of the document is decided on first
	ask(window, "try it");
	const auto card = [&window]() { return window.assistant()->dialog().messages.at(1).calls.at(1); };
	QCOMPARE(card().state, AssistantCall::Offered);
	QVERIFY(card().sentText().contains("has not run yet"));
	QVERIFY(shown(window).contains("[Run...]"));
	QVERIFY(shown(window).contains("events: CALL") && !shown(window).contains("has not run yet"));
	QVERIFY(!window.runAssistantCard(1, 1, nullptr, &error) && error.contains("proposed edit"));
	window.assistant()->rejectEdit(1, 0);

	// Cancel leaves the card, the values of the model are in the dialog
	QString events;
	const auto press = [&events](QDialogButtonBox::StandardButton button) {
		QTimer::singleShot(DIALOG_DELAY_MS, qApp, [&events, button]() {
			PluginParameterDialog* d = qobject_cast<PluginParameterDialog*>(QApplication::activeModalWidget());
			if (!d) return;
			events = d->values().value("events");
			if (button == QDialogButtonBox::Ok) d->accept();
			else d->reject();
		});
	};
	press(QDialogButtonBox::Cancel);
	follow(window, "run/1/1");
	QCOMPARE(events, QString("CALL"));
	QCOMPARE(card().state, AssistantCall::Offered);
	const int requests = window.assistant()->dialog().requests;
	press(QDialogButtonBox::Ok);
	follow(window, "run/1/1");
	QTRY_COMPARE_WITH_TIMEOUT(card().state, AssistantCall::Done, WAIT_MS);
	QVERIFY2(card().text.contains("events: CALL"), qPrintable(card().text));
	// nothing is sent by itself
	QCOMPARE(window.assistant()->dialog().requests, requests);
	const LlmRequest next = window.assistant()->nextRequest("and?", &error);
	QString told;
	for (const LlmMessage& m: next.messages) told += m.text;
	QVERIFY(told.contains("The user ran it."));

	// not followed to its end: the dialog was closed meanwhile
	AssistantDialog open = window.assistant()->dialog(), kept;
	open.messages[1].calls[1].state = AssistantCall::Started;
	QVERIFY(AssistantDialog::fromJson(open.toJson(), &kept));
	QCOMPARE(kept.messages.at(1).calls.at(1).state, AssistantCall::Failed);
	QVERIFY(kept.messages.at(1).calls.at(1).canStart());
	// in Ask there is no run
	window.assistant()->setMode(AssistantDialog::Ask);
	for (const LlmTool& t: window.assistant()->nextRequest("x", &error).tools) QVERIFY(!t.handedOver);
	allowCards(false);
}

// a question of an agent is on its card; the model proposes, the user sends; Stop ends the run
// (EDIT-LLM-40/41)
void TestAssistantEdits::test_card_questions()
{
	allowCards(true);
	CyberiadaSMEditorWindow window;
	window.show();
	QVERIFY(window.openDocument("diagrams/lift.graphml"));
	profile(QJsonArray() << answer(QJsonArray() << cardCall("agent")) << "ready" << "No" << "maybe");
	window.showAssistant();
	ask(window, "the agent, please");
	const auto card = [&window]() { return window.assistant()->dialog().messages.at(1).calls.at(0); };
	const PluginValues none;
	QString error;
	QVERIFY2(window.runAssistantCard(1, 0, &none, &error), qPrintable(error));
	QTRY_COMPARE_WITH_TIMEOUT(card().question, QString("Open the doors?"), WAIT_MS);
	QVERIFY(shown(window).contains("asks") && shown(window).contains("[Answer...]"));
	const int messages = window.assistant()->dialog().messages.size();
	{
		AssistantAnswerDialog dialog(window.assistant(), "Cards", card().question, QStringList() << "yes" << "no");
		QCOMPARE(dialog.answer(), QString("yes"));
		QPushButton* propose = dialog.findChild<QPushButton*>("answerPropose");
		QVERIFY(propose->isEnabled());
		propose->click();
		QTRY_COMPARE_WITH_TIMEOUT(dialog.answer(), QString("no"), WAIT_MS);
		// none of the choices: told, the choice stays
		QTRY_VERIFY_WITH_TIMEOUT(propose->isEnabled(), WAIT_MS);
		propose->click();
		QLabel* note = dialog.findChild<QLabel*>("answerNote");
		QTRY_VERIFY_WITH_TIMEOUT(note->text().contains("maybe"), WAIT_MS);
		QCOMPARE(dialog.answer(), QString("no"));
	}
	QCOMPARE(window.assistant()->dialog().messages.size(), messages);
	// the card is as it was: only the user answers
	QCOMPARE(card().question, QString("Open the doors?"));
	follow(window, "stop/1/0");
	QTRY_COMPARE_WITH_TIMEOUT(card().state, AssistantCall::Done, WAIT_MS);
	QVERIFY2(card().text.contains("Stopped by the user"), qPrintable(card().text));
	QVERIFY(card().question.isEmpty());
	allowCards(false);
}

#include "l4_runner.h"
L4_TEST_MAIN("assistant-edits", TestAssistantEdits)
#include "l4-assistant-edits.moc"
