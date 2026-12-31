/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The MCP mode: the editor without a window as a server of tools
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

#ifndef BATCH_MCP_H
#define BATCH_MCP_H

#include <QStringList>

class CyberiadaSMEditorApplication;

// serves until stdin is closed (EDIT-LLM-27): the files or, of a CYBERIADA.md or its folder, the project;
// a batch exit code
int runMcpMode(CyberiadaSMEditorApplication& app, const QStringList& files, bool edits);

#endif
