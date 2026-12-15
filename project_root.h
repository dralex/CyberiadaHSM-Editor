/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The project root of a file (docs/PROJECT.md, docs/ARCH.md)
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

#ifndef PROJECT_ROOT_H
#define PROJECT_ROOT_H

#include <QString>

// the folder of the nearest CYBERIADA.md up from the file, not above the folder holding
// .git (a file outside git: its own folder only); empty when there is none
QString projectRoot(const QString& file);

// the work tree of a folder: the nearest one up holding .git (a folder, or the file of a
// linked work tree); empty without git
QString workTreeRoot(const QString& folder);

#endif
