/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The records: the lines, the store, a recording of a session, the tab and the dialog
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

#include <functional>

#include <QtTest>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTableView>
#include <QTemporaryDir>
#include <QTreeWidget>

#include "comparison_document.h"
#include "dialogs/record_dialog.h"
#include "document_mode.h"
#include "git_process.h"
#include "plugin_registry.h"
#include "plugin_runner.h"
#include "plugin_session.h"
#include "record.h"
#include "record_document.h"
#include "record_properties_view.h"
#include "record_request.h"
#include "record_rows_model.h"
#include "record_store.h"
#include "recorder.h"
#include "repository_service.h"
#include "settings_manager.h"
#include "smeditor_window.h"

static const char* const RECORDS = "projects/records/";
static const char* const TEST_TIME = "1767225600";
// a session starts, sends its lines and ends
static const int SESSION_TIMEOUT_MS = 10000;
// a modal dialog is answered from the event loop it runs, as soon as it is there
static const int DIALOG_DELAY_MS = 50;

typedef QPair<QString, QString> File;

class TestRecord: public QObject {
	Q_OBJECT

private slots:
	void initTestCase();
	void init();
	void test_lines_data();
	void test_lines();
	void test_names();
	void test_file();
	void test_meaning();
	void test_version();
	void test_findings();
	void test_store();
	void test_source();
	void test_stream();
	void test_open();
	void test_rows();
	void test_device();
	void test_close();
	void test_untold();
	void test_changes();
	void test_dialog();
	void test_dialog_problems();
	void test_action();

private:
	void git(const QString& folder, const QStringList& args, QString* out = nullptr);
	void write(const QString& path, const QByteArray& bytes);
	static QByteArray read(const QString& path);
	// the project committed, its sessions beside it
	QString makeProject(const QString& name, const QString& session = "run.session");
	static RecordRequest request(const QString& folder, RecordRequest::Source source);
	static DataStore csv(const QString& name, const QString& path);
	static QStringList kinds(const Record& record);
	template <typename Dialog> static void answer(std::function<void(Dialog*)> what);

	QTemporaryDir home;
	bool haveGit = false;
};

void TestRecord::initTestCase()
{
	QVERIFY(home.isValid());
	write(home.filePath(".gitconfig"), QByteArray());
	qputenv("HOME", home.path().toUtf8());
	qputenv("XDG_CONFIG_HOME", home.filePath(".config").toUtf8());
	qputenv("GIT_CONFIG_NOSYSTEM", "1");
	qputenv("GIT_CONFIG_GLOBAL", home.filePath(".gitconfig").toUtf8());
	qputenv("GIT_CEILING_DIRECTORIES", home.path().toUtf8());
	for (const char* who : { "GIT_AUTHOR_NAME", "GIT_COMMITTER_NAME" }) qputenv(who, "Cyberiada Test");
	for (const char* who : { "GIT_AUTHOR_EMAIL", "GIT_COMMITTER_EMAIL" }) qputenv(who, "test@localhost");
	SettingsManager::instance().setGitEnabled(true);
	SettingsManager::instance().setGitProgram(QString());
	haveGit = !GitProcess::program().isEmpty();
	PluginRegistry::instance().setSearchPath(QStringList() << PLUGIN_TEST_DIR "/records");
}

void TestRecord::init()
{
	// no message box waits for an answer but in the tests of the window
	qApp->setProperty("batchMode", true);
}

void TestRecord::git(const QString& folder, const QStringList& args, QString* out)
{
	const GitResult r = GitProcess::run(folder, args);
	QVERIFY2(r.ok(), qPrintable(args.join(' ') + ": " + r.message()));
	if (out) *out = QString::fromUtf8(r.out).trimmed();
}

void TestRecord::write(const QString& path, const QByteArray& bytes)
{
	QFile file(path);
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	file.write(bytes);
}

