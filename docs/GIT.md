# Git in the Editor — Architecture

**Document version:** 0.10 (2026-12-13), the disk bar of a tab without edits, the tab mark
and the undoable text reload; 0.9 (2026-11-30), the branch line, the actions apart from the filters,
the remotes (Fetch, Pull, Push) in the background and Merge reviewed in the diff tabs; 0.8
(2026-11-24), the status markers on the icons, the icon tools of
the dock in one row, Untracked a filter of the model, the alternating History rows, one dock apart from the structure tree,
the History its tab; 0.7, the docks at the right — specified (stage 0) and implemented: the disk check
(stage 2), the git core (stage 3), the Repository dock (stage 4), the verbs, the commit, the
compares and the history (stage 5), the branches (stage 6); the git plugin retired from the
packaging (stage 7). The requirements are
`EDIT-GIT-1..31` in `EDITOR-SPEC.md` §4.20, the disk check `EDIT-DOC-13..18, 20` §4.11 and the
docks `EDIT-UI-6`.

The editor shows and changes the git repository of the active tab itself: the files of the
work tree with their status, the stage, the commit, the compares with a revision, the
history, the local branches, the remotes and the merge. It runs the git program and reads its machine output only;
it links no git library and needs no plugin. The work tree is the only project the editor
knows: the dock follows the active tab, and a tab of another repository brings its own.

```
 CyberiadaSMEditorWindow
 | Git menu       Repository dock: the folder, the branch line, the actions, tabs Files | History
 | Commit dialog  Revision dialog  Branch dialog  Merge dialog       Preferences > Git
 |        | verbs, paths, revisions                 ^ snapshot, log, results, errors
 |        v                                         |
 | RepositoryService::rootOf  folder -> work tree root (cached); ::forRoot -> the service
 |        |
 | RepositoryService (QtCore, one per work tree)
 |   status: --no-optional-locks status --porcelain=v2 -z --branch --untracked-files=all
 |           [--ignored] + ls-files -z              -> RepositorySnapshot
 |   verbs:  add, restore, rm, mv, commit -F -, switch, branch, log, cat-file, merge,
 |           checkout --ours|--theirs                  (waited)
 |   remote: fetch, pull, push --progress  (one in the background: progress, Stop)
 |   one command at a time, a queue; a generation number drops a stale read
 |   re-read: a save, a verb's end, the git folder watcher, the activation, Refresh;
 |            at most once a second, only while a git dock is shown
 |        |                                          ^ exit code, stdout bytes, stderr
 |        v                                          |
 | GitProcess (QtCore)  the program of Preferences or PATH, 2.23+; stdin closed,
 |                      GIT_TERMINAL_PROMPT=0, GIT_LITERAL_PATHSPECS=1; async in the
 |                      GUI, waited in the batch mode
 |        |
 |        v                                   git (a process per command)
 |
 | RepositoryModel (QAbstractItemModel)  the snapshot as a tree or as groups, filtered;
 |                                       the open and unsaved marks of the tabs
 | DiffOrigin::originGit                 the base of a diff tab: a revision or the index
 | DiskWatcher + EditorDocument::disk()  the files of the open tabs against the disk
```

## The git program

* `GitProcess::program()` is the path of Preferences > Git, else `git` in `PATH`; `git
  --version` runs once per path and a version before 2.23 (`git restore`, `git switch`)
  counts as not found. *Use git* off makes `program()` empty.
* A command is `GitProcess::start(root, args, stdin)`: `-C <root>`, stdin closed unless the
  command writes it (the commit message), `GIT_TERMINAL_PROMPT=0` so no command waits on a
  password, `GIT_LITERAL_PATHSPECS=1` so a path is never a pattern. `GitResult` holds the exit
  code, stdout as bytes and stderr as text.
* ssh gets `-o BatchMode=yes` through `GIT_SSH_COMMAND` unless the user set an ssh command
  (`core.sshCommand`, `GIT_SSH_COMMAND`), so it never asks on the terminal the editor was
  started from; the credentials come from the helpers and ssh-agent only (`EDIT-GIT-24`).
