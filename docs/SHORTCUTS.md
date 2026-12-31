# Keyboard Shortcuts — Architecture

**Document version:** 0.14 (2026-12-31), the Assistant menu; 0.13 (2026-12-17), the key of Record Measurements; 0.12 (2026-12-17), the key of Sync Configuration; 0.11 (2026-12-16), the key of Check Project; 0.10 (2026-12-15), the Project menu; 0.9 (2026-12-13), Ctrl+Up and Ctrl+Down move by paragraphs in a text; 0.8: Close Panel takes Esc from the Select tool; 0.7: the key of Indent Region; 0.6: the keys of the Git menu; 0.5: the key of Insert Formula; 0.4: the keys of the fill; 0.3: of the Markdown tools. The requirements are
`EDIT-KEYS-1..14` in `EDITOR-SPEC.md` §4.16.

Every built-in action of the window has a name, a list of default keys and, perhaps, the
keys the user gave it. The Preferences edit them; only the changes are stored. A text being
edited takes its keys first.

```
 smeditor_window.ui / .cpp                       dialogs/preferences_dialog.*
   actions with an objectName                      Shortcuts page: filter, tree by menu,
        | add(action, path)   once, initShortcuts()  key field, Assign / Add / Clear /
        v                                            Reset / Reset all
 ShortcutMap (owned by the window)   shortcut_map.*        | a copy of the keys,
   id -> action, path, default keys  <---------------------+ setKeys() on Ok / Apply
        |            ^
        | setShortcuts(keys)         | shortcuts/<id>, only the changes
        v            v
   QAction        SettingsManager (QSettings)      settings_manager.*
```

## The actions

An action is registered under its `objectName`; the page shows it under its menu path
(`Edit > Tools > New State`), the toolbar-only ones under `Tools` and `View`. The actions
made in code get names: `actionSessionStep`, `...Run`, `...Pause`, `...Restart`, `...Stop`,
`...Post`, `...Load`, `...Edit`, `...Save`, `actionOutputPanel`, `actionPluginManager`,
`actionStructureTree`, `actionPropertiesPane`, `actionChangesPane`. The toolbar-only actions are added to the
window itself, so their keys act while the toolbar is hidden.

Not registered: the plugin actions and their toolbars' toggles, Open Recent, the text modes,
the Language and Markup entries — they come and go while the editor runs (`docs/PLUGINS.md`,
Deferred).

## The default keys

One table in `shortcut_map.cpp`; a name not in it has no key. A row is its written keys,
then the platform keys Qt names for it; a platform key some row writes is left to that row
(`Ctrl+G` is Grid, not the Find Next of a desktop). *new* marks the keys the editor did not
have before 0.62.

