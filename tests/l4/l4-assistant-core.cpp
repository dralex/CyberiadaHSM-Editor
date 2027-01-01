/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The in-process test of the assistant without its dock: the client, the context, the
 * blocks, the summary and the kept dialogs (see docs/TESTING.md, L4)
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
#include <QJsonArray>
#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <cyberiadamlpp.h>
#include "assistant_loop.h"

#define WAIT_MS 10000

// a server on this computer: the answers of the list one after another, the requests kept
class ModelServer: public QTcpServer {
	Q_OBJECT
public:
	struct Request {
		QByteArray head;
		QJsonObject body;
	};

	ModelServer()
	{
		listen(QHostAddress::LocalHost);
		connect(this, &QTcpServer::newConnection, this, [this]() {
			QTcpSocket* socket = nextPendingConnection();
			connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { read(socket); });
			connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
		});
	}
	QString url() const { return QString("http://127.0.0.1:%1/v1").arg(serverPort()); }

	static QByteArray http(const QByteArray& status, const QByteArray& body, const QByteArray& headers = QByteArray())
	{
		return "HTTP/1.1 " + status + "\r\nConnection: close\r\n" + headers + "\r\n" + body;
	}
	static QByteArray stream(const QList<QByteArray>& events)
	{
		QByteArray body;
		for (const QByteArray& e: events) body += "data: " + e + "\n\n";
		return http("200 OK", body, "Content-Type: text/event-stream\r\n");
	}

	QList<QByteArray> answers;
	QList<Request> requests;
	// the connection stays open after the answer: the client waits for the rest
	bool hold = false;

private:
	void read(QTcpSocket* socket)
	{
		QByteArray& data = m_data[socket];
		data += socket->readAll();
		const int end = data.indexOf("\r\n\r\n");
		if (end < 0) return;
		const QByteArray head = data.left(end);
		int length = 0;
		for (const QByteArray& line: head.split('\n')) {
			if (line.toLower().startsWith("content-length:")) length = line.mid(line.indexOf(':') + 1).trimmed().toInt();
		}
		if (data.size() < end + 4 + length) return;
		Request r;
		r.head = head;
		r.body = QJsonDocument::fromJson(data.mid(end + 4)).object();
		requests << r;
		m_data.remove(socket);
		// in small pieces: a line and a letter may be cut anywhere
		const QByteArray answer = answers.isEmpty() ? http("404 Not Found", "") : answers.takeFirst();
		for (int i = 0; i < answer.size(); i += 7) {
			socket->write(answer.mid(i, 7));
			socket->flush();
		}
		if (!hold) socket->disconnectFromHost();
	}

	QHash<QTcpSocket*, QByteArray> m_data;
};

// the documents of the test
class TestSource: public AssistantSource {
public:
	bool read(AssistantItem* item, AssistantContent* content, QString* error) override
	{
		if (!texts.contains(item->path)) {
			*error = "no " + item->path;
			return false;
		}
		content->kind = "text";
		content->text = texts.value(item->path);
		if (item->path.endsWith(".png")) {
			content->picture.type = "image/png";
			content->picture.data = "PNG";
		}
		return true;
	}
	QMap<QString, QString> texts;

	// the runs end when the test says so
	QList<LlmTool> pluginTools() override
	{
		LlmTool tool;
		tool.name = "p-run";
		return tools ? QList<LlmTool>() << tool : QList<LlmTool>();
	}
	bool startPlugin(const QString&, const AssistantItem&, const QJsonObject&,
					 const std::function<void(bool ok, const QString& text)>& done, QString*) override
	{
		runs << done;
		return true;
	}
	void stopPlugins() override
	{
		for (const std::function<void(bool ok, const QString& text)>& done: runs) done(false, "cancelled by the user");
	}
	bool tools = false;
	QList<std::function<void(bool ok, const QString& text)>> runs;
};

class TestAssistantCore: public QObject {
	Q_OBJECT

private slots:
	void test_chat();
	void test_messages();
	void test_whole_answer();
	void test_retry();
	void test_dialect();
	void test_calls();
	void test_calls_messages();
	void test_without_tools();
	void test_failures();
	void test_key();
	void test_stop_and_timeout();
	void test_server_log();
	void test_pictures();
	void test_language();
	void test_instructions();
	void test_encode();
	void test_files();
	void test_blocks();
	void test_failed_message();
	void test_summary();
	void test_limit();
	void test_store();
	void test_plugins();

private:
	static LlmProfile profile(const QString& url, const QString& protocol = LLM_PROTOCOL_CHAT);
	static LlmReply send(LlmClient& client, const QString& text = "hello");
	static AssistantItem file(const QString& path);
	// a loop that answers from the file of the folder
	static LlmProfile replay(const QTemporaryDir& dir, const QJsonArray& answers);
	static bool ask(AssistantLoop& loop, const QString& text);
	static QStringList states(const AssistantDialog& dialog, int message);
};

LlmProfile TestAssistantCore::profile(const QString& url, const QString& protocol)
{
	LlmProfile p;
	p.name = p.model = "test-model";
	p.url = url;
	p.protocol = protocol;
	p.timeout = 5;
	return p;
}

LlmReply TestAssistantCore::send(LlmClient& client, const QString& text)
{
	LlmRequest r;
	r.system = "rules";
	LlmMessage m;
	m.role = LLM_ROLE_USER;
	m.text = text;
	r.messages << m;
	QSignalSpy spy(&client, &LlmClient::finished);
	client.send(r);
	if (spy.isEmpty()) spy.wait(WAIT_MS);
	return spy.isEmpty() ? LlmReply() : spy.first().first().value<LlmReply>();
}

AssistantItem TestAssistantCore::file(const QString& path)
{
	AssistantItem i;
	i.path = i.title = path;
	return i;
}

LlmProfile TestAssistantCore::replay(const QTemporaryDir& dir, const QJsonArray& answers)
{
	QFile f(dir.filePath("answers.json"));
	if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(answers).toJson());
	return profile(f.fileName(), LLM_PROTOCOL_REPLAY);
}

bool TestAssistantCore::ask(AssistantLoop& loop, const QString& text)
{
	QString error;
	QSignalSpy spy(&loop, &AssistantLoop::finished);
	return loop.ask(text, &error) && (!spy.isEmpty() || spy.wait(WAIT_MS));
}