* Only the `-z` output is parsed: the paths are bytes split at NUL, never quoted. The messages
  of git are localized; they pass to the user as they are and are never matched.
* The batch mode waits for every command (`waitForFinished`), so a script is deterministic.

## The repository of a tab

```
 tab activated / saved (Save As) / window activated
   -> EditorDocument::filePath() (a diff tab: its target's file)
   -> RepositoryService::rootOf(folder): cached, else git rev-parse --show-toplevel
                                           --absolute-git-dir (waited: a few ms, then cached)
   same root as the dock        -> the dock stays; the tab's file is the current row
   another root                 -> RepositoryModel::setService(that root): the cached
                                   snapshot at once, the view state of the root restored,
                                   a read started
   no root / no file / no git   -> the placeholder line (EDIT-GIT-3)
```

* `rev-parse` gives the root of a linked work tree and of a submodule, and the git folder,
  which may lie outside the root (`.git` as a file).
* A service per root lasts while the editor runs; `RepositoryService::reset()` forgets the
  lookups and the services when the git program or Use git changes. The view state — the
  expanded folders and the scroll — is kept per root in the dock.
* The plugin token `git` keeps its own `.git` lookup (`EDIT-PLUG-55`); the registry does not
  change the plugins.

## The status

```
 git --no-optional-locks status --porcelain=v2 -z --branch --untracked-files=all [--ignored]
   # branch.oid <hash>|(initial)   # branch.head <name>|(detached)
   # branch.upstream <name>        # branch.ab +<ahead> -<behind>
   1 <XY> <sub> <mH> <mI> <mW> <hH> <hI> <path>
   2 <XY> <sub> <mH> <mI> <mW> <hH> <hI> <R|C><score> <path> NUL <old path>
   u <XY> <sub> <m1> <m2> <m3> <mW> <h1> <h2> <h3> <path>
   ? <path>      ! <path>
 git ls-files -z                                 the tracked files: the unchanged ones
 <git folder>/MERGE_HEAD, rebase-merge/, rebase-apply/   -> merging | rebasing
                     |
                     v
 RepositorySnapshot { branch, oid, upstream, ahead, behind, state,
                      entries: [{ path, oldPath, index, tree }] }      repository_status.*
```

* `parseStatus()` and `parseFiles()` are pure functions of bytes: the unit tests feed them
  recorded outputs. `X` and `Y` of `XY` are the index and the work tree letters, `.` none.
* A file both in `ls-files` and in the status takes the status letters; a file only in
  `ls-files` is unchanged.
* The read is `--no-optional-locks`: it never takes `index.lock`, so a `git commit` the user
  runs in a terminal at the same time does not fail.
* The watcher watches the git folder and `refs/heads`, not the `index` file: git replaces the
  index by a rename, and a watcher of the file would lose it.
* A read is asked by a save of a tab of the repository, the end of a verb, a watcher event,
  the window activation and Refresh; the asks within a second join into one read, and a
  service whose docks are hidden reads only when they are shown again.

## The model

```
 RepositorySnapshot + the open tabs (path -> unsaved)
          |
          v
 RepositoryModel::rebuild(layout, changedOnly, untracked)          repository_model.*
   tree:   folder nodes and file nodes; per folder the folders, then the files, the
           changed before the unchanged, then by name; a folder gets the marker of the
           changes under it
   groups: Conflicts | Staged | Changes | Untracked | Ignored, flat paths, a file in
           Staged and Changes when both letters are set; empty groups left out
   one column: the name (bold when open, ● when unsaved), the icon (DecorationRole)
               and the status in words (ToolTipRole); MarkerRole for the view
          |                                     ^ fileKind(name), Marker(entry)
          v                                     |
 RepositoryView: QTreeView over the model,   repository_icons.*: MarkedIconEngine
   the folder + branch button line, the        paints the kind's picture (images/),
   tabs: Files (the icon tools, the tree or    greyed when ignored, then the marker
   the placeholder, the context menu) and      disk + glyph at any size
   History (HistoryView)  repository_view.*
```

```
 +- Repository (QDockWidget title) -------+   one dock: the title over the tabs, which
 | docks-right                    main v  |   QDockWidget tabs could not give (their tab
 | [Files] [History]   (QTabWidget)       |   bar is drawn over each dock's own title)
 | Files: tools + tree | History: commits |
```