| Menu | Action | Keys | |
|---|---|---|---|
| File | New > HSM diagram | `Ctrl+N` | |
| | Open | `Ctrl+O` | |
| | Save, Save as | `Ctrl+S`, `Ctrl+Shift+S` | |
| | Export | `Ctrl+E` | |
| | Close, Exit | `Ctrl+W`, `Ctrl+Q` | |
| Edit | Undo | `Ctrl+Z` | |
| | Redo | `Ctrl+Shift+Z`, `Ctrl+Y` | *new*: `Ctrl+Y` |
| | Cut, Copy, Paste | `Ctrl+X`, `Ctrl+C`, `Ctrl+V` | |
| | Delete Element | `Del` | |
| | Find | the platform Find keys (`Ctrl+F`) | |
| | Find Next, Find Previous | `F3`, `Shift+F3` and the platform keys | |
| | Go to Line | `Alt+G` | *new* |
| | Insert Image, Insert Link | `Ctrl+Shift+I`, `Ctrl+K` | *new* (0.3, `EDIT-MD-2/9`) |
| | Fill Paragraph, Unfill Paragraph | `Alt+Q`, `Alt+Shift+Q` | *new* (0.4, `EDIT-MD-20`, Emacs `M-q`) |
| | Insert Formula | `Ctrl+Shift+M` | *new* (0.5, `EDIT-MD-24`) |
| | Indent Region | `Ctrl+Alt+\` | *new* (0.7, `EDIT-INDENT-6`, Emacs `C-M-\`) |
| Tools | Pan, Zoom | `H`, `Z` | *new* |
| | New State, Transition Tool | `S`, `T` | *new* |
| | New Comment, New Formal Comment | `C`, `Shift+C` | *new* |
| | New Initial, New Final, New Choice | `I`, `F`, `X` | *new* |
| View | Zoom In | `Ctrl++`, `Ctrl+=` | *new* |
| | Zoom Out, Fit Content | `Ctrl+-`, `Ctrl+0` | *new* |
| | Grid, Snap | `Ctrl+G`, `Ctrl+Shift+G` | *new* |
| | Next document, Previous document | the platform keys (`Ctrl+Tab`, `Ctrl+Shift+Tab`) | |
| | Close Panel | `Esc`, which returns to the Select tool among its steps | *new* (0.8, `EDIT-KEYS-13`) |
| | Preferences | `Ctrl+I` | |
| Document | Properties | `Alt+Return` | *new* |
| | Check | `F7` | *new* (of a data description from 0.116, `EDIT-DATA-1`) |
| | Next Change, Previous Change | `Alt+Down`, `Alt+Up` | *new* (0.2) |
| Project | the menu | `Alt+P` (the mnemonic) | *new* (0.10, `EDIT-PROJ-3`) |
| | Sync Configuration... | `Ctrl+Shift+Y` | *new* (0.12, `EDIT-PROJ-7`) |
| | Record Measurements... | `Ctrl+Shift+R` | *new* (0.13, `EDIT-DATA-3`) |
| | Check Project | `Shift+F7` | *new* (0.11, `EDIT-PROJ-6`) |
| Assistant | the menu | `Alt+A` (the mnemonic) | *new* (0.14, `EDIT-LLM-4`) |
| Git | the menu | `Alt+T` (the mnemonic: `Alt+G` is Go to Line) | *new* (0.6) |
| | Stage File | `Ctrl+Alt+A` | *new* (0.6, `EDIT-GIT-16`) |
| | Compare with HEAD | `Ctrl+D` | *new* (0.6) |
| | Commit... | `Ctrl+Shift+K` | *new* (0.6) |
| Repository dock | Rename..., Delete... | `F2`, `Del` while the dock has the focus | *new* (0.6, `EDIT-GIT-8`) |
| Plugins > Session | Step, Run, Pause, Stop | `F10`, `F5`, `F6`, `Shift+F5` | |

Without a default key: Open Terminal, the Select tool (Close Panel returns to it), the other element tools (terminate, the histories, the
submachine state, the entry and exit points, the state machine), Center Horizontally /
Vertically, Insert Diagram, Update Diagram Images, Fill as You Type, Convert Tabs to Spaces, Indent
Automatically, Preview, the modes, Read-only, the geometry
entries, Compare, Refresh, the other View toggles and docks, Zoom to SM, the other session
entries, Plugin manager, About; the Project entries; the other Git entries, the branches and the History entries.

## The keys of a text

A window key reaches its action only when the focused widget does not take it:

| Focus | Takes |
|---|---|
| a canvas text being edited | the typing and editing keys, the clipboard and its own Undo, `Esc` (abandons the edit, `EDIT-KEYS-11`) |
| a text tab | the typing and editing keys, Tab and Shift+Tab indenting (`EDIT-INDENT-1/3`), Ctrl+Up and Ctrl+Down by paragraphs (`EDIT-KEYS-14`); the platform keys of Undo and Redo are refused, so they and any other key of Undo and Redo reach the window (`EDIT-KEYS-12`) |
| the find field | the typing and editing keys, `Enter`, `Shift+Enter`, `Esc` (`EDIT-FIND-1/3`) |
| a line or a table of a dock or a dialog | the typing and editing keys |
| a focused point of a transition | `Del` removes the point (`EDIT-KEYS-9`) |

So a letter key picks its tool on the canvas and types in a text. The text items and the find
bar accept the `ShortcutOverride` of `Esc`; the text widgets of Qt do it for the typing keys.

## The paragraphs of a text

Ctrl+Down and Ctrl+Up move the cursor of a text tab, a diff side too, by paragraphs; with Shift
they select (`EDIT-KEYS-14`, `CodeEditor::moveParagraph`). A paragraph is a run of lines that
are not blank; a line of spaces and tabs only is blank. The stops are the first lines of the
paragraphs and the two ends of the text:

```
    the text                  the stops
  1 |                         <- the start of the text
  2 | int a;                  <- a paragraph
  3 | int b;
  4 |
  5 | void f() {}             <- a paragraph
  6 |                         <- the end of the text
