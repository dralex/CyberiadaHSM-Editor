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

#ifndef CYBERIADA_EDITOR_DOCUMENT
#define CYBERIADA_EDITOR_DOCUMENT

#include <QMap>
#include <QObject>
#include <QPointer>
#include <QString>

#include "disk_state.h"
#include "document_mode.h"
#include "find_query.h"
#include "plugin_conditions.h"

class QWidget;
class QUndoStack;
class PluginRunner;

// One tab of the window (docs/MODES.md): a document in a mode, with the
// read-only flag of the tab (EDIT-MODE-1/4); the kinds derive from it
class EditorDocument: public QObject {
Q_OBJECT
public:
    EditorDocument(QObject* parent = nullptr): QObject(parent) {}

    // the mode id (EDIT-MODE-1)
    virtual QString          mode() const = 0;
    const ModeTraits&        traits() const { return modeTraits(mode()); }
    // the document that has the file, the history, the flag, the disk state and the plugin run of
    // the tab: itself, of a table of data its text (EDIT-DATA-9)
    virtual EditorDocument*  source() const { return const_cast<EditorDocument*>(this); }
    // the flag of Document > Read-only, off in a new tab
    bool                     readOnlyFlag() const { return source()->m_readOnly; }
    void                     setReadOnlyFlag(bool on);
    // made from another document and read-only for good (EDIT-ARCH-16)
    virtual bool             isImplicit() const { return false; }
    // the flag, or a mode that is always read-only
    bool                     isReadOnly() const { return readOnlyFlag() || traits().readOnly; }
    // nothing keeps the edits off: neither the flag, nor the mode, nor a plugin lock
    virtual bool             isEditable() const { return !isReadOnly(); }

    // the title without the marker (EDIT-DOC-10)
    virtual QString          title() const = 0;
    // the platform of the metainformation, in the window title (EDIT-DOC-19)
    virtual QString          platform() const { return QString(); }
    // " [inspection]", " [FA, ro]" ... after the title (EDIT-MODE-2)
    QString                  modeMarker(bool window = false) const;
    // after the name of the mode in the marker
    virtual QString          markerDetail() const { return QString(); }
    // a part of the marker of its own: block of a block diagram (EDIT-ARCH-38)
    virtual QString          markerPart() const { return QString(); }
    virtual QString          filePath() const = 0;
    bool                     hasFile() const { return !filePath().isEmpty(); }
    // the file whose project, HAL and repository are the tab's: its own, of an implicit view its
    // program's
    virtual QString          baseFile() const { return filePath(); }
    virtual bool             isClean() const = 0;
    // write the document back to its file (false without one, or with the error)
    virtual bool             save(QString* error) { Q_UNUSED(error); return false; }
    // read the file again in the mode and the flag of the tab, the undo history emptied (a
    // text's: one undo step) (EDIT-DOC-14); false without a file, or with the error and the
    // tab as it was
    virtual bool             reload(QString* error) { Q_UNUSED(error); return false; }
    // the file renamed (EDIT-GIT-11): the tab follows it to the path; false with the reason
    virtual bool             followFile(const QString& path, QString* error)
                                 { Q_UNUSED(path); Q_UNUSED(error); return false; }

    // the file against the disk (EDIT-DOC-13..18, docs/GIT.md): the bytes last read or
    // written and what the bar of the tab says about the file now
    enum DiskStatus { diskOk = 0, diskChanged, diskUnreadable, diskAbsent };
    const DiskState&         diskState() const { return source()->m_disk; }
    // after a read or a write: the file as it is now, the status cleared
    void                     rememberDisk();
    // the same bytes at another time (a touch, a save of the editor)
    void                     setDiskState(const DiskState& state) { source()->m_disk = state; }
    DiskStatus               diskStatus() const { return source()->m_diskStatus; }
    void                     setDiskStatus(DiskStatus status);
    // the bar shows a status until Keep dismisses it; a gone file stays modified
    bool                     diskBarShown() const { return diskStatus() != diskOk && !source()->m_diskBarDismissed; }
    void                     dismissDiskBar();
    // the undo history holds edits, the disk status aside
    bool                     hasEdits() const;

    // the plugin run of the tab, at most one (EDIT-PLUG-21); nullptr when idle
    PluginRunner*            pluginRun() const;
    void                     setPluginRun(PluginRunner* run);
    // the plugin values of an untitled document last for the session (EDIT-PLUG-11),
    // by "<plugin>/<parameter>"
    QMap<QString, QString>&  sessionPluginValues() { return m_sessionPluginValues; }
    // what the when tokens test (EDIT-PLUG-52): the file, the save and git here; a
    // diagram adds its content and selection, a text has none (EDIT-PLUG-57)
    virtual PluginDocumentFacts pluginFacts() const;
    // the git fact is kept for the path until a save or a scan (EDIT-PLUG-55)
    void                     dropGitFact() { source()->m_gitValid = false; }

    // the page of the document stack and the stack of the undo group
    virtual QWidget*         page() const = 0;
    virtual QUndoStack*      undoStack() const = 0;

    // the find bar searches the shown text of a kind that can (EDIT-FIND-1..9, docs/FIND.md)
    virtual bool             canFind() const { return false; }
    // mark the matches and make the one at or after the place current; navigate goes
    // to it (the bar), a tab switch does not
    virtual void             setFindQuery(const FindQuery& query, bool navigate) { Q_UNUSED(query); Q_UNUSED(navigate); }
    // the next (+1) or the previous (-1) match current, wrapping, navigated to
    virtual void             moveFind(int step) { Q_UNUSED(step); }
    // drop the marks; keep leaves the current match selected (the bar closed)
    virtual void             clearFind(bool keep) { Q_UNUSED(keep); }
    // the selected text when it is one line, else empty
    virtual QString          findSeed() const { return QString(); }

signals:
    void                     titleChanged();
    void                     modeChanged();
    void                     readOnlyChanged(bool on);
    // every search: the current match from 0 (-1 without one), the count, more past the limit
    void                     findResultChanged(int current, int total, bool more);
    // the disk status or its bar changed (EDIT-DOC-15/16)
    void                     diskStatusChanged();

protected:
    // the kind applies the flag to its parts
    virtual void             applyReadOnlyFlag(bool on) { Q_UNUSED(on); }

private:
    bool                     m_readOnly = false;
    QPointer<PluginRunner>   m_pluginRun;
    QMap<QString, QString>   m_sessionPluginValues;
    mutable QString          m_gitPath;
    mutable bool             m_git = false;
    mutable bool             m_gitValid = false;
    DiskState                m_disk;
    DiskStatus               m_diskStatus = diskOk;
    bool                     m_diskBarDismissed = false;
};

#endif