```
 marker = places (index | tree | conflict) + glyph (none + − → ? !)     (EDIT-GIT-4)
   index letter set          -> green half      conflict -> all red, glyph !
   tree letter set/untracked -> orange half     both     -> green left, orange right
   D anywhere -> −   A -> +   R/C -> →   ? -> ?   M/T -> no glyph
   folder: the places of every change under it, no glyph; group: its marker alone
```

* One model with a layout, not two proxies: both layouts are a rebuild of the same snapshot.
* Every read rebuilds the rows (`beginResetModel`); the view keeps the expanded folders and
  groups by their paths, the scroll and the chosen files across it, per root. A folder or a
  group shown first opens when it holds a change.
* The open and unsaved marks change the names in place (`dataChanged`).
* The icons are built once per kind and marker and kept by the model; a `QIconEngine` paints
  them, so the marker stays sharp at any icon size and device pixel ratio.
* The kind of a file is told by its name only (`fileKind`): nothing is read from the disk.
* The batch mode starts the dock from the defaults and stores nothing, so a script runs the
  same on every machine; the GUI stores the layout, Changed only and Untracked per user,
  Ignored is off at every start.
* Ignored is a status option (`--ignored`), Untracked a filter of the model: git refuses
  `--ignored=matching` with `--untracked-files=no`, so the status keeps the untracked files
  and the model leaves them out of the rows, the groups and the folder markers.
* `RepositoryModel::files(indexes)` turns a selection into files: a folder or a group gives
  all its files.

## The verbs

| Verb | git | After it |
|---|---|---|
| Stage | `add -- <files>` | read |
| Unstage | `restore --staged -- <files>`; before the first commit `rm --cached -q -- <files>` | read |
| Discard | `restore -- <files>`; the untracked files removed by the editor | read; the tabs read again, edits dropped |
| Rename | `mv -- <from> <to>`; an untracked file renamed by the editor | read; the tab follows the path |
| Delete | `rm -q -- <files>`; an untracked file removed by the editor | read; the tabs closed |
| Commit | `commit -F -` [`--amend`], the message on stdin | read |
| Compare | `rev-parse --verify -q <rev>^{commit}`, `cat-file blob <hash>:<path>`; the index: `ls-files --stage -z -- <path>` + `cat-file blob <hash>` | the diff tab |
| History | `log --follow -z -n 100 --format=%H%x1f%h%x1f%ad%x1f%an%x1f%s --date=short -- <path>` | the History tab |
| Switch | `switch <branch>` | read; the disk check |
| New Branch | `switch -c <name> <start>` or `branch <name> <start>` | read; the disk check |
| Delete Branch | `branch -d <name>` | read |

* Every verb that may change the repository, and every failure, goes to the *Git output* tab
  of the plugin dock, headed `== git <command> - <root>` (`EDIT-GIT-17`): the plugin dock's
  output tabs are reused under the id `git` (`PluginDock::appendTool`).
* A verb is waited for: git adds, restores and moves at once; a commit whose hooks run long
  holds the window while they do.
* The GUI forms ask first where the spec says so (Discard, Delete, No the default) and show a
  failure in a message box; the window's `git*` functions do the work for the menu, the dock
  and the batch alike.
* A verb then runs the disk check (`EDIT-DOC-13`): any of them may rewrite a file under an
  open tab.
* The paths of a verb are relative to the root and passed after `--`; a revision typed by the
  user is joined to its option or checked not to start with `-`.

## The compares

```
 Compare with HEAD | the Index | a Revision...         compareDocument / compareText
   the file's tab (opened first)                       (smeditor_window.cpp)
   DiffOrigin { kind: originGit, path, revision ("" = the index), label }
        |
        v
 refreshDiff(): RepositoryService::base(path, revision)  (waited: a diff tab is filled
        | rev-parse REV^{commit} -> cat-file blob HASH:PATH       at once)
        | not there: a staged rename's old path (diff --cached -M --name-status), else ""
        v
 ComparisonDocument::setSides(base bytes, the tab's snapshot)
```

