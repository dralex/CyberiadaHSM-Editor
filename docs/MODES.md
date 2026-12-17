# The Document Modes — Architecture

**Document version:** 0.29 (2026-12-17), the mode `records` — stages 1 to 9 implemented (see Stages); 0.16: the
text toolbar and the Markdown tools of a text tab (`EDIT-MD-1..12`, `docs/MARKDOWN.md`, Tools);
0.17: the outline dock of a Markdown tab (`EDIT-MD-13..17`); 0.18: the fill of a Markdown and a
Plain text tab (`EDIT-MD-18..23`); 0.19: the mode line of a source editor (`EDIT-MODE-31`); 0.20: Insert Formula (`EDIT-MD-24..27`); 0.21: the indentation (`EDIT-INDENT-1..9`); 0.22: the code blocks of Markdown indented by their language (`EDIT-INDENT-10`); 0.23: Return starts the next item of a Markdown list (`EDIT-INDENT-11`); 0.24: Check of an architecture and of a program (`EDIT-ARCH-15`, `EDIT-PROJ-13`); 0.25: the implicit view of a program (`EDIT-ARCH-16`); 0.26: the modes of the data description and of the records, specified (`EDIT-DATA-6`, `7`, `9`); 0.27: the table of a data description (`EDIT-DATA-9`); 0.28: the tab of a record (`EDIT-DATA-6`).
The requirements are `EDIT-MODE-1..28` in `EDITOR-SPEC.md` §4.14, the plugin parts
`EDIT-PLUG-56..60`.

A tab holds one document in one **mode**: the format edited, the access, and the tools, the
docks and the plugins that come with them — as an image mode of GIMP (Image > Mode). The mode
shows in the tab and window titles and is chosen in Document > Mode. Beside the mode a tab has a
**read-only flag**, off by default. A diagram is drawn on the canvas; a text replaces the canvas
with a text editor as the page of its tab.

```
CyberiadaSMEditorWindow                                                          GLOBAL
 | File > New > HSM diagram | FA diagram | Text file > Plain text, Markdown, C, ... JSON, Python
 | Document menu ------------------------------------------- acts on the active tab
 | ModeTraits[mode]: the tools, the docks, the actions, the plugin id   (document_mode.h)
 | documents : QList<EditorDocument*>          documentStack page i = documents[i]->page()
 | QUndoGroup <- doc->undoStack()              updateActions() <- traits(doc), readOnly()
 |
 +-- EditorDocument (abstract QObject)                                          PER TAB
 |     mode() setMode()  readOnly() setReadOnly()          modeChanged, readOnlyChanged
 |     title() modeMarker() isModified() filePath()        load() save()
 |     page() : QWidget*  undoStack() : QUndoStack*        diagram() : nullptr for text, diff
 |
 +-- CyberiadaSMEditorDocument           hsm | fa          rw (default) | ro
 |     model + scene + view (as now)     inspection        ro always
 |     model.readOnly() = locked || inspected || the flag
 +-- ComparisonDocument (abstract)       the origins, Refresh, the change list rows
 |   +-- DiffDocument                    diff              ro always
 |   |     base, target: CyberiadaSMModel read as inspected; Document::diff
 |   +-- TextDiffDocument                text-diff         ro always
 |         base, target: UTF-8 texts; text_diff (the editor's line diff)
 +-- TextDocument                        text | markdown | <language>    rw (default) | ro
       QTextDocument; page: CodeEditor, a rendered view for a read-only Markdown
```

## The modes

| Mode | Id | Page | Element tools | Side docks (`EDIT-UI-6`) | Marker |
|---|---|---|---|---|---|
| HSM diagram | `hsm` | canvas | all | tree, properties | — |
| HSM inspection | `inspection` | canvas, the stored geometry | Select, Pan, Zoom | tree, properties (read-only) | `[inspection]` |
| FA diagram | `fa` | canvas | Select, Pan, Zoom, State, Initial, Final, Transition, Comment, Formal comment | tree, properties | `[FA]` |
| HSM diff | `diff` | two canvases | Select, Pan, Zoom | changes | `[diff]` |
| Plain text | `text` | CodeEditor | the toolbar hidden | none | `[text]` |
| Markdown | `markdown` | CodeEditor; rendered when read-only | the toolbar hidden | outline | `[Markdown]` |
| a language | `c`, `cpp`, `csharp`, `json`, `python`, a plugin's (`lua`) | CodeEditor | the toolbar hidden | none | `[C++]` ... |