// the blocks of a message with their states; - for a text sent no more
QStringList TestAssistantCore::states(const AssistantDialog& dialog, int message)
{
	static const char* const names[] = { "new", "changed", "same" };
	QStringList list;
	const QList<AssistantBlock>& blocks = dialog.messages.at(message).blocks;
	for (int i = 0; i < blocks.size(); i++) {
		list << QString("%1%2 %3").arg(dialog.isSent(message, i) ? "" : "-", blocks.at(i).title, names[blocks.at(i).state]);
	}
	return list;
}

// the chat-completions protocol: the request, the stream cut anywhere, the usage
void TestAssistantCore::test_chat()
{
	ModelServer server;
	server.answers << ModelServer::stream(QList<QByteArray>()
		<< R"({"choices":[{"delta":{"role":"assistant","content":""},"finish_reason":null}],"usage":null})"
		<< R"({"choices":[{"delta":{"content":"Через "}}]})" << R"({"choices":[{"delta":{"content":"5 s"}}]})"
		<< R"({"choices":[{"delta":{},"finish_reason":"stop"}]})"
		<< R"({"choices":[],"usage":{"prompt_tokens":120,"completion_tokens":7,"prompt_cache_hit_tokens":64}})" << "[DONE]");
	LlmClient client;
	LlmProfile p = profile(server.url() + "/");
	p.maxTokens = 100;
	p.effort = "low";
	client.setProfile(p);
	QStringList parts;
	connect(&client, &LlmClient::textReceived, this, [&](const QString& t) { parts << t; });
	const LlmReply reply = send(client);
	QCOMPARE(reply.error, QString());
	QCOMPARE(reply.state, LlmReply::Done);
	QCOMPARE(reply.text, QString::fromUtf8("Через 5 s"));
	QCOMPARE(parts.size(), 2);
	QCOMPARE(reply.inputTokens, 120);
	QCOMPARE(reply.cachedTokens, 64);
	QCOMPARE(reply.outputTokens, 7);
	QCOMPARE(reply.requests, 1);
	QVERIFY(!reply.truncated && !client.isRunning());
	QCOMPARE(server.requests.size(), 1);
	QVERIFY(server.requests.first().head.startsWith("POST /v1/chat/completions "));
	QVERIFY(!server.requests.first().head.toLower().contains("authorization"));
	const QJsonObject body = server.requests.first().body;
	QCOMPARE(body.value("model").toString(), QString("test-model"));
	QCOMPARE(body.value("max_tokens").toInt(), 100);
	QCOMPARE(body.value("reasoning_effort").toString(), QString("low"));
	QVERIFY(body.value("stream").toBool());
	const QJsonArray messages = body.value("messages").toArray();
	QCOMPARE(messages.size(), 2);
	QCOMPARE(messages.at(0).toObject().value("role").toString(), QString("system"));
	QCOMPARE(messages.at(1).toObject().value("content").toString(), QString("hello"));
}

void TestAssistantCore::test_messages()
{
	ModelServer server;
	server.answers << ModelServer::stream(QList<QByteArray>()
		<< R"({"type":"message_start","message":{"usage":{"input_tokens":20,"cache_read_input_tokens":100,"output_tokens":1}}})"
		<< R"({"type":"content_block_delta","index":0,"delta":{"type":"thinking_delta","thinking":"hm"}})"
		<< R"({"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":"After 5 s"}})"
		<< R"({"type":"message_delta","delta":{"stop_reason":"max_tokens"},"usage":{"output_tokens":9}})"
		<< R"({"type":"message_stop"})");
	LlmClient client;
	client.setProfile(profile(server.url(), LLM_PROTOCOL_MESSAGES));
	const LlmReply reply = send(client);
	QCOMPARE(reply.error, QString());
	QCOMPARE(reply.text, QString("After 5 s"));
	QCOMPARE(reply.inputTokens, 120);
	QCOMPARE(reply.cachedTokens, 100);
	QCOMPARE(reply.outputTokens, 9);
	QVERIFY(reply.truncated);
	QVERIFY(server.requests.first().head.startsWith("POST /v1/messages "));
	const QJsonObject body = server.requests.first().body;
	QCOMPARE(body.value("system").toString(), QString("rules"));
	QVERIFY(body.value("max_tokens").toInt() > 0);
	QCOMPARE(body.value("messages").toArray().size(), 1);
}

// a server that does not stream
void TestAssistantCore::test_whole_answer()
{
	ModelServer server;
	server.answers << ModelServer::http("200 OK",
		R"({"choices":[{"message":{"content":"yes"},"finish_reason":"stop"}],"usage":{"prompt_tokens":3}})")
		<< ModelServer::http("200 OK", R"({"content":[{"type":"text","text":"yes"}],"stop_reason":"end_turn"})")
		<< ModelServer::http("200 OK", "<html>sign in</html>");
	LlmClient client;
	client.setProfile(profile(server.url()));
	QCOMPARE(send(client).text, QString("yes"));
	client.setProfile(profile(server.url(), LLM_PROTOCOL_MESSAGES));
	QCOMPARE(send(client).text, QString("yes"));
	const LlmReply reply = send(client);
	QCOMPARE(reply.state, LlmReply::Failed);
	QVERIFY(!reply.error.isEmpty());
}

// 429 and 5xx are repeated, the others are not (EDIT-LLM-13)
void TestAssistantCore::test_retry()
{
	const QByteArray good = ModelServer::stream(QList<QByteArray>()
		<< R"({"choices":[{"delta":{"content":"ok"},"finish_reason":"stop"}]})");
	ModelServer server;
	server.answers << ModelServer::http("429 Too Many Requests", "", "Retry-After: 0\r\n")
		<< ModelServer::http("503 Service Unavailable", "") << good;
	LlmClient client;
	client.setRetryPause(1);
	client.setProfile(profile(server.url()));
	LlmReply reply = send(client);
	QCOMPARE(reply.text, QString("ok"));
	QCOMPARE(reply.requests, 3);
	server.answers << ModelServer::http("500 Oops", "a") << ModelServer::http("500 Oops", "b")
		<< ModelServer::http("500 Oops", R"({"error":{"message":"broken"}})") << good;
	reply = send(client);
	QCOMPARE(reply.state, LlmReply::Failed);
	QVERIFY(reply.error.contains("500") && reply.error.contains("broken"));
	QCOMPARE(server.answers.size(), 1);
}