* The base is fetched again on every Refresh: `HEAD` is resolved anew after a commit.
* A conflicted file has stages 1..3 in the index, no stage 0: Compare with the Index is
  greyed for it; the three-way compare belongs to Later.
* The kind of the tab follows the file's tab: a diagram gets a `DiffDocument`, a text a
  `TextDiffDocument`, as `docs/MODES.md` (The diff tab) does for any base.

## The commit

```
 Commit...  -> CommitDialog(service)                              dialogs/commit_dialog.*
   title: Commit to <branch> | Commit at <hash>
   the staged entries of the snapshot (index letter set), a rename as old -> new
   a warning per unsaved tab of the root; "concludes the merge" while merging
   message (QPlainTextEdit), Amend (fills an empty message: log -1 --format=%B)
   Commit greyed: a blank message | nothing staged and no Amend | a conflicted entry
        | commit -F - [--amend]
        v
   exit 0: accept, read the status      else: git's stderr under the message, stay open
 the message not committed is kept per root until the editor exits
```

The hooks run as for any git command, without a terminal: a hook that asks on a terminal
fails, its message shown.

## The history

`HistoryModel` holds the rows of one query — a file (`--follow`) or the repository — and
fetches the next 100 on *More...*. The History tab follows the current row of the Files tab,
else the active tab, and reads its query when it is shown and again after each status read
while it is; a
staged rename is read by its old path, as `--follow` follows only the committed ones. A
double-click compares the file of the query (in the repository scope the active tab's file)
with the row's hash. The rows alternate (the palette's `AlternateBase` set to the base 10%
darker); the commit of the current version is bold: in the repository scope the `HEAD` of the
snapshot, in the file scope the first row, as `git log` starts from `HEAD`.

The dock titles stay `Repository` and `History`: the least width of a dock counts its title,
so a long work tree name would widen it on every tab switch; the name and the branch are the
first line of the dock, a label that never widens it.

## Branches

```
 the snapshot: branch.head, branch.oid, upstream, ab; state from the git folder
   devel | devel ↑1 ↓2 | detached at 3f2a9c1 | devel (no commits) | + ", merging"
 the branch list: git for-each-ref --format=%(refname)%00 refs/heads refs/remotes
   (read with the status, the heads apart from the remote-tracking ones, */HEAD aside;
   the menu of the branch button and Git > Branch share it); the remotes: git remote

 a branch clicked (not while merging or rebasing)
   the unsaved tabs of the root -> "Save <n> documents before switching?"
                                   [Save and Switch] [Cancel]
   git switch <branch>
     refused: git's message (Git output + a message box); nothing changed
     done:    read the status; the disk check of every open tab
```

New Branch... (`dialogs/branch_dialog.*`) takes the name, the start (the current commit or a
local branch) and *Switch to it*; git checks the name. Delete Branch... lists the local
branches but the current one; `branch -d` refuses the unmerged ones.

* The menu is one `QMenu`, the submenu of Git > Branch and the menu of the branch button,
  filled anew when it opens, after a status read waited for.
* The window's `gitSwitch` saves the unsaved tabs of the work tree; the GUI asks the question
  of `EDIT-GIT-19` before it, the batch does not ask. A switch git refuses leaves the files as
  they were, the saved tabs saved.
* The branch line (0.9) is the button — the branch alone, framed, bold, the branch icon —
  and the upstream label after it, `→ origin/devel ↑1 ↓2`, `no upstream`, `, merging`, cut
  with `…`: `CyberiadaSMEditorWindow::branchLabel()` and `upstreamLabel()`; the arrows are
  U+2192, U+2191 and U+2193.

## The remotes

```
 Fetch  git fetch --all --progress                          -> the counts, the remote branches
 Pull   save the tabs? -> git pull --no-rebase --no-edit --no-commit --progress -> a merge's end
 Push   git push --progress | no upstream: ask the remote -> git push --progress -u <remote> <b>

 RepositoryService::start(args)   one background command of the window
   QProcess stderr --progress  ->  progress(line): the last line, split at \r and \n
   Stop                        ->  kill; the end comes as a failure
   finished                    ->  commandFinished(args, result) -> Git output, status read,
                                   Pull: the merge's end (below)
 the batch: command(args) waited, the same functions of the window
```

