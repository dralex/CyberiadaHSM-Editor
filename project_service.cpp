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

#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QSet>
#include <QTimer>

#include "project_root.h"
#include "project_service.h"

// several changes of one save give one reading
static const int READ_DELAY_MS = 200;

ProjectService::ProjectService(QObject* parent): QObject(parent), m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(READ_DELAY_MS);
    connect(m_timer, &QTimer::timeout, this, &ProjectService::refresh);
}

void ProjectService::setFile(const QString& file)
{
    m_file = file;
    refresh();
}

void ProjectService::refresh()
{
    ProjectModel read = ProjectModel::read(projectRoot(m_file));
    bool differs = read != m_project;
    m_project = read;
    // a file written by a rename is another one for the watcher
    watch();
    if (differs) emit changed();
    emit refreshed();
}

void ProjectService::setWatching(bool on)
{
    if (on == (m_watcher != nullptr)) return;
    if (!on) {
        delete m_watcher;
        m_watcher = nullptr;
        m_timer->stop();
        return;
    }
    m_watcher = new QFileSystemWatcher(this);
    auto changedOnDisk = [this]() { m_timer->start(); };
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, changedOnDisk);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, changedOnDisk);
    watch();
}

void ProjectService::watch()
{
    if (!m_watcher) return;
    QSet<QString> wanted;
    auto want = [&wanted](const QString& path) {
        if (!path.isEmpty() && QFileInfo::exists(path)) wanted.insert(path);
    };
    if (m_project.isValid()) {
        want(m_project.folder());
        want(m_project.file());
        for (const ProjectEntry& e : m_project.entries()) {
            want(e.file);
            if (!e.file.isEmpty()) want(QFileInfo(e.file).absolutePath());
        }
    }
    const QStringList watched = m_watcher->files() + m_watcher->directories();
    for (const QString& path : watched) {
        if (!wanted.remove(path)) m_watcher->removePath(path);
    }
    for (const QString& path : wanted) m_watcher->addPath(path);
}