QByteArray TestRecord::read(const QString& path)
{
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString TestRecord::makeProject(const QString& name, const QString& session)
{
	const QDir folder(home.filePath(name));
	QDir().mkpath(folder.path());
	for (const char* file : { "CYBERIADA.md", "bench-arch.graphml", "probe.graphml", "data.json" }) {
		write(folder.filePath(file), read(QString(RECORDS) + file));
	}
	git(folder.path(), QStringList() << "init" << "-q");
	git(folder.path(), QStringList() << "symbolic-ref" << "HEAD" << "refs/heads/main");
	git(folder.path(), QStringList() << "add" << "-A");
	git(folder.path(), QStringList() << "commit" << "-q" << "-m" << "first");
	QString head;
	git(folder.path(), QStringList() << "rev-parse" << "HEAD", &head);
	write(folder.filePath("run.in"), "the scenario\n");
	auto stamp = [&](const QString& from, const QString& to) {
		write(folder.filePath(to), read(RECORDS + from).replace("@HEAD@", head.toUtf8()));
	};
	stamp(session, "run.session");
	stamp("device.session", "device.session");
	return folder.path();
}

RecordRequest TestRecord::request(const QString& folder, RecordRequest::Source source)
{
	RecordRequest r;
	r.program = QDir(folder).filePath("probe.graphml");
	r.source = source;
	r.file = QDir(folder).filePath("run.in");
	return r;
}

DataStore TestRecord::csv(const QString& name, const QString& path)
{
	DataStore store;
	store.name = name;
	store.driver = "csv";
	store.path = path;
	return store;
}

QStringList TestRecord::kinds(const Record& record)
{
	static const char* const names[] = { "field", "table", "row", "summary", "comment", "text" };
	QStringList list;
	for (const RecordEntry& e : record.entries()) list << names[e.kind];
	return list;
}

template <typename Dialog> void TestRecord::answer(std::function<void(Dialog*)> what)
{
	QTimer* timer = new QTimer(qApp);
	connect(timer, &QTimer::timeout, timer, [timer, what]() {
		Dialog* dialog = qobject_cast<Dialog*>(QApplication::activeModalWidget());
		if (!dialog) return;
		timer->stop();
		timer->deleteLater();
		what(dialog);
	});
	timer->start(DIALOG_DELAY_MS);
}

void TestRecord::test_lines_data()
{
	QTest::addColumn<QString>("line");
	QTest::addColumn<int>("columns");
	QTest::addColumn<int>("kind");
	QTest::addColumn<QString>("stored");
	auto add = [](const char* name, const char* line, int columns, RecordEntry::Kind kind, const char* stored = nullptr) {
		QTest::newRow(name) << QString(line) << columns << int(kind) << QString(stored ? stored : line);
	};
	add("table", "# t_ms;N", 0, RecordEntry::table);
	add("table-spaces", "#t_ms; N", 0, RecordEntry::table);
	add("known-column", "# N", 0, RecordEntry::table);
	add("word", "# START", 0, RecordEntry::comment);
	add("row", "0;307", 2, RecordEntry::row);
	add("row-negative", "-1;+2.5e-3", 2, RecordEntry::row);
	add("row-comma", "0;1,5", 2, RecordEntry::row);
	add("row-empty-field", "0;;3", 3, RecordEntry::row);
	add("row-without-table", "0;307", 0, RecordEntry::text, "#> 0;307");
	add("row-of-one", "307", 1, RecordEntry::row);
	add("number-of-more", "307", 2, RecordEntry::text, "#> 307");
	add("row-words", "0;ready", 2, RecordEntry::text, "#> 0;ready");
	add("separators", ";;", 3, RecordEntry::text, "#> ;;");
	add("summary", "# 1.5;2", 2, RecordEntry::summary);
	add("summary-without-table", "# 1.5;2", 0, RecordEntry::comment);
	add("comment", "# two words", 2, RecordEntry::comment);
	add("comment-bare", "#x y", 2, RecordEntry::comment, "# x y");
	add("key", "# note: mine", 2, RecordEntry::text, "#> # note: mine");
	add("no-key", "# noted: mine", 2, RecordEntry::comment);
	add("mark", "#> LCD", 2, RecordEntry::text, "#> #> LCD");
	add("format", "# Cyberiada-Record-0.1", 2, RecordEntry::text, "#> # Cyberiada-Record-0.1");
	add("text", "LCD 0 |U=1.5 V|", 2, RecordEntry::text, "#> LCD 0 |U=1.5 V|");
	add("spaces", "  two", 2, RecordEntry::text, "#>   two");
	add("empty", "", 2, RecordEntry::text, "#>");
	add("hash", "#", 2, RecordEntry::text, "#> #");
}

// what a line of the device is, and the same line read back from a file
void TestRecord::test_lines()
{
	QFETCH(QString, line);
	QFETCH(int, columns);
	QFETCH(int, kind);
	QFETCH(QString, stored);
	auto isColumn = [](const QString& name) { return name == "N"; };
	const RecordEntry entry = RecordEntry::device(line, columns, isColumn);
	QCOMPARE(int(entry.kind), kind);
	QCOMPARE(entry.line(), stored);
	const RecordEntry back = RecordEntry::stored(entry.line(), columns, isColumn);
	QCOMPARE(int(back.kind), kind);
	QCOMPARE(back.value, entry.value);
	QCOMPARE(back.fields, entry.fields);
}

// a name of one line may not bring another one into the file
void TestRecord::test_names()
{
	QCOMPARE(RecordEntry::header(RECORD_NOTE, "one\n# id: two").line(), QString("# note: one # id: two"));
	QCOMPARE(RecordBuild::read("a b.graphml 2edb105+").program, QString("a b.graphml"));
	QCOMPARE(RecordBuild::read("a b.graphml 2edb105+").revision, QString("2edb105"));
	QVERIFY(RecordBuild::read("a b.graphml 2edb105+").changed);
	QVERIFY(!RecordBuild::read("probe.graphml unknown").isCommit());
	QCOMPARE(RecordBuild::read(QString()).text(), QString("unknown"));
	RecordBuild build;
	auto none = [](const QString&) { return false; };
	QVERIFY(RecordBuild::read(RecordEntry::device("# cyberiada p.graphml 2edb105", 0, none), &build));
	QVERIFY(!RecordBuild::read(RecordEntry::device("# cyberiada rocks", 0, none), &build));
	QVERIFY(!RecordBuild::read(RecordEntry::device("cyberiada p.graphml 2edb105", 0, none), &build));
}

// the lines of a file, read and written the same
void TestRecord::test_file()
{
	const QString text =
		"# Cyberiada-Record-0.1\n# id: r-1\n# build: p.graphml 2edb105\n# project: 2edb105\n# program: p.graphml\n"
		"# started: 2026-12-13T10:12:03+03:00\n# constant: K = (1 << 3) k [uV] x1000\n# constant: S = \"a b\" ?\n"
		"# cyberiada p.graphml 2edb105\n#> 1;2\n# column: t_ms = t [ms] The time\n# column: N = ?\n# t_ms;N\n"
		"0;307\n# 0;307\n#> LCD\n# column: U = U [V]\n# U\n1,5\n# stopped: 2026-12-13T10:14:41+03:00\n";
	Record record;
	QString error;
	QVERIFY2(Record::read(text, &record, &error), qPrintable(error));
	QCOMPARE(record.value(RECORD_ID), QString("r-1"));
	QCOMPARE(record.constants().size(), 2);
	QCOMPARE(record.constants().at(0).literal, QString("(1 << 3)"));
	QCOMPARE(record.constants().at(0).meaning.scale, 1000.0);
	QCOMPARE(record.constants().at(1).literal, QString("\"a b\""));
	QVERIFY(!record.constants().at(1).meaning.isKnown());
	QCOMPARE(kinds(record), QStringList() << "comment" << "text" << "table" << "row" << "summary" << "text" << "table" << "row");
	QCOMPARE(record.tables().size(), 2);
	QCOMPARE(record.tables().at(0).title(0), QString("t, ms"));
	QCOMPARE(record.tables().at(0).title(1), QString("N"));
	QCOMPARE(record.tables().at(1).title(0), QString("U, V"));
	QCOMPARE(record.rows(), 2);
	QCOMPARE(record.unknownColumns(), QStringList() << "N");
	// the line ends of another system
	Record windows;
	QVERIFY(Record::read(QString(text).replace("\n", "\r\n"), &windows, &error));
	QCOMPARE(kinds(windows), kinds(record));
	QCOMPARE(windows.entries().last().fields, record.entries().last().fields);
}

void TestRecord::test_meaning()
{
	for (const char* text : { "?", "t [ms]", "t [ms] The time", "m [1] x1000", "m [1] x0.001 The x1000 one", "N [1] x" }) {
		QCOMPARE(RecordMeaning::read(text).text(), QString(text));
	}
	QCOMPARE(RecordMeaning::read("N [1] x").title, QString("x"));
	QCOMPARE(RecordMeaning::read("N [1] x").scale, 1.0);
	double value;
	QVERIFY(Record::number("1,5", &value) && value == 1.5);
	QVERIFY(Record::number(".5", &value) && value == 0.5);
	for (const char* text : { "", "0x10", "nan", "inf", "1.5.2", "1 5", "-", "1e" }) QVERIFY2(!Record::number(text, &value), text);
}

void TestRecord::test_version()
{
	Record record;
	QString error;
	QVERIFY(!Record::read("# t;N\n1;2\n", &record, &error));
	QVERIFY(error.contains("# Cyberiada-Record-0.1"));
	QVERIFY(!Record::read("# Cyberiada-Record-9.0\n1;2\n", &record, &error));
	QVERIFY(error.contains("Cyberiada-Record-9.0"));
	const QString later = home.filePath("later.csv");
	write(later, "# Cyberiada-Record-9.0\n1;2\n");
	CyberiadaSMEditorWindow win;
	QVERIFY(!win.openFile(later, &error));
	QVERIFY(error.contains("Cyberiada-Record-9.0"));
	QVERIFY(!win.currentRecord());
	// a table of another program is a text
	const QString plain = home.filePath("plain.csv");
	write(plain, "# t;N\n1;2\n");
	QVERIFY(win.openFile(plain, &error));
	QVERIFY(!win.currentRecord());
}

// DATA-15
void TestRecord::test_findings()
{
	auto findings = [](const QString& build, const QString& rest) {
		Record r;
		QString error;
		const bool ok = Record::read("# Cyberiada-Record-0.1\n# build: " + build + "\n# project: 2edb105aaa\n# program: p.graphml\n" + rest,
									 &r, &error);
		return ok ? r.findings() : QStringList() << error;
	};
	QVERIFY(findings("p.graphml 2edb105aaa", "# column: N = N [1]\n# column: U = U [V]\n# N;U\n").isEmpty());
	// a short hash is the same commit
	QVERIFY(findings("p.graphml 2edb105", "").isEmpty());
	QCOMPARE(findings("unknown", "").size(), 1);
	QVERIFY(Record().findings().isEmpty());
	QCOMPARE(findings("p.graphml 2edb105aaa+", "").size(), 1);
	QCOMPARE(findings("q.graphml 0123456", "").size(), 2);
	const QStringList columns = findings("p.graphml 2edb105", "# column: N = N [1]\n# a;N\n# a;b\n");
	QCOMPARE(columns.size(), 1);
	QVERIFY(columns.first().endsWith("a, b"));
}

void TestRecord::test_store()
{
	const QDir folder(home.filePath("store"));
	QString error;
	QDir().mkpath(folder.filePath("data"));
	write(folder.filePath("data/other.csv"), "# t;N\n");
	QVERIFY(!RecordStore::make(DataStore(), folder.path()));
	const QSharedPointer<RecordStore> store = RecordStore::make(csv("local", "data"), folder.path());
	QVERIFY(store);
	QVERIFY(store->ids().isEmpty());
	const QDateTime time(QDate(2026, 1, 1), QTime(10, 20, 30));
	QCOMPARE(store->freeId("p", time), QString("p-2026-01-01-102030"));
	QVERIFY2(store->begin("p-2026-01-01-102030", &error), qPrintable(error));
	QVERIFY(store->append(RecordEntry::header(RECORD_ID, "p-2026-01-01-102030"), &error));
	// on the disk at once
	QCOMPARE(read(store->file("p-2026-01-01-102030")), QByteArray("# Cyberiada-Record-0.1\n# id: p-2026-01-01-102030\n"));
	QCOMPARE(store->ids(), QStringList() << "p-2026-01-01-102030");
	store->end();
	QCOMPARE(store->freeId("p", time), QString("p-2026-01-01-102030-2"));
	// no record is written over
	QVERIFY(!store->begin("p-2026-01-01-102030", &error));
	QVERIFY(!error.isEmpty());
	Record record;
	QVERIFY(store->read("p-2026-01-01-102030", &record, &error));
	QVERIFY(!store->read("none", &record, &error));
	// the folder is made for the first record, a file in its place tells
	const QSharedPointer<RecordStore> deep = RecordStore::make(csv("deep", "a/b"), folder.path());
	QVERIFY(deep->begin("r", &error));
	deep->end();
	QVERIFY(QFileInfo(folder.filePath("a/b/r.csv")).isFile());
	error.clear();
	const QSharedPointer<RecordStore> file = RecordStore::make(csv("file", "data/other.csv"), folder.path());
	QVERIFY(!file->begin("r", &error));
	QVERIFY(!error.isEmpty());
}

// the source of a quantity names a record of a store (DATA-14)
void TestRecord::test_source()
{
	const QDir folder(home.filePath("source"));
	QDir().mkpath(folder.filePath("data"));
	QDir().mkpath(folder.filePath("lab"));
	write(folder.filePath("data/r-1.csv"), "# Cyberiada-Record-0.1\n# id: r-1\n");
	write(folder.filePath("data/plain.csv"), "# t;N\n");
	write(folder.filePath("lab/r-2.csv"), "# Cyberiada-Record-0.1\n# id: r-2\n");
	write(folder.filePath("CYBERIADA.md"), "# P\n\n* [The values](data.json \"data\")\n");
	const QStringList sources = QStringList() << "r-1" << "local/r-1" << "lab/r-2" << "r-2" << "lab/r-1" << "plain" << "far/r-1";
	QStringList quantities;
	for (int i = 0; i < sources.size(); i++) {
		quantities << QString("\"q%1\": {\"tex\": \"q_%1\", \"unit\": \"V\", \"kind\": \"measured\", \"value\": 1, "
							  "\"source\": \"record:%2\"}").arg(i).arg(sources.at(i));
	}
	write(folder.filePath("data.json"),
		  QString("{\"format\": \"Cyberiada-Data-0.1\", \"quantities\": {%1}, \"stores\": {"
				  "\"local\": {\"driver\": \"csv\", \"path\": \"data\"}, \"lab\": {\"driver\": \"csv\", \"path\": \"lab\"}}}")
			  .arg(quantities.join(",\n")).toUtf8());
	CyberiadaSMEditorWindow win;
	QString error;
	QVERIFY(win.openFile(folder.filePath("CYBERIADA.md"), &error));
	QStringList told;
	for (const PluginDiagnostic& d : win.checkProject()) {
		if (d.rule == "DATA-14") told << d.message;
	}
	QCOMPARE(told, QStringList() << "q3: no record r-2" << "q4: no record lab/r-1" << "q5: no record plain"
								 << "q6: no record far/r-1");
}

// the protocol 2 (EDIT-PLUG-68): the lines of the program, the items of a stream that wait
void TestRecord::test_stream()
{
	const QString folder = home.filePath("stream");
	QDir().mkpath(folder);
	write(QDir(folder).filePath("probe.graphml"), read(QString(RECORDS) + "probe.graphml"));
	write(QDir(folder).filePath("run.session"),
		  "on initialize\n"
		  "  result {\"kind\":\"driven\",\"steps\":[\"event\"],\"speeds\":[0],\"stream\":true}\n"
		  "  send {\"method\":\"state\",\"params\":{\"status\":\"waiting\"}}\n"
		  "on input\n"
		  "  result {\"items\":[{\"event\":\"A\"},{\"event\":\"B\"},{\"event\":\"C\"}]}\n"
		  "on control:run\n"
		  "  send {\"method\":\"line\",\"params\":{\"text\":\"# one\"}}\n"
		  // the same place told twice handles no more items
		  "  send {\"method\":\"state\",\"params\":{\"status\":\"running\",\"position\":1}}\n"
		  "  send {\"method\":\"state\",\"params\":{\"status\":\"running\",\"position\":1}}\n"
		  "  send {\"method\":\"line\",\"params\":{\"text\":\"  two\"}}\n"
		  "on control:step\n"
		  "  send {\"method\":\"state\",\"params\":{\"status\":\"waiting\",\"position\":3}}\n"
		  "on shutdown\n  result {}\n  exit 0\n");
	CyberiadaSMEditorWindow win;
	QString error;
	QVERIFY(win.openFile(QDir(folder).filePath("probe.graphml"), &error));
	PluginRunner* run = win.runPlugin("bench", "run", PluginValues(), &error, win.currentTab());
	QVERIFY2(run && run->session(), qPrintable(error));
	PluginSession* session = run->session();
	QStringList lines, log;
	connect(session, &PluginSession::lineReceived, this, [&lines](const QString& text) { lines << text; });
	connect(session, &PluginSession::logLine, this, [&log](const QString& text, bool) { log << text; });
	QTRY_COMPARE_WITH_TIMEOUT(session->stateCount(), 1, SESSION_TIMEOUT_MS);
	auto pending = [session]() {
		int n = 0;
		for (const PluginSession::HistoryRow& r : session->history()) n += r.pending;
		return n;
	};
	session->loadStream(QDir(folder).filePath("probe.graphml"));
	QTRY_COMPARE_WITH_TIMEOUT(session->streamItems(), 3, SESSION_TIMEOUT_MS);
	QCOMPARE(pending(), 3);
	QVERIFY(!session->streamEnded());
	session->run(0);
	QTRY_COMPARE_WITH_TIMEOUT(lines.size(), 2, SESSION_TIMEOUT_MS);
	QCOMPARE(lines, QStringList() << "# one" << "  two");
	QCOMPARE(log, lines);
	QCOMPARE(pending(), 2);
	QVERIFY(!session->streamEnded());
	session->step();
	QTRY_COMPARE_WITH_TIMEOUT(pending(), 0, SESSION_TIMEOUT_MS);
	QVERIFY(session->streamEnded());
	QSignalSpy finished(run, &PluginRunner::finished);
	session->stop();
	QVERIFY(finished.size() == 1 || finished.wait(SESSION_TIMEOUT_MS));
}

// a record of a file: read-only, its header in the Properties
void TestRecord::test_open()
{
	const QString path = home.filePath("r-1.csv");
	write(path, "# Cyberiada-Record-0.1\n# id: r-1\n# build: p.graphml unknown\n# source: import a.csv\n# note: mine\n"
				"# t_ms;N\n0;1\n10;2\n#> LCD\n");
	CyberiadaSMEditorWindow win;
	win.show();
	QString error;
	QVERIFY2(win.openFile(path, &error), qPrintable(error));
	RecordDocument* doc = win.currentRecord();
	QVERIFY(doc);
	QCOMPARE(doc->mode(), QString(MODE_RECORD));
	QVERIFY(!doc->isRecording());
	QCOMPARE(win.documentCount(), 1);
	QVERIFY(win.recordProperties()->isVisible());
	for (const char* name : { "actionSave", "actionSaveAs", "actionPaste", "actionUndo", "actionExport", "actionCheck" }) {
		const QAction* action = win.findChild<QAction*>(name);
		QVERIFY2(action && !action->isEnabled(), name);
	}
	// it has no other mode, and no other tab becomes one
	QVERIFY(!win.setDocumentMode(doc, MODE_HSM, &error));
	QVERIFY(!error.isEmpty());
	QCOMPARE(doc->lines()->toPlainText().trimmed(), QString("LCD"));
	QVERIFY(win.openFile(path, &error));
	QCOMPARE(win.documentCount(), 1);
	// another file in its place
	write(path, "# Cyberiada-Record-0.1\n# id: r-1\n# N\n5\n");
	QVERIFY(doc->reload(&error));
	QCOMPARE(doc->record().value(RECORD_NOTE), QString());
	win.setCurrentDocument(win.newDocument());
	QVERIFY(!win.currentRecord());
	QVERIFY(!win.recordProperties()->isVisible());
}

void TestRecord::test_rows()
{
	RecordDocument doc;
	QString error;
	const QString path = home.filePath("rows.csv");
	write(path, "# Cyberiada-Record-0.1\n# column: t_ms = t [ms] The time\n# t_ms;N\n0;1\n10;2\n# 5;1.5\n# a;b;c\n1;2;3\n");
	QVERIFY(doc.load(path, &error));
	const QAbstractItemModel* rows = doc.view()->model();
	QCOMPARE(rows->columnCount(), 3);
	// two lines of names and the rows of each table
	QCOMPARE(rows->rowCount(), 2 + 3 + 2 + 1);
	QCOMPARE(rows->index(0, 0).data().toString(), QString("t_ms"));
	QCOMPARE(rows->index(1, 0).data().toString(), QString("t, ms"));
	QCOMPARE(rows->index(3, 1).data().toString(), QString("2"));
	QCOMPARE(rows->index(4, 1).data().toString(), QString("1.5"));
	QCOMPARE(rows->index(7, 2).data().toString(), QString("3"));
	doc.page()->show();
	doc.view()->setFocus();
	doc.view()->selectionModel()->select(QItemSelection(rows->index(2, 0), rows->index(3, 1)), QItemSelectionModel::ClearAndSelect);
	QCOMPARE(doc.copyText(), QString("0\t1\n10\t2"));
	// rows that come while it is shown
	doc.begin(home.filePath("more.csv"));
	QCOMPARE(rows->rowCount(), 0);
	auto isColumn = [](const QString&) { return false; };
	doc.append(RecordEntry::device("# a;b", 0, isColumn));
	for (int i = 0; i < 5; i++) doc.append(RecordEntry::device(QString("%1;2").arg(i), 2, isColumn));
	QCOMPARE(rows->rowCount(), 0);
	QTRY_COMPARE(rows->rowCount(), 2 + 5);
	doc.append(RecordEntry::device("5;2", 2, isColumn));
	doc.end();
	QCOMPARE(rows->rowCount(), 2 + 6);
}

// the lines of a board until Stop (EDIT-DATA-4): its build asked for, the port in the header
void TestRecord::test_device()
{
	if (!haveGit) QSKIP("no git");
	qputenv("CYBERIADA_RECORD_TIME", TEST_TIME);
	const QString folder = makeProject("device");
	CyberiadaSMEditorWindow win;
	win.show();
	QString error;
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	RecordRequest r = request(folder, RecordRequest::sourceDevice);
	r.values.insert("port", "/dev/ttyTEST");
	QSignalSpy ended(&win, &CyberiadaSMEditorWindow::recordingEnded);
	QVERIFY2(win.startRecording(r, &error), qPrintable(error));
	QVERIFY(win.recorder());
	QTRY_VERIFY_WITH_TIMEOUT(win.currentRecord() && win.currentRecord()->record().rows() == 1, SESSION_TIMEOUT_MS);
	RecordDocument* doc = win.currentRecord();
	QVERIFY(doc->isRecording());
	QVERIFY(doc->markerDetail().contains("1"));
	// one at a time, and the menu says so
	QVERIFY(!win.startRecording(r, &error));
	QVERIFY(!win.findChild<QAction*>("actionRecordMeasurements")->isEnabled());
	doc->refresh();
	QVERIFY(win.grab().save(QString(QT_TESTCASE_BUILDDIR) + "/tests/record-tab.png"));
	QPushButton* stop = doc->page()->findChild<QPushButton*>("recordStop");
	QVERIFY(stop && stop->isVisible());
	QTest::mouseClick(stop, Qt::LeftButton);
	QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, SESSION_TIMEOUT_MS);
	QCOMPARE(ended.first().first().toString(), QString());
	QVERIFY(!win.recorder());
	QVERIFY(!doc->isRecording());
	QVERIFY(!stop->isVisible());
	QVERIFY(doc->markerDetail().isEmpty());
	// the line that came as the cable was let go
	QCOMPARE(doc->record().rows(), 2);
	QCOMPARE(doc->record().value(RECORD_SOURCE), QString("device uno /dev/ttyTEST at 115200 baud"));
	QVERIFY(doc->record().build().changed);
	QCOMPARE(doc->record().constants().size(), 3);
	QVERIFY(win.findChild<QAction*>("actionRecordMeasurements")->isEnabled());
	// the file is what the tab has
	Record stored;
	QVERIFY(CsvStore::readFile(doc->filePath(), &stored, &error));
	QCOMPARE(kinds(stored), kinds(doc->record()));
	QCOMPARE(stored.value(RECORD_STOPPED), doc->record().value(RECORD_STOPPED));
	QVERIFY(!stored.value(RECORD_STOPPED).isEmpty());
	qunsetenv("CYBERIADA_RECORD_TIME");
}