// the fields a server of the protocol does not know are left out after its refusal
void TestAssistantCore::test_dialect()
{
	const QByteArray good = ModelServer::stream(QList<QByteArray>()
		<< R"({"choices":[{"delta":{"content":"ok"},"finish_reason":"stop"}]})");
	ModelServer server;
	server.answers << ModelServer::http("400 Bad Request",
		R"({"error":{"message":"Unsupported parameter: use 'max_completion_tokens' instead."}})")
		<< ModelServer::http("422 Unprocessable Entity", R"({"message":"extra field: stream_options"})") << good << good;
	LlmClient client;
	LlmProfile p = profile(server.url());
	p.maxTokens = 100;
	client.setProfile(p);
	QCOMPARE(send(client).text, QString("ok"));
	QCOMPARE(send(client).requests, 1);
	const QJsonObject body = server.requests.last().body;
	QVERIFY2(body.contains("max_completion_tokens"), server.requests.last().head + "\n" + QJsonDocument(body).toJson());
	QVERIFY(!body.contains("max_tokens") && !body.contains("stream_options"));
	QCOMPARE(body.value("max_completion_tokens").toInt(), 100);
}

// a request with a tool, a call answered in it and what was thought before
static LlmRequest withTools(const LlmProfile& p, const QJsonValue& thinking)
{
	LlmRequest r;
	r.system = "rules";
	r.toolNote = "write a block";
	LlmTool tool;
	tool.name = "read";
	tool.description = "reads";
	tool.parameters.insert("type", "object");
	r.tools << tool;
	LlmMessage m;
	m.role = LLM_ROLE_USER;
	m.text = "hello";
	r.messages << m;
	LlmMessage a;
	a.role = LLM_ROLE_ASSISTANT;
	a.thinking = thinking;
	a.server = LlmClient::serverOf(p);
	LlmCall call;
	call.id = "c1";
	call.name = "read";
	call.arguments = R"({"document":"a.md"})";
	a.calls << call;
	r.messages << a;
	LlmMessage result;
	result.role = LLM_ROLE_TOOL;
	result.callId = "c1";
	result.text = "text of a.md";
	r.messages << result;
	m.text = "go on";
	r.messages << m;
	return r;
}

static LlmReply sendTools(LlmClient& client, const LlmRequest& request)
{
	QSignalSpy spy(&client, &LlmClient::finished);
	client.send(request);
	if (spy.isEmpty()) spy.wait(WAIT_MS);
	return spy.isEmpty() ? LlmReply() : spy.first().first().value<LlmReply>();
}

// the tools, their calls in pieces and their answers, in each protocol (docs/ASSISTANT.md, The tools)
void TestAssistantCore::test_calls()
{
	ModelServer server;
	server.answers << ModelServer::stream(QList<QByteArray>()
		<< R"({"choices":[{"delta":{"reasoning_content":"let me "}}]})" << R"({"choices":[{"delta":{"reasoning_content":"see"}}]})"
		<< R"({"choices":[{"delta":{"content":"Reading."}}]})"
		<< R"({"choices":[{"delta":{"tool_calls":[{"index":0,"id":"x1","type":"function","function":{"name":"read","arguments":""}}]}}]})"
		<< R"({"choices":[{"delta":{"tool_calls":[{"index":0,"function":{"arguments":"{\"docu"}}]}}]})"
		<< R"({"choices":[{"delta":{"tool_calls":[{"index":0,"function":{"arguments":"ment\":\"b\"}"}}]}}]})"
		<< R"({"choices":[{"delta":{"tool_calls":[{"index":1,"function":{"name":"list","arguments":"{}"}}]}}]})"
		<< R"({"choices":[{"delta":{},"finish_reason":"tool_calls"}]})");
	LlmClient client;
	const LlmProfile p = profile(server.url());
	client.setProfile(p);
	const LlmReply reply = sendTools(client, withTools(p, "thought"));
	QCOMPARE(reply.error, QString());
	QCOMPARE(reply.text, QString("Reading."));
	QCOMPARE(reply.thinking.toString(), QString("let me see"));
	QCOMPARE(reply.calls.size(), 2);
	QCOMPARE(reply.calls.at(0).id, QString("x1"));
	QCOMPARE(reply.calls.at(0).arguments, QString(R"({"document":"b"})"));
	// a call without an id gets one
	QVERIFY(reply.calls.at(1).name == "list" && !reply.calls.at(1).id.isEmpty());
	const QJsonObject body = server.requests.first().body;
	QCOMPARE(body.value("tools").toArray().first().toObject().value("function").toObject().value("name").toString(), QString("read"));
	const QJsonArray m = body.value("messages").toArray();
	QCOMPARE(m.size(), 5);
	QCOMPARE(m.at(2).toObject().value("reasoning_content").toString(), QString("thought"));
	QCOMPARE(m.at(2).toObject().value("tool_calls").toArray().first().toObject().value("id").toString(), QString("c1"));
	QCOMPARE(m.at(3).toObject().value("role").toString(), QString("tool"));
	QCOMPARE(m.at(3).toObject().value("tool_call_id").toString(), QString("c1"));
	QCOMPARE(m.at(4).toObject().value("content").toString(), QString("go on"));
	// what was thought is of its server only
	server.answers << ModelServer::stream(QList<QByteArray>() << R"({"choices":[{"delta":{"content":"ok"},"finish_reason":"stop"}]})");
	LlmProfile other = p;
	other.model = "other";
	client.setProfile(other);
	QCOMPARE(sendTools(client, withTools(p, "thought")).text, QString("ok"));
	QVERIFY(!QJsonDocument(server.requests.last().body).toJson().contains("thought"));
}

