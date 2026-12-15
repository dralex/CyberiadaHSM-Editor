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

#include <QDir>
#include <QFileInfo>

#include "project_root.h"
#include "cyberiada_constants.h"

static const char* const GIT_FOLDER = ".git";

QString workTreeRoot(const QString& folder)
{
    if (folder.isEmpty()) return QString();
    // by the path, not by QDir::cdUp: a folder not made yet has a work tree too
    for (QString path = QDir::cleanPath(QDir(folder).absolutePath()); ; ) {
        if (QFileInfo::exists(QDir(path).filePath(GIT_FOLDER))) return path;
        QString parent = QFileInfo(path).path();
        if (parent == path) return QString();
        path = parent;
    }
}

QString projectRoot(const QString& file)
{
    if (file.isEmpty()) return QString();
    const QDir start = QFileInfo(file).absoluteDir();
    QString top = workTreeRoot(start.absolutePath());
    if (top.isEmpty()) top = start.absolutePath();
    for (QDir dir = start; ; ) {
        if (QFileInfo(dir.filePath(PROJECT_FILE)).isFile()) return dir.absolutePath();
        if (dir.absolutePath() == top || !dir.cdUp()) break;
    }
    return QString();
}