* The mode Architecture `arch` (canvas; the architecture tools; tree, properties; `[arch]`, the
  implicit view of a program `[arch, implicit]`) is described in `docs/ARCH.md`.
* The mode Data `data` is the table of a data description (`docs/DATA.md`, The two tabs;
  `[table]`, the properties dock), a second tab of the document of its JSON: Document > Open as
  Table and Open as Text go from one to the other. The mode Record `record` is a record of a
  measurement, read-only, with the properties dock: a `.csv` file with the header of a record opens in
  it (`[record]`, `[record ● 412 rows]` while it is recorded), another `.csv` as a text. The mode
  Records `records` is the records of the project and their plot, without a file, read-only
  (`[records]`, the properties dock). They are no entries of Document > Mode.
* A language mode is a language file: a built-in one of `syntax/`, or one a plugin brings in
  its `languages` (`EDIT-PLUG-60`, `PLUGINS.md` Discovery) — a new language needs no rebuild.
  Its stem is the id, its `name` the marker; the file gains `extensions`, the ones Open
  recognises (`cpp`: `.cpp .cxx .cc .h .hpp .hh .ino`).
* The read-only flag adds `ro` to the marker: the tab `a.graphml [FA, ro]*`, the window
  `a.graphml [FA, read-only][*]`; an HSM tab `a.graphml [ro]`.
* The traits decide which actions and docks a tab gets (`ModeTraits::docks`; a text diff tab
  has the changes, a Markdown tab the outline); a dock the tab has not is hidden with its View
  entry greyed. The read-only flag, a plugin lock and the inspection then disable the editing
  ones as today.

## Mode transitions

```
     diagram tabs                      tabs of their own (read-only)          text tabs
 +-------+  set type/ fa  +------+  HSM inspection  +----------------+   +------+ +----------+
 |  HSM  |--------------->|  FA  |----------------->| HSM inspection |   | text | | markdown |
 |       |<---------------|      |<-----------------| read from the  |   +------+ +----------+
 +-------+  drop type/ fa +------+  HSM / FA:       | file without   |   | c cpp csharp      |
     |                       |      in place        | the recovery   |   | json python       |
     |   Compare with...     |                      +----------------+   +-------------------+
     +-----------------------+--------------------->| HSM diff       |    any <-> any: the
     |   Plugins > ... (result: diff)               | base vs target |    highlighting only
     +--------------------------------------------->|                |
                                                    +----------------+
```

* **HSM <-> FA** edits the document: the meta `type/ fa` set or removed as one undo step. The mode
  follows the meta, so an undo, a properties edit or a plugin result moves the tab with it, and
  a file with `type/ fa` opens in FA.
* **HSM inspection** needs the document read without the recovery (the endpoint snap of
  `EDIT-EDGE-1` happens at the load), so it opens a new tab: the file when the source tab is
  saved, its snapshot otherwise. HSM or FA on an inspection tab converts it in place, as leaving
  the inspection did (`EDIT-INSPECT-4`).
* **HSM diff** is never reached by a switch: Compare with... or a plugin opens it.
* **The text modes** switch freely: the text stays, the highlighting and the marker change.

## Inspection and read-only

```
                        loaded with      drawn from          edits     recovery, [U] laws
 HSM, FA                recovery         the editing layout  yes       kept
 HSM, FA + read-only    recovery         the editing layout  refused   kept
 HSM inspection         no recovery      the stored geometry refused   suspended
 HSM diff (both sides)  no recovery      the stored geometry refused   suspended
```

* The model holds `inspected` (set before the load, which then skips the recovery) and the
  flag of the tab; `readOnly() = locked || inspected || the flag`. The items follow its
  `inspectedChanged`, the properties panel its `readOnlyChanged`; nothing is global.
* The Open dialog's inspection box and `--inspect` open inspection tabs.
* Leaving an inspection tab (`leaveInspection`) is one model reset: the recovery of the
  endpoints, then the scene reloaded in the editing layout adopts the regions; no undo step.

## The FA mode

* The traits remove the creation tools EXT-FA has no element for: choice, terminate, the
  histories, the submachine state, the entry and exit points, a second state machine.