// the tab, or the window, closed while it records: the record is whole
void TestRecord::test_close()
{
	if (!haveGit) QSKIP("no git");
	const QString folder = makeProject("close");
	const QDir data(QDir(folder).filePath("data"));
	QString error;
	{
		CyberiadaSMEditorWindow win;
		win.show();
		QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
		QSignalSpy ended(&win, &CyberiadaSMEditorWindow::recordingEnded);
		QVERIFY2(win.startRecording(request(folder, RecordRequest::sourceDevice), &error), qPrintable(error));
		QTRY_VERIFY_WITH_TIMEOUT(win.currentRecord() && win.currentRecord()->record().rows() == 1, SESSION_TIMEOUT_MS);
		QVERIFY(win.closeDocument(win.currentRecord()));
		QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, SESSION_TIMEOUT_MS);
		QVERIFY(!win.currentRecord());
		QCOMPARE(data.entryList(QDir::Files).size(), 1);
		QVERIFY(read(data.filePath(data.entryList(QDir::Files).first())).contains("# stopped: "));
		QVERIFY(win.startRecording(request(folder, RecordRequest::sourceDevice), &error));
		QTRY_VERIFY_WITH_TIMEOUT(win.currentRecord() && win.currentRecord()->record().rows() == 1, SESSION_TIMEOUT_MS);
	}
	const QStringList files = QDir(data.path()).entryList(QDir::Files);
	QCOMPARE(files.size(), 2);
	for (const QString& file : files) QVERIFY2(read(data.filePath(file)).contains("# stopped: "), qPrintable(file));
}

