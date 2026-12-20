/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The verbs of a data description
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

#include <algorithm>

#include <QStringList>
#include <QUndoStack>

#include "batch_data.h"
#include "batch_plugin.h"
#include "data_context.h"
#include "data_description.h"
#include "data_edit.h"
#include "smeditor_window.h"

namespace {

// the arguments after the verb, from the least to the most; a value may have spaces
struct DataVerb {
	const char* name;
	int         least;
	int         most;
	const char* usage;
};

const int ANY = -1;

const DataVerb VERBS[] = {
	{ "open-table",      0, 0,   "" },
	{ "open-text",       0, 0,   "" },
	{ "new-quantity",    1, 1,   "<id>" },
	{ "rename-quantity", 2, 2,   "<id> <new id>" },
	{ "set-quantity",    2, ANY, "<id> <field> [<value>]" },
	{ "delete-quantity", 1, 1,   "<id>" },
	{ "new-code",        3, ANY, "<name> <quantity> <role> [<type>]" },
	{ "rename-code",     2, 2,   "<name> <new name>" },
	{ "set-code",        2, ANY, "<name> <field> [<value>]" },
	{ "delete-code",     1, 1,   "<name>" },
	{ "describe-name",   1, 2,   "<name> [<quantity> | new:<id>]" },
	{ "new-store",       3, 3,   "<id> <driver> <path>" },
	{ "rename-store",    2, 2,   "<id> <new id>" },
	{ "set-store",       3, 3,   "<id> <field> <value>" },
	{ "default-store",   1, 1,   "<id>" },
	{ "delete-store",    1, 1,   "<id>" },
};

const DataVerb* verbOf(const QString& cmd)
{
	for (const DataVerb& v : VERBS) {
		if (cmd == v.name) return &v;
	}
	return nullptr;
}

// the words from the place on, as one value
QString rest(const QStringList& items, int from)
{
	return QStringList(items.mid(from)).join(' ');
}

bool change(DataEdit& edit, const QString& verb, const QStringList& a)
{
	if (verb == "new-quantity") return edit.newQuantity(a.at(0));
	if (verb == "rename-quantity") return edit.renameQuantity(a.at(0), a.at(1));
	if (verb == "set-quantity") return edit.setQuantity(a.at(0), a.at(1), rest(a, 2));
	if (verb == "delete-quantity") return edit.removeQuantity(a.at(0));
	if (verb == "new-code") return edit.newCode(a.at(0), a.at(1), a.at(2), rest(a, 3));
	if (verb == "rename-code") return edit.renameCode(a.at(0), a.at(1));
	if (verb == "set-code") return edit.setCode(a.at(0), a.at(1), rest(a, 2));
	if (verb == "delete-code") return edit.removeCode(a.at(0));
	if (verb == "new-store") return edit.newStore(a.at(0), a.at(1), a.at(2));
	if (verb == "rename-store") return edit.renameStore(a.at(0), a.at(1));
	if (verb == "set-store") return edit.setStore(a.at(0), a.at(1), a.at(2));
	if (verb == "default-store") return edit.setDefaultStore(a.at(0));
	return edit.removeStore(a.at(0));
}

TextDocument* activeData(CyberiadaSMEditorWindow* win)
{
	TextDocument* text = win->currentFileText();
	return CyberiadaSMEditorWindow::canCheckData(text) ? text : nullptr;
}

} // namespace

bool isDataVerb(CyberiadaSMEditorWindow* win, const QString& cmd)
{
	return verbOf(cmd) || ((cmd == "undo" || cmd == "redo") && activeData(win));
}

bool runDataVerb(CyberiadaSMEditorWindow* win, const QString& line, QString* error)
{
	QStringList items;
	if (!splitPluginItems(line, &items, error)) return false;
	const QString cmd = items.takeFirst();
	TextDocument* text = activeData(win);
	if (!text) { *error = cmd + " needs an active data description"; return false; }
	if (cmd == "undo" || cmd == "redo") {
		QUndoStack* stack = text->undoStack();
		if (!items.isEmpty()) { *error = cmd + " takes no argument"; return false; }
		if (!text->isEditable()) { *error = "the tab is read-only"; return false; }
		if (cmd == "undo" ? !stack->canUndo() : !stack->canRedo()) { *error = "nothing to " + cmd; return false; }
		cmd == "undo" ? stack->undo() : stack->redo();
		return true;
	}
	const DataVerb& verb = *verbOf(cmd);
	if (items.size() < verb.least || (verb.most != ANY && items.size() > verb.most)) {
		*error = cmd + (*verb.usage ? QString(" needs ") + verb.usage : QString(" takes no argument"));
		return false;
	}
	if (cmd == "open-table") return win->openAsTable(error);
	if (cmd == "open-text") return win->openAsText(error);
	if (cmd == "describe-name") {
		const DataContext context = win->dataContext(text->data()->model(), text->filePath());
		const auto name = std::find_if(context.names.begin(), context.names.end(),
									   [&items](const ProgramName& n) { return n.name == items.at(0); });
		if (name == context.names.end()) {
			*error = items.at(0) + " is no name of the programs that no data description has";
			return false;
		}
		const ProgramName described = *name;
		const QString choice = items.value(1);
		return text->data()->edit([&](DataEdit& e) {
			return ProgramNames::describe(e, described, choice, context.added, context.file);
		}, cmd, error);
	}
	return text->data()->edit([&cmd, &items](DataEdit& e) { return change(e, cmd, items); }, cmd, error);
}
