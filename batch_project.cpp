/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The batch verbs of a project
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

#include <cstdio>

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include "batch_plugin.h"
#include "batch_project.h"
#include "project_maker.h"
#include "smeditor_window.h"

bool isProjectVerb(const QString& cmd)
{
	return cmd == "project";
}

// project new <dir> [title=...] [platform=<id>] [board=<type>] [without=<part>,...]
static bool runNewProject(CyberiadaSMEditorWindow* win, const QStringList& items, QString* error)
{
	if (items.isEmpty()) { *error = "project new needs a folder"; return false; }
	NewProject what;
	QFileInfo folder(QDir::cleanPath(QDir(items.first()).absolutePath()));
	what.folder = folder.path();
	what.name = folder.fileName();
	what.git = NewProject::gitByDefault(what.folder);
	for (const QString& item : items.mid(1)) {
		int eq = item.indexOf('=');
		QString key = item.left(eq);
		QString value = item.mid(eq + 1);
		if (eq > 0 && key == "title") what.title = value;
		else if (eq > 0 && key == "platform") what.platform = value;
		else if (eq > 0 && key == "board") what.board = value;
		else if (eq > 0 && key == "without") {
			for (const QString& part : value.split(',')) {
				if (what.leaveOut(part)) continue;
				*error = "unknown part " + part + ": architecture, program, data, ontology, git or gitignore";
				return false;
			}
		} else {
			*error = "project new takes title=, platform=, board= and without=, not " + item;
			return false;
		}
	}
	QString notice;
	if (!win->newProject(what, error, &notice)) return false;
	if (!notice.isEmpty()) fprintf(stderr, "%s\n", qPrintable(notice));
	return true;
}

bool runProjectVerb(CyberiadaSMEditorWindow* win, const QString& line, QString* error)
{
	QStringList items;
	if (!splitPluginItems(line, &items, error)) return false;
	QString verb = items.value(1);
	if (verb == "open") {
		if (items.size() != 3) { *error = "project open needs a folder or a CYBERIADA.md"; return false; }
		return win->openProject(items.at(2), error);
	}
	if (verb == "new") return runNewProject(win, items.mid(2), error);
	*error = "project needs open or new";
	return false;
}