void TestAssistantCore::test_calls_messages()
{
	ModelServer server;
	server.answers << ModelServer::stream(QList<QByteArray>()
		<< R"({"type":"content_block_start","index":0,"content_block":{"type":"thinking","thinking":""}})"
		<< R"({"type":"content_block_delta","index":0,"delta":{"type":"thinking_delta","thinking":"hm"}})"
		<< R"({"type":"content_block_delta","index":0,"delta":{"type":"signature_delta","signature":"s1"}})"
		<< R"({"type":"content_block_start","index":1,"content_block":{"type":"tool_use","id":"t1","name":"read","input":{}}})"
		<< R"({"type":"content_block_delta","index":1,"delta":{"type":"input_json_delta","partial_json":"{\"document\":"}})"
		<< R"({"type":"content_block_delta","index":1,"delta":{"type":"input_json_delta","partial_json":"\"b\"}"}})"
		<< R"({"type":"message_delta","delta":{"stop_reason":"tool_use"}})" << R"({"type":"message_stop"})")
		<< ModelServer::http("200 OK", R"({"content":[{"type":"tool_use","id":"t2","name":"read","input":{"document":"c"}}]})");
	LlmClient client;
	const LlmProfile p = profile(server.url(), LLM_PROTOCOL_MESSAGES);
	client.setProfile(p);
	QJsonObject thought;
	thought.insert("type", "thinking");
	thought.insert("thinking", "old");
	LlmReply reply = sendTools(client, withTools(p, QJsonArray() << thought));
	QCOMPARE(reply.error, QString());
	QCOMPARE(reply.calls.size(), 1);
	QCOMPARE(reply.calls.first().arguments, QString(R"({"document":"b"})"));
	QCOMPARE(reply.thinking.toArray().first().toObject().value("signature").toString(), QString("s1"));
	const QJsonObject body = server.requests.first().body;
	QVERIFY(body.value("tools").toArray().first().toObject().contains("input_schema"));
	const QJsonArray m = body.value("messages").toArray();
	QCOMPARE(m.size(), 3);
	const QJsonArray called = m.at(1).toObject().value("content").toArray(), user = m.at(2).toObject().value("content").toArray();
	QCOMPARE(called.at(0).toObject().value("thinking").toString(), QString("old"));
	QCOMPARE(called.at(1).toObject().value("type").toString(), QString("tool_use"));
	// the answer to the call and the next message are one message of the user
	QCOMPARE(user.at(0).toObject().value("tool_use_id").toString(), QString("c1"));
	QCOMPARE(user.at(1).toObject().value("text").toString(), QString("go on"));
	reply = sendTools(client, withTools(p, QJsonValue()));
	QCOMPARE(reply.calls.first().arguments, QString(R"({"document":"c"})"));
}

// a server that refuses the tools gets them asked for in the text
void TestAssistantCore::test_without_tools()
{
	ModelServer server;
	server.answers << ModelServer::http("400 Bad Request", R"({"error":{"message":"this model does not support tools"}})")
		<< ModelServer::http("200 OK", QJsonDocument::fromJson(R"({"choices":[{"message":{"content":
			"I read it.\n\n```tool\n{\"tool\": \"read\", \"arguments\": {\"document\": \"b\"}}\n```\n"}}]})").toJson())
		<< ModelServer::http("200 OK", R"({"choices":[{"message":{"content":"```tool\nnot json\n```"}}]})");
	LlmClient client;
	const LlmProfile p = profile(server.url());
	client.setProfile(p);
	LlmReply reply = sendTools(client, withTools(p, "thought"));
	QCOMPARE(reply.error, QString());
	QCOMPARE(reply.text, QString("I read it."));
	QCOMPARE(reply.calls.size(), 1);
	QCOMPARE(reply.calls.first().name, QString("read"));
	QCOMPARE(reply.calls.first().arguments, QString(R"({"document":"b"})"));
	const QJsonObject body = server.requests.last().body;
	QVERIFY(!body.contains("tools"));
	const QJsonArray m = body.value("messages").toArray();
	QVERIFY(m.at(0).toObject().value("content").toString().endsWith("write a block"));
	QVERIFY(m.at(2).toObject().value("content").toString().contains("```tool"));
	QVERIFY(m.at(3).toObject().value("content").toString().contains("<result of=\"read\">\ntext of a.md\n</result>"));
	// known from now on, one request; a block that cannot be read is a call to refuse
	reply = sendTools(client, withTools(p, QJsonValue()));
	QCOMPARE(reply.requests, 1);
	QCOMPARE(reply.calls.first().arguments, QString("not json"));
}