// a program that prints nothing leaves no file
void TestRecord::test_untold()
{
	if (!haveGit) QSKIP("no git");
	const QString folder = makeProject("untold", "silent.session");
	CyberiadaSMEditorWindow win;
	QString error;
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	QSignalSpy ended(&win, &CyberiadaSMEditorWindow::recordingEnded);
	QVERIFY2(win.startRecording(request(folder, RecordRequest::sourceSimulator), &error), qPrintable(error));
	QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, SESSION_TIMEOUT_MS);
	QVERIFY(!ended.first().first().toString().isEmpty());
	QVERIFY(!win.currentRecord());
	QVERIFY(!QDir(folder).exists("data"));
}

// the files that changed since a record, each compared with its commit (EDIT-DATA-6)
void TestRecord::test_changes()
{
	if (!haveGit) QSKIP("no git");
	const QString folder = makeProject("changes");
	CyberiadaSMEditorWindow win;
	win.show();
	QString error;
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	QSignalSpy ended(&win, &CyberiadaSMEditorWindow::recordingEnded);
	QVERIFY2(win.startRecording(request(folder, RecordRequest::sourceSimulator), &error), qPrintable(error));
	QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, SESSION_TIMEOUT_MS);
	RecordDocument* doc = win.currentRecord();
	QVERIFY(doc);
	QVERIFY(doc->changes().isEmpty());
	const QString data = QDir(folder).filePath("data.json");
	write(data, read(data).replace("4.883", "4.9"));
	// as its tab is shown again
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	win.setCurrentDocument(doc);
	QCOMPARE(doc->changes(), QStringList() << "data.json");
	QVERIFY(win.grab().save(QString(QT_TESTCASE_BUILDDIR) + "/tests/record-changed.png"));
	const int tabs = win.documentCount();
	for (QPushButton* button : doc->page()->findChildren<QPushButton*>()) {
		if (button->text() == "Compare") QTest::mouseClick(button, Qt::LeftButton);
	}
	// the file and the comparison
	QTRY_COMPARE(win.documentCount(), tabs + 2);
	QVERIFY(win.currentComparison());
}