```

| The cursor | Ctrl+Down | Ctrl+Up |
|---|---|---|
| on line 1 | 2 | the start |
| at the start of line 2 | 5 | the start |
| inside line 2, on line 3 or 4 | 5 | 2 |
| at the start of line 5 | the end | 2 |
| inside line 5, on line 6 | the end | 5 |

The editor accepts the `ShortcutOverride` of the keys, so an action given them does not take
them from the text; on macOS Cmd+Up and Cmd+Down stay the document start and end.

## Close Panel

One key steps back one level each time it is pressed (`EDIT-KEYS-13`,
`CyberiadaSMEditorWindow::slotClosePanel`):

| | When | Effect |
|---|---|---|
| 1 | the focus is in the find bar or in the plugin dock | that panel closed, the focus to the page |
| 2 | a canvas text is being edited | the edit abandoned (`CyberiadaSMEditorScene::cancelTextEdit`) |
| 3 | a tool other than Select is armed in a diagram tab | the Select tool |
| 4 | the find bar is shown | the find bar closed (`FindBar::dismiss`) |
| 5 | the plugin dock is shown | the dock hidden, all its tabs with it: the plugin outputs, the Diagnostics, the *Git output* |
| 6 | none of them | nothing |

With `Esc` the canvas text and the find field take the key themselves (`ShortcutOverride`),
as the editor of a tree or a table row does to end a rename; the steps 1 and 2 are for another
key given to Close Panel. The plugin dock keeps no stored choice: it shows itself again with
the next run or git output.

## The storage

| Key | Value |
|---|---|
| `shortcuts/<id>` | the keys as portable text joined by `; `; empty — no key; absent — the default keys |

`load()` reads the group over the defaults; `setKeys()` writes the key or removes it when
the keys equal the defaults. A key left by a removed action is ignored. Reset of the
Preferences removes the group.

## The page

| Event | Effect |
|---|---|
| filter | the rows whose action, path or keys hold the text |
| a row chosen | its first key in the key field; a changed row is bold |
| a key pressed in the field | it is the key, shown at once: a press replaces the one before, never chains to it (`KeyField` over Qt's field, which joins the presses of a second into one sequence) |
| Assign, Add | the key of the field replaces the keys of the row, or joins them |
| the key is another action's | the action is named; a confirmation takes the key from it; a chain of keys stored by hand clashes with the key it begins with (`shortcutKeysClash()`) |
| Clear | the row has no key |
| Reset, Reset all | the default keys of the row, of every row; a key they take back is taken from its new holder |
| Ok, Apply | `ShortcutMap::setKeys()` for the changed rows, the menus show the new keys at once |
| Cancel | nothing changes |

## Go to Line

Edit > Go to Line asks a line number from 1 to the number of lines, the current one
offered, and puts the cursor at its start, the line scrolled into view
(`TextDocument::goToLine`, shared with the line links of the plugin dock). Enabled in the
text tabs that show their source.

## The pending text

`CyberiadaSMEditorScene::commitTextEdit()` ends the edit of the focused text as a focus-out
does. The window calls it before New, Open, Save, Save as, Export, Close, Exit, a tab
switch, a mode change, Check, Compare, the geometry entries, a plugin run and a session
start, so that they see the text typed (`EDIT-KEYS-10`). Save is enabled while a text is
edited (`textEdited()`, `textEditChanged`), as the text may differ from the document.

`EditableTextItem::cancelEditing()` puts back the text of `startEditing()` and ends the edit
through `abandonTextEdit()`, under the discard flag a model reset uses: no focus-out commits.

## Code layout

| File | Part |
|---|---|
| `shortcut_map.*` | `ShortcutMap`, the default table, the key list as text, the conflicts |
| `settings_manager.*` | `shortcuts/<id>`: read, write, remove, the group reset |
| `smeditor_window.*` | `initShortcuts()`, the action names, Go to Line, `commitPendingEdit()`, Del on a point |
| `dialogs/shortcuts_page.*` | `ShortcutsPage`: the tree, the key field, the copy of the keys |
| `dialogs/preferences_dialog.*` | the page as a tab, its load, apply and reset |
| `editable_text_item.*`, `cyberiadasm_editor_state_item.cpp` | `commitEditing()`, `cancelEditing()`, `Esc` |
| `cyberiadasm_editor_scene.*` | `commitTextEdit()`, `abandonTextEdit()`, `cancelTextEdit()`, `textEdited()` |
| `find_bar.*` | `Esc` ahead of the window, `dismiss()` for Close Panel |
| `text_document.*` | `goToLine()` |
| `tests/l4/l4-keys.cpp` | the cases `EDIT-KEYS-1..12` |