void TestAssistantCore::test_failures()
{
	ModelServer server;
	server.answers << ModelServer::http("400 Bad Request",
		R"({"error":{"message":"This model's maximum context length is 65536 tokens."}})")
		<< ModelServer::http("302 Found", "", "Location: http://127.0.0.1:1/\r\n")
		<< ModelServer::stream(QList<QByteArray>() << R"({"choices":[{"delta":{"content":"half"}}]})")
		<< ModelServer::stream(QList<QByteArray>() << R"({"error":{"message":"overloaded"}})");
	LlmClient client;
	client.setProfile(profile(server.url()));
	LlmReply reply = send(client);
	QVERIFY(reply.tooLong && reply.state == LlmReply::Failed);
	// a redirection would take the key to another server
	reply = send(client);
	QVERIFY(reply.error.contains("302") && !reply.tooLong);
	QCOMPARE(server.requests.size(), 2);
	reply = send(client);
	QCOMPARE(reply.state, LlmReply::Failed);
	QCOMPARE(reply.text, QString("half"));
	QCOMPARE(send(client).error, QString("overloaded"));
	const QString closed = server.url();
	server.close();
	client.setProfile(profile(closed));
	QCOMPARE(send(client).state, LlmReply::Failed);
	client.setProfile(profile("nowhere"));
	QVERIFY(send(client).error.contains("nowhere"));
	QVERIFY(LlmClient::isLocal("http://localhost:8080/v1") && LlmClient::isLocal("http://[::1]/v1") &&
			LlmClient::isLocal("http://127.0.0.1/v1"));
	QVERIFY(!LlmClient::isLocal("https://localhost.example.com/v1") && !LlmClient::isLocal("https://10.0.0.1/v1"));
}

// the key goes to the server and nowhere else (EDIT-LLM-2)
void TestAssistantCore::test_key()
{
	ModelServer server;
	server.answers << ModelServer::http("401 Unauthorized", R"({"error":{"message":"wrong key s3cr3t"}})")
		<< ModelServer::http("401 Unauthorized", "no") << ModelServer::http("401 Unauthorized", "no");
	LlmClient client;
	LlmProfile p = profile(server.url());
	p.key = "env:CYBERIADA_TEST_KEY";
	client.setProfile(p);
	LlmReply reply = send(client);
	QVERIFY(reply.error.contains("CYBERIADA_TEST_KEY"));
	QVERIFY(server.requests.isEmpty());
	qputenv("CYBERIADA_TEST_KEY", "s3cr3t");
	reply = send(client);
	QVERIFY(server.requests.last().head.contains("Authorization: Bearer s3cr3t"));
	QVERIFY(reply.error.contains("401") && !reply.error.contains("s3cr3t"));
	QTemporaryDir dir;
	QFile f(dir.filePath("key"));
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write("fr0m-file\n");
	f.close();
	p.key = "file:" + f.fileName();
	p.protocol = LLM_PROTOCOL_MESSAGES;
	client.setProfile(p);
	send(client);
	QVERIFY(server.requests.last().head.contains("x-api-key: fr0m-file"));
	qunsetenv("CYBERIADA_TEST_KEY");
}

void TestAssistantCore::test_stop_and_timeout()
{
	const QByteArray begun = ModelServer::stream(QList<QByteArray>() << R"({"choices":[{"delta":{"content":"half"}}]})");
	ModelServer server;
	server.hold = true;
	server.answers << begun << begun;
	LlmClient client;
	LlmProfile p = profile(server.url());
	p.timeout = 1;
	client.setProfile(p);
	const QMetaObject::Connection stop =
		connect(&client, &LlmClient::textReceived, this, [&]() { client.stop(); });
	LlmReply reply = send(client);
	QCOMPARE(reply.state, LlmReply::Stopped);
	QCOMPARE(reply.text, QString("half"));
	QVERIFY(reply.error.isEmpty() && !client.isRunning());
	disconnect(stop);
	reply = send(client);
	QCOMPARE(reply.state, LlmReply::Failed);
	QCOMPARE(reply.text, QString("half"));
}

// what went over the wire: each repeated request, the bytes of the stream, no key (EDIT-LLM-26)
void TestAssistantCore::test_server_log()
{
	const QByteArray event = R"({"choices":[{"delta":{"content":"ok s3cr3t"},"finish_reason":"stop"}]})";
	ModelServer server;
	server.answers << ModelServer::http("503 Service Unavailable", "busy") << ModelServer::stream(QList<QByteArray>() << event);
	qputenv("CYBERIADA_TEST_KEY", "s3cr3t");
	LlmClient client;
	LlmProfile p = profile(server.url());
	p.key = "env:CYBERIADA_TEST_KEY";
	client.setProfile(p);
	client.setRetryPause(1);
	int running = 0;
	connect(&client, &LlmClient::textReceived, this, [&]() { running = client.log().size(); });
	send(client, "hello");
	QCOMPARE(running, 2);
	const QList<LlmExchange> log = client.log();
	QCOMPARE(log.size(), 2);
	QCOMPARE(log.first().status, 503);
	QCOMPARE(log.first().response, QByteArray("busy"));
	QCOMPARE(QJsonDocument::fromJson(log.last().request).object(), server.requests.last().body);
	QVERIFY(log.last().response.startsWith("data: ") && log.last().firstByte >= 0 && log.last().end >= 0);
	const QString text = LlmExchange::toText(log);
	QVERIFY(text.contains("Authorization: Bearer ***") && text.contains("HTTP 503 Service Unavailable"));
	QVERIFY(text.contains("ok ***") && !text.contains("s3cr3t"));
	// a picture is told by its size
	LlmRequest r;
	LlmMessage m;
	LlmPicture picture;
	picture.type = "image/png";
	picture.data = "PNG";
	m.role = LLM_ROLE_USER;
	m.pictures << picture;
	r.messages << m;
	QSignalSpy spy(&client, &LlmClient::finished);
	client.send(r);
	QVERIFY(spy.wait(WAIT_MS));
	QVERIFY(client.log().last().request.contains("base64,<3 bytes>"));
	// nothing was sent: no log
	p.key = "env:CYBERIADA_NO_KEY";
	client.setProfile(p);
	send(client);
	QVERIFY(client.log().isEmpty());
	qunsetenv("CYBERIADA_TEST_KEY");
}

void TestAssistantCore::test_pictures()
{
	ModelServer server;
	server.answers << ModelServer::http("400 Bad", "") << ModelServer::http("400 Bad", "");
	LlmRequest r;
	LlmMessage m;
	m.role = LLM_ROLE_USER;
	m.text = "first";
	r.messages << m;
	m.text = "look";
	LlmPicture picture;
	picture.type = "image/png";
	picture.data = "PNG";
	m.pictures << picture;
	r.messages << m;
	LlmClient client;
	for (const char* protocol: { LLM_PROTOCOL_CHAT, LLM_PROTOCOL_MESSAGES }) {
		client.setProfile(profile(server.url(), protocol));
		QSignalSpy spy(&client, &LlmClient::finished);
		client.send(r);
		QVERIFY(spy.wait(WAIT_MS));
		// the messages of one role are joined
		const QJsonArray messages = server.requests.last().body.value("messages").toArray();
		QCOMPARE(messages.size(), 1);
		const QJsonArray parts = messages.first().toObject().value("content").toArray();
		QCOMPARE(parts.size(), 3);
		const QJsonObject image = parts.at(1).toObject();
		if (protocol == QString(LLM_PROTOCOL_CHAT)) {
			QCOMPARE(image.value("image_url").toObject().value("url").toString(), QString("data:image/png;base64,UE5H"));
		} else {
			QCOMPARE(image.value("source").toObject().value("data").toString(), QString("UE5H"));
		}
	}
}

// the names of the elements do not tell the language (EDIT-LLM-23)
void TestAssistantCore::test_language()
{
	QCOMPARE(AssistantContext::languageOf("when do the doors close?"), QString("en"));
	QCOMPARE(AssistantContext::languageOf(QString::fromUtf8("Что делает DoorsOpen -> timer1.TIMEOUT при open_doors()?")), QString("ru"));
	QCOMPARE(AssistantContext::languageOf(QString::fromUtf8("what does the state Открыта do?")), QString("en"));
	QCOMPARE(AssistantContext::languageOf(QString::fromUtf8("що робить цей стан і чому")), QString("en"));
	QCOMPARE(AssistantContext::languageOf("DoorsOpen timer1.TIMEOUT?"), QString());
	QCOMPARE(AssistantContext::languageOf("?"), QString());
}

// the two texts say the same: the same sections, tables, words of the notation
void TestAssistantCore::test_instructions()
{
	QString en = AssistantContext::instructions("en", true, true), ru = AssistantContext::instructions("ru", true, true);
	// each mode and each context has its own sections, their marks are not sent (EDIT-LLM-19)
	for (const char* language: { "en", "ru" }) {
		const QString ask = AssistantContext::instructions(language, false, false);
		const QString review = AssistantContext::instructions(language, true, false);
		QVERIFY(!ask.contains("new-transition") && review.contains("new-transition"));
		QVERIFY(!review.contains("CYBERIADA.md") && AssistantContext::instructions(language, true, true).contains("CYBERIADA.md"));
		QVERIFY(!en.contains("<!--") && !ask.contains("```tool"));
		QVERIFY(AssistantContext::toolNote(language).contains("```tool"));
	}
	QVERIFY(en.startsWith("# Role") && ru.startsWith(QString::fromUtf8("# Роль")));
	QCOMPARE(en.count(QRegularExpression("^# ", QRegularExpression::MultilineOption)), 8);
	QCOMPARE(en.count(QRegularExpression("^# ", QRegularExpression::MultilineOption)),
			 ru.count(QRegularExpression("^# ", QRegularExpression::MultilineOption)));
	QCOMPARE(en.count(QRegularExpression("^- ", QRegularExpression::MultilineOption)),
			 ru.count(QRegularExpression("^- ", QRegularExpression::MultilineOption)));
	// the diagram of the example and the words in code marks but the ones to translate
	QCOMPARE(en.section("```", 1, 1), ru.section("```", 1, 1));
	auto words = [](const QString& text) {
		QStringList list;
		QRegularExpressionMatchIterator i = QRegularExpression("`([a-z/ .-]+)`").globalMatch(text);
		while (i.hasNext()) list << i.next().captured(1);
		return list;
	};
	QCOMPARE(words(en), words(ru));
	for (const char* language: { "en", "ru" }) {
		const QString summary = AssistantContext::summaryRequest(language);
		QVERIFY(!summary.isEmpty() && !summary.contains('#'));
		QVERIFY(!AssistantContext::instructions(language, true, true).contains(summary.left(20)));
	}
}

void TestAssistantCore::test_encode()
{
	Cyberiada::LocalDocument d;
	d.open("diagrams/lift.graphml", Cyberiada::formatDetect, Cyberiada::geometryFormatQt);
	d.meta().set_string("cyberiadaEditorView", "1 2 3");
	AssistantContent content;
	QString error;
	QVERIFY2(AssistantContext::encode(d, &content, &error), qPrintable(error));
	QCOMPARE(content.kind, QString("diagram"));
	QVERIFY(content.text.contains("sm Lift\n") && !content.text.contains("cyberiadaEditorView"));
	// the document itself is not changed
	QCOMPARE(d.meta().get_string("cyberiadaEditorView"), Cyberiada::String("1 2 3"));
	const Cyberiada::StateMachine* sm = d.get_state_machines().front();
	const QString id = QString::fromStdString(sm->get_id());
	QCOMPARE(AssistantContext::references(d, QStringList() << "gone" << id), QString("Lift"));
}

void TestAssistantCore::test_files()
{
	QTemporaryDir dir;
	auto write = [&](const QString& name, const QByteArray& bytes) {
		QFile f(dir.filePath(name));
		if (f.open(QIODevice::WriteOnly)) f.write(bytes);
		return f.fileName();
	};
	AssistantContent content;
	QString error;
	QVERIFY(AssistantContext::readFile(write("a.md", "one\r\ntwo\n"), &content, &error));
	QCOMPARE(content.text, QString("one\ntwo\n"));
	QCOMPARE(AssistantContext::wrap("a \"b\"", content), QString("<item name=\"a 'b'\" kind=\"text\" revision=\"d9822126\">\none\ntwo\n</item>"));
	QVERIFY(!AssistantContext::readFile(write("b.txt", "\xff\xfe"), &content, &error));
	QVERIFY(!AssistantContext::readFile(write("c.txt", QByteArray("a\0b", 3)), &content, &error));
	QVERIFY(!AssistantContext::readFile(write("d.graphml", "no xml"), &content, &error));
	QVERIFY(!AssistantContext::readFile(dir.filePath("absent.md"), &content, &error));
	QVERIFY(error.contains("absent.md"));
	AssistantContent picture;
	QVERIFY(AssistantContext::readFile(write("e.PNG", "PNG"), &picture, &error));
	QCOMPARE(picture.picture.type, QString("image/png"));
	AssistantContent diagram;
	QVERIFY(AssistantContext::readFile("diagrams/lift.graphml", &diagram, &error));
	QCOMPARE(diagram.kind, QString("diagram"));
}

// the current text of an item once, wherever it stands (EDIT-LLM-8/9)
void TestAssistantCore::test_blocks()
{
	QTemporaryDir dir;
	TestSource source;
	source.texts["a"] = "one";
	source.texts["b"] = "two";
	AssistantLoop loop(&source);
	loop.setProfile(replay(dir, QJsonArray() << "A1" << "A2" << "A3" << "A4" << "A5"));
	const int a = loop.addItem(file("a"));
	loop.addItem(file("b"));
	QCOMPARE(loop.addItem(file("a")), a);
	QCOMPARE(loop.next().parts, 3);
	QVERIFY(ask(loop, "the first question"));
	const AssistantDialog& d = loop.dialog();
	QCOMPARE(d.language, QString("en"));
	QCOMPARE(d.title(), QString("the first question"));
	QCOMPARE(d.messages.last().text, QString("A1"));
	QCOMPARE(states(d, 0), QStringList() << "Instructions new" << "a new" << "b new");
	source.texts["a"] = "ONE";
	QVERIFY(ask(loop, "the second"));
	QCOMPARE(states(d, 0), QStringList() << "Instructions new" << "-a new" << "b new");
	QCOMPARE(states(d, 2), QStringList() << "Instructions same" << "a changed" << "b same");
	QCOMPARE(d.shownBlock(2, 2).text, d.messages.first().blocks.at(2).text);
	QString error;
	LlmRequest r = loop.nextRequest("the third", &error);
	QCOMPARE(r.messages.size(), 5);
	QVERIFY(r.system.startsWith("# Role"));
	QVERIFY(!r.messages.first().text.contains("one\n") && r.messages.first().text.contains("an older text"));
	QVERIFY(r.messages.at(2).text.contains("ONE") && r.messages.at(2).text.endsWith("the second"));
	QCOMPARE(r.messages.last().text, QString("the third"));
	// an item taken out is sent no more, its place is not told; back again it is sent from where it was
	loop.removeItem(a);
	QCOMPARE(d.context().size(), 1);
	QCOMPARE(states(d, 2), QStringList() << "Instructions same" << "-a changed" << "b same");
	r = loop.nextRequest("the third", &error);
	QVERIFY(!r.messages.first().text.contains("older") && !r.messages.at(2).text.contains("ONE"));
	QCOMPARE(loop.addItem(file("a")), a);
	QCOMPARE(states(d, 2), QStringList() << "Instructions same" << "a changed" << "b same");
	// what cannot be read is told, and nothing is sent
	source.texts.remove("b");
	QVERIFY(!loop.ask("the third", &error));
	QCOMPARE(error, QString("no b"));
	QCOMPARE(d.messages.size(), 4);
	QVERIFY(!loop.ask("  ", &error));
	// a picture needs a model that reads pictures
	source.texts["b"] = "two";
	source.texts["c.png"] = "";
	loop.addItem(file("c.png"));
	QVERIFY(!loop.ask("the third", &error));
	LlmProfile p = loop.profile();
	p.pictures = true;
	loop.setProfile(p);
	QVERIFY(ask(loop, "the third"));
	QCOMPARE(d.request().messages.at(4).pictures.size(), 1);
	QCOMPARE(states(d, 4).last(), QString("c.png new"));
}

void TestAssistantCore::test_failed_message()
{
	QTemporaryDir dir;
	TestSource source;
	source.texts["a"] = "one";
	QJsonObject failure;
	failure.insert("text", "half");
	failure.insert("error", "no luck");
	AssistantLoop loop(&source);
	loop.setProfile(replay(dir, QJsonArray() << failure << "good" << "more"));
	loop.addItem(file("a"));
	QVERIFY(ask(loop, "a question"));
	QCOMPARE(loop.dialog().messages.last().error, QString("no luck"));
	QCOMPARE(loop.dialog().messages.last().text, QString("half"));
	QVERIFY(loop.canAskAgain());
	source.texts["a"] = "two";
	QString error;
	QSignalSpy spy(&loop, &AssistantLoop::finished);
	QVERIFY(loop.askAgain(&error));
	QVERIFY(!loop.ask("too early", &error));
	QVERIFY(spy.wait(WAIT_MS));
	QCOMPARE(loop.dialog().messages.size(), 2);
	QCOMPARE(loop.dialog().messages.last().text, QString("good"));
	QVERIFY(loop.dialog().messages.first().blocks.last().text.contains("two"));
	QVERIFY(!loop.canAskAgain() && !loop.askAgain(&error));
	QCOMPARE(loop.dialog().requests, 2);
}

// the summary stands for the older messages while it is used (EDIT-LLM-24)
void TestAssistantCore::test_summary()
{
	QTemporaryDir dir;
	TestSource source;
	source.texts["a"] = "one";
	AssistantLoop loop(&source);
	loop.setProfile(replay(dir, QJsonArray() << "A1" << "A2" << "A3" << "agreed: 5 s" << "A4" << "agreed: 6 s"));
	loop.addItem(file("a"));
	QString error;
	QVERIFY(ask(loop, "question one") && ask(loop, "question two"));
	QVERIFY(!loop.summarize(&error));
	QVERIFY(ask(loop, "question three"));
	QSignalSpy spy(&loop, &AssistantLoop::finished);
	const AssistantDialog& d = loop.dialog();
	// the texts of the items are not in the request of a summary
	const LlmRequest asked = d.summaryRequest(d.summaryLimit());
	QCOMPARE(asked.messages.size(), 3);
	QCOMPARE(asked.messages.first().text, QString("(a)\nquestion one"));
	QVERIFY(loop.summarize(&error) && spy.wait(WAIT_MS));
	QCOMPARE(d.messages.size(), 7);
	QCOMPARE(d.messages.last().until, 2);
	QVERIFY(!d.messages.last().used && d.isSent(0));
	LlmRequest r = loop.nextRequest("question four", &error);
	QCOMPARE(r.messages.size(), 7);
	loop.editSummary(6, "agreed: 7 s");
	loop.useSummary(6, true);
	QVERIFY(!d.isSent(0) && !d.isSent(1) && d.isSent(2));
	r = loop.nextRequest("question four", &error);
	QVERIFY(r.messages.first().text.endsWith("agreed: 7 s"));
	QCOMPARE(r.messages.at(1).text, QString("question two"));
	QVERIFY(r.system.startsWith("# Role"));
	// the text of the item went with the older messages: it comes again
	QVERIFY(r.messages.last().text.contains("one\n</item>"));
	QVERIFY(ask(loop, "question four"));
	QCOMPARE(states(d, 7), QStringList() << "Instructions same" << "a new");
	QCOMPARE(states(d, 0), QStringList() << "Instructions new" << "-a new");
	// the second summary takes in the first one
	QVERIFY(d.summaryRequest(d.summaryLimit()).messages.first().text.contains("agreed: 7 s"));
	spy.clear();
	QVERIFY(loop.summarize(&error) && spy.wait(WAIT_MS));
	const int second = d.messages.size() - 1;
	QCOMPARE(d.messages.at(second).until, 4);
	loop.useSummary(second, true);
	QCOMPARE(d.firstSent(), 4);
	// without them the messages are sent again
	loop.removeSummary(6);
	QCOMPARE(d.messages.last().until, 4);
	QCOMPARE(d.firstSent(), 4);
	loop.removeSummary(d.messages.size() - 1);
	QCOMPARE(d.firstSent(), 0);
	r = loop.nextRequest("question five", &error);
	QCOMPARE(r.messages.first().text, QString("(a: an older text, left out)\n\nquestion one"));
	QCOMPARE(r.messages.size(), 9);
}

void TestAssistantCore::test_limit()
{
	QTemporaryDir dir;
	TestSource source;
	source.texts["a"] = QString(4000, 'x');
	QJsonObject refused;
	refused.insert("error", "too long");
	refused.insert("too_long", true);
	AssistantLoop loop(&source);
	LlmProfile p = replay(dir, QJsonArray() << refused << "A");
	loop.setProfile(p);
	loop.addItem(file("a"));
	const int size = loop.next().tokens;
	QVERIFY(size > 1000 && !loop.isNearLimit(size));
	p.contextSize = size + 10;
	loop.setProfile(p);
	QVERIFY(loop.isNearLimit(size));
	p.contextSize = size - 10;
	loop.setProfile(p);
	QString error;
	QVERIFY(!loop.ask("why", &error));
	QVERIFY(error.contains(QString::number(p.contextSize)) && loop.dialog().isEmpty());
	p.contextSize = 0;
	p.model = "other";
	loop.setProfile(p);
	QVERIFY(!loop.isNearLimit(size));
	QVERIFY(ask(loop, "why"));
	QVERIFY(loop.isNearLimit(0));
}

void TestAssistantCore::test_store()
{
	QTemporaryDir dir;
	TestSource source;
	source.texts["a"] = "one";
	source.texts["c.png"] = "";
	AssistantLoop loop(&source);
	LlmProfile p = replay(dir, QJsonArray() << "**A1**");
	p.pictures = true;
	loop.setProfile(p);
	loop.addItem(file("a"));
	loop.addItem(file("c.png"));
	AssistantItem selection;
	selection.kind = AssistantItem::Selection;
	selection.path = "a";
	selection.elements << "n0" << "n1";
	loop.removeItem(loop.addItem(selection));
	QVERIFY(ask(loop, "a question"));
	const QStringList folders = QStringList() << QString() << dir.filePath("dialogs");
	QVERIFY(AssistantStore::list(folders).isEmpty());
	AssistantDialog kept = loop.dialog();
	QVERIFY(AssistantStore::save(&kept, folders.last()));
	QCOMPARE(AssistantStore::list(folders).size(), 1);
	QCOMPARE(AssistantStore::list(folders).first().title, QString("a question"));
	QCOMPARE(AssistantStore::list(folders).first().file, kept.file);
	QVERIFY(!(QFile::permissions(kept.file) & QFile::ReadOther));
	// the same title on the same day
	AssistantDialog second = loop.dialog();
	QVERIFY(AssistantStore::save(&second, folders.last()) && second.file != kept.file && AssistantStore::remove(second.file));
	AssistantDialog read;
	QVERIFY(AssistantStore::load(kept.file, &read));
	QCOMPARE(read.toJson(), loop.dialog().toJson());
	QCOMPARE(read.request().messages.first().pictures.size(), 1);
	QCOMPARE(read.context().size(), 2);
	QCOMPARE(read.toMarkdown(), QString("# a question\n\n*Given: a, c.png*\n\n**You:**\n\na question\n\n**Assistant:**\n\n**A1**\n"));
	QCOMPARE(read.toText(), QString("user: a question\n\nassistant: **A1**"));
	QVERIFY(AssistantStore::remove(kept.file) && AssistantStore::list(folders).isEmpty() && !AssistantStore::load(kept.file, &read));
	// a dialog of another version is not read
	QVERIFY(!AssistantDialog::fromJson(QJsonObject(), &read));
	QVERIFY(!AssistantStore::load(dir.filePath("answers.json"), &read));
}

// the calls of plugins: one after another, the next request after the last of them; a stop ends the run (EDIT-PLUG-72)
void TestAssistantCore::test_plugins()
{
	QTemporaryDir dir;
	TestSource source;
	source.texts.insert("/x/a.md", "text");
	source.tools = true;
	const QByteArray arguments = R"("arguments": {"document": "/x/a.md", "n": 1}})";
	const QByteArray two = R"({"calls": [{"name": "p-run", )" + arguments + R"(, {"name": "p-run", )" + arguments + "]}";
	const QJsonArray answers = QJsonDocument::fromJson("[" + two + R"(, "after them", )" + two + "]").array();
	QCOMPARE(answers.size(), 3);
	AssistantLoop loop(&source);
	loop.setProfile(replay(dir, answers));
	loop.addItem(file("/x/a.md"));
	QString error;
	QSignalSpy finished(&loop, &AssistantLoop::finished);
	QVERIFY(loop.ask("run it", &error));
	QTRY_COMPARE(source.runs.size(), 1);
	const AssistantCall call = loop.dialog().messages.at(1).calls.at(0);
	QCOMPARE(int(call.state), int(AssistantCall::Running));
	QCOMPARE(call.title, QString("/x/a.md: n=1"));
	source.runs.at(0)(true, "the result");
	QVERIFY(loop.isRunning() && finished.isEmpty());
	QCOMPARE(source.runs.size(), 2);
	source.runs.at(1)(false, "no simulator");
	QTRY_COMPARE(finished.size(), 1);
	QCOMPARE(loop.dialog().messages.last().text, QString("after them"));
	QCOMPARE(loop.dialog().messages.at(1).calls.at(0).sentText(), QString("the result"));
	QCOMPARE(int(loop.dialog().messages.at(1).calls.at(1).state), int(AssistantCall::Failed));

	source.runs.clear();
	QVERIFY(loop.ask("again", &error));
	QTRY_COMPARE(source.runs.size(), 1);
	loop.stop();
	QVERIFY(!loop.isRunning());
	QCOMPARE(finished.size(), 2);
	QVERIFY(loop.dialog().messages.last().stopped && loop.canAskAgain());
	// the second one was not begun
	QCOMPARE(source.runs.size(), 1);
	QCOMPARE(loop.dialog().messages.at(loop.dialog().messages.size() - 2).calls.at(1).sentText(), QString("not run"));
}

#include "l4_runner.h"
L4_TEST_MAIN("assistant-core", TestAssistantCore)
#include "l4-assistant-core.moc"
