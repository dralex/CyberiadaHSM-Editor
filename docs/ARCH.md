# The Architecture Mode and the Project Services — Architecture

**Document version:** 0.55 (2027-01-02), `refines/` renamed `implements/`, the verb `set-implements`; 0.54 (2026-12-28), the calibration implemented (stage 9); 0.53 (2026-12-28), the same specified; 0.52 (2026-12-28), PROG-3 of an event whose pin is a port of the board; 0.51 (2026-12-25), the touch, tone and servo ports, `limitGroup`; 0.50 (2026-12-21), a board given its records by Sync Schemes... and Create Block Diagram... stored at the fit of its texts (`setRecords()` grows it as `setRun()` does); 0.49 (2026-12-21), the block diagram the default implemented (stage 8h4, stage 8h done): the implicit view, Create Architecture..., New Project and New Architecture... make one, Sync Configuration... reads the block diagram with the active level of its circuit; 0.48 (2026-12-21), Sync Schemes..., Create Circuit... and Create Block Diagram... implemented (stage 8h3): `SchemePair`, `SchemeSync`, the rows of a read-only tab refused, the pin of a device on any port its block variant leaves out, a new block at the nearest free place of the grid; 0.47 (2026-12-21), the circuit refining a block diagram implemented (stage 8h2): `ArchRefinement`, the records drawn through the owner, ARCH-17 and ARCH-18 in the file of their element, Open the Circuit and Open the Block Diagram, a line opening the circuit; 0.46 (2026-12-21), the block diagram drawn and edited (stage 8h1): the block variants of the definitions, the bus ports and their checks, the views of stage 8e removed with their code; 0.45 (2026-12-21), the block diagram and the circuit specified (stage 8h, `EDIT-ARCH-38..43`): two files of one system, `scheme/`, `refines/`, ARCH-17, ARCH-18, Sync Schemes..., Create Circuit..., Create Block Diagram...; the Devices and the Circuit view of stage 8e withdrawn; 0.44 (2026-12-21), the names of the programs implemented (stage 8g): the variables of the formal comments only, the files of `Init Scripts` read, the fixes named by their name; 0.43 (2026-12-20), the names of the programs (stage 8g): PROG-6 of a name declared nowhere, ProgramNames, the constants of the data written before an action of a platform plugin and kept in the program, the fixes of the findings; 0.42 (2026-12-20), the Interface dock of a program and of an architecture implemented (stage 8f, `EDIT-PROJ-16..18`): a note at the pointer tells why nothing is inserted (no status bar), a method without arguments leaves the cursor after the parentheses, a double click of a read-only tab shows the uses; 0.41 (2026-12-20), the interface of a program and of an architecture, the aliases of the events specified (stage 8f, `EDIT-PROJ-16..18`, PROG-5); 0.40 (2026-12-20), the Devices and the Circuit view implemented (stage 8e, `EDIT-ARCH-35..37`): the hidden contacts exactly, the lines of two devices joined without a board, Delete of a hidden item; 0.39 (2026-12-20), the components of a board and the ports on its pins implemented (stage 8d, `EDIT-ARCH-32..34`, `EDIT-PROJ-15`): the timers added by a double click, the settings of a built-in in the sync; 0.38 (2026-12-20), the devices and the ports, the Devices and the Circuit view specified (stage 8e, `EDIT-ARCH-35..37`), a port beside a device on one pin a warning; 0.37 (2026-12-20), a junction of two wires removed by a double click, its icon (`EDIT-ARCH-10`, `EDIT-ARCH-21`); 0.36 (2026-12-20), the components of a board, gray until they are added, and the ports on its pins specified (stage 8d, `EDIT-ARCH-32..34`); 0.35 (2026-12-20), the boards of New Architecture and New Project limited to the one of the platform chosen (`EDIT-ARCH-1`, `EDIT-PROJ-4`); 0.34 (2026-12-20), the timers of a board, synced both ways, implemented (stage 8c); 0.33 (2026-12-20), the same specified; 0.32 (2026-12-19), the modules as objects (hsm-to-c D38), the `software` parts out of the implicit view and of PROG-4; 0.31 (2026-12-19), PROG-3 an error as hsm-to-c D37: the events typed in listed in `events/`; 0.30 (2026-12-18), stage 8b, the data updated from the ontology, done; 0.29 (2026-12-18), the button of a new architecture on the main toolbar (`EDIT-UI-10`); 0.28 (2026-12-18), the black preview of the gestures (`EDIT-ARCH-30`); 0.27
(2026-12-18), the alias of a port drawn after its name; the platforms of New Architecture and
New Project with their boards, `(none)`, a board choosing its platform, a line when none is described (`EDIT-ARCH-1`,
`EDIT-ARCH-4`, `EDIT-PROJ-4`); 0.26 (2026-12-17), the end segments of a wire dragged, the blocks resized, Route Again, the fit of
the lone port names and of the parameters (`EDIT-ARCH-28`, `EDIT-ARCH-29`); 0.25 (2026-12-17), stage 8, the frames of the quantities, done; 0.24 (2026-12-17), the stages 9 to 11 proposed; 0.23 (2026-12-17), stage 7f, the Records tab with the plots, done; 0.22 (2026-12-17), stage 7e, the recordings, done; 0.21 (2026-12-17), stage 7d, the table of a data description, done; 0.20 (2026-12-17), stage 7c, the sync with the active level of the wiring, done;
0.19 (2026-12-17), stage 7 specified: the data model and its two tabs, the
sync with the active level found in the wiring, the recorder, the Records tab with the plots; the
stages 8 and 9 joined to it; 0.18 (2026-12-16), the board pin behind the parts in series, the renamed
boundary ports followed by the outer diagrams (`EDIT-ARCH-26`), the wires of two nets never drawn
as joined (`EDIT-ARCH-27`); 0.17 (2026-12-16), stage 6e, the implicit view and Create Architecture, done;
0.16 (2026-12-16), stage 6d, the checks, done; 0.15 (2026-12-16), stages 6b and 6c, the platforms
and the execution context, done; 0.14 (2026-12-16), stage 6 specified: `PlatformCatalog` with the project HAL,
`ExecutionContext`, the checks with their rules, the implicit view of any program; 0.13
(2026-12-15), the comment links edited (`EDIT-ARCH-25`); 0.12
(2026-12-15), the snap of the gestures and the ends of a wire moved
(`EDIT-ARCH-23`, `EDIT-ARCH-24`); 0.11 (2026-12-15), the speed of the routing (`EDIT-ARCH-22`); 0.10
(2026-12-15), stage 5, the project, done; 0.9 (2026-12-15), stage 5
specified: `ProjectModel`, `ProjectService`, the dock, New Project; 0.8 (2026-12-15), stage 4d, the sub-architectures, done; 0.7 (2026-12-15), stage 4d, the sub-architectures: the `system` blocks and
the boundary ports, the link icons, the level of a diagram, specified; 0.6 (2026-12-15), stage 4c, the tools, the drags, Rename, New
Architecture and the Properties, done; 0.5 (2026-12-15), stage 4b, `ArchEditor` and the batch
verbs, done; 0.4
(2026-12-15), stage 4, the editing, specified: `ArchEditor`, the verbs, the tools, the drags, the
properties; 0.3 (2026-12-14), stage 3, the read-only `arch` mode, done: the blocks
fitted to their texts, the wires routed round them (`ArchRouter`), the notes grown to their
text; 0.2 (2026-12-14), stage 2, the element library (ElementLibrary), done; the name, the
platform and the instances in the metainformation Properties, not on the canvas; 0.1
(2026-12-13), specified (stage 0); stage 1, the libraries, done (2026-12-14).

The requirements are `EDIT-PROJ`, `EDIT-ARCH` and `EDIT-DATA` in `EDITOR-SPEC.md` (§4.22-4.24).
The formats are the architecture dialect (cyberiadaml-compat-tests `docs/ARCH-extension.md`),
the element library ([ELEMENTS.md](ELEMENTS.md)) and the data description
([DATA.md](DATA.md)); the vision and the interface are in [PROJECT.md](PROJECT.md). This
document is the developer's side: the classes, the data flow, the input and the stages.

```
CyberiadaSMEditorWindow                                                            GLOBAL
 | Project menu (Alt+P), Project dock, Records tab, Record Measurements...
 |
 +-- ProjectService            the project of the active tab's file (one at a time)
 |     ProjectModel            CYBERIADA.md: the nearest up the tree, the entries by role (md4c)
 |     ElementLibrary          elements/ on the search path (ELEMENTS.md), the symbols, i18n
 |     ArchReferences          the architectures the elements refer to: their boundary ports, level
 |     PlatformCatalog         the platform descriptions + the project HAL: boards, modules, drivers
 |     DataModel               data.json (DATA.md): quantities, code, stores
 |     ExecutionContext        per program: the built-ins + the instances (computed, not stored)
 |     Checks                  no GUI: the project, ARCH-1..18, PROG-1..6 -> findings
 |     SyncEngine              architecture + data -> the rows of the program changes
 |     Recorder                a plugin session (`line`) -> RecordStore (csv; sqlite, cybersphere later)
 |
 +-- CyberiadaSMEditorDocument  mode arch                                          PER TAB
 |     CyberiadaSMModel over Cyberiada::Document (gFormat ...-Architecture-1.0)
 |     scene: ElementItem, PortItem, JunctionItem, WireItem, LevelItem; the comments as now
 +-- DataDocument               mode data: the table of a data description; a second view of the
 |                              TextDocument of its file (the text, the undo, the save)
 +-- RecordDocument             mode record (read-only): the bar, the rows table
 +-- RecordsDocument            mode records (no file, one a project): RecordList and the plot
```

The architecture reuses the HSM stack: one model, one scene, the snapshot undo, the geometry
precision, the comments and their links, the dump and the polygon. What differs is the kind of
the document, its items, its tools and its checks.

## The library side

The editor reads and writes an architecture only through libcyberiadamlpp, described in its
`docs/API.md` (Architecture documents) over the C model of libcyberiadaml (`docs/API.md`) and
the EXT-ARCH profile of compat-tests (testing spec §2.10). What it uses:

| Dialect | libcyberiadamlpp | Like |
|---|---|---|
| the document (`gFormat`), `CGML_META` `name/`, `platform/` | `Document` with `is_architecture()`, opened with `architecture = true`; its implicit root `Architecture` holds the rest | the SM document |
| element (`node`, `dName` = id, the body) | `ArchElement : ElementCollection` (`Element` is the base class of the library): the name = the id, the ordered `Records` (`type/` first, `name/` the title, `run/`, `architecture/`), the rect, the ports | `State` |
| port (`dVertex port` in the element's subgraph) | `Port : Vertex`: the name, a point on the parent's border | `ConnectionPoint` |
| junction (`dVertex junction`) | `Junction : Vertex`: a point | `ChoicePseudostate` |
| connection (`edge`, `label/`) | `Connection`: the source and the target (a port or a junction), the label, the polyline, the end points | `Transition` |
| level (`level/`, `time/`) | `Level : ElementCollection`: the kind, the time scale, the rect | `State` |
| the comments, the comment links | as now | |

* The format rules (ARCH-1..8) are checked by the library under the strict flag, as EXT-FA
  (`check_arch()`, `ArchException`). The rules that need the element library or a platform
  (ARCH-9..16) are the editor's Checks.
* The editor opens every file with `architecture = true`; the other readers of the stack
  (hsm-to-c, hsmd, fa-dispatcher) leave it out and refuse an architecture.
* The diff of the git compare takes architectures (`CYBERIADA_DIFF_FLAG_RECORDS`); the
  libraries make no layout for them, the editor places a port without a point from its
  definition.
* The library keeps the body of an element as the ordered `name/ value` records; the editor
  types them from the definition.

## The mode `arch`

| Mode | Id | Page | Element tools | Side docks | Marker |
|---|---|---|---|---|---|
| Architecture (a circuit) | `arch` | canvas | Select, Pan, Zoom, Wire, Junction, Power, Ground, Level, Comment, the elements | tree, properties | `[arch]` |
| a block diagram (`scheme/ block`) | `arch` | canvas | Select, Pan, Zoom, Wire, Level, Comment, the boards, the devices, the named `pin`, the computer, System | tree, properties | `[arch, block]` |
| the implicit view | `arch` + read-only | canvas | Select, Pan, Zoom | tree, properties (read-only) | `[arch, implicit]` |
| Record | `record` | the record view | the toolbar hidden | none | `[record]` |

* A `.graphml` of the architecture `gFormat` opens in `arch`. Document > Mode offers no
  switch to HSM or FA: the kinds of the documents differ.
* File > New > Architecture... asks for the platform (a list of the PlatformCatalog, another one
  may be typed) and places its board; no platform: an architecture of other systems (Sub-architectures).
* The root is not drawn as a state machine: no border and no title. The canvas is the HSM
  canvas (the grid, the snap); nothing is painted on it but the items.
* The document's name and platform are its metainformation (`CGML_META`), a node of the tree
  with its Properties, as in HSM (`EDIT-META-1..4`). From stage 6 these Properties show the
  *Execution context*, read-only: the built-ins and the instances with their types, pins,
  events and methods (ExecutionContext).

## The items

```
 ┌ ok · Кнопка запуска игры ┐   ┌──────────────── uno · Arduino Uno R3 ─────────────────┐
 │        ─o o─             ●1──●D7 D6 D5 ...                         ▣ run game.graphml │
 │                          ●2─┐│ [LED D13] [USB serial] [ADC]                           │
 └──────────────────────────┘  ││ A0 A1 A2 ... 5V GND ...                                │
                               │└────────────────────────────●────────────────────────┘
                               └── ⏚                          GND
   ElementItem: the id and the title, the symbol, the parameters with `show`, the ports
   PortItem:    a dot on the border, its name; a board pin with no wire is dimmed
   WireItem:    orthogonal segments; a junction is a black dot; ⏚ and +5V as symbols
```

| Item | Draws | Built from |
|---|---|---|
| `ElementItem` (like `StateItem`) | the block: the id and the title on top, the symbol inside, the `show` parameters; a board: the headers, the internal hardware as small blocks, the `▣ run` chip | the element + its definition |
| `PortItem` (like the connection points) | a dot on the border with the port name; the number of a board pin in the tooltip | a stored port; a virtual one (placed by `side` and order) is drawn by its `ElementItem` until an edit stores it |
| `JunctionItem` | a black dot over the wires | a junction |
| `WireItem` (like `TransitionItem`, no arrow) | the orthogonal polyline, the label; a data link dashed with an arrow from the sender | a connection |
| `LevelItem` | a band titled with its kind and time scale (`scenario · 10 ms`) | a level |

* An element of an unknown type is a dashed block with `?` and a finding (ARCH-9).
* A port is stored only when it is wired, moved or linked by a comment; a virtual `PortItem`
  becomes stored by the edit that does it, and is dropped by the edit that takes its last wire when
  it is neither moved nor linked.
* `power` and `ground` are drawn as their symbols only; their nets join by name.

**Drawing** (stage 3). The file is drawn as it is; what it leaves out is placed for the display
only, the document unchanged:

```
 ┌ R1 · Resistor ──────────┐  the title band: id · title (name/, else the definition's title);
 │ R 22 kOhm               │    the id alone when both do not fit
 │     ┌─────────────┐     │  the `show` parameters: the stored value, else the default (grey);
 ●1────┤  ─┤▭▭▭├─  ├────2● │    under the block when they do not fit in it with the symbol
 │     └─────────────┘     │  the symbol: the largest square under the band and the lines, centred on
                                the line of the lone side ports, beside their names
 └─────────────────────────┘  one port on a side: a line from the symbol's side to the port,
                                broken off under the title
                              a port: a dot on the border, its name inside: below its lead, else
                                above it under the band, else none; beside the dot on a side of
                                several ports
 ┌ uno · Arduino Uno R3 ─────────────────────────────────────┐
 │ D0 D1 D2 ...                  a header: its pins on its side, labelled inside; unused grey │
 ●USB  [LED] [USB serial] [ADC]   ▣ run main.graphml           the internal blocks, the chip │
 │ A0 ... A5   IOREF ... VIN                                                               │
 └───────────────────────────────────────────────────────────┘
```

* A port with an `alias` (ELEMENTS.md) is labelled `A4 / SDA`, in its tooltip and the Properties
  too; the block makes room for the longer label. The files, the wires and the verbs keep `A4`.

| Left out of the file | Drawn |
|---|---|
| the rect of an element | a block of the default size (a board: sized by its headers) in a row under the drawn items |
| the point of a port | evenly on its side (`side`; a board: the side of its header) in the order of the ports of that side: `length · (i + 1) / (n + 1)`; a device's left and right sides below its title band when at least 12 px of the side are left; a board pin outside every header is not drawn |
| a stored point off the border | the nearest border point |
| the polyline of a connection | routed round the blocks (below); one bend when there is no way: horizontal first from a port on the left or right side or from a junction, vertical first from the top or the bottom |
| a definition (unknown type) | a dashed block, `?` in place of the symbol, its stored ports at their points (without one: the border point nearest the centre) |

**The fit.** A block of a document without full geometry (`geometry/ full` absent) is drawn no
smaller than its texts need at the fonts of the canvas, the file keeping its rect until an edit
stores the drawn one. A full-geometry document carries exact sizes (the editor stores them on
save, and `normalize-geometry` migrates an older file): its blocks are drawn at the stored size,
the texts fitting in, so the host fonts move nothing and the drawing reproduces across toolchains.
The fit below is how the drawn size is computed — on the canvas for a non-full file, at save or
`normalize-geometry` for a full one:

```
 file 70x40   ┌──────┐            drawn 92x61 ┌───────────────┐   no smaller than:
 (keyGreen)   │keyGr…│   ──────►              │ keyGreen      │   the id + padding
              └──────┘                        ├───────────────┤   the name columns of the sides of
                                              ●     ─o o─     ●     several ports + the symbol (24 px
                                              └───────────────┘     or the title height, + insets)
                                                                    (rows + 1) port rows under the band

 file 120x80  ┌ led ───────┐      drawn 151x80 ┌ led ───────────┐   when the height has room for them and it
              │ color ye…  │                   │ color yellow   │   is at most 1.5 times wider: twice the
              ●──┐ ▷| ┌────●      ──────►      ●────── ▷| ──────●   wider name of the lone side ports +
              │ano└───┘thode                   │ anode  cathode │   the symbol
              └────────────┘                   └────────────────┘

 file 30x80   ┌ R2 ─┐            drawn 36x80  ┌ R2 ─┐              too narrow for `1` and `2`: in the
              │  ▭  │   ──────►               ●  ▭  ●              tooltip
              └─────┘                         └─────┘
                                               R 10 kOhm
```

* It grows round the stored centre; the stored port points are scaled with it and snapped to
  its border.
* A board is no smaller than its pin names (the bands of its sides), its title, its internal
  blocks in a row and its `▣ run` chip.
* The items after a grown one (by the file's top, then left) are pushed down or right to keep
  the file's room to it, up to two clearances; a level then grows round its centre to hold its
  content under its title.
* A block too low for the names of its lone ports, or too narrow (under two thirds of the width they
  need), leaves them to the tooltip and does not grow for them: a compact diagram stays compact. A
  resize meets the same two forms: it stops at the one with the names, then goes on to the compact one.
* The size a block is drawn with does not change once it is stored.
* The parameter lines a block has no room for go under it, or above it when its bottom has ports, then to the right
  of a port on its top. They are inside only when they end left of the line to that port.
* A grown block or its text pushes the next item right or down, keeping the room the file had
  between them (their texts included, up to two clearances); a text running into the next item
  keeps one clearance from it. An item stored at its drawn place is not pushed again.
* A two-sided device of no stored port point is drawn mirrored when its wires are shorter so
  (the symbol mirrored with it).
* A note grows down to the end of its name and body wrapped at its width, its top as the file's.

**The routes.** `ArchRouter` (`arch_router.h`, no GUI) routes the wires of no stored polyline in
the order of the file:

```
  ┌───┐ a stub out of the port: a clearance (12), or half the way to a facing block less a track
  │ A ●──┐
  └───┘  │  Dijkstra over the lines of the block margins, the stubs and the tracks beside the
         │  wires of the other nets (8): a run costs its length, + 40 a bend, + 20 a unit along
         └────────────┐  another net or nearer than 4 to it, + 200 a touch of another net at a bend
                ┌───┐ │  or an end, + 4 a unit in a margin; no run crosses a block, a text outside a
                │ B ●─┘  block or a level title
                └───┘    into the target across its side; a dot where the routes of a net branch
```

* Two nets may only cross, each going straight on: wires meeting at a bend look joined. The points
  where the wires not routed yet leave their blocks count as their bends.

* A stored polyline is kept; an end moved with its grown block brings it back into a row or a
  column. A bend its own block covers is drawn a clearance out of it, its segment with it.

**The speed of the routes.** The routing is the costly part of a drawing, and an edit builds the
layout twice: for `ArchEditor` and for the scene made again (`EDIT-ARCH-22`).

```
  ArchLayout ──blocks, ends, nets──► ArchRouter::routes ──the same input──► the routes kept
                                            │ another one
                                            ▼
                     a wire: the cost and the bar of every run of the grid, filled block by
                     block and track by track, then the search, until no better end is left
```

* The routes depend on the rects of the blocks, the ends with their sides and the nets alone, so
  the last results are kept by that input and never go stale. A text edit that keeps the sizes and
  an undo of the last edits route nothing; a move routes once.
* The order of the sums and of the ties is a part of the result: a change of it draws other routes.

* A wire ends on its port items, not on the stored end points. A data link (`usb`, `serial`) is
  dashed with an arrow at the target; the label is at its point, else the middle of the longest
  segment.
* `power` and `ground` have no border and no title band: the symbol fills the rect, the `show`
  parameter (`5 V`) beside it.
* A level is a band of its rect with a light fill, titled `name · kind · time` at its top left.
* The units are shown as stored (`22 kOhm`); the localised units come with the parameter editors
  (stage 4).
* Read-only (stage 3): the items are selectable, not movable; a selected port, wire or
  junction highlights its net; a board pin's tooltip gives its number, capabilities and net;
  a double click on `▣ run` or on an element with `architecture/` opens the file; View > Compact
  pins hides the unused board pins in place.

## Sub-architectures

One document is one architecture. An element of the type `system` stands for another document;
the blocks are opened by their icons.

```
 lab-arch.graphml                                        instrument-arch.graphml   level/ scenario
 ┌ left · Left instrument      [A]┐                       ┌ uno · Arduino Uno R3 ───────────────┐
 │                                │                       ● A1    [P] run instrument.graphml    ● USB
 │ scenario · 10 ms           usb ●───● pc1               └──────────────────────────────────────┘ │
 └────────────────────────────────┘                        R1, R2 ...                        usb ▷─┘
      ▲            │                                                                        type/ boundary
      │            └─ [A] a click opens the document             [P] a click opens the program
      └── ArchReferences: instrument-arch.graphml as saved ──► its boundary ports, level, title
```

* **Boundary ports.** The ports of a `system` block are the `boundary` elements of its document, in
  the order of the file: the name is the id, the title is `name/`. The kind is that of the inner
  net: `usb` or `serial` when it has such a port, else `ground`, `power` (its voltage), `pin`,
  else `any`. The side is that of the boundary element in its document: the left half is the left
  side, the right half the right one.
* **The nets.** `ground` and `power` join the nets of one document by name; those of a `system`
  block join by its wires only, as each system has its own supply.
* **The level.** `level/` and `time/` of the metainformation name the level of the whole diagram
  (edited there, instead of the bands: `new-level` is refused beside it). The outer block shows it.
* `architecture/` on another element (a computer, a board) is a link: the icon, no ports.
* `ArchReferences` (`arch_reference.h`, no GUI) reads the documents from the disk, cached by path
  and time of change:

  | The reference | The block |
  |---|---|
  | read | the ports, the level; the document's name as the title when the element has no `name/` |
  | none, no such file, not readable, not an architecture, a cycle, the holding document not saved yet | the stored ports only, down the left side; the icon dimmed, the reason in its tooltip and the findings (ARCH-16) |

  A document changed on the disk is read again when the tab is activated or edited, or the window
  is; the unsaved edits of another tab are not seen until it is saved. The inner documents are
  read with the element library of the open one (its project's `elements/` first).
* A boundary port in its own document takes the kind of its net too: wired to a USB connector, it
  refuses a pin (ARCH-10).
* **A renamed boundary port** (`EDIT-ARCH-26`). The outer diagrams store the port by its name, so a
  save of the inner document offers to rename it there too:

  ```
   ArchEditor::renameElement ─► the model notes usb -> link     (an undo keeps the note)
   save ─► the file before it and the document compared ─► the names gone and found again by the notes
        ─► the open tabs and the architectures of the project that store them ─► asked ─► renamed:
             a tab         one undo step; saved too when it had no other edits
             a closed file edited and saved; the batch mode renames without asking and says so
  ```

  Two ports that exchanged their names are not told from no change: ARCH-16 cannot see it either.

**The link icons.**

```
   program        architecture       a title band:   ┌ pc1 · Computer         [A]┐
   ┌────────┐     ┌────────┐         a board:        │ ...   ([P] run main.graphml) │
   │ ■ → ●  │     │ ■──┐   │         images/sm-root.svg, images/arch-root.svg: one frame,
   │ └──←   │     │    └──□│         the states and transitions or the blocks and wires in it
   └────────┘     └────────┘
```

* `run/` has the program icon (on a board in the chip of the program, else in the title band),
  `architecture/` the architecture icon at the right end of the title band.
* A press and a release in place on an icon with the Select tool opens the file; a drag from it
  moves the block. The cursor over it is a hand, the tooltip names the file. It works in a
  read-only tab too.
* The double click stays: on the chip, or on the body of a block with a link; on the title band
  it renames.
* The architecture icon marks the architectures everywhere the program icon marks the machines:
  the root of the tree; its page (`document-new-arch`) is File > New > Architecture... and its button
  on the main toolbar (`EDIT-UI-10`).
* A junction has its own icon in the tree and the Properties (`images/junction.svg`): the dot over its
  wires, as on the button of its tool.

## Input

| Gesture | Effect |
|---|---|
| an element tool, a click | places the element at the point, the id proposed from the type (`button1`) and selected for editing |
| the Wire tool: press on a port or a junction, clicks for the bends, a click on a port, a junction or a wire | a connection; a click on the block it starts from is no bend; each segment is horizontal or vertical (the longer axis of the move); ending on a wire makes a junction there; Esc cancels; a port of a kind that cannot be wired (ARCH-10) refuses the end, the reason in the tooltip |
| the Junction tool, a click on a wire | places a junction there and breaks the wire into two connections meeting at it |
| drag a junction | moves it; its wires re-route their end segments |
| a double click on a junction | of two wires: removed, the two joined into one; of fewer or more nothing changes, the reason in the tooltip |
| drag an element | moves it with its ports; the wires keep their ends and re-route their end segments to stay orthogonal; dropped into a level band it becomes its child, out of the bands the root's |
| drag a comment | as an element, into or out of a band |
| drag a level by its title | moves the band with its content |
| drag a port | slides along the border of its element (as `EDIT-NODE-14`) |
| a wire alone selected, drag a handle at its end | moves the end onto another port, a junction or another wire (a junction made there); anywhere else nothing changes |
| a comment link selected, drag a handle at its end | as in HSM (`EDIT-EDGE-20`): slides along the border, onto another element, port, junction, level or wire it links there; nothing under the handle moves |
| drag a wire segment | moves it across itself; the neighbouring segments stretch, the route stored with its ends; an end segment leaves a stub out of its port, or turns at its junction |
| drag the right or the bottom border of a block, a level or a comment, or the corner between them | resizes it, the top left corner kept; a port or a link icon there takes the press |
| Route Again, a wire selected | its stored bends dropped, the wire routed |
| a press and a release in place | selects only (the start-drag distance): the port under the cursor, not the wires ending on it |
| select a port, a wire or a junction | highlights the whole net |
| hover a board pin | the number, the capabilities, the net |
| Delete | an element with its wires; a comment link, never its comment; a wire (its junctions stay); a junction of two wires joins them into one, a junction of more wires is removed with them |
| F2, the properties | renames the id: a formal name unique in the document (ARCH-4) |
| a click on a link icon; a double click on the run chip or on the body of an element with `architecture/` | opens the file |
| the Level tool, a drag | a band across the drawn items holding the root content its centres are in; the kind the first of planning (1 s), scenario (10 ms), reaction (1 ms) the document has not, else `level` (10 ms); kind, time and name edited in the Properties |
| F2, a double click on the title band | Rename: the id in a dialog, refused with the reason (ARCH-4) and asked again; a level: its name |
| Esc | drops the gesture in progress (a wire, a band), then the tool for Select |
| Copy, Cut, Paste | off: a state machine would take the elements (the batch refuses them, exit 4) |

**The ends of a wire** (`EDIT-ARCH-24`). The handles are drawn over the ports and take the press
before them, so a port slides when no wire on it is selected:

```
   a wire selected        a handle dragged         released on a port or a junction
  ┌─────┐   ┌────┐       ┌─────┐   ┌────┐         ┌─────┐   ┌────┐
  │  D2 ■───■ 1  │       │  D2 ●╌┐ ■ 1  │         │  D2 ●   ■ 1  │   the same wire, routed again;
  │  D3 ●   └────┘       │  D3 ◎╌┘ └────┘         │  D3 ■───┘────┘   elsewhere: nothing
  └─────┘                └─────┘  the port found  └─────┘
```

**The end segments** (`EDIT-ARCH-9`). The end keeps its place: a port gives a stub of a clearance (at
most half of the segment) on its outer side, a junction none:

```
 ┌ R3 ───┐                  ┌ R3 ───┐                       ┌───┐        ┌───┐        ┌───┐        ┌───┐
 ●1     2●                  ●1     2●─┐                     │   ●────────● B │  ──►   │   ●─┐    ┌─●   │
 ═══╤════╛     dragged      └───────┘ │                     └───┘        └───┘        └───┘ └────┘ └───┘
    │          down  ──►      ┌───────┘                     a straight wire: a stub at both ends
    ● D4                      ● D4
```

Dragged back into line with its neighbour the segment joins it and the bends between them are dropped.

**The resize** (`EDIT-ARCH-28`). The zone is 7 px on both sides of the border, as of a state; a wire
over the border, a port and a link icon take the press, the title of a band before the band above it:

```
 ┌───────────────┐            ┌──────────────────┐
 │               ║ ↔          │                  ┊
 ●       R       ●            ●        R         ┊●──┐  a port moves with its side, its distance from the
 │               ║            │                  ┊   │  top left corner kept; a bend the block would cover
 └═══════════════╝ ⤡          └┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┈┘   │  goes a clearance out, the others stay
        ↕                      the preview, dashed
```

**The snap** (`EDIT-ARCH-23`), with Snap on and `Alt` not held:

| Gesture | On the grid |
|---|---|
| an element, a comment, a level: placed, dragged | its top left corner |
| a power or ground symbol | its port |
| a port dragged | its place along its side |
| a junction dragged | its point |
| the Junction tool, a wire ended on a wire | the place along the segment of the wire |
| the bends of the Wire tool | the coordinate that is free |
| a segment dragged | the coordinate that is free: the nearest of the grid lines and the lines of the segments it would join; with Snap off these lines alone, within 3 px |
| a border or a corner dragged | the right and the bottom side; at the least size the next line past it |
| the Level tool | the top and the bottom of the band |

When a neighbour drawn larger than its stored rect would push the snapped item, the drawn rects of the
neighbours are stored with it. Dropped onto the parameter lines under another block, an item goes on
to the next grid line past them.

The gestures are the scene's (`cyberiadasm_editor_scene_arch.cpp`): applied through `ArchEditor` at
the release with a dashed preview meanwhile, black and 2 px wide at any zoom (`EDIT-ARCH-30`), a
refusal shown at the cursor and logged; the batch replays them by its gesture verbs (`tool`,
`press`, `drag`, `release`, `click`, `key`).

Every edit is one undo step (the document snapshot, as in HSM).

## The properties

```
┌ Properties ─────────────────────────────────┐
│ ok · button              elements/button.json│
│ Id         [ok                   ]           │
│ Title      [Кнопка запуска игры  ]           │
│ ─ Parameters                                 │
│ (none)                                       │
│ ─ Ports                                      │
│ 1   → uno.D7  (pin 7)                        │
│ 2   → ⏚                                      │
│ ─ In the programs                            │
│ game.graphml   ok  type/ button  pin/ 7      │
│ ─ Findings                                   │
└──────────────────────────────────────────────┘
```

* A parameter is edited by its definition: a number with its unit, an SI prefix allowed
  (`22 kOhm`, normalized), a choice list (its first entry none: the default), a text; the row
  of an unset required one is marked `(required)`, of a default `(default)` with the default
  shown. Only the set values are stored (ARCH-extension 4.1).
* Edited (stage 4c): the ID of an element (Rename), Title, the parameters and the built-in
  settings, Run of a board, the Name, Kind and Time of a level, the Source and the Target of a wire
  (`uno.D7` or a junction), the Rect of an element and a level as drawn, round its centre
  (`EDIT-ARCH-28`); a text row is applied when its line is left, a choice when chosen, each one `ArchEditor` edit; a refusal shows the reason at
  the cursor and puts the row back. The other rows are read-only.
* A comment and the metainformation have their rows of HSM, edited as there; the rect of a comment
  goes by the rules of `move`, and a note is laid out again after its text. The Subject Target
  lists the elements, the stored ports (`uno.D7`), the junctions, the levels and the connections
  (`EDIT-ARCH-25`).
* A board shows its built-in settings (`serial.baud`) and the `run` file chooser.
* *In the programs* is the instance the sync writes, with the events and the methods of its
  driver; the rows are read-only.
* The metainformation node: Name, Platform and the free parameters; from stage 6 the
  *Execution context* section.
* Read-only (stage 3): an element shows Type (with the file of its definition), ID, Title, the
  parameters (the stored records; the defaults of the others greyed), Run and Architecture,
  the ports with their nets, the findings of its definition; a port its element, kind, number,
  capabilities and net; a connection its source, target, label and kind (wire or data link);
  a junction its net; a level its name, kind and time.

## Opening and the nets (stage 3)

* Every `.graphml` is read with the architecture option; an architecture opens in `arch`,
  read-only until stage 4: the model refuses the edits as in an inspection (`readOnly()`),
  the creation tools are off, Save As writes a copy (the save and the reopen keep the document).
* The library converts the geometry to the Qt one (centre-relative): an element and a level
  to their parent, a port to its element, a junction to its parent; a connection's points and
  polyline are relative to its source port or junction, as a transition's to its source.
* `ArchNets` (`arch_layout.h`, no GUI) joins the ports and the junctions by the connections, then
  every `ground` port into one net and the `power` ports of one voltage (a `power` element:
  its `voltage`; a board pin: its definition) into one; a port of no connection is a net of its
  own. The selection highlight, the tooltips, the Properties and the dump read it.
* `ArchLayout` (`arch_layout.h`, no GUI) gives the drawn rect of every element and note, the
  point of every port of its definition, stored or virtual, and the drawn route of every
  connection (`ArchRouter`) with its branch dots; the items give it the sizes of their texts
  (`ArchMetrics`), and the items and the dump read it, so the batch and the GUI agree.

## Editing (stage 4)

```
 a tool, a drag, Delete, F2,       ┌ ArchEditor (arch_edit.h, no GUI) ───────────────┐
 the Properties, a batch verb ───► │ checks the edit first: a refusal changes nothing │
                                   │ and gives the reason; then one undo step:        │
                                   │ beginUndoStep, the model reset, the document     │
                                   │ changed (mlpp), endUndoStep                       │
                                   └──────────────┬───────────────────────────────────┘
                                                  ▼ modelReset
                      the scene rebuilds ArchLayout, ArchNets and the items; the edited
                      element selected again
```

* The model is no longer read-only for an architecture; the HSM verbs and tools that make
  states, transitions or pseudostates are refused in it (exit 4), as the modes other than
  `arch`.
* The first geometry edit of an element (a move, a port moved or pinned) stores its drawn rect,
  the fit and any push included, so the drawing stays as seen; a new element is stored with it.
* A stored port without a point that loses its last wire is removed with it; a port is stored
  by the wire that takes it (at no point) or by a move (at its point).
* A resize (`ArchEditor::resize`) stores the size the layout would draw (`ArchLayout::fit`), a level no
  smaller than its content; the bends of its wires are stored again as drawn. The stored ports keep
  their distances from the top left corner; on a side with ports of no stored point (the pins of a
  board) their shares of it. A band an item outgrows is grown to the right and down, its content held.
* A wire with bends stores the drawn points of its two ends (the library keeps a polyline only
  between ends of a stored geometry); a mirrored element stores all its ports then, so it stays
  mirrored.

| Operation | Verb | Rules |
|---|---|---|
| a new architecture | `new-architecture [<platform> [<board type>]]` | an untitled tab of the dialect with `platform/` in its metainformation, the board placed when given; no platform: an architecture of other systems |
| a new element | `new-element <type> <id> [<x> <y>]` | a type of the library; the id a formal name (`[A-Za-z_][A-Za-z0-9_]*`) unique in the document (ARCH-4); centred at the point, else under the drawn items at their left; the child of the level whose band holds the point |
| rename | `rename-element <id> <new id>` | the id rule; its ports, connections and comment links follow |
| the title | `set-title <id> [<text>]` | `name/`; none removes it |
| a parameter | `set-param <id> <name> [<value>]` | a parameter of the definition, or a board's `<component>.<parameter>`: a choice of its list; a number with the unit of the definition (an SI prefix allowed: `22 kOhm`) within `min`..`max`; else a text; none, or the default, removes the record; a level: `level` (a formal name) and `time` (seconds, `10 ms`) |
| run | `set-run <id> [<file>]` | a board: `run/` relative to the architecture; none removes it |
| the block diagram | `set-implements [<file>]` | a circuit: `implements/` relative to it, not itself; none removes it; `update-meta implements` is refused |
| the sub-architecture | `set-architecture <id> [<file>]` | `architecture/` relative to the document, not the document itself; none removes it; the wired ports stay stored, unknown when the new document has no such boundary port |
| move | `move <id> <x> <y> [<w> <h>]` (as HSM) | an element or a comment: its centre relative to its parent, the size kept or given, no smaller than it is drawn at (its stored ports as after a resize); the stored polylines keep their source end and come back into a row or a column at the other; a junction: its point |
| a port | `move-port <id>.<port> <x> <y>` | relative to the element's centre: the nearest point of its border; the port stored |
| a wire | `new-wire <end> <end> [via <x>,<y> ...]` | an end: `<id>.<port>`, a junction, or `<x>,<y>` on a drawn wire (a junction made there); two compatible kinds (ARCH-10), two different ends; the via points (absolute, each segment horizontal or vertical) become its polyline, else it is routed |
| an end of a wire | `rewire <wire> source\|target <end>` | the end as of `new-wire`, by the same rules; the wire keeps its id, label and links and is routed again, its stored bends and label place dropped; the port it left is removed when it has no point, no other wire and no comment link |
| the route of a wire | `route <wire>` | the stored bends and the label place dropped, the wire routed; a wire of no stored bends is refused |
| the geometry | `normalize-geometry` | every block fit to its texts and its drawn geometry stored (the sizes and the ports), so a hand-authored file is migrated to full geometry (`geometry/ full`) in one step and reproduces across toolchains |
| a junction | `new-junction <x>,<y>` | on a drawn wire (within 4 px): the junction there, the wire broken into two at it |
| a level | `new-level <kind> <time> <y> <height> [<name>]` | a band across the drawn items (the name: the kind), not over another band; the root elements, junctions and comments whose drawn centres it holds become its children, the band grown to hold them and its title |
| delete | `delete <id>` (as HSM) | an element: with its ports, wires and comment links; a wire: its junctions stay; a junction of two wires: joined into one (the first keeps its id, label and links), of more: removed with them; a level: its content kept, moved to the root; the metainformation and a port: refused |
| comments | `new-comment`, `update-comment`, the subjects (as HSM) | the root or a level the parent; a subject: an element, a stored port, a junction, a level or a connection |

The tools (the left toolbar of `arch`, instead of the HSM ones):

```
 ┌───────────┐
 │ ↖ Select  │  Pan, Zoom as in HSM
 │ ─ Wire    │  click a port or a junction, click the bends, click a port, a junction or a wire
 │ ● Junction│  click a wire
 │ ▭ Level   │  drag the band
 │ ▤ Comment │  click
 ├───────────┤
 │ ▦ [A]     │  the board of the platform; system: asks for its document
 │ ⏚ ┬ ▷ ⊐   │  ground, power, pin, boundary
 │ ─o o─ ▶|  │  the types the platform drives and those of the document (their symbols)
 │ ▾ More... │  the whole library, with a search
 └───────────┘
```

* Without a described platform the toolbar has every element of the library. A type taken from More...
  is in the toolbar while it is in hand, then with its first element.
* A click of an element tool places the element with the id `<type><n>` (the first free:
  `button1`), selected; the tool stays until Esc or Select.
* The System tool asks for the architecture file at the click and places the block with its
  ports as one step; Cancel places nothing. The document is saved first: the reference is relative
  to its file. A batch places the block, its file given by `set-architecture`.
* File > New > Architecture... asks for the platform (a list, another one may be typed; may be
  empty) and the board (the one of the platform, or none), the two lists as in New Project
  (PlatformCatalog).
* The Properties edit the id (Rename), the title, the parameters by their definition (a choice
  list; a number with its unit; a text), Run of a board, Architecture, a level's name, kind and
  time; each field one `ArchEditor` edit.
* The element tools carry the symbols of their definitions in the text color (a board, a
  block when it has none); More... lists the library with a search.

## The implicit view and Create Architecture

```
 program (no architecture)          ImplicitArchitecture                 [arch, implicit] tab
 CGML_META platform/ ArduinoUno ──► the platform's board          ──►   uno with ok on D7,
 CGML_COMPONENT ok  type/ button    one element per part instance        in15 on A1; a column
   pin/ 7                           wired to the board pin of its `pin`  layout; read-only
 CGML_COMPONENT serial baud/ 9600   the built-in settings on the board   [Create Architecture...]
```

`ImplicitArchitecture` (`implicit_architecture.h`, no GUI) makes the document through
`ArchEditor`, so its blocks, ports and wires obey the rules of an edit.

* Any program with a `platform/` that has a description with a board has the view, in a project or
  not. The machine is the first one of the document, as hsm-to-c takes it.
* What the program says is drawn, nothing is invented:

| In the program | In the view |
|---|---|
| a driver parameter with a `port` and a pin number | a line from the port of the block variant (an LED by its anode, `activeLow/ 1` or not) to the board pin of the number |
| (the element's definition) a port whose `requires` exactly one board pin has | a line to it, of a bus to the bus port: the LCD to `I2C` |
| a parameter the element's definition has (`address/ 0x27`) | the same parameter |
| a parameter given by the wiring (`activeLow/ 1`) | left in the program: a circuit gives it (The active level) |
| the other parameters of the driver (`stableMs/ 50`) | left in the program |
| the parameters of a module or of a built-in instance (`serial`, `baud/ 9600`) | a setting of the board (`serial.baud/ 9600`) |
| an instance of a `software` driver (a timer) | a timer of the board (The timers of a board) |
| `constants`, `aliases`, the modules of the project HAL, `events/` of a module that types them in (`serial`) | nothing |

  The view is a block diagram (`scheme/ block`, The block diagram and the circuit); the circuit is the
  author's to draw (Create Circuit...).
* What cannot be drawn is named, never dropped in silence: a component of a type the platform or
  the element library lacks, a number no pin of the board has, a value the element refuses. The
  part is listed in the bar (`Not shown: probe.1, fan`), its reason in the tooltip.
* The parts stand in rows and columns at the side of the board their first pin is on, in the order
  of the pins and centred about them, on the grid; the parts of no wire come last.
* Project > Architecture opens it when no architecture of the project runs the active program. The
  tab is the program as it was then; the menu entry makes it again, in the same tab.
* It is an `arch` document with the title of the program, read-only for good: Document > Read-only,
  Save and Save As are off. Its project, its links and its git file are those of the program. The
  bar above the canvas (`ImplicitBar`, with `DiskBar` a `NoticeBar`) tells what it is and holds
  Create Architecture...

```
+ Create Architecture ---------------------------------------+
| Program   instrument.graphml  (ArduinoUno)                 |
| File      [instrument-arch.graphml              ] [...]     |
| [x] Link it in CYBERIADA.md as "architecture"               |
| ! instrument-arch.graphml exists                            |
|                                      [Cancel] [Create]      |
+------------------------------------------------------------+
```

Create Architecture... writes the view as a block diagram beside the program with `run/` to it, links
it in `CYBERIADA.md` (the box is greyed outside a project and for a file outside its folder) and
opens it in `arch`; the implicit view closes. A file that exists, another extension, a folder that
is not there and a program not saved are refused. The link is a list item before the entry of the
program, else after the last entry, with the name of the architecture as its text; a
`CYBERIADA.md` open in a tab takes it there as one undo step, saved when the tab had no other
edits. A link that cannot be added (a read-only tab) is told, the architecture stays.

## The timers of a board

The architecture is the configuration of the system: the parts, the settings of the board and its
timers. `CGML_COMPONENT` binds them to a program.

```
 DATA             ARCHITECTURE                              PROGRAM
 T = 10 ms        the board: which timers there are         when they run
   │              blink.type/ timer             ◄────────►  CGML_COMPONENT blink       type/ timer
   │              blink.name/ LED blinking        sync      entry/ blink.start(SAMPLE_MS);
   │
   └─────────────────────────────────────────────────────►  CGML_COMPONENT constants   SAMPLE_MS/ 10U
```

The period is no parameter of the architecture: it is a constant of the data or a value the program
computes, and one timer may run with several.

```
 ┌ uno · Arduino Uno R3 ──────────────────┐
 │ [LED] [USB serial] [ADC]               │   the internal hardware
 │ [◷ timer] [◷ blink] [+ timer]          │   the timers, one more by a double click
 │ [▣ run instrument.graphml]             │
 └────────────────────────────────────────┘
```

* The row shows the `software` drivers the platform has (`timer`), not one fixed type: another
  one needs no change here. Without timers there is no row and the board is drawn as before.
* `+ timer` ends the row, or the one of the hardware when there are no timers; beside or under the program
  when the row is full. It is drawn in an editable tab whose platform has such a driver, never in an
  export, and takes no room: the board does not grow for it. With several types it opens their list.
* A board is never smaller than its texts: a new or renamed timer, and `run/`, grow a block with a
  stored size, its top left corner kept.

| Gesture | Effect |
|---|---|
| a double click on `+ timer` | asks for the id, the one proposed from the type (`timer1`) open for editing, then makes the timer and selects it |
| a click on a timer | selects it in the place of its board; the Properties show ID, Title, Description, the parameters of the driver and *In the Programs* with its events and methods. A drag of it moves the board |
| F2, a double click on a timer | renames it: a formal name, unique among the elements and the timers, no name of a module or a built-in instance |
| Delete, a timer selected | removes its records |

| Operation | Verb |
|---|---|
| a new timer | `new-part <board> <type> <id>` |
| rename, title, delete | `rename-element <board>.<id> <new id>`, `set-title <board>.<id> [<text>]`, `delete <board>.<id>` |

* Stored in the body of the board, in their order: `<id>.type/ <type>`, then `<id>.name/`,
  `<id>.description/` and the parameters of the driver (ARCH-extension 4.4). The libraries read and
  write them as any record of a board.
* The implicit view draws the timers of its program, Create Architecture... writes them.
* `ExecutionContext` of an architecture has them, beside its driven elements.

The sync goes both ways for a timer alone: it has no wiring, so its declaration in the program is
all the architecture needs. A button of the program says nothing of its other contact.

| In the architecture | In the program | Row | Ticked |
|---|---|---|---|
| `blink` | – | the program: `blink` *(new)* | when the program uses the name |
| – | `blink` | the board: `blink` *(new)* | when the program uses the name |
| `blink`, another title | `blink` | the program: `name` | yes |
| `blink` | `timer`, each missing on the other side, no other such pair of the type | the program: `timer` *(renamed)* `blink` | when the program uses one of the names |

```
┌ Sync Configuration ──────────────────────────────────────────────────────────────────────┐
│   File                     Component  Parameter  Now  New    Source                      │
│ ☑ instrument.graphml       blink      (new)      –    timer  uno.blink                   │
│ ☑ instrument-arch.graphml  count      (new)      –    timer  declared in instrument.gr...│
│ ☐ instrument-arch.graphml  old        (new)      –    timer  declared in ..., not used   │
└──────────────────────────────────────────────────────────────────────────────────────────┘
```

* The first column is the file a row changes; the dock marks that file *out of sync*. An edit of the
  architecture is one undo step in its tab, unsaved, as of a program.
* The sync removes no timer on either side: one deleted on the board while the program uses it
  is offered to the board again; an unused one stays without a tick.
* The architecture of a row is the one whose board runs the program; of several each has its row. A
  program no architecture runs has none.
* A timer the program gets from one of them is offered to the others by the next sync.
* No tick and the reason: a read-only file, a name an element of the architecture has.
* Checks: ARCH-11 a type that is no `software` driver of the platform; ARCH-14 the names; PROG-4 a
  timer of one side only, an information when the program does not use it.

## The components of a board

A board lists what it can give a program, gray; what the system uses is added to it and bold. The
rule is one for the built-ins, the timers and the pins, as the unused pins are gray already:

```
 ┌ uno · Arduino Uno R3 ────────────────────────┐
 │ D0  D1  ...  D9 · motor  D10  ...  D13       │   a pin: gray, bold with a wire or a port
 │ [+ LED] [serial] [ADC]                       │   the hardware: gray + to add, bold when used
 │ [◷ blink] [◷ pause] [+ timer]                │   the timers; + timer stays, for one more
 │ [▣ run instrument.graphml]                   │
 │ A0 · in5  A1 · in15  A2  A3  A4 / SDA  ...   │
 └──────────────────────────────────────────────┘
```

| On the board | Component | How many | Stored in the body of the board |
|---|---|---|---|
| a block of `internal` the platform maps (`builtins`) | a module or a built-in instance: `serial`, `led13`, `motion` | one, its name the platform's | `serial.type/ serial`, `led13.type/ led` |
| a timer | an instance of a `software` driver without a pin | any number | `blink.type/ timer` |
| a pin | an instance of a `software` driver with a pin (`capability`): a **port** | one a pin | `in15.type/ analog-in`, `in15.pin/ A1` |

| Gesture (the Select tool) | Gray | Bold |
|---|---|---|
| a click | selects it; the Properties show its title, settings, events and methods | the same, editable |
| a double click | adds it: a built-in at once, a timer asks for its id, a pin opens New Port | renames a timer or a port |
| F2 | - | renames a timer or a port |
| Delete | - | removes its records: it is gray again, a timer is gone |

* `+` is a drawn mark, no button: the whole block takes the gestures, its tooltip says *Double click to
  add*. It is drawn in an editable tab whose platform is described, never in an export; `+ timer` is
  not exported at all.
* In the batch a double click adds at once: a timer by its proposed id, a port of the first use that can
  be. The dump of the scene tells the points (`Component:`, `Timer:`, `New Timer:`) and the ports
  (`Port (board):`).
* An added block has the name the program uses (`serial`), its title in the tooltip; a gray one the title
  of the hardware. Blocks of one component are one block (`+ Accelerometer, Compass` of `motion`).
  Hardware of no component (the ADC) is drawn plain: its pins are what a program uses.
* The settings of an added built-in (`serial.baud`) are in its Properties, no longer among the
  *Parameters* of the board; those of a component the board does not draw (`clock.tickMs`) stay there.
* A board with a setting of a built-in and no `type/` of it (the files before 0.6 of the format) uses it;
  the record is written with the next edit of the component.

**A port.** A double click on a pin with a number asks what it is for:

```
┌ New Port ────────────────────────┐
│ Pin   D9                         │
│ Id    [motor                  ]  │     the uses: the port drivers of the platform whose
│ Use   ( ) digital input          │     capability the pin has; D7 has no PWM output,
│       ( ) digital output         │     A1 has no PWM output and has an analog input
│       (•) PWM output             │
│                 [Cancel] [Add]   │
└──────────────────────────────────┘
```

| Use | Driver | Pins of the Uno | In the program |
|---|---|---|---|
| digital input | `digital-in` | D0-D13, A0-A5 | `door.read()`, `door.RISE`, `door.FALL`, `door.CHANGED` |
| digital output | `digital-out` | D0-D13, A0-A5 | `relay.high()`, `relay.low()` |
| analog input | `analog-in` | A0-A5 | `in15.read()` |
| PWM output | `pwm-out` | D3, D5, D6, D9, D10, D11 | `motor.write(512)`: the duty, 0 to 1023 |
| touch input | `touch-in` | P0-P2 of the micro:bit | `pad.DOWN`, `pad.UP`, `pad.touched()` |
| tone | `tone-out` | of the micro:bit, one | `sound.play(440, 200)`, `sound.DONE` |
| servo | `servo-out` | of the micro:bit, 3 with the PWM outputs | `arm.angle(90)` |

* The Properties of a port: ID, Title, Description, *Use* (a list of what the pin can do; another use
  keeps the id, the pin and the title), *Pin* (a list of the free pins of the capability), the
  parameters of the driver (`pull`, `stableMs`), *In the Programs*.
* **The PWM.** The duty is a value of the program. The period is a setting of the platform: the group
  *All PWM Outputs* shows the `settings` of the driver, `pwmPeriodUs` of the micro:bit, stored as the
  setting of the module (`pins.pwmPeriodUs/ 2000`); of the Uno it is fixed and told in the text of
  the driver. A use over the `limit` of the driver is listed and disabled with the reason; the drivers of one
  `limitGroup` count together (3 PWM outputs and servos of the micro:bit).
* The name of the port follows the one of its pin (`A1 · in15`, `A4 / SDA · temp`); the board grows for it.
* The wires go to the pin: a socket, a divider, a motor driver. The wires of a pin stay when its port is
  removed.
* A pin has one port at most. A pin of a `device` or of an added built-in (`led13` on D13, `serial` on D0
  and D1) may have a port too, a program mixes the levels so (`lamp.on()`, `glow.write(300)`): the dialog
  tells who uses the pin, F7 warns (ARCH-13).
* The `pin` element stays, with its instance of the driver `pin`: no document is converted.

| Operation | Verb |
|---|---|
| a built-in added | `new-part <board> <component>` (`new-part uno serial`) |
| a timer, a port | `new-part <board> <type> <id> [<pin>]` (`new-part uno pwm-out motor D9`) |
| the use, the pin, a setting | `set-param <board>.<id> type\|pin\|<parameter> <value>` |
| rename, title, remove | `rename-element`, `set-title`, `delete` with `<board>.<id>`, as of a timer |

The sync of The timers of a board, for the three kinds:

| In the architecture | In the program | Row |
|---|---|---|
| `serial` | declared, or its name used in the code | none |
| `serial` | neither | the program: `serial` *(new)*, not ticked |
| - | declared or used | the board: `serial` *(new)*, ticked when it is used |
| `in15` on A1 | - | the program: `in15` *(new)* with `pin/ 15`, ticked when it is used |
| - | `in15`, `pin/ 15` | the board: `in15` *(new)* on A1, ticked when it is used |
| `in15` on A2, or of another use | `in15`, `pin/ 15` | the program: `pin`, `type` |
| `in15` on A1 | another id of the type on the pin 15 | the program: *(renamed)* |

* A built-in with settings gives them as the rows `serial`, `baud` in place of *(new)*, ticked whether the program
  uses it or not.
* A module is used by its object (`serial.print()`), by one of its functions or by an event of it.
* No tick and the reason: a number no pin of the board has, a pin in use, a use over the `limit`.
* The implicit view adds the built-ins the program declares or uses, its timers and its ports.
* Checks: ARCH-11 the type of a built-in and of a port; ARCH-12 a port on no pin of the board or on one
  without the capability; ARCH-13 a pin of two ports an error, of a port and a device or an added built-in
  a warning, the pins of a shared bus apart; ARCH-14 the names; more ports than the `limit` (ARCH-11).

## The block diagram and the circuit

A system is drawn in two files (stage 8h, ARCH-extension 3.4, after GOST 2.701): the **block
diagram** of what the programs use, and the **circuit** that implements it. The block diagram is the
master.

```
 box-blocks.graphml  [arch, block]   scheme/ block                       Sync Configuration reads it
   uno      type/ arduino-uno-r3  run/ box.graphml  blink.type/ timer  serial.baud/ 9600
   lamp     type/ led  name/ Лампа                lamp.anode ── uno.D5
   display  type/ lcd1602-i2c  address/ 0x27      display.I2C ── uno.I2C
        │  the same ids and types
        ▼  implements/ box-blocks.graphml
 box-circuit.graphml [arch]          scheme/ circuit
   uno, lamp, display: the type only  R1 type/ resistor  R/ 220 Ohm
   lamp.anode ── R1.1   R1.2 ── uno.D5   lamp.cathode ── ⏚   display.SDA ── uno.A4   display.VCC ── 5V
```

| | Block diagram | Circuit |
|---|---|---|
| boards, devices, the named `pin`, data devices (`pc`), systems, boundary ports | the id, the type, `name/`, the parameters, the lines to the pins | the id, the type, the ports, the wires |
| `run/`, the settings, the timers and the ports of a board | stored | drawn from the block diagram, read-only |
| resistors, potentiometers, sockets, batteries, `power`, `ground`, junctions | refused (ARCH-17) | stored |
| the active level (an LED's cathode on its pin) | none | given by the wiring |
| levels, comments | its own | its own |

* A document without `scheme/` is a circuit, and without `implements/` it is complete, as before
  stage 8h: the architectures of hsm-box and of the voltmeter open unchanged.
* The metainformation Properties show Scheme, read-only, and of a circuit Implements (a file chosen
  as `architecture/` is, the verb `set-implements`). A scheme is chosen by New Architecture... and
  changed by Create Block Diagram... only.
* Document > Open the Circuit, in a circuit Open the Block Diagram, opens the other file of the
  pair, greyed when there is none. The circuit of a block diagram is the architecture with `implements/`
  of it: among the architecture entries of its project, else of its folder.

**The block diagram** (ELEMENTS.md, Presentation):

```
 ┌ uno · Arduino Uno R3 ────────────────────────────┐
 │ D2 D3 D4 D5 ... D13          [LED D13] [USB serial]│        ┌ lamp ┐
 │ ▣ run box.graphml   blink · timer   A1 · in15      ● D5 ────●  ◉   │
 │ A0 A1 A2 A3 A4 A5                                  ● I2C ─┐ └──────┘
 └────────────────────────────────────────────────────┘      │ ┌ display ┐
                                                              └─●   ▤     │  address 0x27
                                                                └─────────┘
```

* A device is a square: the title band with its id, the symbol at `BLOCK_SYMBOL_SIZE` (48 px) under it,
  its ports with `requires` or `block`, a bus as one port; the title and the `show` parameters under
  the block.
* A board draws its numbered pins and its bus ports, never its supply pins; its components, timers,
  ports and chip as in the circuit.
* A line is a connection of the file as a wire is, routed and edited the same way. The pin of a
  device is the board pin its line ends on, a bus port takes the pins of the bus (ARCH-12, ARCH-13).
* Junction, Power, Ground and the circuit elements are no tools of it; the batch refuses them
  (exit 4).
* A double click on a line opens the circuit with the parts its net passes selected, with its wire
  when there are none.

**A circuit that implements a block diagram:**

* It stores the types, the ports, the wires and the circuit elements. What the block diagram owns
  is drawn from it, read-only: the titles and the parameters of the devices, the chip of the
  program, the settings, the timers and the ports of a board. The Properties show them greyed with
  *Open the Block Diagram*; a gesture that would store one (a double click on a grey component) is
  refused with a note at the pointer.
* A device the block diagram lacks keeps its title and parameters in the circuit until Sync
  Schemes... moves them.
* The drawing reads the block diagram as saved, as a sub-architecture is read (`ArchReferences`);
  the checks and the sync read the open tabs as edited (`ProjectFiles`).

**The checks** ARCH-17 and ARCH-18 (Checks) run by F7 in either file and by Check Project. A finding
is told in the file where its element is: one the circuit lacks on the block diagram's element, one
the block diagram lacks and a pin that differs on the circuit's.

**Sync Schemes...** (Document menu, in a file of a pair) compares the two files and gives the rows
`{file, element, what, now, new, source}`; `file()` is the one a row changes:

```
┌ Sync Schemes ────────────────────────────────────────────────────────────────────────┐
│   File                 Element   What        Now      New            Source          │
│ ☑ box-circuit.graphml  display   (new)       –        lcd1602-i2c    box-blocks      │
│ ☑                      lamp2     (renamed)   lamp     lamp2          box-blocks      │
│ ☑ box-blocks.graphml   fan       (new)       –        led on D9      box-circuit     │
│ ☐                      lamp      pin         D5       D6             behind R1       │
│ ⚠ box-circuit.graphml  ok        type        button   led            1 is not of led │
│                                                                  [Cancel]  [Apply]   │
└──────────────────────────────────────────────────────────────────────────────────────┘
```

* **To the circuit:** an element it lacks is added beside its board, placed as in the implicit
  view, the ports of its lines wired straight to the board pins (a bus port: each port to the pin of
  its capability), for the author to cut in a resistor. A renamed element (one in each file only, of
  one type on the same pins) is renamed. Another type is changed when every wired port is in the new
  definition, else the row tells why it cannot be.
* **To the block diagram:** an element it lacks but a circuit element is added with lines to the pins
  its nets reach (`BoardPins`, through the parts in series), its title and parameters moved from the
  circuit. A pin that differs is a row that moves the line, not ticked: the circuit is rewired by
  hand.
* Nothing is deleted: an element of one file only that is no rename stays, told by ARCH-18.
* Apply edits each file as one undo step in its tab, opened when needed and left unsaved, as Sync
  Configuration... does. A row of a read-only tab cannot be applied, nor a new element of the block
  diagram when the circuit is read-only: its records leave the circuit.

**Create Circuit...** (a block diagram no circuit implements) asks for the file, by default
`<name>-circuit.graphml` beside it, and writes `scheme/ circuit`, `implements/`, the platform, the name
and the rows *To the circuit* of every element. **Create Block Diagram...** (a circuit without
`implements/`) writes `<name>-blocks.graphml` with `scheme/ block`: every element but the circuit ones,
at the centres it has in the circuit, one overlapping those placed before it moved to the nearest
free place of the grid, with lines
to the pins its nets reach, and moves there the records the block diagram owns; the circuit gets
`implements/` as one undo step of its tab, left unsaved. Both refuse a file that exists, link the new
file in `CYBERIADA.md` as `architecture` (an option, on; the block diagram before the circuit's
entry, the circuit after the block diagram's) and open it.

**What else follows the block diagram:** File > New > Architecture... asks for the scheme, the block
diagram first; New Project... makes a block diagram; the implicit view is one and Create
Architecture... writes one (The implicit view and Create Architecture); Sync Configuration... reads it
(SyncEngine).

**What stage 8e leaves:** View > Devices View, View > Circuit View, the verb `view`, the hidden items,
the links and `ArchLayout::placeDevices` go. The nets through the parts in series that the links were
drawn by (`BoardPins::joined`) serve ARCH-18, Sync Schemes... and Create Block Diagram....

**The code** (8h1): `ElementDefinition::blockDiagram()` gives the block variant of a definition, which
`ArchLayout` draws when `archSchemeOf()` of the document is `ArchScheme::Block`; a device's place is a
`block` (a square of the title band and `BLOCK_SYMBOL_SIZE`, the names of its lone ports in their
tooltips, its title under it). `BoardPins::bus()` gives the pins of the board's bus port a device's bus
port is linked to; ARCH-12 and ARCH-13 check them. `ArchEditor` refuses a circuit element and a
junction in a block diagram, the scene hides their tools (`hasArchElement`, `hasTool`).

**The code** (8h2): `ArchImplemented` (`arch_reference.h`) is the block diagram a circuit implements, read
once per file stamp by `ArchReferences::implemented()` or given by the checks as it is edited.
`ArchLayout` takes it for a circuit with `implements/`; `ArchElementPlace::owner` is its element of the
same id for every element but a circuit one, `records()` the owner's records or the element's own,
`recordPath()` a file of them relative to its file. The items, the Properties (the row Drawn From,
the owned rows read-only), the execution context and the dump read through `records()`.
`ArchEditor::ownedProblem()` refuses the edits and the gestures of what is owned, `setImplements()` sets
the record. `ProjectFiles::implementingCircuits()` finds the circuits of a block diagram among the
architecture entries of its project, else in its folder; `ProjectChecks::schemes()` reports ARCH-17,
`pair()` ARCH-18 in the file of the element.

**The code** (8h3): `SchemePair` (`scheme_sync.h`, no GUI) compares a block diagram and its circuit:
the layouts, the nets and the `BoardPins` of both, the differences in order and the data links;
`ProjectChecks::pair()` reports them as ARCH-18. The pin of a device in the circuit is that of the
port of the same name, and of a port its block variant leaves out for its only plain port (the
cathode of an LED for the anode: the driver takes either, ARCH-extension 4.5). `SchemeSync` gives
the rows of Sync Schemes... and applies those of a file to its model as one undo step through
`ArchEditor` (`setType()`, `setRecords()`, which grows a board to its texts, `removeRecords()`); the new devices of a circuit are placed
by `ImplicitArchitecture::place()`, then each one overlapping those before it goes to the nearest free
place of the grid. `createCircuit()` and `createBlockDiagram()` fill an empty model, `implementBy()` gives
the circuit `implements/` and takes its records. The dialog is `SchemesDialog` on `TickedRowsDialog`,
the base of `SyncDialog` too; Create Circuit... and Create Block Diagram... reuse
`CreateArchitectureDialog`, and `linkArchitecture()` puts the link before or after the entry of the
other file.

**The code** (8h4): `ElementDefinition::blockPort()` gives the port of the block variant a port is
drawn as (itself, its bus port, else the only plain port it folds into), shared by `SchemePair` and
`ImplicitArchitecture`, which draws its wires that way (the cathode of an LED on its anode, an LCD on
the bus port of the board) in a document of `scheme/ block`; New Project and New Architecture...
(its Scheme box, the block diagram first) make one too. `BoardPins` of a block diagram gives no
wiring; `SyncEngine` skips a circuit with `implements/` and reads the wiring values of a block diagram's
devices from the elements of the circuit implementing it (`ExecutionContext::instanceOf()` with the
place and the `BoardPins` of the circuit), none without one.

**Later, for the robots:** the chain grows upwards and sideways. A robot diagram (drive, see,
signal) is implemented by the block diagram of its parts (the motors on M1 and M3, the sensors on D1
and D2), that by the circuit and by a kinematic scheme (`scheme/ kinematic`). A block of the robot
realised by several parts (drive by the two motors) needs a record of its own (`realizes/`), designed
with the robot level.

## The interface of a program

The **Interface** dock lists the events and the methods a program may use: the context of the
platform and the parts (`ExecutionContext`), the names of the author (the aliases) and the uses in
the triggers and the code. It is a tab beside the Structure tree, so the Properties stay in view
under it.

```
 platform.json, hal/<id>.json ──┐
 CGML_COMPONENT of the program ─┼─► ExecutionContext ─┐                       ┌─► InterfaceView, the dock:
   aliases: START/ ok.CLICK ────┘                     ├─► ProgramInterface ───┤   a program: edits
 the elements, the board (arch) ─► ExecutionContext ──┤    groups, rows, uses │   an architecture: read-only
 the triggers, the code ─► ProgramCode, the uses ─────┘                       └─► --dump-context
                                                        ProgramEdit ◄── a double click, Add Alias..., the verbs
                                                        one undo step of the program
```

```
 a program                                      an architecture
┌ Structure │ Interface ────────────────────┐  ┌ Structure │ Interface ──────────────────────┐
│ [filter                                 ] │  │ [filter                                   ] │
│ v Aliases                                 │  │ v ok         button                         │
│     START    → ok.CLICK            1 use  │  │     ok.CLICK            START in instrument │
│     MEASURE  → timer.ELAPSED       4 uses │  │     ok.LONG                                 │
│ v Parts                                   │  │ v uno        runs instrument, logger        │
│   v ok       button                       │  │   v timer    timer                          │
│       ok.CLICK                  as START  │  │       timer.ELAPSED   MEASURE in instrumen… │
│       ok.LONG                       gray  │  │       timer.every(ms)     2 in instrument   │
│       ok.pressed() -> int                 │  │ v Platform   ArduinoUno                     │
│   v timer    timer                        │  │   v clock                                   │
│       timer.ELAPSED           as MEASURE  │  │       TIME_TICK_1S        1 in logger       │
│       timer.every(ms)              2 uses │  │                                             │
│ v Platform   ArduinoUno                   │  │                                             │
│   v clock                                 │  │                                             │
│       TIME_TICK_1S                  1 use │  │                                             │
│ v Typed in   serial, events/              │  │                                             │
│     STOP                            1 use │  │                                             │
│ v Unknown                                 │  │                                             │
│   ! TIMER_TICK_1S       TIME_TICK_1S?     │  │                                             │
├ Properties ───────────────────────────────┤  ├ Properties ─────────────────────────────────┤
```

| Group | Rows |
|---|---|
| Aliases | of a program: the records of its `CGML_COMPONENT aliases`, in their order |
| Parts | the instances: of a program its `CGML_COMPONENT` comments, of an architecture its driven elements, under each board its timers, ports and built-ins |
| Platform | the modules and the built-in instances not declared, those of a project HAL too |
| Typed in | the names of `events/` of the module reading the input |
| Unknown | the names of the triggers nothing raises (PROG-3) with the nearest event; shown when there is one |

* A row is an event or a method (`every(ms)`, its result after `->`), told apart by the icon; the tooltip has
  the description and the C signature. A name in use is bold, the others gray; an empty group is not
  shown.
* A use of an event is a trigger, of a method a behaviour, a guard or a code comment that calls it. An
  event with aliases shows them instead of a number, then the uses under its own name if any.
* The filter takes the rows whose name, part, alias or description has the text, in any case; a part or a
  module whose name or type has it shows all its rows. A filter opens every group; without it a group
  keeps the state the author left it in.
* The names are never cut: a narrow dock scrolls, and the uses are in the tooltip too.
* The machine is that of the selected element, else the first. A program without a described
  platform has its aliases and *Used*, the names of its triggers: nothing is gray or unknown.
* The *Execution context* of the metainformation stays: it has the types, the pins and the values.
* View > Interface shows it, behind the tree at first; the tab in front is kept when another tab has no
  dock and comes back. The dock is filled only while it is in view, after the edits of an event loop.

**The gestures of a program.** A click takes no focus from a text being edited on the canvas; the
filter, as any other field, ends the edit.

| Gesture | On an event or an alias | On a method |
|---|---|---|
| a double click, Enter; a text is edited | the name at its cursor, in place of the selected text | `timer.every()` at its cursor, the cursor between the parentheses, after them without arguments |
| the same; a transition is selected | its trigger; the guard and the action stay | nothing, a note tells why |
| the same; a state is selected | a new internal transition of the state | nothing, a note tells why |
| the same; another or no element | nothing, a note tells what to select | the same |
| Show Uses | the find bar with the name, *Match case* and *Whole words* on; of an event with aliases all its names | the same, `timer.every` |
| Add Alias... | the dialog with the event; of an unknown name with the name | – |
| Change to `TIME_TICK_1S` | of an unknown name with a nearest one: in its triggers | – |
| Rename (F2), Change Event..., Delete (Del) | of an alias | – |

The window has no status bar: a note is a tooltip at the pointer, as in the outline. Selecting a transition
makes the row of its trigger current. An inspection tab has the list and Show Uses only; there a double click
and Enter show the uses.

```
┌ Add Alias ────────────────────────────────┐
│ Name   [MEASURE                  ]        │   a reason it cannot be added under the fields,
│ Event  [timer.ELAPSED           v]        │   while typing; Add greyed
│ [x] Use it in the 4 triggers of the event │   greyed without one
│                        [Cancel]  [Add]    │
└───────────────────────────────────────────┘
```

**The aliases** are a component of the program, open as the constants (hsm-to-c
`docs/SPECIFICATION.md`, Aliases): `CGML_COMPONENT aliases`, `type/ aliases`, `START/ ok.CLICK`.

* The first alias adds the comment under the last component, the last one deleted removes it.
* Rename changes the name in the triggers too, Delete puts the event back into them, Change Event...
  leaves them as they are; each is one undo step.
* An alias is a C identifier that names one event, not another alias; it is no event of a module of the platform,
  no name of `events/` and no reserved one (`ANY`, `UNKNOWN`). Several aliases may name one event.
* Everything that reads a trigger takes the event for its alias: the uses, the checks, the sync (an
  instance only an alias in use names is used).
* The architecture stores no alias and the sync changes none: a renamed element leaves the alias on the old
  name, PROG-5 tells it, Change Event... sets it.

**An architecture** has the same dock, read-only: what its boards and devices offer to the programs
they run.

* The uses and the aliases are those of the programs of `run/`, each with its name; a program open in a tab is read as
  edited, the others as saved. The implicit view has its own program.
* Selecting a block or a part of a board makes its group current, a click on a group selects its
  block.
* A double click on a name in use opens the program with the find bar on it; of several programs a menu asks
  which, of none a note tells it. A timer added on the board is listed at once, in the program after the sync.
* `--dump-context` of an architecture prints the uses and the aliases of each program
  (`event TIME_TICK uses=instrument:1,logger:1`, `aliases=instrument:MEASURE`).

| Verb | Does |
|---|---|
| `insert-event <name>` | the double click: the trigger of the selected transition, a new internal transition of the selected state |
| `new-alias <name> <event> [uses=no]` | Add Alias...; `uses=no` leaves the triggers |
| `rename-alias <name> <new name>`, `set-alias <name> <event>`, `delete-alias <name>` | Rename, Change Event..., Delete |

`--dump-context` (`== context`) adds the aliases, the names of `events/`, the unknown ones and, where there are
any, the uses; without a described platform `(none)` and the aliases:

```
module clock
  event TIME_TICK_1S uses=1
module serial input-events
  typed STOP uses=1
alias START ok.CLICK uses=1
instance ok button pin="7"
  event ok.CLICK aliases=START
  event ok.LONG
unknown TIMER_TICK_1S nearest=TIME_TICK_1S uses=1
```

Implementation: `ProgramInterface` (`program_interface.h`) is a value without a GUI, `ProgramCode` counts the
uses beside the first element it keeps, `ProgramEdit` (`program_edit.h`) makes the edits of the dock and of the
verbs, the comment of the aliases through the code of the sync. `InterfaceView` (`interface_view.h`) draws the
rows and asks for the edits; the window (`smeditor_window_interface.cpp`) makes them, `AliasDialog`
(`dialogs/alias_dialog.h`) asks for an alias. `ProjectFiles::readRuns` gives the programs of an architecture.

## The project services

**ProjectModel** (`project_model.h`). The project of a file is the nearest `CYBERIADA.md` up
from its folder, not above the root of its work tree (a folder without git: the folder itself
only). The entries are the links whose title is a role, read by md4c (the rules of PROJECT.md).

```
 active tab ──file──► ProjectService ──projectRoot()──► ProjectModel::read(folder)
                        one per window                    title, description of every entry
 QFileSystemWatcher ──►  refresh()                        entries[]  {role, title, description, file,
   CYBERIADA.md, the targets, their folders                           fragment, line, column}
 a save, an activation ─►   │ changed()                   findings[] {rule, severity, line, column,
                            ▼                                         message}   PROJ-1..4
                      ProjectView (the dock)   Project menu   --dump-project
 F7 in a CYBERIADA.md ──► ProjectModel::parse(the text of the tab, folder) ──► Diagnostics
```

* A value without a GUI: one reading gives the title, the entries in the order of the text and
  the findings. The batch and the checks (stage 6) use it as it is.
* The line and the column of an entry are those of its `[`: md4c gives the texts as pointers
  into the source.
* The kind of a target is told by its head, not by loading it: the root element and the
  `gFormat` of a GraphML, the extension of a Markdown file, the `format` of a JSON. A project
  is read again at every tab switch, so a reading must stay cheap.
* `ProjectService` reads the project of the active tab's file: at a tab switch, a save, the
  activation of the window and a change on the disk of `CYBERIADA.md`, of a target or of their
  folders (a file made or gone); several changes give one reading. The batch watches nothing
  and reads before each dump. `changed()` comes only when what was read differs.
* The dock (`ProjectView`, `project_view.h`) shows the project as saved; F7 reads the text being
  edited. It opens as high as its entries, then its height is the user's. The current row is the
  file of the active tab, unless its group is closed.

**ProjectMaker** (`project_maker.h`). New Project without a GUI: `NewProject {folder, name, title,
platform, board, the parts}` → `problem()`, the reason it cannot be made (the line of the
dialog), and `make()`. The diagrams are written through the libraries as a save of a tab writes
them, the board through `ArchEditor::newDocument` (as File > New > Architecture...), the texts as UTF-8 with `\n`; `git init` runs through
`GitProcess`. It keeps the list of what it made and removes it on a failure; a failed `git init`
is a notice, the project stays. The board is one of the shared library (`ProjectLibraryScope`):
a new project has no elements of its own.

**ElementLibrary** (`element_library.h`). The definitions on the search path of ELEMENTS.md:
the project's `elements/`, then `--element-path` alone, else `CYBERIADA_ELEMENT_PATH`, the
user's folder and the system's. One per process, as the plugin registry; the batch sets the
project of the active tab's file before its dump.

```
ElementLibrary                                     ElementDefinition (read once, cached)
  setProjectFolder(dir)  the project root            id, kind, title, description, readable
  setCustomPath(dirs)    --element-path              file, folder {label, path}
  setLanguage(code)      the interface language      ports[]      name, kind, side, title, voltage,
  searchPath()           [ElementFolder]                          number, capabilities, requires, shared
  definition(id)         nullptr: no file of the id  parameters[] name, unit, default, required, choices,
  ids()                  the ids on the path                      min, max, show, title, description
  shadowed(id)           the files the first hides   headers[]    name, side, pins
  text(def, english)     through i18n/<code>.json    internal[]   name, title, element, ports, parameters
  symbol(def)            a QSvgRenderer, cached      symbol, findings[] {rule, severity, line, message}
  rescan()               drops the cache
```

* A definition is read on the first use of its id, again after `rescan()` (Rescan, a change of
  the project); a broken file gives a definition that is not `readable` with its findings, so
  the checks report it and the canvas draws an unknown type (ARCH-9).
* The order of the ports, the parameters and the internal hardware comes from the text:
  `QJsonObject` sorts its keys, so `json_text` gives the keys of an object in the order of the
  text (its strict tokenizer, as the JSON check of a text tab).
* The project root is `projectRoot(file)` (`project_root.h`): the folder of the nearest
  `CYBERIADA.md` up from the file, not above the folder holding `.git`; ProjectService is built
  on it.

**PlatformCatalog** (`platform_catalog.h`). The platform descriptions, `<folder>/<id>/platform.json`
(hsm-to-c `docs/SPECIFICATION.md`, The Platform), on the search path: the folders of
`--platform-path` alone when given, else those of `CYBERIADA_PLATFORM_PATH` and the folders the
plugins switched on name in `platforms` (`PLUGIN-API.md`); the first description of an id wins.
One per process, as the element library.

```
PlatformCatalog                              PlatformDescription (a value)
  setCustomPath(dirs)  --platform-path         id, language, file, findings[]
  setPluginPath(dirs)  the registry's scan     board {element, builtins, pins}
  searchPath()         [PlatformFolder]        modules[]   name, project, inputEvents, parameters,
  ids()                                                    events, methods (object: with a call)
  platform(id)         nullptr: unknown        drivers[]   type, project, software, parameters,
                                                           events, methods
  forFile(id, file)    with the project HAL    instances[] id, type, values   (led13, buttonA)
  rescan()                                     ignore      the outputs of a build
                                             parameter: name, type or choices, default, optional,
                                                        port, shared, description
```

* The **project HAL** is `hal/<id>.json` of the folder of the diagram, else of its parent, as hsmc
  finds it. Its drivers and modules are added to those of the platform, one of the same name
  replacing the platform's; without it the `speaker` of hsm-box has no driver.
* Only what the editor uses is read; the build fields are the generator's and are not checked. A
  broken file gives no platform and one finding, `platform-json` with its line.
* The order of the modules, the drivers, the parameters and the events is that of the file
  (`jsonObjectKeys`).
* A document has the platform when `platform/` names it and its `platformLanguage/` is the
  language of the description or not set: a Lapki diagram of `ArduinoUno` is not a program of
  hsm-to-c.
* New Project and New Architecture list the platforms with their boards:

```
 Platform: [(none)                         v]   the field empty: no platform, an architecture of systems
           | ArduinoUno · Arduino Uno R3    |   an entry: the id · the title of its board; the id is taken
           | LinuxConsole · no board        |   another platform typed is taken as typed
           | MicrobitV1 · BBC micro:bit v1  |
 Board:    [(none)                         v]   follows the platform chosen
```

| Platform | Boards listed |
|---|---|
| described, with a board (`ArduinoUno`) | `(none)`, its board, chosen |
| described, without a board (`LinuxConsole`) | `(none)` |
| empty, or typed and not described | `(none)`, all the boards of the library; the one chosen stays |

* A board chosen while the platform is empty chooses the platform that names it, when one alone does.
* A board of another platform is still placed by More... of the toolbar; F7 tells it (`arch-board`).
* No platform described: a line under the list says so; the plugins bring them (PLUGIN-API.md).
* The program gets the `platformLanguage/` and `.gitignore` the `ignore` of the description.

**ExecutionContext** (`execution_context.h`). What a program sees: the modules and the built-in
instances of the platform, then the instances with their type, title, values, events
(`ok.CLICK`) and methods (`in15.analog_read()`). A method of a module with `call` is of its object,
`clock.now()` (hsm-to-c D38); one without is the C function it names.

* Of a program (`ofProgram`): the instances are the `CGML_COMPONENT` comments of the machine whose
  `type/` is a driver.
* A built-in instance the program declares again keeps the values of the platform and gets those of
  the program; `type/ constants` and `type/ aliases` are the open components of hsm-to-c, no instances.
* Of an architecture (`ofArchitecture`): its driven elements — those whose type has a driver — with
  the pin numbers of their nets, and the timers of its boards (`BoardPart`, `board_parts.h`: the
  records `<id>.type/` of a board and those beside them), the parts of the `software` drivers.
* The pin of a port is the one of its net, else the one behind the parts in series
  (`BoardPins::of`, ELEMENTS.md): the checks, the Properties and later the sync use the same one.
* It is computed when asked, never stored. The Properties show it, the checks test the events of the
  programs against it, the sync compares the two and the completion of the text editors
  reads it later.

**Checks** (`project_checks.h`). One engine without a GUI over documents already read: the
findings `{rule, severity, file, element, line, column, message}`.

```
 F7        the active tab ───────────► checkArchitecture(document, file)   ──► Diagnostics
                                       checkProgram(document, file)             the outlines (arch)
 Shift+F7  ProjectModel ─► the entries ─► open tab: its snapshot ─► both ──► Diagnostics + File
                           + their run/    else the file                        the marks of the dock
```

| Rule | Severity | Finding |
|---|---|---|
| ARCH-1..8 | error | the library's (`check_arch()`) |
| ARCH-9 | error | an unknown or unreadable type; a port or a parameter not of the definition; a value of another unit, out of the choices or the range; a required parameter not set |
| `element-*`, `platform-json` | of the rule | the findings of a definition (ELEMENTS.md, Reading a definition), of a platform description or a project HAL used, with its file, once a file |
| ARCH-10 | error | a connection or a net of kinds that may not be wired |
| ARCH-11 | error | a `device` without a driver on the platform; a setting `<component>.<parameter>/` of an element that is no board, or naming no parameter of a module, of a built-in instance, of a timer or of a port, or out of its values; a timer or a port of a type that is no `software` driver of the platform; a built-in of another type than the platform's; more ports than the `limit` of their driver |
| ARCH-12 | error | a port a driver parameter names, or with `requires`, that has not exactly one numbered board pin, in its net or behind the parts in series (in a block diagram the pin its line ends on, the pins of the bus of a bus port) (none is allowed for a parameter that may be left out), or a pin without the capability; of several ports a parameter names (the anode and the cathode of an LED) one is enough; a port on no pin of its board or on one without its capability |
| ARCH-13 | error | a board pin of two driven elements whose ports are not all `shared`, through the parts in series too; a pin of two ports; a pin of a built-in instance the board uses and of a driven element |
| ARCH-13 | warning | a pin of a port and of a driven element or a built-in, a pin of a module the board uses and of a driven element: a program may mix them, only one of them at a time |
| ARCH-14 | error | a driven element, a timer or a port named as a module or a built-in instance; a timer or a port named as an element or as one of another board |
| ARCH-15 | error | a connection of two levels that are not neighbours; a `system` in a level of another kind than the `level/` of its diagram |
| ARCH-16 | error | `architecture/` missing, unreadable, of another kind or in a cycle; a `system` without it; a stored port the architecture has not |
| ARCH-17 | error | `scheme/` neither `block` nor `circuit`; `implements/` in a block diagram, or naming a file missing, unreadable, no block diagram, of another platform, or implemented by another circuit; a circuit element or a junction in a block diagram; a bus port of an element without the bus; a record of an implementing circuit that its block diagram owns |
| ARCH-18 | error | an element of a block diagram and of its circuit of other types; the pin of a device in the circuit (behind the parts in series, on any port its block variant leaves out) other than the one of its line; a data link of one only |
| ARCH-18 | warning | an element of the block diagram the circuit lacks, an element of the circuit but a circuit element the block diagram lacks: the other one is being drawn |
| `arch-board` | warning | a board that is not the one of the platform |
| `arch-run` | error | `run/` naming a missing file, no state machine, or a program of another platform |
| `arch-junction` | warning | a junction with fewer than two wires |
| `arch-wire` | warning | stored bends that take a wire through a block (its border apart), the blocks named: Route Again takes it round them |
| `graphml-read` | error | a linked diagram that cannot be read |
| CGML-FA-* | error | the rules of an automaton (`check_fa()`), the only ones of its program |
| PROG-1 | info | the platform of the program or of the architecture has no description, or none is set: the parts and the events are not checked; an architecture of systems, with no board and no device, needs none |
| PROG-2 | error | a `CGML_COMPONENT` whose `type/` is neither a module nor a driver of the platform nor `constants` nor `aliases` |
| PROG-3 | error | an event nothing raises: `<id>.<EVENT>` of an unknown instance or not of its driver; a plain event that is no signal of a module (of the platform or the project HAL) and that no `events/` of a module with `inputEvents` lists (`CGML_COMPONENT serial`, `events/ START STOP`); the message names the nearest event of the program of a close spelling (`TIMER_TICK_1S`: `TIME_TICK_1S?`), as hsm-to-c (D37); an event of one pin (`pin` of the signal) when a part of the program is a port on this pin, the events of the port named (`PIN0_DOWN is not raised: the pin 0 is of 'pad': pad.DOWN, pad.UP`), as hsm-to-c (D43) |
| PROG-4 | warning | a program out of sync with the architecture that runs it: an instance missing (an information when the program does not use it), of another type or value, a setting of a built-in of another value, an instance the architecture has not, a timer, a port or a used built-in its board has not; the row of Sync Configuration... tells the two values |
| PROG-5 | error | an alias that is no C identifier, is an event of the platform, of `events/` or a reserved name, is given twice, names another alias, several events or an event nothing raises (the nearest named); a trigger with it has no PROG-3 of its own |
| PROG-5 | warning | an alias no trigger uses |
| PROG-6 | warning | a name the code uses that nothing declares: no word of the language, no declaration of the program (a variable, a parameter, a type, a constant of an enum, a macro, a label, a declaration of the files of `Init Scripts`), no line of `constants`, no code name of a data description of its project, no module, instance or alias, no name the platform gives (`names` of its description, hsm-to-c); a name called (`f(`) and a member (`a.b`, `a->b`) are left to the compiler; the nearest known name is told; the fix *Describe `<name>` in the Data* |
| DATA-1..15 | of the rule | the rules of a data description and of the records ([DATA.md](DATA.md), Checks); DATA-10 and DATA-11 are reported in the program |

* Without a description of the platform ARCH-11..14, `arch-board`, PROG-2..4, PROG-6 and the events of PROG-5 are left out.
* PROG-6 is a warning: the headers of the platform are not read, the compiler has the last word. It is told in a
  program of C.
* DATA-15 is told where a record is seen, not by F7 (DATA.md). PROG-4, DATA-10 and DATA-11 need a project: F7
  in a program compares it with the architectures and the data of its project, F7 in a data description
  tells the programs that differ from it.
* Document > Check (F7) works in an architecture tab and in a state machine tab whose `platform/` is
  described, and from stage 7b in both tabs of a data description. Project > Check Project (Shift+F7) checks
  `CYBERIADA.md`, every architecture, program and data entry and the programs of `run/`, each file once.
* A file open in a tab is checked as edited there, the others as saved.
* A finding of another file than the tab's, and every one of Check Project, names its file in a File
  column, shown only then; a row opens its file and selects the element, or goes to the line; an edit
  greys the rows of its file.
* `ArchElementItem` draws a red outline when its element, one of its ports or its wires' end there has
  an error or a warning, after Check Project in the open tabs too. The outlines of a tab go with its
  next edit, as the Diagnostics turn grey, and are never exported.
* After Check Project the entries of the dock with errors or warnings are marked until the next
  check or a change of the project.

**DataModel** (`data_model.h`). A data description read from its text, without a GUI: the
quantities, the code entries and the stores in the order of the text, each value with its range
there, so a finding has its line and an edit its place. It gives the literal of a constant from the
value of its quantity; the rules of the format are its own (DATA-1..3, 13).

```
 data.json ─ readJson() ─► DataModel ──┐          json_text.h      the values with their places
                                       ├► Checks  si_units.h       mV, kOhm, %, deg: the conversion
 the programs ───────────► ProgramCode ┤          program_code.h   the names used, the types declared,
 the architectures ► ArchLayout (from) ┤                           the constants of a machine
 the ontology ► the formulas ──────────┘          tex_symbol.h     a symbol in a formula
```

```
 TextDocument: the text, the undo stack, the file, the disk state         the tabs [JSON] and [table]
   │ a change ─ JSON_CHECK_DELAY_MS, an edit of a cell or an undo at once
   ▼
 DataDescription (data_description.h): the DataModel of the last valid text, its JSON error
   │    ├─► DataTableModel ──► DataView: the table       ─┐  DataTreeModel: the rows as cells, those that
   │    │     ▲                                           │  stay kept with the selection
   │    │   DataContext: the values of `from`, the        │  DataView: a line, a list or a folder edits
   │    │   programs of a code name, the completions      │  a cell, a refusal keeps it open
   │    └─► DataStoresModel ─► DataPropertiesView        ─┘
   ◄─ replaceRanges(ranges, label) ◄─ JsonEdit ◄─ DataEdit: the edits by name and their refusals,
      one undo step                                         of the cells and of the batch verbs
```

**ProgramNames** (`program_names.h`). The names of the programs of a project that no data
description has, without a GUI: the lines of `constants`, the variables of C declared outside the
functions, the columns printed, the names declared nowhere (PROG-6); each with what is proposed for it
(DATA.md, The names of the programs). `ProgramCode` gives the names; the known ones are its
declarations, the words of the language, the context of the program and the `names` of its platform.

```
 ProjectFiles ─► the programs ─► ProgramCode: used, declared, constants, columns, known
      │                                   │
      ├─► the data descriptions ──────────┼─► ProgramNames ─┬─► the rows In the programs (DataTableModel)
      ├─► OntologySymbols: the new symbols┘   + proposals   ├─► PROG-6 (ProjectChecks)
      └─► SyncEngine: the rows DATA-10 ─┬─► Sync Configuration..., F7 *Write the Constants*
                                        └─► before a platform plugin: writeConstants(), one undo step
 CyberiadaSMModel::updateCommentBody ◄─ the guard of the window: the lines of the data kept, a note
```

* `DataEdit` (`data_edit.h`) knows the rules of the format (a kind without a value, a renamed id), `JsonEdit`
  (`json_edit.h`) the characters: set, insert, remove, rename or move a member. Both work on a text,
  without a GUI.
* `DataContext` (`data_context.h`) reads the files of the project as the checks do. It belongs to the
  table, so a tab in the background costs nothing: the table is read again when it is shown.

* A description links the project it is in; a JSON that names the format and is not linked is checked
  alone, as outside a project.
* `DataDocument` is an `EditorDocument` over the `TextDocument` of its file: the path, the undo
  stack, the clean state, the save, the reload, the disk state and the read-only flag are those of
  the text (`EditorDocument::source()`). The `TextDocument` lives while one of its tabs is open, with a
  tab or without; the window closes, saves and watches the two as one document (`EDIT-DATA-9`).
* The Properties dock shows `DataPropertiesView` (`data_properties_view.h`) in the modes `data`,
  `json` of a data description, `record` and `records`, the panel of the diagrams elsewhere.

**SyncEngine** (`sync_engine.h`). Compares the programs with what runs them, without a GUI, and
gives the rows `{program, component, parameter, now, new, source}`; a row of a timer its board lacks has
the architecture and the board, `file()` is the one it changes.

```
 the elements of the architecture with run/ of the program ─► CGML_COMPONENT ledRed   type/ name/ pin/
 the settings of its board (serial.baud/ 9600) ─────────────► CGML_COMPONENT serial   baud/
 the constants of the data the program uses ────────────────► CGML_COMPONENT constants K_UV_DEFAULT/
 the timers of its board (blink.type/ timer) ◄──────────────► CGML_COMPONENT blink    type/ name/
```

```
┌ Sync Configuration ───────────────────────────────────────────────────────────────────────┐
│   File                Component  Parameter     Now     New     Source                     │
│ ☑ instrument.graphml  buttonA    pin           2       4       uno.D4                     │
│ ☑                     ledRun     activeLow     –       1       ledRun.cathode is on uno.D6│
│ ☑                     constants  K_UV_DEFAULT  4880L   4883L   k = 4.883 mV               │
│ ☐                     pump       (new)         –       led     element pump, not used     │
│ ⚠ logger.graphml      serial     baud          9600    –       a.graphml gives 9600, b... │
│                                                                         [Cancel]  [Apply] │
└───────────────────────────────────────────────────────────────────────────────────────────┘
```

* Apply edits each file as one undo step in its tab, opened when needed and left unsaved. Only
  the ticked rows are applied; a row that cannot be (a read-only program, two architectures of
  one program with other values) has no tick and tells why.
* The parameters compared are the ones the engine computes: the pin numbers, the active level, the
  parameters the element has (`address/`), `name/`. The other lines of an instance (`stableMs/ 50`)
  stay. A value equal to the default of the driver is written only over another one.
* An instance the program lacks is a row *(new)*, ticked when its texts or its triggers use the name;
  its comment is put under the last component. An instance the architecture lacks is told by PROG-4,
  never removed; a timer is offered to the board (The timers of a board).
* A renamed element renames its instance: an instance the architecture lacks and an element the
  program lacks, of one type on the same pins, are one row *(renamed)*. The uses in the texts of the
  program are left to the author and found by the checks.
* The architecture of a program is the block diagram with `run/` of it, or a circuit without `implements/`.
  The active level is computed from the circuit that implements the block diagram; without one nothing is
  computed and the line of the author stays.
* The parts of a program are those on the pins of the board that runs it; a part on no numbered pin is
  of the only board with `run/`. The architecture and the program are of one described platform, else
  there is nothing to compare (PROG-1, `arch-run`).
* A row names its program once a program, the source in words (`ledRun.cathode is on uno.D6`,
  `k = 4.883 mV`), the architecture or the data file in its tooltip.
* PROG-4 and DATA-10 are the same rows told in the program, so the dialog and F7 never differ. A new
  instance the program does not use is an information there.
* The Project dock marks the programs *out of sync* by the same rows without being asked, but not by
  the unused instances: `SYNC_DELAY_MS` after a change of the project, of an open tab or of the
  active one, while the dock is shown. The rows are in the tooltip.

```
 ProjectFiles: the documents and the texts (the open tabs as edited, else the disk), the entries read
   ├─► SyncEngine ─► rows ─┬─► Sync Configuration... ─► apply(model, rows): one undo step
   │                       ├─► PROG-4, DATA-10
   │                       └─► the mark of the dock, `project sync`, `--dump-project`
   └─► ProjectChecks
```

**OntologySymbols** (`ontology_symbols.h`). What the ontology pages say of the quantities, without a GUI:
the symbols introduced with their section, value and law, and the rows that compare them with the data descriptions.
DATA-9 reads the pages by it too, so the checks, the dialog and the mark of the dock never differ.

```
 ProjectFiles: the ontology pages, the data descriptions (the open tabs as edited, else the disk)
   └─► OntologySymbols ─► rows ─┬─► Update Data... ─► apply(DataEdit, rows): one undo step a table
            ▲                   ├─► DATA-9, 16, 17, 19
       tex_symbol.h: a symbol   ├─► the mark *outdated*
       alone, an equation       └─► `project update-data`
       si_units.h: a unit as a text writes it
```

**The active level** is the part of the wiring a driver asks for. The description of the driver
(hsm-to-c, The Part Drivers) says which ports may be on the pin and which wiring gives which value:

```
 "led":    "pin": {"port": ["anode", "cathode"]}
           "activeLow":  {"default": 0, "wiring": [{"pin": "anode", "value": 0}, {"pin": "cathode", "value": 1}]}
 "button": "activeHigh": {"default": 0, "wiring": [{"ground": "2", "value": 0}, {"power": "2", "value": 1}]}

 D5 ─── 1 keyRed 2 ─── 5V          the pin 5, the contact 2 on a supply: activeHigh/ 1
 5V ──[ R1 ]── anode ledRun cathode ─── D6      the pin 6 from the cathode: activeLow/ 1
```

* `BoardPins` finds all of it: the pin of a port as before, and the supply a port is on — its net,
  else the nets behind the parts in series that are no pin net. A port between a supply and the
  ground is on neither.
* The first row whose every condition holds gives the value. When none does, nothing is computed
  and the line of the author stays.
* The number of the pin is of the first port of the list that has exactly one.
* The implicit view goes the other way: the value of the program chooses the row, the row the port.

**Recorder and RecordStore** (`recorder.h`, `record_store.h`). As DATA.md:

```
 Record Measurements... ─► Recorder ─► PluginSession (protocol 2) of the action with `record`
                             │            device: the port        simulator: input {path}, run 0
                             │  ◄── line {text} ──
                             ▼
     the build line, the committed files, the DataModel ─► the header, the columns, the rows
                             │
                             ├─► RecordStore: ids, read, begin, append, end               (CsvStore)
                             ├─► RecordDocument [record]: the rows as they come
                             └─► RecordsDocument [records]: the row of the list, the plot
```

* A `Record` is a list of `RecordEntry` (a field of the header, the names of a table, a row, a summary,
  a comment, a text) in their order; a store writes the same entries. The tables, the constants, the
  findings are computed from them as they come.
* The window starts a recording with a `RecordRequest` (`smeditor_window_record.cpp`), one at a time, and
  tells its end with `recordingEnded`; the dialog, the batch verbs and the tests make the request. The
  Recorder knows no window: it has the store, the data description and a reader of the files of a commit
  in its `RecordingSetup`.
* An import goes the same way without a session: `Recorder::import()`.

* The files of the build are read by `git show <build>:<path>`: the constants of the header are
  those of the program on the device.
* A `line` goes to the output tab and to the Recorder. Those before the build are kept until the header
  can be written.

**RecordsDocument** (`records_document.h`). The list and the plot side by side:

```
 the stores of the project ─► RecordList (record_list.h): the headers, the ticks, their colours
 Recorder: begun, entries ─►        │ the ticked records with their rows
                                    ▼
 the axes, the kind ──────► RecordSeries (record_series.h): Plot {axes, series {name, color, lines}}
                                    │                            │
                                    ▼                            ▼
                            RecordPlot (record_plot.h)      --dump, the tests: no picture needed
                            the only user of JKQtPlotter
```

* The tab has no file; its `baseFile()` is the `CYBERIADA.md`, so the docks show its project. One tab a
  project, not modified ever.
* `RecordList` keeps the rows of the ticked records only. A record whose file has the size and the time
  of the last reading is not read again.
* The window computes the changed files of the records (`git diff` once per commit), as for a record tab.
* The plot is computed anew at most once in `PLOT_REFRESH_MS` while recording; the zoom of the user
  stays until the axes change.
* An export is a second plot of the same view with the colours of white paper.

### The calibration

The format and the interface are in [DATA.md](DATA.md), The calibration. No class but the window has a GUI.

```
 OntologySymbols ── the laws, their TeX ──► TexExpression (tex_expression.h)   the tree of the right side
                                                  │ evaluated for each point
 RecordStore ── the rows ──► the points ──►  LinearForm: c0 + c1 k + c2 b      a row of the equations
 DataModel ── the known, in base units ──►        │
                                             Calibration (calibration.h)       the least squares, the file
                                                  │                 │
              CalibrationSource: laws, tables, means                │
                          │                                         │
                  CalibrationDialog, calibrate ──► window ──► DataEdit: value, uncertainty, source
```

* The tree is evaluated in `LinearForm` instead of numbers: a sum adds the coefficients, a product of two forms
  that both have a found quantity, a quotient by one, a function of one have no form and name the quantities. So
  one evaluation checks that the law is linear and gives the equation of a point.
* The least squares of a few unknowns are solved in the editor: the columns are made orthogonal one by one, which
  needs no scaling (`N` is up to 1023 beside the 1 of `b`) and tells the points that do not tell the quantities
  apart; no library is added.
* `RecordPlot` selects a stretch itself: the rectangle of the plot library needs a height, a stretch is level.
* `OntologySymbols` keeps the text of a law beside the mark `law`; the parser is separate from the one of
  the symbols (`tex_symbol.h`), whose tokens it reads.

## Batch

| Verb or option | Effect |
|---|---|
| `--dump-project` | the project, its entries in the order of the text, the findings; a `sync <file> <rows>` line per program out of sync |
| `project open <dir>`, `project check` | the menu verbs; `project check` prints `== check` and a `<file>[:<line>[:<column>]]: [<element>] <severity> <rule> <message>` per finding, or `none` |
| `check` | F7 in an architecture, an automaton or a program tab: the same lines, the file only of a finding of another one |
| `project new <dir> [title="..."] [platform=<id>] [board=<type>] [without=<part>,...]` | New Project...; the parts `architecture`, `program`, `data`, `ontology`, `git`, `gitignore`; the values are quoted as those of a plugin |
| `project architecture` | Project > Architecture: the architecture that runs the active program, its implicit view, or the first entry |
| `project create-architecture [<file>] [link=no]` | Create Architecture... of the active program or view; the file by default `<program>-arch.graphml` beside it |
| `new-architecture [<platform> [<board type>]] [scheme=block]` | a new architecture, a circuit unless `scheme=block` is given (the dialog offers the block diagram first) |
| `set-implements [<file>]` | `implements/` of a circuit, relative to it; none removes it; refused in a block diagram |
| `sync-schemes [dry-run]` | Sync Schemes...: prints the rows (`== schemes`, or `none`), one a line: `[x] <file> <element> <what>: <now> -> <new> (<source>)`, `[ ]` not ticked, `[-]` one that cannot be applied with its reason; without `dry-run` applies the ticked ones |
| `create-circuit [<file>] [link=no]`, `create-block-diagram [<file>] [link=no]` | Create Circuit... of a block diagram, Create Block Diagram... of a circuit without `implements/`; the file by default `<name>-circuit.graphml`, `<name>-blocks.graphml` beside it |
| `new-architecture`, `new-element`, `new-part`, `rename-element`, `set-title`, `set-param`, `set-run`, `set-architecture`, `move-port`, `new-wire`, `rewire`, `route`, `new-junction`, `new-level`, `update-meta level|time` (the level of the diagram); `move`, `delete` and the comment verbs as in HSM | the edits (Editing) |
| `project sync [dry-run]` | prints the rows (`== sync`, or `none`), one a line: `[x] <file> <component> <parameter>: <now> -> <new> (<source>)`, `[ ]` not ticked, `[-]` one that cannot be applied with its reason; without `dry-run` applies the ticked ones |
| `open-table`, `new-quantity`, `set-quantity`, ... | the edits of a data description (DATA.md, The batch verbs of the data) |
| `project record --simulator <scenario>`, `project import-record <file> [--build <rev>]`, `--dump-record`, `project records`, `plot` | the records (DATA.md) |
| `--element-path <dirs>`, `--platform-path <dirs>` | the search paths |
| `--dump-platforms` | the platforms of the active tab's file: the folders, the descriptions with the project HAL, the findings |
| `--dump-context` | the execution context of the active program (of every machine) or architecture; the names in use, the aliases (The interface of a program) |
| `insert-event`, `new-alias`, `rename-alias`, `set-alias`, `delete-alias` | the edits of the Interface dock (The interface of a program) |
| `--dump-elements` | the element library of the active tab's file: the folders, the definitions, the shadowed files, the findings |

`--dump-project` writes the project of the active tab's file, the paths relative to its folder,
or `none` outside a project:

```
== project
project voltmeter "Вольтметр-регистратор"
ontology docs/ontology.md 6:3 "Измерение напряжения АЦП"
  description "$U = k N + b$, делитель"
architecture instrument-arch.graphml 7:3 "Прибор на Arduino Uno"
finding PROJ-2 error 9:3 file not found: data.json
```

The dump of an architecture tab lists the elements, the stored ports, the junctions, the
connections and the levels in `== document` (the library's dump) and their items in `== scene`
as the HSM ones (`Element`, `Port`, `Junction`, `Connection`, `Level`), each element followed by
the block diagram it is drawn from (`Owner: {file, [title]}`, relative to the tab), its link icons (`Link: {program|architecture, icon}`), the parts of a board
(`Component: {id, [free,] pos}`, `Timer: {id, pos}`, `New Timer: {pos}`, `Port (board): {id, type, pin}`), its architecture (`Reference: {state, name,
level, ports}`, the ports as `<name>: <kind> <side>`) and its virtual ports
(`Port (virtual): {name, pos}`), and each connection by its drawn route, its
net and its branch dots (`branches`, when it has any).

## The polygon

New standing laws, checked on the dump after every operation:

* a port lies on the border of its element;
* every segment of a wire is horizontal or vertical, and its ends lie on its port or junction;
* a junction lies on the ends of its wires;
* a stored port is wired or moved;
* the save and the reopen keep the document (`[I]`), the unused ports dropped.

## Stages

Each stage is planned on request; the code waits for the specs it depends on.

| # | Stage | Depends on |
|---|---|---|
| 1 | the dialect in libcyberiadaml, mlpp, the binding and the py/js cores; EXT-ARCH in compat-tests | the library docs; done |
| 2 | the element library files and symbols; ElementLibrary | ELEMENTS.md; done |
| 3 | the `arch` mode, read-only: open, draw, the properties, the dump | 1, 2; done |
| 4 | the editing: 4a the specs; 4b `ArchEditor` and the batch verbs; 4c the tools, the drags, the properties; 4d the link icons and the sub-architectures | 3; done |
| 5 | ProjectModel, the Project dock and menu, New Project, Open Project | 1; done |
| 6 | 6b the platforms of hsm-to-c, done; 6c PlatformCatalog, ExecutionContext, done; 6d Checks with Check Project, done; 6e the implicit view, Create Architecture, done | 4, document 6 |
| 7a | the design of the data screen; the specs | 6; done |
| 7b | DataModel, ProgramCode, DATA-1..13 in F7 and Check Project; done | 7a |
| 7c | the active level in the drivers of hsm-to-c; ProjectFiles, SyncEngine, Sync Configuration..., PROG-4, the marks *out of sync*; done | 7b |
| 7d | JsonEdit, DataEdit, the table tab, the Properties of a data description, the verbs; done | 7b, 7c (the literals, the states of the programs) |
| 7e | the scenario of the hsm-to-c session; the protocol 2, the Recorder, CsvStore, the record tab, DATA-14, DATA-15; done | 7b |
| 7f | the Records tab; JKQtPlotter, the plots; done | 7e |
| 8 | QuantitySymbols, the frames of the formalised quantities (`EDIT-DATA-2`, `docs/MARKDOWN.md`); done | 7b |
| 8b | OntologySymbols, Update Data... (`EDIT-DATA-15`, `16`), DATA-16 to DATA-19, the bar and the mark of the Project dock; done | 7d, 8 |
| 8c | the timers of a board, synced both ways (`EDIT-ARCH-32`, `EDIT-PROJ-15`, The timers of a board); done | 4, 6, 7c |
| 8d | the components of a board, gray until added (The components of a board, `EDIT-ARCH-32..34`): 8d1 the port drivers of hsm-to-c (`digital-in`, `digital-out`, `analog-in`, `pwm-out`) with their tests, the devices over the ports (hsm-to-c D40); 8d2 the built-ins and the timers on the board, their sync and checks; 8d3 the ports on the pins; done | 8c |
| 8e | the Devices and the Circuit view (`EDIT-ARCH-35..37`); done, withdrawn by 8h | 8d |
| 8f | the Interface dock and the aliases (The interface of a program, `EDIT-PROJ-16..18`): 8f1 `CGML_COMPONENT aliases` in hsm-to-c (D41); 8f2 the aliases in the context, PROG-5, the verbs, the dump; 8f3 the dock of a program; 8f4 of an architecture; done | 6, 7c, 8c |
| 8g | the names of the programs (DATA.md, `EDIT-DATA-17`, `EDIT-PROJ-19`): 8g1 `names` of the platforms in hsm-to-c; 8g2 the known names of `ProgramCode`, PROG-6, DATA-2 of the case, `ProgramNames`, the constants written and kept, the verbs, the dumps; 8g3 the rows In the programs of the table; 8g4 the constants before a platform plugin, the fixes of the findings; done | 7c, 7d, 8b |
| 8h | the block diagram and the circuit (The block diagram and the circuit, `EDIT-ARCH-38..43`): 8h1 the field `block` and the bus ports of the library, the block diagram drawn and edited, the views of 8e removed; 8h2 `implements/`, the records drawn from the block diagram, ARCH-17, ARCH-18; 8h3 Sync Schemes..., Create Circuit..., Create Block Diagram...; 8h4 the implicit view, Create Architecture, New Project and Sync Configuration on the block diagram; done | 8e, 8g |
| 9 | the calibration (DATA.md, The calibration; `EDIT-DATA-18..20`): 9a `TexExpression`, `LinearForm`, the laws of `OntologySymbols`; 9b `Calibration` with its file, DATA-20, the verb and the dump; 9c the window, the stretches of the plot, its entries in the Records tab and the table; done | 7d, 7f, 8b |

Proposed, each to be designed before it is planned:

| # | Stage | Main question |
|---|---|---|
| 10 | the simulation from the wiring: 1.5 V set on a socket, followed through the wires and the divider to the input of the converter, the scenario of the simulator written from it | which parts the editor can calculate |
| 11 | the values of an instrument: two equal instruments with their own calibrations; the values that outlive a restart (a storage module of hsm-to-c) | where the values of an instrument are stored |

After them: the devices over PWM (a motor, a servo, a dimmed LED, a relay, a water sensor); the logic
diagrams of the circuit (gates, triggers), a block of the circuit with its own diagram; the robot over the
block diagram of its parts and the kinematic scheme beside the circuit (The block diagram and the circuit).

Later, when they are needed: the sqlite and cybersphere stores, the records of states and events, ROS
on the architecture screen (after the decision whether ROS stays behind the HAL).

## Open questions

* The rotation and the mirroring of a symbol as a stored choice (the dialect has no field; the
  drawing mirrors a two-sided device of no stored port point only).
* An inspection of an architecture (the stored geometry only).
* The values that differ between the systems of one document (the calibration of two equal
  instruments): with the data description.
* A `system` block opened in place: its document drawn inside, read-only.