// the fields of the dialog (EDIT-DATA-3)
void TestRecord::test_dialog()
{
	if (!haveGit) QSKIP("no git");
	const QString folder = makeProject("dialog");
	CyberiadaSMEditorWindow win;
	QString error;
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	const QList<File> programs = QList<File>() << File(QDir(folder).filePath("probe.graphml"), "The probe");
	auto reader = [&win](const QString& program) { return win.recordOptions(program); };
	RecordDialog dialog(programs, folder, reader, RecordRequest());
	dialog.show();
	auto line = [&dialog](const char* name) { return dialog.findChild<QLineEdit*>(name); };
	auto button = [&dialog](const char* name) { return dialog.findChild<QAbstractButton*>(name); };
	// the first source there is, ready
	QVERIFY(button("recordDevice")->isChecked());
	QCOMPARE(dialog.problem(), QString());
	QVERIFY(!button("recordCommit")->isVisible());
	QVERIFY(dialog.findChild<QLabel*>("recordProject")->text().endsWith("committed"));
	// the stores this editor writes
	QCOMPARE(dialog.findChild<QComboBox*>("recordStore")->count(), 2);
	QVERIFY(line("recordParameter-port"));
	QTest::keyClicks(line("recordParameter-port"), "/dev/ttyTEST");
	QCOMPARE(dialog.request().values.value("port"), QString("/dev/ttyTEST"));
	// typing chooses the source; a file there must be
	QTest::keyClicks(line("recordScenario"), "run.i");
	QVERIFY(button("recordSimulator")->isChecked());
	QVERIFY(!button("recordStart")->isEnabled());
	QTest::keyClicks(line("recordScenario"), "n");
	QVERIFY(button("recordStart")->isEnabled());
	QCOMPARE(dialog.request().file, QDir(folder).filePath("run.in"));
	QVERIFY(dialog.request().values.isEmpty());
	QTest::keyClicks(line("recordFile"), "run.in");
	QVERIFY(button("recordImport")->isChecked());
	// the one in the file, the commit, unknown
	QComboBox* builds = dialog.findChild<QComboBox*>("recordBuild");
	QCOMPARE(builds->count(), 3);
	QVERIFY(dialog.request().build.isEmpty());
	builds->setCurrentIndex(1);
	QCOMPARE(dialog.request().build.size(), 40);
	QTest::keyClicks(line("recordNote"), " mine ");
	QCOMPARE(dialog.request().note, QString("mine"));
	QVERIFY(dialog.grab().save(QString(QT_TESTCASE_BUILDDIR) + "/tests/record-dialog.png"));
	// the last recording told again
	RecordRequest last = dialog.request();
	last.store = "lab";
	RecordDialog again(programs, folder, reader, last);
	QVERIFY(again.findChild<QRadioButton*>("recordImport")->isChecked());
	QCOMPARE(again.findChild<QLineEdit*>("recordFile")->text(), QString("run.in"));
	QCOMPARE(again.request().store, QString("lab"));
}

