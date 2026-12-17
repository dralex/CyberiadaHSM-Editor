/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The verbs of a data description (docs/DATA.md, The batch verbs of the data)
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

#ifndef CYBERIADA_BATCH_DATA
#define CYBERIADA_BATCH_DATA

#include <QString>

class CyberiadaSMEditorWindow;

// the edits of the active data description, its text or its table, as their cells take them
// (EDIT-DATA-12); undo and redo are its verbs while such a tab is active
bool isDataVerb(CyberiadaSMEditorWindow* win, const QString& cmd);
// the line of the script as written: the values may be quoted
bool runDataVerb(CyberiadaSMEditorWindow* win, const QString& line, QString* error);

#endif