* The window holds one background command at a time: `RepositoryView::setBusy(text)` shows
  the line with Stop under the actions; the actions that change the branch or reach the
  remotes are greyed until it ends (`EDIT-GIT-24`). A tab switch keeps it running.
* Every failure of a remote command gets the hint line of `EDIT-GIT-24` after git's
  message: git's messages are localized and never matched, so the hint is worded for any
  failure (`if git needs a password: ...`).
* `pull.rebase` is overridden by `--no-rebase`: a rebase in progress has no tools in the
  editor. `--no-commit` makes a pull end as Merge does.

## The merge

```
 Merge... dialog (non-modal)          merge --no-commit        conflicts                      Commit
 ---------------------------          -----------------        ---------                      ------
 files the revision brings:           up to date: nothing      a conflicted diagram holds     the dialog filled
   git diff --name-status -z          fast-forward: done,      OURS (git checkout --ours,     from MERGE_MSG,
   HEAD...<rev>                       tabs reload; Compare     still unmerged): it opens      "concludes the merge";
   ⚠ changed on both sides            with ORIG_HEAD shows     Compare with Theirs  tab ↔ :3  warns about a staged
 double-click: Their Changes          what came                Compare with the Base tab ↔ :1 diagram that does not
   merge-base ↔ <rev> diff tab        else: stops, merging,    Their Changes        :1 ↔ :3   open
 Compare with Mine: tab ↔ <rev>       files staged; Compare    Take Ours / Take Theirs (whole
                                      with HEAD per file =     file), or edit by the diffs,
                                      what the merge brings;   save, Stage = resolved
                                      each staged diagram
                                      read by the library
```

* git merges a diagram as text. A conflict writes `<<<<<<<` into the XML, which the library
  does not read, and even a clean merge may join two elements of one id. So the merge stops
  before its commit, each staged `.graphml` is read, and a conflicted one gets ours in the
  work tree: the tab opens, the conflict stays in the index (`EDIT-GIT-29`).
* The sides of a diff tab: `RepositoryService::base()` reads `:1:`, `:2:` and `:3:` (the
  stages of a conflicted file) besides a revision and the index; `merge-base` is `git
  merge-base HEAD <revision>`. `compareOrigins(base, target)` opens a diff tab of two git
  sides, with no tab, as a diagram or a text diff by the file (`DiffOrigin` for both sides,
  `originBuffer()` already reads either).
* Take Ours/Theirs looks the stages up (`git ls-files -u -z`): a side without its stage
  deleted the file, so it is `git rm`, else `checkout --ours|--theirs` and `add`.
* Merge and Pull save the unsaved tabs of the work tree first (Pull asks, the Merge dialog
  says so), and every end runs the disk check of the open tabs (`EDIT-DOC-13..16`).

## The disk check

```
 EditorDocument::disk(): DiskState { size, mtime, digest (SHA-1 of the bytes) }
   set by every read and every write of the tab's file                disk_state.*
 the window: a QFileSystemWatcher on the files of the open tabs, the events joined
   for DISK_CHECK_DELAY_MS (a path re-added after git or a save replaced the file by a rename)
 triggers: ask     the watcher (held while a background git command runs), the window
                   activation, the batch disk-check
           follow  the end of a git verb of the editor (Discard reads its tabs itself)
        |
        v
 check(tab, follow):
              size+mtime same          -> nothing, unless read within 2 s of the mtime
              digest same              -> take the new state (a touch, our own save); the
                                          bar of the tab, if any, goes
              file gone                -> bar "not on disk" [Close] [Keep]; modified
              changed, follow, tab clean -> read again (no bar)
              changed, otherwise       -> bar "changed on disk" [Reload] [Keep] [Compare]
                                          (Keep my edits in an edited tab)
              read again (Reload, follow), cannot be read
                                       -> the tab as it was + the bar "cannot be read"
 a tab with a bar: the warning icon on its tab, the status in its tooltip
 Reload:  diagram -> read again (mode, flag, zoom, scroll kept), the undo history emptied
          text    -> the whole text replaced in one undo step "reload from disk", clean
 Keep:    the file's state remembered, the undo stack's clean state reset -> modified
 Save: the file changed since the remembered state -> "Overwrite it?" (Cancel default)
```

