/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The document of a tab: its mode, its read-only flag and its title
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

#include <QUndoStack>

#include "editor_document.h"
#include "plugin_runner.h"

PluginRunner* EditorDocument::pluginRun() const
{
    return source()->m_pluginRun.data();
}

void EditorDocument::setPluginRun(PluginRunner* run)
{
    source()->m_pluginRun = run;
}

PluginDocumentFacts EditorDocument::pluginFacts() const
{
    if (source() != this) return source()->pluginFacts();
    PluginDocumentFacts facts;
    if (!m_gitValid || filePath() != m_gitPath) {
        m_gitPath = filePath();
        m_git = PluginConditions::readGit(m_gitPath);
        m_gitValid = true;
    }
    facts.git = m_git;
    facts.file = hasFile();
    facts.saved = hasFile() && isClean();
    return facts;
}

void EditorDocument::setReadOnlyFlag(bool on)
{
    if (source() != this) {
        source()->setReadOnlyFlag(on);
        return;
    }
    // a read-only mode keeps its flag off: leaving the mode leaves no flag behind
    if (on && traits().readOnly) return;
    if (!on && isImplicit()) return;
    if (m_readOnly == on) return;
    m_readOnly = on;
    applyReadOnlyFlag(on);
    emit readOnlyChanged(on);
}

void EditorDocument::rememberDisk()
{
    if (source() != this) {
        source()->rememberDisk();
        return;
    }
    m_disk = hasFile() ? DiskState::read(filePath()) : DiskState();
    setDiskStatus(diskOk);
}

void EditorDocument::setDiskStatus(DiskStatus status)
{
    if (source() != this) {
        source()->setDiskStatus(status);
        return;
    }
    if (m_diskStatus == status && !m_diskBarDismissed) return;
    m_diskStatus = status;
    m_diskBarDismissed = false;
    emit diskStatusChanged();
}

void EditorDocument::dismissDiskBar()
{
    if (source() != this) {
        source()->dismissDiskBar();
        return;
    }
    if (m_diskStatus == diskOk || m_diskBarDismissed) return;
    m_diskBarDismissed = true;
    emit diskStatusChanged();
}

bool EditorDocument::hasEdits() const
{
    return undoStack() && !undoStack()->isClean();
}

QString EditorDocument::modeMarker(bool window) const
{
    return ::modeMarker(mode(), readOnlyFlag(), window, isImplicit(), markerDetail(), markerPart());
}