// a change that is not committed, a program of no platform
void TestRecord::test_dialog_problems()
{
	if (!haveGit) QSKIP("no git");
	const QString folder = makeProject("problems");
	CyberiadaSMEditorWindow win;
	QString error;
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	const QString data = QDir(folder).filePath("data.json");
	write(data, read(data).replace("4.883", "4.9"));
	const QString other = QDir(folder).filePath("other.graphml");
	write(other, read("diagrams/hierarchy.graphml"));
	const QList<File> programs = QList<File>() << File(QDir(folder).filePath("probe.graphml"), "The probe") << File(other, "Other");
	RecordDialog dialog(programs, folder, [&win](const QString& program) { return win.recordOptions(program); }, RecordRequest());
	dialog.show();
	QPushButton* commit = dialog.findChild<QPushButton*>("recordCommit");
	QPushButton* start = dialog.findChild<QPushButton*>("recordStart");
	QVERIFY(commit->isVisible());
	QVERIFY(!start->isEnabled());
	QVERIFY(start->toolTip().contains("data.json"));
	connect(&dialog, &RecordDialog::commitRequested, this, [this, folder](const QStringList& files) {
		QCOMPARE(files, QStringList() << "data.json");
		git(folder, QStringList() << "commit" << "-q" << "-am" << "second");
	});
	QTest::mouseClick(commit, Qt::LeftButton);
	QVERIFY(start->isEnabled());
	QVERIFY(!commit->isVisible());
	// no source but an import
	dialog.findChild<QComboBox*>("recordProgram")->setCurrentIndex(1);
	QVERIFY(!dialog.findChild<QRadioButton*>("recordDevice")->isEnabled());
	QVERIFY(!dialog.findChild<QRadioButton*>("recordSimulator")->isEnabled());
	QVERIFY(!dialog.findChild<QLineEdit*>("recordParameter-port"));
	QVERIFY(!start->isEnabled());
}

