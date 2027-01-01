/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The assistant verbs of the batch script and the dump of the dialog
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

#include <QEventLoop>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

#include "assistant_loop.h"
#include "batch_assistant.h"
#include "plugin_runner.h"
#include "plugin_session.h"
#include "smeditor_window.h"

bool isAssistantVerb(const QString& cmd)
{
	return cmd == "assistant";
}

// the end of the request that runs; false with the reason of a failed one
static bool waitForAnswer(AssistantLoop* loop, QString* error)
{
	if (loop->isRunning()) {
		QEventLoop events;
		QObject::connect(loop, &AssistantLoop::finished, &events, &QEventLoop::quit);
		events.exec();
	}
	*error = loop->dialog().messages.last().error;
	return error->isEmpty();
}

// the end of a run handed over or its next question (EDIT-LLM-42)
static void waitForCard(AssistantLoop* loop, int message, int call)
{
	const auto waits = [loop, message, call]() {
		const AssistantCall& c = loop->dialog().messages.at(message).calls.at(call);
		return c.state == AssistantCall::Started && c.question.isEmpty();
	};
	QEventLoop events;
	QObject::connect(loop, &AssistantLoop::changed, &events, [&events, waits]() {
		if (!waits()) events.quit();
	});
	if (waits()) events.exec();
}

bool runAssistantVerb(CyberiadaSMEditorWindow* win, const QString& line, QString* error)
{
	const QStringList tokens = line.trimmed().split(QRegularExpression("\\s+"));
	const QString verb = tokens.value(1);
	const QStringList args = tokens.mid(2);
	AssistantLoop* loop = win->assistant();
	if (verb == "new") {
		// assistant new [files <file>... | selection | project]: the active document without them
		const bool files = args.value(0) == "files" && args.size() > 1;
		const bool selection = args.value(0) == "selection" && args.size() == 1;
		if (args.value(0) == "project" && args.size() == 1) return win->newProjectAssistant(error);
		if (!args.isEmpty() && !files && !selection) {
			*error = "assistant new takes files <file>..., selection or project";
			return false;
		}
		return win->newAssistant(files ? args.mid(1) : QStringList(), selection, error);
	}
	if (verb == "add" || verb == "remove") {
		if (args.size() != 1) {
			*error = QString("assistant %1 needs a file").arg(verb);
			return false;
		}
		return verb == "add" ? win->addToAssistant(args.first(), error) : win->removeFromAssistant(args.first(), error);
	}
	if (verb == "mode") {
		const int mode = AssistantDialog::modeNames().indexOf(args.value(0));
		if (mode < 0 || args.size() != 1) {
			*error = "assistant mode takes " + AssistantDialog::modeNames().join(", ");
			return false;
		}
		win->startAssistant();
		loop->setMode(AssistantDialog::Mode(mode));
		return true;
	}
	if (verb == "plugins") {
		if (args.size() != 1 || (args.first() != "on" && args.first() != "off")) {
			*error = "assistant plugins takes on or off";
			return false;
		}
		win->allowPluginTools(args.first() == "on");
		return true;
	}
	if (verb == "run") {
		PluginValues values;
		for (const QString& arg: args) {
			if (arg.indexOf('=') < 1) {
				*error = "assistant run takes parameter=value...";
				return false;
			}
			values.insert(arg.section('=', 0, 0), arg.section('=', 1));
		}
		int message = 0, call = 0;
		if (!loop->dialog().openCall(&message, &call, AssistantCall::Offered)) {
			*error = "there is no run to start";
			return false;
		}
		if (!win->runAssistantCard(message, call, &values, error)) return false;
		waitForCard(loop, message, call);
		return true;
	}
	if (verb == "answer") {
		int message = 0, call = 0;
		const bool asks = loop->dialog().openCall(&message, &call, AssistantCall::Started) &&
			!loop->dialog().messages.at(message).calls.at(call).question.isEmpty();
		PluginRunner* run = asks ? win->assistantCardRun(loop->dialog().messages.at(message).calls.at(call).run) : nullptr;
		if (!run || !run->session()->answer(line.trimmed().section(QRegularExpression("\\s+"), 2))) {
			*error = "there is no question to answer so";
			return false;
		}
		waitForCard(loop, message, call);
		return true;
	}
	if (verb == "extend" || verb == "apply" || verb == "reject") {
		if (!args.isEmpty()) {
			*error = QString("assistant %1 takes no argument").arg(verb);
			return false;
		}
		if (verb == "extend") return win->extendAssistant(error);
		int message = 0, call = 0;
		const bool open = loop->dialog().openCall(&message, &call) ||
			(verb == "reject" && loop->dialog().openCall(&message, &call, AssistantCall::Offered));
		if (!open) {
			*error = "there is no proposal";
			return false;
		}
		if (verb == "apply") return loop->applyEdit(message, call, error);
		loop->rejectEdit(message, call);
		return true;
	}
	if (verb != "ask" && verb != "summarize") {
		*error = "assistant needs new, ask, mode, plugins, apply, reject, run, answer, add, remove, extend or summarize";
		return false;
	}
	if (!win->updateAssistantProfile()) {
		*error = "the assistant needs --llm-profile";
		return false;
	}
	win->startAssistant();
	if (verb == "ask") {
		const QString message = line.trimmed().section(QRegularExpression("\\s+"), 2);
		return loop->ask(message, error) && waitForAnswer(loop, error);
	}
	if (!args.isEmpty()) {
		*error = "assistant summarize takes no argument";
		return false;
	}
	// made and used at once
	if (!loop->summarize(error) || !waitForAnswer(loop, error)) return false;
	loop->useSummary(loop->dialog().messages.size() - 1, true);
	return true;
}