* The bar (`disk_bar.*`) is one strip of the window between the tab line and the pages,
  like the find bar under them; it shows the status of the active tab.
* Two seconds is the time step of the coarsest file system (FAT): a file written again
  within it keeps its time, so a state read that close to the time of its file is checked
  by its bytes, and the state read then is taken (git's racy check).
* The batch mode has no watcher: a script checks with `disk-check` and the git verbs, so
  it runs the same on every machine.
* A tab with a running plugin is treated as an edited one: the run read the old bytes, and a
  reload under it would break its result.
* The editor changes no tab unasked: a file written by another program, a terminal git or
  another tab gets the bar, a tab without edits too. A git verb of the editor was asked for,
  so its end reads the tabs without edits again.
* *Keep my edits* (*Keep*) takes the file's state as the remembered one and makes the tab
  modified: the tab differs from its file, so closing asks, Undo never makes it clean, and the
  next Save writes without a question, as the user chose.
* A diagram reload empties the undo history: the history of the old bytes does not apply to
  the new ones. A text reload is an edit of the whole text, so Undo brings the old text back.
* Discard reads its tabs again even with edits: the confirmation named them
  (`EDIT-GIT-10`).

## Batch mode

The verbs are `EDIT-GIT-21` and `EDIT-DOC-18`; the dumps `EDIT-GIT-22`. The script's
`commit`, `compare` and `discard` were taken, so the git verbs go under `git`, the dock state
under `repository` and the bar under `disk`. A test makes its repositories with a
configuration of its own — `GIT_CONFIG_GLOBAL` and `GIT_CONFIG_SYSTEM` empty files, `HOME`
in the temporary folder — and fixed `GIT_AUTHOR_DATE` and `GIT_COMMITTER_DATE`, so the
hashes in the dumps are the same on every run.

## Code layout

| File | Holds |
|---|---|
| `git_process.{h,cpp}` | `GitProcess`, `GitResult`: the program, the environment, the runs |
| `repository_status.{h,cpp}` | `RepositorySnapshot`, `StatusEntry`, `parseStatus()`, `parseFiles()`, `parseLog()` |
| `repository_service.{h,cpp}` | `RepositoryService`: the roots of the folders and the services (static), the reads one command after the other, the watcher |
| `repository_model.{h,cpp}` | `RepositoryModel`: the layouts, the filters, the marks |
| `repository_view.{h,cpp}` | `RepositoryView`: the dock contents, the folder and the branch lines, the actions and the filters bars, the busy line, the placeholder |
| `history_view.{h,cpp}` | `HistoryModel`, `HistoryView` |
| `dialogs/commit_dialog.*`, `dialogs/revision_dialog.*`, `dialogs/branch_dialog.*`, `dialogs/merge_dialog.*` | the dialogs |
| `disk_state.{h,cpp}`, `disk_bar.{h,cpp}` | `DiskState`, `checkDiskState()`, `DiskBar`; the watcher, the checks and the answers in the window |
| `batch_git.{h,cpp}` | the `git` and `repository` verbs, `--dump-repository`, `--dump-history`; the `disk` verbs are document verbs of `batch_script.cpp` |
| `comparison_document.h` | `DiffOrigin::originGit` |
| `smeditor_window.*`, `editor_document.*`, `dialogs/preferences_dialog.*` | the menu, the docks, the wiring; the disk state of a tab; the Git page |

## The git plugin and the textconv

The git plugin of cybersphere-git-plugin is superseded: its stage, commit, compares and
history are the verbs above, its diff text the change list of a diff tab. Its one function
outside the editor, the listing of a diagram that makes `git diff` show the elements, is
`cybparser listing` of libcyberiadaml:

```
 .gitattributes:  *.graphml diff=cyberiada
 git config diff.cyberiada.textconv "cybparser listing"
```

On Windows `cybparser.exe` is in the editor folder (the zips and the installer), named
by its quoted path: `'"C:/Program Files/CyberiadaPro/cybparser.exe" listing'` in Git Bash;
its arguments are read as UTF-8, so git's file of a diagram's non-ASCII name opens.

The `cyberiada-pro` package breaks the old plugin package (`Breaks: python3-cybersphere-git`)
and the Windows installer removes its plugin folder, so the Plugins menu never shows a second
Git; the build scripts, the package tests (`git-textconv`, `git-diff` by `cybparser listing`,
`editor-git` by the batch verbs) and `check-plugins.py` (the editor stages a sample, a note
without git) no longer know the plugin.

## Testing

* `repository_status` on recorded outputs: every entry kind, a rename, the `-z` paths with
  spaces and newlines, the branch headers (initial, detached, an upstream).
* The service on temporary repositories in `l4-git` (`QSKIP` without git): the roots, a read
  waited for and one in the background, the ignored files, the watcher; the disk check in
  `l4-disk`; the model under `QAbstractItemModelTester`, the dock following the tabs, the
  rows opened, the view state per root, the stored toolbar, the Git page and a save read in
  `l4-repository`.
* The remotes and the merge without a network: the setup step `remote` makes a bare
  repository beside the work tree as `origin`, the step `other <step>` runs a step in a
  second clone of it, another user pushing first (`docs/TESTING.md`).
* The `git-*`, `repository-*` and `disk-*` batch cases with `--dump-repository`,
  `--dump-history` and `--dump-tabs` goods (`docs/TESTING.md`, Git).

## Stages

0. The specification and this document.
1. `cybparser listing` in libcyberiadaml.
2. The disk check (`EDIT-DOC-13..18`).
3. `GitProcess`, `repository_status`, `RepositoryService`, `git refresh`, `--dump-repository`.
4. The Repository dock: the model, the layouts, the filters, the tab following, Open,
   Preferences > Git, the `repository` verbs.
5. The verbs, the compares, the commit, the history, the Git menu, the Git output.
6. The branches.
7. The git plugin retired from the packaging and the installers.

0.9: 0 the specification; 1 the dock lines and bars; 2 the remotes in the snapshot and the
background command; 3 Fetch, Pull, Push; 4 Merge, its review and conflicts, Abort Merge;
5 the translations.

## Later

* A change set of the whole repository (the files, then the elements) and an editable
  three-way merge tab of a conflicted diagram (base | ours | theirs → the result, Take This
  Change per element): it needs a three-way element diff in the library.
* A rename that updates the Markdown links and the submachine references to the file.
* Rebase, stash, a force push, a password dialog of the editor (`GIT_ASKPASS`). Until then
  they stay in File > Open Terminal (`EDIT-DOC-12`).

## Decisions of 0.1

* Git is a part of the editor, not a plugin: a dock and a repository scope are outside the
  plugin interface, and the work of several files builds on it.
* The git program, not libgit2: the hooks, the whole configuration, the credential helpers,
  the signing and the filters work as in a terminal; no library joins the build.
* No project of its own: the work tree of the active tab. No work tree, no dock content.
* Both layouts, a tree and status groups, from one snapshot.
* The commit takes the index; the dialog shows it and never stages.
* Local branches only; a switch saves the unsaved tabs first, then checks the open tabs
  against the disk.
* A file changed on disk reloads a clean tab, bars an edited one (changed in 0.10).

## Decisions of 0.10

* A tab without edits asks before it is read again: a text that changes under the reader
  unnoticed is worse than a bar to answer. Every tab, a diagram too.
* The git verbs of the editor still read the tabs without edits again: the user asked for the
  change.
* *Keep* makes the tab modified; the warning icon on the tab shows a bar of a background tab.
* A text reload is one undo step; a diagram reload empties the history as before.

## Decisions of 0.9

* The actions (the branch and the remotes) above the tabs, the filters inside Files; the
  branch on a line of its own with its upstream, so the branch a pull or a push acts on is
  always in sight.
* Pull merges (`--no-rebase`); the credentials come from the helpers and ssh-agent, no
  prompt of the editor; Merge picks its revision in a dialog.
* A merge stops before its commit, reviewed in the diff tabs; a conflicted diagram keeps
  ours in the work tree so it opens.