* Nothing else is filtered: a paste, a plugin result or a loaded file may bring any element. An
  FA draft is a valid document (EXT-FA 5); Document > Check lists what it breaks.
* Check runs `Document::check_fa()` and shows the findings in Diagnostics, linked to their
  elements, as a plugin's findings (`EDIT-PLUG-15`).
* View > FA symbols (off by default) draws a state's entry action as its output symbol alone,
  without `entry/` (EXT-FA 3.1); the document is not changed.

## The diff tab

```
 Compare with...: a tab | a file | the saved file          a plugin action, result: diff
            |                                                   | ${output} = the base
            v                                                   v
 +---------------------------------------------------------------------------------+
 | DiffDocument                                                                    |
 |  target <- the snapshot of the source tab        (origin: the tab)              |
 |  base   <- the origin: a tab, a file, the saved file, a plugin run              |
 |  both read as inspected: any format the library reads, an empty base = empty    |
 |  DocumentDiff = base.diff(target, DiffOptions{geometry})                        |
 +---------------------------------------------------------------------------------+
      | pairs + flags                       | marks                     ^ Refresh:
      v                                     v                           | both sides
 +------------------------+    +------------------------------------+   | again from
 | the change list        |    |  base view       |   target view   |   | their origins;
 | (Changes): machine >   |--->|  removed,        |   added,        |   | a plugin base
 | element: what differs  |    |  changed         |   changed       |   | re-runs it
 +------------------------+    +------------------------------------+---+
   a row selects and centres the element in both views; the marks reuse RunMark
```

* The pairs come from the library, never from the editor: the same `Document::diff` the git
  plugin prints. Without Document > Geometry the ids, the geometry and the
  `cyberiadaEditorView` metainformation are not reported, as `cybparser listing` does, nor the
  `regionGeometry` marker the editor writes itself on a save.