static void dumpText(const QString& text, const char* indent, std::ostream& os)
{
	for (const QString& line: text.split('\n')) os << indent << "| " << line.toStdString() << std::endl;
}

void dumpAssistant(CyberiadaSMEditorWindow* win, std::ostream& os)
{
	static const char* const states[] = { "new", "changed", "same" };
	const AssistantDialog& d = win->assistant()->dialog();
	const QList<AssistantItem> context = d.context();
	for (const AssistantItem& i: context) os << "item " << i.title.toStdString() << std::endl;
	if (!d.language.isEmpty()) os << "language " << d.language.toStdString() << std::endl;
	os << "mode " << AssistantDialog::modeNames().at(d.mode).toStdString() << std::endl;
	if (!d.project.isEmpty()) os << "project " << QFileInfo(d.project).fileName().toStdString() << std::endl;
	for (int i = 0; i < d.messages.size(); i++) {
		const AssistantMessage& m = d.messages.at(i);
		os << (m.kind == AssistantMessage::User ? "user" : m.kind == AssistantMessage::Answer ? "answer" : "summary");
		if (m.kind == AssistantMessage::Summary) os << " of " << m.until << (m.used ? ", used" : "");
		if (!d.isSent(i)) os << ", not sent";
		if (m.truncated) os << ", cut";
		os << std::endl;
		dumpText(m.text, "  ", os);
		for (int b = 0; b < m.blocks.size(); b++) {
			const AssistantBlock& block = m.blocks.at(b);
			os << "  block " << block.title.toStdString() << ": " << states[block.state]
			   << (d.isSent(i, b) ? "" : ", not sent") << std::endl;
			// the instructions are a file of the editor: their name is enough
			if (block.item && block.carries()) dumpText(block.text, "    ", os);
		}
		for (const AssistantCall& c: m.calls) {
			os << "  call " << c.name.toStdString() << " " << c.title.toStdString() << ": "
			   << (c.outdated ? "outdated" : AssistantCall::stateName(c.state).toStdString());
			if (c.state == AssistantCall::Proposed && !c.earlier.isEmpty()) os << ", edits " << c.earlier.size() + 1;
			if (c.state == AssistantCall::Proposed && c.problems) os << ", problems " << c.problems;
			os << std::endl;
			dumpText(c.sentText(), "    ", os);
		}
	}
	os << "requests " << d.requests << ", tokens in " << d.inputTokens << ", out " << d.outputTokens;
	if (d.uncounted) os << ", without a count " << d.uncounted;
	os << std::endl;
}
