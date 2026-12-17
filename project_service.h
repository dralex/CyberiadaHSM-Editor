/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The project of the active tab (docs/ARCH.md, The project services)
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

#ifndef CYBERIADA_PROJECT_SERVICE
#define CYBERIADA_PROJECT_SERVICE

#include <QObject>

#include "project_model.h"

class QFileSystemWatcher;
class QTimer;

// The project of the active tab's file, one per window (EDIT-PROJ-1, docs/ARCH.md, The project
// services): read again at every ask, and on a change of its files while it is watched
class ProjectService: public QObject {
Q_OBJECT
public:
    explicit ProjectService(QObject* parent = nullptr);

    // invalid outside a project
    const ProjectModel& project() const { return m_project; }
    // the file of the active tab, empty without one: its project read
    void                setFile(const QString& file);
    void                refresh();
    // CYBERIADA.md, the targets and their folders watched (not in the batch)
    void                setWatching(bool on);

signals:
    // what was read differs from before
    void                changed();
    // read again: a file of the project may differ
    void                refreshed();

private:
    void                watch();

    QString             m_file;
    ProjectModel        m_project;
    QFileSystemWatcher* m_watcher = nullptr;
    QTimer*             m_timer;
};

#endif