* A pair reads in the names of the target, a removed element in those of the base. Two
  elements of one id pair on enough evidence only (the library's rule): a rename without
  geometry reads as removed and added.
* The title is `<target> ↔ <base>`; the base is named by its tab title, its file name, `saved`,
  or, for a plugin run, the values of the action's string parameters (`HEAD`), else the action
  label.
* A closed source tab leaves the target as it was taken; Refresh keeps it then.
* The marks: the element by its border (a state machine's too); a changed pair also tints
  the drawn text of what differs, found by `fieldText()` (`SubjectFragment`) and painted
  behind the glyphs like the find marks (`EditableTextItem::setDiffRanges`). The library
  flags only that the actions differ, so the editor pairs them itself: entry and exit by
  type, the others by trigger and order.

The git plugin hands the revision of a diagram to a diff tab:

```
 Plugins > Git > Compare with a Revision...      (modes: hsm, fa, inspection; when: git)
   editor -- ${input}: the tab's unsaved copy ------> hsm-git revision DOC --revision=REV
                                                        rev-parse, cat-file blob, a rename
   editor <- ${output}: the revision file ----------- (empty: not in the revision)
   editor: a diff tab "light.graphml ↔ HEAD", base = ${output}, target = ${input}
```

## The text diff tab

```
 Compare with... (a text tab)               a plugin action in a text mode, result: diff
   the saved file | a text tab | a file       ${output} = the base, UTF-8, empty = no text
             \                                 /
              v                               v
 +-----------------------------------------------------------------------------+
 | TextDiffDocument : ComparisonDocument                                       |
 |  target <- the text of the source tab       base <- its DiffOrigin          |
 |  the mode of the source tab: the highlighting of both sides                 |
 |  TextDiff = diffLines(base lines, target lines, ignoreWhitespace)           |
 +-----------------------------------------------------------------------------+
        | rows, hunks                                   | rows
        v                                               v
 +--------------------------+    +-------------------------------------------+---+
 | the change list          |    | base pane          | target pane          | r |
 | (Changes) 13-13 -> 13-14 |--->| DiffTextPane       | DiffTextPane         | u |
 |   changed 1 -> 2         |    | (CodeEditor, ro,   | fillers have no      | l |
 | Next/Previous Change     |    |  lineLabel)        | number               | e |
 +--------------------------+    +-------------------------------------------+---+
                                   one scroll for both: equal rows share a line
```

```
 text_diff.{h,cpp} (no widgets)
   lines A, B --normalise (Ignore Whitespace)--> Myers O(ND) --> equal / delete / insert runs
   a delete+insert run --pair in order while similar (>= 1/2 of the characters)--> ~ rows
   a ~ row --character diff, extended to the word bounds--> the changed ranges of each side
   rows --> hunks (runs of rows that are not =) --> the change list, the dump, the ruler
```

* The engine is the editor's own, as the diagram pairs are the library's: no library of the
  stack compares texts, and the git plugin hands over the base only, so Compare with... and the
  plugin show the same hunks. Myers is the default algorithm of `git diff`.
* The panes are `CodeEditor`s read-only: the line numbers come from `lineLabel(block)`, which
  a pane maps to the line of its own text or to nothing for a filler; the highlighting is the
  `CodeHighlighter` of the mode, the diff marks are `ExtraSelection`s under the find marks.
* `ComparisonDocument` holds what both diff tabs share — the origins, `setSides`, the rows of
  the change list, the current row — so the window's Compare, Refresh, plugin result and
  change list code is one path; Geometry stays on `DiffDocument`, Ignore Whitespace goes on
  `TextDiffDocument`.
* No tabs inside a tab: one comparison is one tab, the Changes dock is its navigator. A
  repository change set (all the staged files) would list files and their hunks in the same
  dock over one page.

## Text tabs

```
 File > New > Text file > <mode>       Open: the extension -> the mode (else text)
            |                                      |
            v                                      v
 +--------------------------------------------------------------------------+
 | TextDocument: QTextDocument (UTF-8), mode, file path                     |
 |  QTextDocument::undoCommandAdded -> a proxy step on its QUndoStack       |
 +--------------------------------------------------------------------------+
            | rw                                     | read-only Markdown
            v                                        v
 +----------------------------------+     +-------------------------------+
 | CodeEditor: QPlainTextEdit, the  |     | MarkdownView: the rendered    |
 | line numbers, CodeHighlighter by |     | document, the formulas and    |
 | the language or the Markdown     |     | the SVG images (MARKDOWN.md)  |
 +----------------------------------+     +-------------------------------+
   a JSON tab: the error bar under the editor (JSON, below)
```

* File > Open shows first the files of the active tab's mode - the graphs for a diagram or a
  diff, Markdown, the plain texts, a language's files (one filter per language), a text
  diff's language - in the folder of the active tab's file (`EDIT-MODE-13`,
  `OpenFileDialog::filterFor`, `CyberiadaSMEditorWindow::openFileMode`).
* The proxy step lets the window's Undo and Redo, bound to the `QUndoGroup`, drive the text's own
  undo, and the stack's clean state gives the `*` of the title.
* Save writes the text as it is, in UTF-8; Save As proposes the mode's first extension.
* A text tab shows the Text toolbar in the place of the element tools and hides the Diagram
  toolbar (`EDIT-MD-1`): Go to Line; Fill Paragraph in a Markdown and a Plain text tab; in a
  Markdown tab Insert Image, Insert Diagram, Insert Link, Insert Formula and Update Diagram
  Images. A Markdown
  and a Plain text source fill their paragraphs to the text width, by Edit > Fill Paragraph
  and as they are typed (`EDIT-MD-18..23`, `docs/MARKDOWN.md`, Fill). Every text tab indents:
  Return puts the new line at its place, Tab moves a line there, by the rules of its language
  or the prefix of a paragraph, a code block of Markdown by the language of its tag, Return in
  a Markdown list item starting the next item (`EDIT-INDENT-1..11`, `docs/INDENT.md`). View > Preview puts the rendered page beside the source of a
  writable Markdown tab (`EDIT-MD-11`). The tools are `docs/MARKDOWN.md`, Tools.
* A `CodeEditor` (a text tab, a side of a text diff tab) draws in the text editor font of the
  Preferences, `FontManager::editorFont()`, and follows its change (`EDIT-MODE-27`); the
  diagram font is another one. Its cursor is a line or a block over the character, as the
  Preferences choose (`EDIT-MODE-29`); its long lines scroll or wrap at the width with a sign at
  the end of each continued row (`EDIT-MODE-30`, View > Wrap Long Lines), a text diff side
  always scrolling. Under the text a mode line (`EDIT-MODE-31`, View > Mode Line) tells the
  state, the name, the `(line,column)` of the cursor, the mode, the fill switch of a Markdown
  and a Plain text tab and the size of a selection; a text diff side has none.
* File > Export of a Markdown tab saves the rendered text as a PDF (`MARKDOWN.md`, PDF); the
  other text tabs have nothing to export.
* The link targets of a Markdown tab open by Ctrl+click (`EDIT-MODE-28`). The highlighter
  underlines them and keeps each in its format (`anchorHref`); the editor knows no Markdown,
  only the format under the pointer:

```
 CodeHighlighter (setOpenLinks)   the target: link color + underline + anchorHref
 CodeEditor                       Ctrl over a target: hand, tooltip; Ctrl+click: linkActivated
 TextDocument::openLink           #anchor -> the heading's line in the source
                                  a file (markdownImagePath, the tab's directory):
                                    isDocumentFile -> openFileRequested -> the window opens it
                                    else           -> QDesktopServices::openUrl
                                  a site -> QDesktopServices::openUrl
```

## JSON

JSON is the built-in language file `syntax/json.json` (`EDIT-MODE-13`): Open, File > New > Text
file > JSON, Save As `.json`, the highlighting (the keys and the strings share the string color),
the ```` ```json ```` fences of Markdown, `input.json` of a plugin. The tab adds the check by the
language id `json` (`EDIT-MODE-26`); a read-only JSON tab shows its source, as the other
languages do:

```
 TextDocument, mode json
   m_document --contentsChange--> timer, 300 ms --> checkJson(text) --> JsonCheck {ok, position,
        |                                                               length, line, column,
        |                                                               message}
                   +-------------------------------+---------------------------+
                   v                               v                           v
            CodeEditor: a red wavy          CodeEditor margin: the      the bar under the editor:
            underline, one more extra       line number in red          "Line 3, column 7: missing
            selection beside the find                                   comma"; a click puts the
            marks                                                       cursor at the error

 json_text.h/.cpp
   JsonLexer   the tokens with their places: { } [ ] : , string number literal, or an error
   checkJson   the grammar over the tokens with a stack of the open brackets (no recursion)
```

The check is the editor's own: Qt's parser takes `"\q"`, calls a missing comma "unterminated
object", refuses a lone `42` in Qt 5 and gives the place in UTF-8 bytes.

The first error stops the check; the line and the column count the characters from 1:

| Text | Message | Underlined |
|---|---|---|
| `{"a": 1 "b": 2}` | missing comma | the token after the value |
| `[1, 2,]`, `{"a": 1,}` | trailing comma | the comma |
| `{"a" 1}` | missing colon | the token after the key |
| `{"a": }`, `[1,,2]` | missing value | the token where a value is due |
| `{a: 1}`, `{'a': 1}` | a key must be a string in double quotes | the key |
| `['a']` | a string must be in double quotes | the quote |
| `"abc` up to the line end | unterminated string | the string to its line end |
| `"\q"`, `"\u12"` | invalid escape sequence | the escape |
| a tab or another control character in a string | control character in a string | the character |
| `01`, `1.`, `.5`, `+1`, `-`, `1e` | invalid number | the number |
| `tru`, `True`, `NaN` | 'tru' is not a JSON value | the word |
| `[1}` | expected ']' | the bracket |
| `[1:2]` | unexpected ':' | the character |
| `// x`, `/* x */` | comments are not allowed in JSON | the `//` or `/*` |
| `{"a": 1` up to the end | the object is not closed | its `{` |
| `[1, 2` up to the end | the array is not closed | its `[` |
| `{} {}`, `1, 2` | extra text after the value | the token after the value |

An empty or blank text and a byte order mark at the start are no error.

## The menus

```
File                              Document
  New            > HSM diagram       Mode         > (*) HSM diagram
                   FA diagram                       ( ) HSM inspection
                   Text file   >                    ( ) FA diagram
  Open...            Plain text                     ( ) HSM diff
  ...                Markdown                       ---------------
                     C, C++,                        ( ) Plain text
                     C#, JSON,                      ( ) Markdown
                     Python                         Code > ( ) C ( ) C++ ( ) C# ( ) JSON ( ) Python
                                     Open as Table   Open as Text     (a data description)
                                     [ ] Read-only
                                     Language >  Markup >
                                     Properties...
                                     Check
                                     Reconstruct geometry   Update geometry
                                     Compare with...   [ ] Geometry   Refresh
                                     Update Diagram Images            (a Markdown tab)
Edit > Insert Image..., Insert Diagram..., Insert Link..., Insert Formula...
                                        View > [ ] Preview   (a Markdown tab)
```

* Document stands between Edit and View. Edit keeps Cut, Copy, Paste, Delete, the centring,
  Undo, Redo and Tools; Language, Markup and the two geometry actions move to Document; Edit >
  Inspector mode is gone.
* A Mode entry the tab cannot reach is disabled; Read-only is checked and disabled in an
  inspection or a diff tab; Geometry and Refresh act on a diff tab only; Check on an FA, a
  Markdown, an architecture tab and a state machine of a described platform (`docs/ARCH.md`) only; the inserts and Update Diagram Images on a Markdown tab only; Open as Table on the JSON of a data
  description, Open as Text on its table (`EDIT-DATA-9`).
* Properties... selects the Document element in the structure tree and the properties.

## Plugins

* An action's `modes` lists the modes it works in, `["hsm", "fa"]` by default, so the plugins
  written before the modes keep their place. In another tab the action is greyed out with the
  modes in the reason (`EDIT-PLUG-56`).
* In a text tab `${input}` and `${output}` are `input.<ext>`, `output.<ext>` holding the text
  (`EDIT-PLUG-57`); a `files` result opens a listed text file in a tab on a click, an
  `open` result opens it at once, in its mode (`EDIT-PLUG-65`).
* `result: "diff"` opens a diff tab with `${output}` as the base (`EDIT-PLUG-58`).
* An unknown `result` greys out that action only, as an unknown `when` token does
  (`EDIT-PLUG-59`).
* A plugin's `languages` add language modes and highlighting at the scan; the built-ins come
  first, a clash is a warning (`EDIT-PLUG-60`). The language menus are rebuilt on Rescan.

## Batch mode

| Verb, option | Does |
|---|---|
| `new-document [<mode>]` | a new untitled tab in the mode (`hsm` by default) |
| `mode <id>` | Document > Mode; `inspection` opens the inspection tab |
| `read-only on\|off` | Document > Read-only |
| `open-table`, `open-text` | Document > Open as Table, Open as Text (`docs/DATA.md`) |
| `compare <index\|title\|file>` | a diff tab: the base given, the active tab the target |
| `geometry on\|off`, `refresh` | Document > Geometry, Refresh of the active diff tab |
| `--inspect` | the command-line files open in inspection tabs |
| `--dump-tabs` | `i <title>[*] <mode>[ ro] [active]`, `implicit` in the place of `ro` for the implicit view of a program |
| `--dump` | a text tab: `== text`, a JSON one with `error:`; a diff tab: `== diff` (the pairs and their flags); a table of data: `== data` |
| `--export <file>.pdf` | a Markdown tab: the rendered PDF; another export of a text tab is a usage error |
| `insert-image`, `insert-diagram`, `insert-link`, `update-diagram-images`, `check`, `preview` | the Markdown tools (`EDIT-MD-12`) |

## Code layout

| File | Holds |
|---|---|
| `editor_document.h/.cpp` | `EditorDocument`: the mode, the flag, the title marker |
| `document_mode.h/.cpp` | the mode ids, `ModeTraits`, the extensions of the text modes |
| `cyberiadasm_editor_document.*` | the diagram tab, now an `EditorDocument` |
| `diff_document.h/.cpp` | `DiffDocument`, the base origins, the change list model |
| `text_document.h/.cpp`, `code_editor.h/.cpp` | `TextDocument`, `CodeEditor` |
| `json_text.h/.cpp`, `syntax/json.json` | the JSON lexer and check; the language |
| `smeditor_window.*`, `smeditor_window.ui` | the Document menu, File > New, the traits applied |

## Stages

1. `EditorDocument`, inspection tabs, the read-only flag, the Document menu — done: the
   menu has Mode (HSM diagram, HSM inspection), Read-only, Language, Markup, Properties...
   and the geometry actions; File > New, Check, Compare with..., Geometry and Refresh come
   with their stages.
2. The FA mode — done: Mode > FA diagram writes `type/ fa` as one undo step
   (`CyberiadaSMModel::setFA`), the tab follows the type, File > New > FA diagram marks the
   empty document until its first machine, the FA tools (`modeHasTool`, also refused by the
   batch `tool` gesture), Document > Check into Diagnostics, View > FA symbols.
3. The text tabs (Java and JavaScript leave `syntax/`) — done: `TextDocument` with its
   `CodeEditor`, the window holds `EditorDocument` tabs (`currentTab()`, `tabAt()`; the
   diagram ones stay `currentDocument()`, `documentAt()`, null for a text), the canvas
   parts go with a text tab (`showDiagramParts`), Open and File > New > Text file, the
   batch `== text` dump; the plugins wait for a diagram until stage 5.
4. The diff tabs — done: `DiffDocument` (two inspected models, scenes and views in a
   splitter, `DiffOrigin` per side, the rows), Document > Compare with... (the saved file,
   another diagram tab, a file), Geometry, Refresh, the change list in the tree dock, the
   added/removed/changed run marks, the batch `compare`/`geometry`/`refresh` and the
   `== diff` dump; a plugin run as a base comes with stage 5.
5. The plugin `modes`, the text input, `result: "diff"`, the plugin `languages` — done: the
   plugin bookkeeping in `EditorDocument` (the run, the session values, the git fact), the
   mode gate before the `when` tokens, `input.<ext>`/`output.<ext>` and the text lock, the
   `diff` result opening or refreshing a diff tab (`DiffOrigin::originPlugin`), an unknown
   result or mode as a warning, `CodeStyle::setPluginLanguages` with the language menus
   rebuilt on `languagesChanged`, the `files` links and the line links of a text tab.
6. The git plugin: Compare with a Revision... — done in cybersphere-git-plugin: `hsm-git
   revision` writes the base, `modes` on every git action, its text diff hides
   `regionGeometry` without the geometry as the tab does. Superseded: the compares with a
   revision are the editor's own (`EDIT-GIT-12`, `docs/GIT.md`).
7. The text diff tab — done in the editor (0.11, `EDIT-MODE-19..25`): `text_diff` and its
   tests, `ComparisonDocument` taken out of `DiffDocument` (the window's Compare, Refresh,
   plugin result and change list one path), `TextDiffDocument` with its `DiffTextPane`s and
   `OverviewRuler`, Compare with... on a text tab, Next and Previous Change (also in an HSM
   diff tab), Ignore Whitespace, the batch verbs and `== text diff`; a diff tab now reaches no
   entry of Document > Mode; `EDIT-PLUG-58` in the text modes: a `diff` action may list any
   mode but `diff` and `text-diff`, its base read as UTF-8 in a text tab. The git plugin
   compares texts with it (cybersphere-git-plugin).
8. The JSON language file — done: `syntax/json.json`, `.json` in Open, New and Save As.
9. The JSON check — done: `json_text.*` (lexer, `checkJson`), the underline among the find
   marks, the margin number and the bar of `CodeEditor` (a bottom viewport margin), the
   `error:` dump line (`EDIT-MODE-26`).

## Decisions of 0.1

* The mode and the flag belong to a tab; inspection stops being an application mode.
* Inspection is a mode of its own, not a read-only HSM: it changes how the document is read.
* The inspection and the diff open tabs of their own; the source tab is never changed.
* FA is the meta `type/ fa`, not a view: the file says what it is.
* A language is a mode; the language files are the one list of the languages.
* The diff is computed by the editor; a plugin only supplies the base, so the git plugin and
  `Compare with...` show the same pairs.

## Decisions of 0.2

* A new language comes with a plugin (`languages`), not with a rebuild; the built-in ones stay
  compiled in and are never replaced.

## Decisions of 0.11

* A text comparison is a tab of its own mode, `text-diff`, beside the HSM `diff`: read-only
  always, no new flag and no tabs inside a tab.
* Two columns only, the base on the left; the equal lines aligned by filler rows.
* The line diff is the editor's (Myers, as `git diff`); the plugins supply the base text only.
* One comparison per file; a repository change set is a later stage.

## Decisions of 0.12

* JSON is a language file, not a mode of its own: no new token or scheme color, the keys colored
  as strings; the check hangs on the built-in id `json`.
* Strict JSON only (RFC 8259); the check is the editor's own, not Qt's.
* A read-only JSON tab shows its source: no formatted or tree page. The table of a data description
  is a tab of its own (0.26).