// Project > Record Measurements...
void TestRecord::test_action()
{
	if (!haveGit) QSKIP("no git");
	qApp->setProperty("batchMode", false);
	const QString folder = makeProject("action");
	CyberiadaSMEditorWindow win;
	win.show();
	QString error;
	QAction* action = win.findChild<QAction*>("actionRecordMeasurements");
	QVERIFY(action && !action->isEnabled());
	QVERIFY(win.openFile(QDir(folder).filePath("CYBERIADA.md"), &error));
	QVERIFY(action->isEnabled());
	QSignalSpy ended(&win, &CyberiadaSMEditorWindow::recordingEnded);
	answer<RecordDialog>([](RecordDialog* dialog) {
		QTest::keyClicks(dialog->findChild<QLineEdit*>("recordScenario"), "run.in");
		QTest::mouseClick(dialog->findChild<QPushButton*>("recordStart"), Qt::LeftButton);
	});
	action->trigger();
	QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, SESSION_TIMEOUT_MS);
	QVERIFY(win.currentRecord());
	QCOMPARE(win.currentRecord()->record().rows(), 5);
	// the same again
	answer<RecordDialog>([](RecordDialog* dialog) {
		QCOMPARE(dialog->findChild<QLineEdit*>("recordScenario")->text(), QString("run.in"));
		dialog->reject();
	});
	action->trigger();
	// a scenario the simulator refuses is told
	write(QDir(folder).filePath("run.session"), read(QString(RECORDS) + "error.session"));
	RecordRequest r = request(folder, RecordRequest::sourceSimulator);
	QString told;
	answer<QMessageBox>([&told](QMessageBox* box) {
		told = box->text();
		box->accept();
	});
	QVERIFY(win.startRecording(r, &error));
	QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 2, SESSION_TIMEOUT_MS);
	QTRY_VERIFY(told.contains("no pin 99"));
}

#include "l4_runner.h"
L4_TEST_MAIN("record", TestRecord)
#include "l4-record.moc"
