# CyberiadaPro, the Cyberiada HSM Editor — Behavioural Specification

**Overview:** The document contains the requirements for the possible/required
editor behaviour. This document is used as the root specification for the test systems
used within the project.

**Document version:** 0.181 (2027-01-02), `refines/` of a circuit renamed `implements/` (`EDIT-ARCH-39`); 0.180 (2027-01-01), the minus of an expanded composite state (`EDIT-COLL-15`); 0.179 (2027-01-01), the runs handed over (`EDIT-LLM-38..42`, `EDIT-PLUG-74`, stage 8); 0.178 (2027-01-01), fewer requests of the assistant (`EDIT-LLM-37`); 0.177 (2027-01-01), the same implemented, `place` (`EDIT-LLM-35`); 0.176 (2027-01-01), the drawing of the diagrams by the assistant specified (`EDIT-LLM-31..36`, stage 7); 0.175 (2027-01-01), the dialogs of the assistant kept beside their files and the use of the models (`EDIT-LLM-29`, `30`, `EDIT-PLUG-73`); 0.174 (2027-01-01), the collapsed states implemented; 0.173 (2027-01-01), the same specified (`EDIT-COLL-1..14`, §4.26); 0.172 (2027-01-01), a new text document of the assistant (`EDIT-LLM-28`); 0.171 (2027-01-01), the tools of the MCP server described by themselves (`EDIT-LLM-27`); 0.170 (2027-01-01), the plugins as tools of the assistant (`EDIT-PLUG-72`) and the MCP server (`EDIT-LLM-27`, stage 6); 0.169 (2027-01-01), the context of the plugins and the session protocol 3 (`EDIT-PLUG-70`, `71`, stage 5); 0.168 (2027-01-01), the edits of the assistant and the project context implemented (`EDIT-LLM-6`, `7`, `14..20`, stages 3 and 4); 0.167 (2027-01-01), the server log of the assistant (`EDIT-LLM-26`); 0.166 (2026-12-31), the Assistant dock, the constructed context, the client and the summary implemented (`EDIT-LLM-3..5`, `8..13`, `22..24`, stage 2); 0.165 (2026-12-31), the model profiles and the `llm` block of a plugin implemented (`EDIT-LLM-1`, `2`, `21`, `25`, stage 1); 0.164 (2026-12-31), the summary of a long dialog (`EDIT-LLM-24`); 0.163 (2026-12-31), the language of the instructions of the assistant (`EDIT-LLM-23`); 0.162 (2026-12-31), the language model assistant specified (`EDIT-LLM-1..22`, §4.25); 0.161 (2026-12-28), the calibration implemented (`EDIT-DATA-18..20`, stage 9); 0.160 (2026-12-28), the same specified; 0.159 (2026-12-28), an event of a pin that is a port of the board is not raised (`EDIT-PROJ-13`); 0.158 (2026-12-25), the touch input, the tone and the servo of a pin, a limit several uses share (`EDIT-ARCH-34`); 0.157 (2026-12-25), a diagram with a `do` activity or several regions of a state refused with a clear message (`EDIT-IO-10`); 0.156 (2026-12-25), a drag never reparents an element into its own subtree: the drop target skips the dragged element and its descendants, so a drag over the element's own child resolves to the enclosing collection and the overlapped siblings are cleared, never left overlapping (`EDIT-NODE-6`); 0.155 (2026-12-23), the interactive grow walks the whole ancestor chain, not only the immediate parent, so resizing or moving a deeply nested child grows every container it spills out of and a reopen reproduces the geometry (`EDIT-NODE-2`, `EDIT-NODE-17`); 0.154 (2026-12-22), reopening a document reproduces its geometry: the load-time containment measures a pseudostate by its stored point, not its drawn circle, so a machine with a pseudostate on its border no longer grows by the point radius on reopen (`EDIT-NODE-17`); 0.153 (2026-12-21), the block diagram the default implemented (`EDIT-ARCH-43`, stage 8h4): the implicit view, Create Architecture..., New Project and the Scheme box of New Architecture..., Sync Configuration... reading the block diagram with the active level of the circuit refining it; 0.152 (2026-12-21), Sync Schemes..., Create Circuit... and Create Block Diagram... implemented (`EDIT-ARCH-41`, `42`, stage 8h3): the rows of a read-only tab refused, the pin of a device on any port its block variant leaves out (`EDIT-ARCH-40`), a new block at the nearest free place of the grid; 0.151 (2026-12-21), a circuit refining its block diagram implemented (`EDIT-ARCH-39`, `40`, stage 8h2): the row Drawn From, `update-meta refines` refused; 0.150 (2026-12-21), the block diagram drawn and edited (`EDIT-ARCH-38`, stage 8h1), `new-architecture ... scheme=block` (`EDIT-ARCH-43`); 0.149 (2026-12-21), the block diagram and the circuit specified (`EDIT-ARCH-38..43`, stage 8h), the views of stage 8e withdrawn (`EDIT-ARCH-35..37`); 0.148 (2026-12-21), the names of the programs implemented (`EDIT-DATA-17`, `EDIT-PROJ-19`, stage 8g): the fixes named by their name; 0.147 (2026-12-20), the names of the programs specified (`EDIT-DATA-17`, `EDIT-PROJ-19`, stage 8g): the rows In the programs of the table bound by one cell, the constants of the data written before an action of a platform plugin and kept in the program, PROG-6 of a name declared nowhere, DATA-2 of a lowercase constant, the fixes of the findings in the Diagnostics; 0.146 (2026-12-20), the Interface dock and the aliases implemented (`EDIT-PROJ-16..18`, stage 8f): a note at the pointer in place of the status bar, a double click of a read-only tab shows the uses; the Panels toolbar (`EDIT-UI-9`) marked open, never built; 0.145 (2026-12-20), the Interface dock, the events and the methods of a program with its aliases, specified (`EDIT-PROJ-16..18`, stage 8f, its place in `EDIT-UI-6`, `EDIT-UI-9`); 0.144 (2026-12-20), new text scrolls a plugin output to its tail (`EDIT-PLUG-17`); 0.143 (2026-12-20), the Devices and the Circuit view of an architecture implemented (`EDIT-ARCH-35..37`, stage 8e), Delete of an item of the tree the view hides; 0.142 (2026-12-20), the components of a board and the ports on its pins implemented (`EDIT-ARCH-32..34`, `EDIT-PROJ-15`, stage 8d); 0.141 (2026-12-20), the Devices and the Circuit view of an architecture (`EDIT-ARCH-35..37`), a port and a device on one pin a warning (`EDIT-ARCH-34`), stage 8e; 0.140 (2026-12-20), a junction of two wires removed by a double click, the icon of a junction (`EDIT-ARCH-10`, `EDIT-ARCH-21`); 0.139 (2026-12-20), the components of a board, gray until they are added, and the ports on its pins specified (stage 8d, `EDIT-ARCH-33`, `34`, `EDIT-PROJ-15`); 0.138 (2026-12-20), the boards of New Project and New Architecture limited to the one of the platform chosen (`EDIT-PROJ-4`, `EDIT-ARCH-1`); 0.137 (2026-12-20), the timers of a board, synced both ways, implemented (stage 8c, `EDIT-ARCH-32`, `EDIT-PROJ-15`, with `EDIT-PROJ-7`, `13` and `EDIT-ARCH-17`); 0.136 (2026-12-20), the same specified; 0.135 (2026-12-19), the modules as objects of hsm-to-c D38 (`clock.now()`), a part with no element (`software`, the timer) out of the implicit view and of PROG-4 (`EDIT-PROJ-13`, `EDIT-PROJ-3`); 0.134 (2026-12-19), PROG-3 an error, the events typed in listed in `events/` (`EDIT-PROJ-13`); 0.133 (2026-12-19), a raster export of a diagram too large to draw at full size scaled down uniformly to fit a bounded image so PNG export succeeds for any document, the vector formats kept exact (`EDIT-IO-2`, `EDIT-IO-6`); 0.132 (2026-12-19), a full-geometry architecture drawn at its stored sizes so the drawing reproduces across toolchains, the texts fitting in, with `normalize-geometry` to migrate a file (`EDIT-ARCH-31`); 0.131 (2026-12-18), the data updated from the ontology implemented (stage 8b, `EDIT-DATA-15`, `16`, DATA-16 to DATA-19 in `EDIT-DATA-1`, the mark and the bar of the Project dock in `EDIT-PROJ-2`); 0.130 (2026-12-18), the same specified; 0.129 (2026-12-18), a data description opens as its table from everywhere, a link of a Markdown tab included (`EDIT-DATA-9`); 0.128 (2026-12-18), the new documents on the main toolbar (`EDIT-UI-10`), the toolbars at the top
in two rows, the plugin ones in the second (`EDIT-UI-11`, `EDIT-PLUG-6`), the Zoom toolbar always whole, in an
architecture too (`EDIT-TOOL-7`); 0.127 (2026-12-18), Delete on only with something to delete (`EDIT-TOOL-19`), the
metainformation never deleted (`EDIT-META-2`), the view tools on again after a tab of another kind (`EDIT-DOC-3`); 0.126 (2026-12-18), the black preview of the gestures of an architecture
(`EDIT-ARCH-30`); 0.125 (2026-12-18), the alias of a port drawn after its name (`EDIT-ARCH-4`); the
platforms of New Architecture and New Project with their boards, `(none)`, a board choosing its platform, a line
when none is described (`EDIT-ARCH-1`, `EDIT-PROJ-4`); 0.124 (2026-12-17), the end segments of a wire dragged, the blocks resized, Route
Again, the texts of a block fitted (`EDIT-ARCH-4`, `5`, `8`, `9`, `15`, `23`, `28`, `29`); 0.123 (2026-12-17), Settings... saves with a required plugin value left
empty (`EDIT-PLUG-7`); 0.122 (2026-12-17), the frames of the formalised quantities implemented (stage 8, `EDIT-DATA-2`); 0.121 (2026-12-17), the frames of the formalised quantities in detail (stage 8, `EDIT-DATA-2`, the role `quantity` in `EDIT-COLOR-1`, `2`, `6`, `7`); 0.120 (2026-12-17), the Records tab with the plots implemented (stage 7f, `EDIT-DATA-7`, `14`,
of `EDIT-DATA-8` the rest, the entry Records in `EDIT-PROJ-3`); 0.119 (2026-12-17), the recordings implemented (stage 7e, `EDIT-DATA-3..6`, `EDIT-PLUG-68`,
of `EDIT-DATA-8` all but `project records`, DATA-14 and DATA-15); 0.118 (2026-12-17), the table of a data description implemented (stage 7d, `EDIT-DATA-9..13`, `EDIT-DATA-1` in
the table, its docks in `EDIT-UI-6`, the entries of the dock and of the menu in `EDIT-PROJ-2`, `3`); 0.117 (2026-12-17), Sync Configuration... with the active level of the wiring implemented
(stage 7c, `EDIT-PROJ-7`, `EDIT-PROJ-14`, of `EDIT-PROJ-2` the marks *out of sync*, of `EDIT-PROJ-9` `project sync`);
0.116 (2026-12-17), the checks of the data descriptions implemented (stage 7b,
`EDIT-DATA-1`, `EDIT-PROJ-13` with DATA-10 and DATA-11); 0.115 (2026-12-17), stage 7 specified:
the two tabs of a data description with its table (`EDIT-DATA-9..13`), the records and their plots
(`EDIT-DATA-3..8`, `14`), the sync
with the active level found in the wiring (`EDIT-PROJ-7`, `EDIT-PROJ-14`), the sources of the
recordings (`EDIT-PLUG-68`), the modes `data`, `record` and `records`; 0.114 (2026-12-16), the parts in series between a device and its pin
(`EDIT-ARCH-15`), the renamed boundary ports followed (`EDIT-ARCH-26`), the wires of two nets never
drawn as joined (`EDIT-ARCH-27`), the round trip of a submachine state renumbered `EDIT-IO-9`
(`EDIT-IO-7` was given twice); 0.113 (2026-12-16), the implicit view and Create Architecture implemented
(stage 6e, `EDIT-PROJ-3`, `9`, `EDIT-ARCH-16`, `EDIT-MODE-16`); 0.112 (2026-12-16), the checks of the architectures, the programs and the
project implemented (stage 6d, `EDIT-PROJ-6`, `13`, `EDIT-ARCH-15`, `EDIT-MODE-9`, `EDIT-PLUG-15`); 0.111 (2026-12-16), the platforms and the execution context implemented (stage
6c, `EDIT-PROJ-4`, `10`, the display of `13`, `EDIT-ARCH-2`, `3`, `12`, `EDIT-PLUG-67`); 0.110 (2026-12-16), the platforms, the execution context, the checks of a
project and the implicit architecture specified in detail (stage 6, `EDIT-PROJ-3`, `4`, `6`, `9`,
`10`, `13`, `EDIT-ARCH-2`, `12`, `15`, `16`, `EDIT-MODE-9`, `EDIT-PLUG-15`, `67`); 0.109 (2026-12-15), the comment links of an architecture (`EDIT-ARCH-25`,
`EDIT-STRUCT-12`); 0.108 (2026-12-15), the snap of an architecture and the ends of its wires
moved (`EDIT-ARCH-23`, `EDIT-ARCH-24`); 0.107 (2026-12-15), the routing of an architecture
repeated only for a
changed drawing (`EDIT-ARCH-22`); 0.106 (2026-12-15), the project dock and menu, Open Project and New Project
implemented (stage 5, `EDIT-PROJ-1..5`, `12`, of `EDIT-PROJ-9` the verbs of the stage); 0.105 (2026-12-15), the project dock and menu, Open Project and New Project
specified in detail (stage 5, §4.22, `EDIT-PROJ-1..5`, `9`, `12`); 0.104 (2026-12-15), the sub-architectures implemented (stage 4d, §4.23,
`EDIT-ARCH-18..21`): an architecture not saved yet takes no reference, a system block is drawn as
wide as its title; 0.103 (2026-12-15), the sub-architectures, the link icons of the programs and
the architectures and the architecture icon specified (stage 4d, §4.23, `EDIT-ARCH-18..21`), several
architectures in a project (`EDIT-PROJ-6`); 0.102 (2026-12-15), the editing of an architecture in the window
implemented (stage 4c, §4.23): the tools, the drags, Rename, File > New > Architecture... and the
Properties; 0.101 (2026-12-15), the editing of an architecture by the batch verbs
implemented (stage 4b, §4.23), the room kept by a pushed item counts the texts; 0.100 (2026-12-15), the editing of an architecture specified (stage 4,
§4.23: the board asked by File > New > Architecture..., the tools of the library until the
platform catalog, F2 Rename, the verbs `set-title` and `set-run`); 0.99 (2026-12-14), the element library (`EDIT-PROJ-8`, `EDIT-PROJ-11`,
implemented; the platform path moved to `EDIT-PROJ-10`; the name, the platform and the
instances of an architecture in its metainformation Properties, `EDIT-ARCH-2`; an
architecture read and drawn, read-only, §4.23; its blocks fitted to their texts and its wires
routed round them, `EDIT-ARCH-4`, `EDIT-ARCH-7`); 0.98 (2026-12-13), the projects, the
architecture mode and the records (`EDIT-PROJ`, `EDIT-ARCH`, `EDIT-DATA`, specified)

**Related authorities:**

- PNST 984-2024 — the HSM (ПРИМС) diagram semantics (states, regions,
  pseudostates, transitions); the source for the structural rules.
- PNST 1044-2025 — the CyberiadaML-GraphML serialization; checked by the
  separate `cyberiadaml-compat-tests` suite. This document does **not**
  re-check the format; it checks only that the editor round-trips through it.
- UML2 Statecharts (`docs/UML2-statecharts.pdf`) — the semantic background.

## 1. Purpose

The Cyberiada-GraphML format has a standard and a conformance suite; the editor's
*behaviour* should have also. The editor's testing system requires the ground truth to
check the operations results which user sees on the screen and evaluates according to her
semantical estimations.

This document externalises that specification: the requirements the editor must
satisfy, each written so a test can check it against the batch dump. It is the
single source for both test suites:

- the good-file `ctest` layers (`docs/TESTING.md`) — fixed cases per requirement;
- the exploratory polygon (`docs/POLYGON.md`) — the requirements become the
  standing laws its oracles check after every operation.

## 2. How a requirement is checked

Every requirement carries a **level** — MUST (required), SHOULD (recommended), MAY
(allowed) — and a **check kind** that says how it connects to the offscreen behaviour in
the dump:

- **[C] crash-free** — the operation completes and leaves a loadable document;
  checked by running it and inspecting the exit and the reload.
- **[U] universal law** — a property quantified over the *whole* model or scene
  that must hold after *any* operation (an editing-mode invariant — see Modes).
  Checked by graph/rectangle arithmetic on the dump, with no prediction of the
  specific operation — this is the machine form of a person's "that looks wrong".
  A [U] law names the exact offending pair, so it reproduces minimally.
- **[A] action-effect** — the specific result an operation must produce (a
  placement, an offset, a rename). Checked by predicting it in the shadow model
  and comparing.
- **[I] identity** — undo/redo or save/reopen returns the prior state exactly.

Requirement identifiers use `EDIT-<AREA>-<n>`.

A requirement records its **source** (an authority clause, or *design* for editor-specific
behaviour) and its additional **status** - *open* (still in discussion, temporary
exception, etc.)

### Editing and inspection modes

The mode of a tab (§4.14, `docs/MODES.md`) decides whether the geometric requirements are
enforced:

- **Editing** (an HSM or FA tab, the default): operations mutate the document and the editor's
  *recovery* keeps it spec-compliant — a container grows to fit its content (`EDIT-NODE-2`), a grown,
  dropped or reparented element pushes its siblings clear (`EDIT-NODE-6`), and the geometry is
  reconstructed on request - rebuilt from scratch, or *updated*: the drawn elements keep
  their places and the geometry-less ones are laid out around them. The `[U]` geometric laws hold after every operation because this
  recovery maintains them. The read-only flag of a tab refuses the operations and keeps the
  recovery.
- **Inspection** (an HSM inspection tab, also both sides of an HSM diff tab): the document is
  read-only, read and drawn as faithfully as possible to its stored geometry — the recovery is
  suspended, so a loaded diagram may break the `[U]` geometric laws and is shown as-is (see
  §4.10). No operation runs, so nothing enforces or breaks a law.

A `[U]` geometric law is therefore an **editing-mode** invariant, and the test system checks
it in editing tabs; an inspection tab is where a non-compliant diagram is read without change.

## 3. Where the specification sits

```
  authority                   this specification              checks
 ┌───────────┐  semantics    ┌──────────────────┐  law kind  ┌──────────────┐
 │ ПНСТ 984  │──structure───▶│ STRUCT  SEM      │───[U]─────▶│  model+scene │
 │ UML2      │               ├──────────────────┤            │  dump        │
 ├───────────┤  geometry     │ NODE  EDGE  TEXT │───[U]/[A]─▶│              │─▶ polygon laws
 │ editor    │──interaction─▶│ TOOL INSPECT DOC │───[A]─────▶│  graph +     │   (every round)
 │ design    │  history      │ HIST  PLUG  MODE │───[I]/[A]─▶│  rectangle   │
 ├───────────┤               ├──────────────────┤            │  arithmetic  │─▶ ctest cases
 │ ПНСТ 1044 │──round-trip──▶│ ROBUST IO META   │───[I]/[C]─▶│              │   (per requirement)
 └───────────┘               └──────────────────┘            └──────────────┘
```

**Dump implementation.** The batch dump already exposes every graphical object offscreen —
`== document` (the model tree: ids, names, actions, geometry) and `== scene` (every scene
item with its role and `pos`/`rect`, absolute rect computable). A [U] law is a predicate
over those rows; nothing more than the existing dump is needed.

## 4. Requirements

### 4.1 Robustness — ROBUST

- `EDIT-ROBUST-1` MUST [C]: every editing operation on a valid document
  completes without crashing or hanging. *design.*
- `EDIT-ROBUST-2` MUST [C]: after any sequence of operations the document stays
  internally consistent and can be saved and reopened. *design.*
- `EDIT-ROBUST-3` MUST [C]: an operation that cannot apply is refused with no partial
  document mutation. The cancellation could be followed by an error (a second initial
  pseudostate per level) or be silent (a bad/repeated state name). *design.*

### 4.2 Structure and semantics — STRUCT / SEM

- `EDIT-STRUCT-1` MUST [U]: every element id is unique in the document. *PNST 1044*
- `EDIT-STRUCT-2` MUST [U]: a state's name is non-empty and unique among its
  siblings; a pseudostate may keep an empty name; if set, it must follow the same
  uniqueness rule. *PNST 984*
- `EDIT-STRUCT-3` MUST [U]: the containment tree is a forest rooted at the state
  machines — one parent per element, no cycle. *PNST 1044*
- `EDIT-STRUCT-4` MUST [U]: a transition's source and target resolve to elements
  of the same state machine. The invariant holds on creation and on an endpoint
  retarget alike: a retarget that would bind an end to an element of another machine
  is refused and the endpoint stays put. Reparenting a node into another machine is
  allowed, but any transition it leaves no longer sitting in the one machine of both
  its ends is deleted as part of the move (an endpoint leaving a machine removes its
  edge, like a delete does — `EDIT-STRUCT-5`). *PNST 1044*
- `EDIT-STRUCT-5` MUST [U]: deleting an element removes its whole subtree and
  every incident transition — no dangling endpoint. The only exception is a state
  machine. Deleting a state machine just removes the geometry and makes the element
  invisible. Clearing the border preserves the content's absolute position (the children
  are re-based back to global coordinates, the inverse of adding a border) and the now
  frameless machine is re-anchored to the origin, so the live scene matches a reload. *design*
- `EDIT-STRUCT-6` MUST [U]: a state with children is composite, a leaf is
  simple and is a state or a pseudostate. *PNST 984*
- `EDIT-STRUCT-7` MUST [U]: a state might contain several blocks: a header block with the
  state name, entry/exit behavior blocks with actions, internal transition blocks with
  actions, and for composite states - a content block containing a region with the
  children. *PNST 984*
- `EDIT-STRUCT-8` MUST [U]: a comment may carry subjects — a link to a target element, to
  a fragment of a target's name, or to a fragment of its data. *PNST 984*
- `EDIT-STRUCT-9` MUST [U]: deleting an element strips every subject that referenced it
  (the link goes, the comment stays); a copy or a reparent rebinds the subject to the
  moved or copied element. The link itself is drawn by `EDIT-EDGE-6` and `EDIT-EDGE-17..21`.
  *design*
- `EDIT-SEM-1` MUST [U]: at most one initial pseudostate per region (per level);
  a second is refused. *PNST 984*
- `EDIT-SEM-2` MUST [U]: transition endpoints follow the rules — a source is a state,
  an initial pseudostate or a choice; a target is a state, a final state, a choice, a
  terminate or a history pseudostate (shallow or deep). A history pseudostate may also be
  the source of at most one optional default transition; it is not required. *PNST 984*
- `EDIT-SEM-3` SHOULD [U]: a choice pseudostate's outgoing transitions are
  guarded. Only one guard is allowed to have `else` guard. *PNST 984*
- `EDIT-SEM-4` MUST [U]: a submachine state references a state machine by id (internal) or
  URI (external); the only children it may hold are entry/exit points, which act as its
  connection-point references, bound by name to the referenced machine's entry/exit. *PNST 1044 8.1*
- `EDIT-SEM-5` MUST [U]: entry/exit endpoint direction is the mirror of the container — on a
  submachine-state connector an entry point is a transition target only and an exit point a source
  only; a standalone entry/exit point in a state machine is reversed (entry = source only, exit =
  target only). *PNST 984*
- `EDIT-SEM-6` MUST [U]: a shallow history pseudostate restores the last active substate of its
  enclosing region; a deep history restores the full nested active configuration; the single
  optional default transition is taken when the region was never entered. A region holds at most
  one shallow and at most one deep history (one of each); a second of a kind is refused. *PNST 984*
- `EDIT-STRUCT-10` MUST [U]: a state carries at most one `entry/` and at most one `exit/`
  behaviour block (and at most one `do/`; the editor refuses such a file, `EDIT-IO-10`). *PNST 1044 6.8.1*
- `EDIT-STRUCT-11` MUST [A]: a state machine with no geometry is not drawn on the scene; the
  element tree marks it — its name is shown in square brackets and its icon greyed — while the
  inline-rename value stays the plain name. *design*
- `EDIT-STRUCT-12` MUST [U]: a subject's target is an element of the comment's state machine —
  a state, a pseudostate, a choice, another comment or a transition — never the state machine
  itself nor the comment itself; a name or data fragment is non-empty and lies inside one field
  of the target's text, searched in this order (the first occurrence is the commented one):

  ```
  target                     name fragment               data fragment
  state                      the name                    each action in turn: the event,
                                                         the guard, the behaviour
  transition (no name)       -                           the event, the guard, the behaviour
  comment                    the name                    the body
  pseudostate, choice        the name                    -
  ```

  A fragment spanning two fields or holding a keyword or a separator (`entry/`, `[`, `/`) is
  refused, as the strict reading of PNST 1044 does. A transition carries no name, so a **name**
  fragment on a transition is refused — only a data fragment of its label is valid (PNST 1044 8.5,
  `CGML-8.5-4`). A link or a retarget breaking these rules is refused and the subject stays as it
  was. In an architecture the targets are those of `EDIT-ARCH-25`. *PNST 1044 6.7/8.5*
- `EDIT-STRUCT-13` MUST [U]: an edit of the target's text that leaves no field holding a
  fragment turns that subject into an element subject of the same target in the same undo
  step; the link keeps its source point and gets the box of `EDIT-EDGE-6`. *PNST 1044 6.7*
- `EDIT-SEM-7` MUST [U]: an entry point and an exit point carry a non-empty name; a new point
  gets a unique default name. *PNST 1044 8.3.1*
- `EDIT-SEM-8` MUST [U]: a submachine state never references the state machine that contains it;
  an internal reference names a state machine of the document, otherwise the reference is an
  external URI. *PNST 1044 8.1.1*

### 4.3 State machines/states/pseudostates/comments geometry and layout — NODES

The `[U]` laws below are editing-mode invariants: the editor's recovery maintains them after
each operation (grow-to-fit, push-siblings). An inspection tab suspends them and shows the stored
geometry as-is (see Modes and §4.10).

Three geometries are distinct and must not be conflated (PNST 1044 §7.2 defines the first two;
the third is a derived display value the format does not store):

- **element geometry** — an element's own rect (top-left + size) or centre point (`EDIT-NODE-3`)
  + known radius; rect sizes are advisory and the editor may size them to the content (PNST 1044).
- **state-machine geometry** — a state machine's own `dGeometry` rect: its drawn border and the
  frame that lays out its content (`EDIT-NODE-1`, `EDIT-NODE-4`). It is the machine's own rect,
  **not** a box that must enclose everything drawn.
- **document bounding rect** — the union of *everything drawn* across the state machines. It is
  derived, the format stores nothing for it, and it may extend beyond the state-machine rects
  (`EDIT-NODE-12`, `EDIT-NODE-13`).

- `EDIT-NODE-1` MUST [U]: a parent's rect contains every child's rect with a
  margin. The parent's rect should consider the actual region rect available for children
  (the whole rect minus a header, other blocks, etc.) *design*
- `EDIT-NODE-2` MUST [U]: when an operation would leave a child outside its parent, the
  editor grows the parent to fit; a parent never shrinks below its content — a resize through
  the model (the `move` verb) re-contains the children just as the interactive border drag does.
  Adding new content (by `move`, `new-state` or `new-comment`) grows the parent (see also
  `EDIT-NODE-5`, `EDIT-NODE-11`): a comment shown inside a state is given its text-sized geometry so
  the state grows to contain it. A drag that
  moves a child within its own parent grows the parent to keep it inside the same way
  (snap-to-grid included); a dragged element is never relocated away from where it is
  dropped. The grow walks the whole ancestor chain, not only the immediate parent: resizing
  or moving a child nested several levels deep (a comment in a composite state inside another
  composite, say) grows every enclosing container it would otherwise spill out of, about the
  centre, so no grandparent is left too small and a save then reopen reproduces the geometry
  (`EDIT-NODE-17`). A loaded document is recovered the same way: a composite whose child the title
  band pushed past the stored border is grown to contain it (sizes are advisory, PNST 1044
  7.2.2; an inspection tab shows the stored geometry as-is and is exempt). *design*
- `EDIT-NODE-3` MUST [A]: an element's point is its centre; a top-level element
  is in absolute coordinates, a nested one relative to its parent's centre, and one nested
  in a composite state relative to the centre of its region (`EDIT-NODE-15`).
  *PNST 1044 7.2.1*
- `EDIT-NODE-4` SHOULD [U]: a state machine without a rect frames the union of
  its content and sits at the origin; several rect-less machines would share
  the origin, so the geometry reconstruction of a document with several
  machines gives every machine its rect and places the machines side by side.
  The reconstruction and the update lay the comments out inside their own
  containers - a linked comment beside the element of its container that holds
  the subject, the others on a shelf after the content - and the containers and
  the machine border grow around them (`EDIT-NODE-1`). *design*
- `EDIT-NODE-5` MUST [A]: a state, a comment, and a state machine resize directionally - a drag
  of the right or bottom border (or the corner between them) grows that side; a drag of the top or
  left border moves the element. A state and a machine clamp to their content; a comment holds none.
  A container resize holds the absolute position of every contained element (a state, a pseudostate
  including a rect choice, and a comment alike); only the dragged edge extends, no child is
  relocated. A child without stored geometry is laid out by the scene and is neither counted in the
  content the resize clamps to nor relocated by it, so sizing and holding cover the same children;
  the editor never fabricates a rectangle for such a child (`EDIT-ROBUST-1`). *design*
- `EDIT-NODE-6` MUST [U]: sibling elements do not overlap. A grown element pushes the siblings it
  grows into outward by its growth. A dropped element - a drag released within its parent or the
  `move` verb - stays where it is dropped (`EDIT-NODE-2`) and each sibling it overlaps moves out the
  shorter way, away from it, to the placement gap. A pushed sibling that lands on another settles
  in the nearest free slot, and the parent grows to re-contain them. A drop never reparents an
  element into its own subtree: the drop target skips the dragged element and its descendants, so a
  drag whose centre falls over the element's own child still resolves to the enclosing collection
  and its siblings are cleared, never left overlapping. *design*
- `EDIT-NODE-7` MUST [U]: If an element is separated from parent it should be placed on
  the top level of hierarchy not overlapping the parent and the rest of the elements, but
  close to the parent. *design*
- `EDIT-NODE-8` MUST [U]: a state's blocks are stacked vertically top-to-bottom (if
  available): the name block, the entry action block, the internal transition blocks, the
  content block with a region for composite states, the exit action block. If a simple
  state has no actions the header block is not drawn and the state name is drawn in the
  center of a state. *PNST 984*
- `EDIT-NODE-9` MUST [U]: a comment name is shown in the top of the element if set. *PNST
  984*
- `EDIT-NODE-10` MUST [U]: a node with a colour is drawn in it — the outline of a state, a
  composite, a submachine state, a state machine, a choice, a comment or a terminate; the fill of
  an initial, a history, or an entry/exit pseudostate; the outer-circle outline and the inner-circle
  fill of a final. A history pseudostate is drawn as a small circle like an initial, carrying an `H`
  (shallow) or `H*` (deep) glyph; an entry point is a small empty circle and an exit point a small
  empty circle with an inscribed cross, as on the tool icons (a terminate keeps its heavy cross to the
  corners); a submachine state is drawn like a state carrying a submachine marker.
  The selection highlight overrides it while selected. *design*
- `EDIT-NODE-14` MUST [U]: an entry/exit point that is a submachine state's connector lies on that
  state's border and stays on it when moved; a standalone entry/exit point in a state machine may lie
  on the border or anywhere inside it. A point is not content the border must contain: moving or
  creating one near the border never grows the parent (`EDIT-NODE-2` does not apply), and a point
  does not floor the parent's resize (`EDIT-NODE-5`), like a comment. *PNST 1044 8.1/8.3*
- `EDIT-NODE-11` MUST [A]: an auto-sized comment's box follows its body text; changing the body
  re-lays-out the box so its live geometry matches a save/reopen (keeps `EDIT-IO-1`). *design*
- `EDIT-NODE-12` MUST [U]: the document bounding rect is the union of everything drawn — the
  state-machine rects and every element geometry that reaches past a border: a point pseudostate's
  drawn circle/rhombus, a terminator marker, an entry/exit point, a transition `dLabelGeometry`
  rect, a comment link. It may exceed the state-machine rects. It is derived, not part of the
  serialization (PNST 1044), so the editor recomputes it on load; a stored or cached bounding
  that disagrees with the recomputed one is corrected, never a reason to refuse the document. A
  document with valid element geometry always loads (see `EDIT-ROBUST-2`). *PNST 1044*
- `EDIT-NODE-13` MAY [U]: an element's geometry may reach beyond the state-machine border — a point
  pseudostate (initial/final/choice/history) near the border whose drawn shape overhangs it, an
  `exitPoint`/entry point on the border (PNST 1044), a transition label. The standard imposes
  no containment at the state-machine level, so this is not a violation: `EDIT-NODE-1` containment
  is checked only for the rect children of a rect state, never against the state-machine frame.
  *PNST 984/1044*
- `EDIT-NODE-15` MUST [I]: a composite state's region is stored: the state rect less its bands -
  the header (the name, the entry, the internal transitions), the footer (the exit) and the side
  margins it was stored with - and the nested elements are placed in it (`EDIT-NODE-3`). A document
  with the meta parameter `regionGeometry/ stored` is drawn from its region rects. A document
  without it (an earlier editor's or another tool's) is drawn with the regions computed from the
  texts, as it was seen before, and the editor then holds them as stored: a save writes every
  region rect and the marker, so the other tools read the nested elements where the editor drew
  them. A state promoted to composite gets its computed region. A composite without a rect has no
  bands: its region is centred on it, so its nested elements are drawn where the model places them.
  A resize keeps the bands; the region never follows the font or the text visibility. *PNST 1044
  6.5.1, 6.9*

```
 a composite        the header band: name, entry, internal transitions
 +-----------+ --
 |  Moving   |   } the header  (state top .. region top)
 | entry/... |
 |+---------+| --
 ||  region || } the nested elements, relative to the region centre
 |+---------+| --
 | exit/...  |   } the footer  (region bottom .. state bottom)
 +-----------+ --
```

- `EDIT-NODE-16` MUST [A]: a change of a composite's text (its name or an action) gives the
  changed band the height of its text in the current font: the state border moves, the region and
  the nested elements keep their places. A simple state whose texts no longer fit after a change of
  its text grows down by the missing height, its top and texts keeping their places; it never
  shrinks on its own. A font change moves nothing: a text wraps to the state
  width and one taller than its band is cut at the band with an ellipsis, the whole text in its
  tooltip; the text being edited is shown whole. *design*
- `EDIT-NODE-17` MUST [I]: reopening a saved document reproduces its geometry. The load-time
  containment, which grows a state machine or a composite about its centre so a child that spilt
  past its border is held again (`EDIT-NODE-15`), measures a pseudostate by its stored point, not
  by its drawn circle: a border that already bounds the point centres, as a save writes them, is
  left as it is, so a machine whose initial or final pseudostate sits on its border does not grow
  by the point radius on each reopen. An interactive move of a pseudostate still extends its
  container to keep the whole circle inside. *design*

### 4.4 Transitions/comment links geometry and layout — EDGES

- `EDIT-EDGE-1` MUST [U]: an endpoint of a rect elements (a state, a comment) lies on the
  elements border; the rounded corners of a state are a part of it, so an endpoint released on
  one stays on its arc (`EDIT-EDGE-15`) and a load keeps it there. An endpoint without a stored point lies on the border of its node
  toward the other end (a vertex at its centre), within tolerance. Resizing a node holds each
  attached endpoint at its absolute position while its border did not move (a point on a
  perpendicular border stays put), and keeps an endpoint whose edge moved attached to the new
  border. This holds however the node geometry changes — an interactive border drag, a move or
  resize through the model, a grow to fit the children, a reparent — so a transition never hangs
  off a state that was moved, resized or reparented. Dragging an endpoint onto the centre of its
  own node leaves no border ray to project it onto; the endpoint then holds where it was rather
  than collapsing off the border (a self-loop endpoint dragged to the node centre keeps its
  place). A loaded document is recovered the same way:
  an endpoint stored off its border is snapped onto it on load (an inspection tab shows it as
  stored, `EDIT-INSPECT-*`). *design*
- `EDIT-EDGE-2` MUST [U]: an endpoint of a point-based circle elements (initial
  pseudostate, final state, history pseudostate, or entry/exit point) lies on the border of the
  drawn element, not the center. *design*
- `EDIT-EDGE-3` MUST [U]: an endpoint of the rest point-based elements (terminator) lies
  on the center. *design*
- `EDIT-EDGE-4` MUST [U]: an endpoint of a choice element lies on vertexes of the
  rhombus. The end of a comment link is the exception: its comment point lies anywhere on
  the rhombus border (`EDIT-EDGE-17`). *design*
- `EDIT-EDGE-5` MUST [U]: a transition line finishes with an arrow. *PNST 984* 
- `EDIT-EDGE-6` MUST [U]: a comment link is a dashed line from the comment to its subject; a
  link to an element (a node or a transition) finishes with a small black box at the target, a
  link to a fragment has no box: the fragment is underlined instead (`EDIT-EDGE-21`).
  *PNST 984 7.2.7*
- `EDIT-EDGE-7` MUST [A]: a rebind moves the endpoint to the new node; the
  transition then connects the new pair. The identity of endpoints, not the id,
  which may be renamed). *design*
- `EDIT-EDGE-8` MUST [U]: a self-loop stays a loop unless an endpoint is dragged
  onto a non-ancestor node; it is drawn outside its state (`EDIT-EDGE-22`). *design*
- `EDIT-EDGE-9` MUST [A]: adding, moving or removing a polyline point changes
  only that point; the endpoints stay. A point is removed by double-clicking its
  dot or pressing Delete on it. *design*
- `EDIT-EDGE-10` SHOULD [U]: transition (lines and polylines) should not cross state
  borders if possible *design*
- `EDIT-EDGE-11` MUST [U]: a transition's label geometry is a rect — the live and persisted
  geometry of the label, migrated from a legacy label point when only a point is stored. *design*
- `EDIT-EDGE-12` SHOULD [U]: a transition's label sits near its path by default.
- `EDIT-EDGE-13` SHOULD [A]: the label position and size can be changed — dragged to move,
  resized by the corner handles under the selection tool, edited in the properties view, and
  driven by the `label <x y w h>` verb. An in-place text edit re-fits the box to the new text's
  natural width (it shrinks as well as grows); a manual corner-handle width is superseded by the
  next text edit. *design*
- `EDIT-EDGE-14` MUST [U]: a transition with a colour draws its line and arrow in it; the
  selection highlight overrides it while selected. *design*
- `EDIT-EDGE-15` MUST [A]: with snap on, an endpoint placed by a drag or a release bind on a
  straight edge of a rect node stays on that edge and slides along it to the nearest grid line
  within the edge; on a rounded corner, or on an edge with no grid line, it keeps the plain
  projection. Pseudostates and choices keep `EDIT-EDGE-2/3/4`; the coordinate locked by `Ctrl`
  keeps the neighbour's. The node under the cursor itself takes the endpoint, so a snapped point
  never misses a small node. *design*
- `EDIT-EDGE-16` MUST [A]: with snap on, a polyline point placed, moved or inserted by a gesture
  lies on a grid crossing in scene coordinates, whatever the size of the drag steps. A seeded
  self-loop has its endpoints snapped by `EDIT-EDGE-15`, its out-levels on grid lines past the
  border and its segments orthogonal. The label box is not snapped. *design*
- `EDIT-EDGE-17` MUST [U]: a comment link starts on the comment border and ends on the target
  border by `EDIT-EDGE-1..3`, on a choice anywhere on the border of its rhombus (not only on the
  vertexes of `EDIT-EDGE-4`), or on the transition path for a transition target; an end without
  a stored point attaches toward the other end at display time, a drawn or dragged end slides
  along the border, and a resize of the target puts it back on the new border.
  *PNST 1044 9.1.1*

```
        /\            a transition ends on a vertex (EDIT-EDGE-4),
       /  \  ■ - - -  a comment point anywhere on an edge
       \  /
        \/
```
- `EDIT-EDGE-18` MUST [U]: a link drawn in the editor stores its source point and, unless it
  points at a fragment, its target point, so a saved document has a source point on every link;
  the geometry reconstruction computes the link points and the geometry update fills only the
  missing ones. *PNST 1044 9.1.2*
- `EDIT-EDGE-19` MUST [U]: a link is drawn only while both the comment and the target are drawn,
  and follows the moves and resizes of both ends as a transition does (`EDIT-EDGE-1`).
  *PNST 1044 9.1.2*
- `EDIT-EDGE-20` MUST [A]: a selected link shows a source handle sliding along the comment
  border and a target handle sliding along the target border; dropping the target handle on
  another element retargets the subject under `EDIT-STRUCT-12`. Delete or the link context menu
  removes the subject, never the comment. *design*
- `EDIT-EDGE-21` MUST [U]: a fragment link underlines the commented occurrence
  (`EDIT-STRUCT-12`) in the drawn text of its target — every line of a wrapped fragment — and
  ends at the middle of the first underline segment. While that text is hidden or edited in
  place, on a choice and for a fragment not drawn, the link ends on the target border by
  `EDIT-EDGE-17`, still without the box. *PNST 984 7.2.7, PNST 1044 9.1.1*

```
   ┌────────────────────────────┐
   │          Moving            │
   │ entry/ motor.on()          │        ┌───────────────┐
   │ TIMEOUT [count > 3] / stop()│- - - -│ Stops the     │
   │                       ‾‾‾‾‾‾       │ motor safely  │
   └────────────────────────────┘        └───────────────┘
```
- `EDIT-EDGE-22` MUST [U]: a self-loop is drawn outside its state as an orthogonal polyline
  leaving one border and returning into one, never as an arc and never across the state. A
  drawn loop starts on the side nearest the press that began the draw (on a tie, the side of
  the first move), at the press projected onto it, and returns into the side the release
  points to (the same side: a bump); the drawn route is stored (`EDIT-EDGE-16` with snap on).
  A loop without a stored polyline takes a default route at display time, nothing stored:
  stored endpoints keep their sides, otherwise the k-th such loop of the state takes the
  right, bottom, left, top side in document order, nesting farther out after four; the first
  drag of a bend or a segment stores the shown route. A resize moves every bend of a stored
  loop with the border it lies beyond. A loop label without a stored box lies outside, past
  the outer segment. *design*

```
   drawn: the press near the top            default, nothing stored
          ┌────┐                                   ┌────┐ loop 3
   ┌──────┴────▼──┐                         ┌──────┴────▼──┐
   │      ▪ press │                     ┌──►│              ├──┐
   │              │              loop 2 └───┤    State     │◄─┘ loop 0
   └──────────────┘                         └──────▲────┬──┘
                                                   └────┘ loop 1
```

### 4.5 Text of names, actions, and labels — TEXT

- `EDIT-TEXT-1` MUST [U]: a state's or a state machine's title lies inside its owner; when
  editing a taller header grows the element and the other roles reflow, none moving
  sideways. A simple state becoming composite reflows its title the same way. *design*
- `EDIT-TEXT-2` MUST [U]: an action keeps its `entry/`, `exit/` or `event [guard]/`
  prefix. A single-line behaviour is drawn inline after the prefix and soft-wraps at the element
  width if too long; a behaviour spanning several lines starts on its own line under the prefix. The
  `entry/`, `exit/`, `do/` keyword prefix is drawn bold, and an event name (of an internal or an edge
  transition) is drawn bold when a guard or behaviour follows it (a lonely event name stays normal);
  a preference switches each of the three to normal weight (bold by default). *design*
- `EDIT-TEXT-3` MUST [A]: a title, an action text, or an edge label is edited in place. *design*
- `EDIT-TEXT-4` MUST [A]: if an edge label text no longer fits the label rect, it wraps at
  a word boundary. *design*
- `EDIT-TEXT-5` MUST [U]: an event name is not one of the reserved words `entry`, `exit`, `do`,
  `propagate`, `block`, `defer`, `else`; the reserved event names `ANY` and `UNKNOWN` are
  permitted. *PNST 1044 6.8.1*
- `EDIT-TEXT-6` MUST [U]: `defer` is the whole behaviour of an internal transition of a state and
  never labels a transition; `propagate` and `block` accompany a non-empty event name. *PNST 1044
  6.8.1, 6.8.2*
- `EDIT-TEXT-7` SHOULD [A]: the code parts of a text are highlighted by the language of the
  `platformLanguage` metainformation parameter of its own document, so the tabs are highlighted
  independently; an empty or unknown language leaves the text plain. The keywords, the types,
  the strings and the characters, the numbers, the comments, the operators and the brackets are
  highlighted, and a preprocessor line from its `#` to its end, a `\` at the end continuing it,
  its strings, numbers and comments in their own colours (0.84); outside a text tab the operators
  keep the text colour. The highlighting is a display colour only: the text, the saved document and the bold
  prefix (EDIT-TEXT-2) are not changed. A preference turns it off. A text tab draws the colors
  of its color scheme (`EDIT-COLOR-1`). *design*

  ```
  entry/ foo(1);        ─► after the keyword "/"          (entry, exit, do behaviour)
  EV [x > 0] / f();     ─► the guard and after the "/"    (internal and edge transitions)
  formal comment body   ─► the whole text, unless its own dMarkup is markdown (EDIT-TEXT-11)
  titles, names, informal comments ─► plain
  ```

  Languages: the built-in ones (`syntax/*.json`: C, C++ (Arduino), C#, JSON, Python) and those the
  plugins bring (`EDIT-PLUG-60`); the value is matched case-insensitively by the name or an
  alias. The same languages are the language modes of the text tabs (`EDIT-MODE-13`).
- `EDIT-TEXT-8` SHOULD [A]: the new action and new internal transition dialogs highlight the
  entered text as EDIT-TEXT-7 does; an exported image is plain unless the export preference
  keeps the colours. *design*
- `EDIT-TEXT-9` SHOULD [A]: the Document > Language menu (after Document > Read-only) sets the
  `platformLanguage` of the active document; choosing an entry writes the value, *Undefined*
  removes the parameter, each choice is one undo step; an empty document first gets the state
  machine the first drawn element would create (the format needs one). The checked entry follows the active document on load, tab switch, properties edit,
  undo/redo and batch `update-meta`. The menu is enabled only in an editable diagram tab — HSM or
  FA without the read-only flag (`EDIT-MODE-4`). *design*

  ```
  ( ) Undefined                 the parameter is absent or empty
  ( ) C  C++ … Python           the languages of EDIT-TEXT-7; an alias checks its language
  ─────────
  ( ) Lua (no highlighting)     an unknown value of a loaded file, or one replaced from the
                                menu: kept in the menu until the editor exits
  (•) Rust (no highlighting)    an unknown value typed in the properties: shown while current
  ```
- `EDIT-TEXT-10` SHOULD [A]: a multiline text — a state action's behaviour, a comment body and the
  document `description` metainformation parameter — is editable in the properties view through a
  multiline editor (a dialog opened from the row), and the newlines are preserved on write-back. The
  editor highlights the text as `EDIT-TEXT-7` does (behaviour and a formal/component comment body by
  the document language, an informal body by its markup as `EDIT-TEXT-11` does); the `description` is
  plain text and is not highlighted. *design*
- `EDIT-TEXT-11` SHOULD [A]: a comment body is highlighted by its markup language. An informal
  comment takes its own `dMarkup`, else the document `markupLanguage`, else `plain` (no
  highlighting). A formal comment has no document default: its own `dMarkup` `markdown` makes it
  Markdown, anything else keeps it code (EDIT-TEXT-7); the reserved `CGML_META` and
  `CGML_COMPONENT` comments are always code. `markdown` (alias `md`) colours the elements below; a
  fenced block is highlighted by the language of its tag (EDIT-TEXT-7 names and aliases), else by
  the document `platformLanguage`, else in one code colour. An inline element goes on over the
  line feeds of its paragraph as the reader joins them, not over a blank line, a table row or
  another block; an edit re-colours the earlier lines it changes. Colour only, as EDIT-TEXT-7: the
  text and its size are not changed. *PNST 1044 9.3; compat spec 1.9 CGML-9.3-1/3*

  ```
  informal   own dMarkup ─► markupLanguage ─► plain
  formal     CGML_META, CGML_COMPONENT ─► code
             own dMarkup markdown ─► Markdown      otherwise ─► code
  ```

  ```
  # Heading            ─► heading (the whole line)
  > quote              ─► the marker, the rest of the quote and its lazy lines as quote
  - item  1.           ─► the markers
  ---  ***             ─► a rule
  **strong** *em*      ─► emphasis
  `code`               ─► code
  [text](url) <url>    ─► link; the target underlined in a text tab (EDIT-MODE-28)
  *over a              ─► one element over the lines of a paragraph; the quote markers
  > line* [a⏎b](url)      and the indents between them keep their colours
  $x^2$  $$ … $$       ─► the dollars as markers, the TeX as a formula, where the reader
                          finds one (EDIT-MODE-14): not in code, \$ or $ next to a letter
  [text]: #  <!-- … --> ─► comment: the lines a rendered document does not show
  ```cpp … ```         ─► the fence lines as markers, the body as code
  ```
- `EDIT-TEXT-12` SHOULD [A]: the Document > Markup menu (after Document > Language) sets the
  `markupLanguage` of the active document with the rules of `EDIT-TEXT-9`: *Plain* removes the
  parameter (a `plain` value checks it too), *Markdown* writes `markdown`, an unknown value shows as
  an extra entry kept for the session, the check follows the active document, and the menu is
  enabled only in an editable diagram tab. A comment's own `dMarkup` still overrides the document
  value. The batch verbs `set-platform-language <language>` and `set-markup <language>` set these
  two document choices headlessly as one undo step (an empty value clears the parameter), for the
  tests. *design*
- `EDIT-TEXT-13` MUST [A]: a model reset (a document load, an undo/redo, the geometry
  reconstruction or update) discards an unfinished canvas text edit before the old document is
  freed: nothing is committed and no undo step is added. *design*
- `EDIT-TEXT-14` SHOULD [A]: with *Render Markdown comments* (Preferences > Text, off by default)
  a comment body highlighted as Markdown (`EDIT-TEXT-11`) is drawn rendered as `EDIT-MODE-14`
  draws a tab, the images relative to the directory of the document's file; an edit of the body
  shows its highlighted source and the end of the edit renders it again; the box, its band and
  its cut (`EDIT-NODE-16`) measure the rendered text; a fragment link to a rendered body ends on
  the target border as for an edited one (`EDIT-EDGE-21`); the exports draw it as the canvas does. The option `--render-markdown` and the batch
  verb `render-markdown on|off` set it for the run without storing it. *design*

### 4.6 Tools and interaction — TOOL

- `EDIT-TOOL-1` MUST [A]: a creation tool click creates exactly one element of
  its kind, parented to the element under the press point (a state or a state machine).
  The first element on an empty canvas lands under the press point too: the canvas gains
  a hosting state machine and the element is placed where the cursor is, not centred in
  the viewport (which stranded a small pseudostate at the view corner). *design*
- `EDIT-TOOL-2` MUST [A]: a rect tool draws a rubber-band rect or places a
  default size on a bare click. *design*
- `EDIT-TOOL-3` MUST [A]: a creation tool reverts to select after one use.
  *design*
- `EDIT-TOOL-4` MUST [A]: copy-paste places a sibling with a fresh id, cleared of
  the source's box so the two do not overlap (`EDIT-NODE-6`), and grows the parent
  to keep the copy inside it. A pasted edge keeps a shifted copy of its stored route,
  but a pasted self-loop drops its route and auto-routes to the next free side
  (`EDIT-EDGE-22`): shifting a loop's border-anchored endpoints would leave them off
  the border (`EDIT-EDGE-1`). *design*
- `EDIT-TOOL-5` MUST [A]: a state machine is not copyable. *design*
- `EDIT-TOOL-6` MUST [A]: while the selection tool is used a drag moves the element;
  dragging a child past the parent border grows the parent (the interactive side of
  `EDIT-NODE-2`).  *design*
- `EDIT-TOOL-7` MUST [I]: the view tools (pan, zoom — first-class tools with the `pan`/`zoom`
  verbs) change only the viewport; the document model and the scene geometry in the dump are
  unchanged. Zoom-to-content frames a rect-less state machine, and the viewport is restored after
  a layout pass. While the Zoom tool is on, the *Zoom* toolbar at the top - Zoom In, Zoom Out, Fit
  Content, Zoom to SM and the scale - is shown whole (`EDIT-UI-11`) in a tab of a diagram and of an
  architecture. The scale is the one of the canvas after every zoom, Fit Content, Zoom to SM and an
  opened file too. *design*
- `EDIT-TOOL-8` MUST [A]: with snap-to-grid on (the toolbar toggle), a placed, moved or resized
  geometry snaps to the grid spacing (the grid lines are its multiples in scene coordinates); with
  it off the geometry is unrounded. The transition points follow `EDIT-EDGE-15`/`16`, an
  architecture `EDIT-ARCH-23`. *design*
- `EDIT-TOOL-9` MUST [A]: holding `Alt` suspends snap-to-grid while it is held; the modifier is
  read from the gesture, so a scripted `alt` suspends it too. *design*
- `EDIT-TOOL-10` MUST [A]: holding `Ctrl` locks a move to a single axis (the dominant one). *design*
- `EDIT-TOOL-11` MUST [A]: the submachine-state, entry-point and exit-point creation tools each
  create one element of their kind under the press point; a new submachine state takes a default
  reference set afterward in the property panel. *design*
- `EDIT-TOOL-12` MUST [A]: a click selects the smallest (innermost) element under the cursor — a
  leaf, or a smaller state over a larger one — even when it overlaps a composite state; clicking the
  composite's own margin or title still selects the composite. *design*
- `EDIT-TOOL-13` MUST [A]: the element tree can drag any reparentable element (a state, a
  pseudostate or a comment) to a new parent, through the same reparent step as a scene drag; the
  state machine, a transition, an entry/exit connector and the metainformation node are not
  tree-draggable. A pseudostate dropped onto a state on the canvas reparents the same way a state
  does (an entry/exit connection point stays pinned to its container, `EDIT-NODE-14`); the reparent
  refuses a drop that would give the target a second initial, or a second history of the same kind
  (`EDIT-SEM-1`, `EDIT-SEM-6`). *design*
- `EDIT-TOOL-14` MUST [A]: the batch mode starts with snap off and the default spacing, whatever
  the GUI settings hold; `--snap`, `--grid <n>` and the script verbs `snap on|off` and `grid <n>`
  set them for the run only, never persisted. A gesture log records a non-default snap state at its
  start and every change during the session, so a replay snaps as the recording did. *design*
- `EDIT-TOOL-15` MUST [A]: the transition tool started on a comment (a body drag or one of its
  boxes) draws a comment link: a release over an accepted target (`EDIT-STRUCT-12`) adds an
  element subject with the points of `EDIT-EDGE-18`, a release anywhere else creates nothing,
  and the tool reverts to select after one use. *design*
- `EDIT-TOOL-16` MUST [A]: the fragment dialog — *Comment a Fragment…* of the link context menu
  or the `…` of the Fragment row in the properties — shows the target's text one read-only box
  per field of `EDIT-STRUCT-12`; a selection in one box clears the others, fills the fragment and
  the type (the name box gives a name fragment, the others data), both editable and checked by
  `EDIT-STRUCT-12`; the occurrence that will be underlined is marked, and OK retargets the subject
  in one undo step. *Comment the Element* of the link menu turns a fragment subject into an element
  one; a type switched in the properties takes the first non-empty field as its fragment. *design*

```
 ┌ Comment a Fragment ──────────────────────────────────────────────┐
 │ Target: Moving (state)                                           │
 │ Name     [Moving                                               ] │
 │ entry    [motor.on()                                           ] │
 │ TIMEOUT  [TIMEOUT      ] [ count > 3      ] [ stop()            ] │
 │ exit     [▒stop()▒; log("out")                                 ] │
 │ Fragment [stop()                         ]  Type [Data ▾]        │
 │ The first occurrence (TIMEOUT, behaviour) will be underlined.    │
 │                                               [Cancel]  [OK]     │
 └──────────────────────────────────────────────────────────────────┘
```
- `EDIT-TOOL-17` MUST [A]: a selection in a text edited in place — a name, an action, a label,
  a comment body — offers *Comment the Selection* in its context menu: *New Comment* places a
  comment beside the element, clear of its siblings (the comments too), an existing comment of the machine is picked by its name; either
  gets a fragment subject of the selection in one undo step. A selection outside one field
  (`EDIT-STRUCT-12`) disables the entry; the comment's own body is not offered to itself. *design*
- `EDIT-TOOL-18` MUST [A]: *Center Horizontally* / *Center Vertically* (the toolbar and *Edit*)
  put the selected node's centre on its parent's vertical / horizontal axis (`x = 0` / `y = 0`,
  `EDIT-NODE-3`), the other coordinate kept, in one undo step; a sibling it lands on moves to the
  nearest free slot (`EDIT-NODE-6`) and the parent grows to fit (`EDIT-NODE-2`). Enabled only for a
  node with geometry in a state or a bordered state machine; disabled on the top level (a machine,
  a child of a frameless machine), for a submachine connector and in a tab that is not editable
  (`EDIT-MODE-4`). *design*
- `EDIT-TOOL-19` MUST [A]: *Delete* is on only when it has something to act on: what is selected on
  the canvas; with nothing selected there, the row selected in the structure tree when the canvas
  does not draw its element (a component comment, `EDIT-META-6`). A state machine counts with its
  border only, which is what Delete removes of it. An element of the canvas that lost its selection
  is never deleted, though the tree still shows its row. Off in a tab that is not editable
  (`EDIT-MODE-4`). *design*

### 4.7 History — HIST

- `EDIT-HIST-1` MUST [I]: undo of an operation restores the exact prior model
  and geometry. *design*
- `EDIT-HIST-2` MUST [I]: redo re-applies it exactly. *design*
- `EDIT-HIST-3` MUST [I]: undo-all returns to the initial document; redo-all to
  the final. Undo is bounded by the first version of the document opened. Redo line is
  dropped as soon as the document was changed right after the undo operation. *design*
- `EDIT-HIST-4` MUST [I]: a canvas gesture (press … release) is one undo step; a
  transition-drawing gesture commits one undo step per completed transition. *design*

### 4.8 Persistence — IO

- `EDIT-IO-1` MUST [I]: save then reopen yields the same model and geometry, within the
  format's expressiveness. *PNST 1044.* Note: the format does not distinguish local and
  external transitions, so the transition type is excluded from the identity.
- `EDIT-IO-2` MUST [C]: export to PNG and SVG succeeds for any valid document. The export
  dialog proposes the open diagram's file base name as the default image name. A diagram too large
  to raster at full size has its PNG scaled down uniformly to fit a bounded image (`EDIT-IO-6`); the
  vector formats stay exact at the full size. *design*
- `EDIT-IO-3` MUST [I]: geometry round-trips losslessly *design.*
- `EDIT-IO-4` MUST [I]: an element's colour is a persisted attribute and round-trips
  through save and reopen. *PNST 1044.*
- `EDIT-IO-5` MUST [A]: an element's colour is editable — from the property menu and the
  `set-color` verb — for every node and edge (state, composite, submachine state, state machine,
  choice, initial, final, terminate, shallow history, deep history, entry point, exit point,
  comment, transition); the change is one undo step. *design*
- `EDIT-IO-9` MUST [I]: a submachine state's reference and its nested entry/exit points, and a
  standalone entry/exit point, round-trip through save and reopen. *PNST 1044 8.1/8.3*
- `EDIT-IO-10` MUST [A]: a valid diagram with a `do/` activity or with several regions of a state
  (PNST 1044) is refused, as the editor can neither draw nor edit them and a save would damage
  the file: Open and Reload, a compared revision, a merged file and a plugin result name the
  first such state; a file of a project counts as not read. The file is left as it is. *design*
- `EDIT-IO-6` MUST [A]: an exported image is the diagram's own size — the visible items'
  bounding rect padded by 1px, with no scene margin — and the `export frame` is reported on stderr
  in batch mode only (silent in the interactive editor). A raster export of a diagram beyond the
  image bounds is scaled down uniformly to fit (reported as `export scaled to fit` in batch mode);
  the vector formats keep the full size. *design*
- `EDIT-IO-7` MUST [A]: Save is enabled only for an open document in an editable tab
  (`EDIT-MODE-4`) that is modified or has a canvas text being edited (`EDIT-KEYS-10`); Save-As is enabled in every tab but a diff tab, Export in every diagram tab.
  *design*
- `EDIT-IO-8` MUST [A]: an SVG export records the diagram it is drawn from when asked. File >
  Export has *Record the source diagram in the SVG metadata*, off by default and remembered
  (`export/svgMetadata`), enabled for SVG of a saved, unmodified diagram and greyed with the
  reason otherwise; in batch mode `--svg-metadata` beside `--export <file>.svg`, a usage error
  (exit 1) for a modified diagram. On, the SVG has the `<title>` of the document name (else the
  file's base name), the `<desc>` `Generated by CyberiadaPro from <file>.graphml` and a
  `<metadata>` RDF description of itself (`rdf:about=""`): `dc:source` the diagram file
  relative to the SVG, `dc:format` `image/svg+xml`, `cyb:sourceDigest` `sha256:<hex>` of the
  diagram file and `cyb:font` the font family drawn (`cyb:` =
  `https://cyberiada.dev/ns/svg#`); off, the SVG is written as before. The drawing is the
  same either way. Specified in 0.72. *SVG 1.1 §21; design*

  ```xml
  <title>Traffic light</title>
  <desc>Generated by CyberiadaPro from semaphore.graphml</desc>
  <metadata><rdf:RDF><rdf:Description rdf:about="">
    <dc:source>semaphore.graphml</dc:source>
    <dc:format>image/svg+xml</dc:format>
    <cyb:sourceDigest>sha256:9f2c…</cyb:sourceDigest>
    <cyb:font>Courier New</cyb:font>
  </rdf:Description></rdf:RDF></metadata>
  ```

### 4.9 Metainformation — META

- `EDIT-META-1` MUST [U]: the machine-readable metainformation node (the CGML_META formal
  comment: standard version, transition order, event propagation, geometry mode) is not
  drawn on the scene. *design*
- `EDIT-META-2` MUST [A]: the metainformation is edited only through the metainformation
  editor (`update-meta`); it is not an ordinary comment, its body is not editable
  through the comment-body path and the node is not deleted. *design*
- `EDIT-META-3` MUST [I]: editing the metainformation changes no diagram element and no
  geometry, and the metainformation round-trips through save and reopen. *PNST 1044*
- `EDIT-META-4` MUST [A]: a free-form metainformation parameter can be added and removed
  through the properties view; the reserved parameters (standard version, transition order,
  event propagation, geometry mode, name) cannot be removed; each change is one undo step. *design*
- `EDIT-META-5` MUST [U]: the state machines of a document carry distinct non-empty names. *PNST
  1044 6.1.2*
- `EDIT-META-6` MUST [A]: a `CGML_COMPONENT` formal comment is a machine-readable component
  descriptor; it is not drawn on the scene by default — even when it carries geometry (the geometry
  reconstruction leaves a geometry-less one without geometry) — and is drawn only while the *show
  component comments* preference is
  on. It is always present in the element tree and editable through the properties; it is also
  deletable from the tree with Del even when it has no scene item (no geometry, or hidden). A
  sibling of `EDIT-META-1`, which keeps the `CGML_META` node off the scene unconditionally. *design*

### 4.10 Inspection — INSPECT

Inspection is the mode HSM inspection of a tab of its own (`EDIT-MODE-6`); the sides of an HSM
diff tab are inspected the same way (`EDIT-MODE-10`).

- `EDIT-INSPECT-1` MUST [C]: in an inspection tab the document is read-only — every editing
  operation (create, delete, rename, move, resize, reparent, action edit, paste,
  metainformation) is refused and changes nothing. *design*
- `EDIT-INSPECT-2` MUST [A]: an inspected diagram is read and drawn from its stored geometry —
  no endpoint is snapped on load (`EDIT-EDGE-1`), a composite state's region follows the
  document's region rect (the state rect when it has none), even in a document without the
  marker (`EDIT-NODE-15`); the geometric recovery (the `[U]` NODE/EDGE laws) is suspended, so a
  diagram whose stored geometry breaks them is shown as-is. *design*
- `EDIT-INSPECT-3` MUST [A]: inspection and geometry reconstruction are mutually exclusive — an
  inspected document is never given the geometry it does not have. *design*
- `EDIT-INSPECT-4` SHOULD [I]: turning an inspection tab into an editing one (Document > Mode >
  HSM diagram or FA diagram) re-applies the editing layout and the recovery — the endpoints are
  snapped (`EDIT-EDGE-1`), a document without the marker gets its computed regions
  (`EDIT-NODE-15`) and the `[U]` compliance laws regain force; the undo history starts
  there. *design*

### 4.11 Documents and tabs — DOC

The window holds several documents; the structure is drawn in `docs/WINDOW.md`. The check of
the files changed on disk (`EDIT-DOC-13..18`) is specified in 0.80, the bar of a tab without
edits and the tab mark (`EDIT-DOC-20`) in 0.96, the architecture in `docs/GIT.md`, The disk
check.

- `EDIT-DOC-1` MUST [A]: the window starts with one untitled document and no tab line; the tab
  line appears with the second open document and disappears when one is left. *design*
- `EDIT-DOC-2` MUST [A]: New opens a new untitled document in a new tab without a prompt; Open
  loads into the active tab when it is a clean untitled document with no plugin run
  (`EDIT-PLUG-21`) and into a new tab otherwise;
  opening a path that is already open activates its tab instead of loading it twice — an
  editing and an inspection tab of one path are counted apart (`EDIT-MODE-6`). *design*
- `EDIT-DOC-3` MUST [A]: the structure tree, the properties panel, undo/redo and their texts, the
  window title with the modified marker, the zoom level and the armed tool follow the active
  document on every tab switch; a background document is not changed by a switch. A command a tab
  of another kind turns off is on again in the tab of the diagram, the Select, Pan and Zoom tools
  too. *design*
- `EDIT-DOC-4` MUST [A]: closing a tab with unsaved changes asks to save, discard or cancel for that
  document only; closing the last tab leaves a fresh untitled document; exiting the editor asks
  for every modified document in turn and a cancel keeps the editor open. *design*
- `EDIT-DOC-5` MUST [A]: the clipboard is shared by the documents — an element copied in one
  document is pasted into the active one with the rules of `EDIT-TOOL-4`; the paste target is the
  copied element's parent collection when the active document has it, else its first state
  machine. *design*
- `EDIT-DOC-6` MUST [A]: the mode and the read-only flag belong to a tab (`EDIT-MODE-1`) —
  changing them in one tab leaves the other tabs as they are; the Document menu, the tools, the
  docks and the plugin actions follow the active tab on every switch, and the window title
  carries its marker (`EDIT-MODE-2`). *design*
- `EDIT-DOC-7` MUST [A]: the files given on the command line in GUI mode open as tabs in order,
  the last one active; a file that fails to load is reported and skipped. *design*
- `EDIT-DOC-8` MUST [A]: a gesture-log session is bound to one document — a tab switch while
  logging ends the session and starts a new one on the newly active document. *design*
- `EDIT-DOC-9` MUST [A]: the batch verbs `open`, `new-document`, `switch` and `close` act on the
  tab line as the GUI does; the dumps, the save and the export describe the active document;
  `close` of a modified document is a script error unless it is `close discard`. *design*
- `EDIT-DOC-10` MUST [A]: a document without a file is titled by its document name (the meta
  `name`, the Name of the Document element) in square brackets — `[CoffeeMachine]` — in the
  window title and the tab text, `untitled` when it has no name; the title follows a rename, an
  undo/redo and a plugin result; a document with a file is titled by the file basename; Save As
  of a named unsaved document proposes `Name.graphml`. *design*
- `EDIT-DOC-11` MUST [A]: the batch verb `save [<file>]` saves the active tab as Save does, or
  as `<file>` (relative to the current directory) as Save As does; the tab is no longer
  modified, so the `saved` token holds (`EDIT-PLUG-52`). It follows the enabling of Save and
  Save As (`EDIT-IO-7`), except that `save` of an unmodified tab with a file writes nothing;
  a refused `save` and a failed write are script errors. *design*
- `EDIT-DOC-12` MUST [A]: File > Open Terminal, also the main toolbar button after Export,
  opens the system terminal in the folder of the active tab's file: `cmd` on Windows, Terminal
  on macOS, elsewhere the program of `TERMINAL` or the first found of `x-terminal-emulator`,
  `gnome-terminal`, `konsole`, `xfce4-terminal`, `mate-terminal`, `lxterminal`, `xterm`. It is
  enabled only for a tab with a file — an untitled tab, a plugin's `new-document` result
  before its save and a diff tab have none; a folder gone or a terminal that cannot start is
  reported. It has no default key (0.70). *design*
- `EDIT-DOC-13` MUST [A]: a tab with a file remembers the size, the modification time and the
  digest of the bytes it last read from the file or wrote to it. The file is checked when it
  changes on disk (a watcher on the files of the open tabs), on the window activation, after
  a git command of the editor (`EDIT-GIT-17`) and by the batch verb `disk-check`; the batch
  mode has no watcher, so a script checks by its verbs only. A change seen while a git command
  of the editor runs in the background (`EDIT-GIT-24`) is checked at its end. A size and a
  time as remembered end the check, unless the bytes were read within two seconds of the time
  of the file (the time step of a file system, as git's racy check); a digest as remembered
  only takes the new state (a touch, a save of the editor). An untitled, a diff and a text
  diff tab are not checked. *design*
- `EDIT-DOC-14` MUST [A]: a tab is read again from its file only when asked — the *Reload* of
  `EDIT-DOC-15` — or after a git command of the editor, which the user asked for (`EDIT-GIT-10`,
  `EDIT-GIT-19`, `EDIT-GIT-26`, `EDIT-GIT-29`): then a tab without unsaved edits and without a
  plugin running on it is read again without a bar (0.96). A tab read again keeps its mode,
  its read-only flag, the zoom and the scroll where they still apply; a diagram tab empties
  its undo history, a text tab takes the new text as one undo step `reload from disk`, so Undo
  brings the old text back and the tab is modified. A file that cannot be read keeps the tab
  as it was, with the bar of `EDIT-DOC-15` saying `<name> changed on disk and cannot be read`.
  *design*
- `EDIT-DOC-15` MUST [A]: a tab whose file changed gets a bar above its page,
  `<name> changed on disk` — a tab without edits too (0.96), unless `EDIT-DOC-14` read it
  again: *Reload* reads the file (`EDIT-DOC-14`), the edits lost; *Keep my edits*, *Keep* in a
  tab without edits, closes the bar, remembers the file as it is now and makes the tab
  modified: closing it asks, Undo does not make it unmodified, and a Save writes over the file
  without a question; *Compare* opens a diff tab — a text diff tab for a text — of the file on
  disk against the tab, labelled `<name> ↔ on disk`, the bar kept. The bar stays until a
  choice, a Save or a reload; the file back with the remembered bytes closes it. *design*

  ```
  +- traffic.graphml* ------------------------------------------------------+
  | traffic.graphml changed on disk      [Reload] [Keep my edits] [Compare] |
  +-------------------------------------------------------------------------+
  |   the canvas or the source, the edits kept until a choice               |

  +- notes.md --------------------------------------------------------------+
  | notes.md changed on disk                      [Reload] [Keep] [Compare] |
  +-------------------------------------------------------------------------+
  |   the text as the tab read it, until a choice                           |
  ```
- `EDIT-DOC-16` MUST [A]: a tab whose file is gone gets the bar `<name> is not on disk` —
  *Close* closes the tab without a question, *Keep* closes the bar — and counts as modified, so
  closing it asks and Save writes the file again. The file back with the remembered bytes
  closes the bar and the tab is unmodified again, unless it was edited. *design*
- `EDIT-DOC-17` MUST [A]: a Save of a tab whose file changed since it was remembered — the bar
  shown or the change not seen yet — asks `<name> changed on disk. Overwrite it?`, Cancel the
  default; the batch `save` of such a tab is a script error. *design*
- `EDIT-DOC-18` MUST [A]: the batch verb `disk-check` checks the open tabs as the window
  activation does; `disk reload`, `disk keep`, `disk compare` and `disk close` answer the bar of
  the active tab, a script error without one, or with an answer the bar does not offer;
  `--dump-tabs` adds `disk changed`, `disk unreadable` or `disk absent` to a tab with a bar.
  *design*
- `EDIT-DOC-19` MUST [A]: the window title of a diagram tab carries the platform of the
  document, `platform/` of its metadata, in parentheses after the title and before the mode
  marker (`EDIT-MODE-2`): `blink.graphml (ArduinoUno)[*]`, `blink.graphml (ArduinoUno) [FA,
  read-only][*]`, `[blink] (MicrobitV1)[*]`; nothing for an empty platform, a text tab or a
  diff tab, and the tab text does not carry it. The title follows a metadata edit, an
  undo/redo and a plugin result. *design*
- `EDIT-DOC-20` MUST [A]: a tab with the bar of `EDIT-DOC-15` or `EDIT-DOC-16` carries the
  warning icon in the tab line, and its tooltip adds `changed on disk`, `changed on disk and
  cannot be read` or `not on disk` under the path (0.96), so a tab in the background shows the
  bar it holds; the icon goes with the bar. *design*

### 4.12 Plugins — PLUG

The plugins are external programs run on the active document: the architecture is
`docs/PLUGINS.md`, the contract a plugin follows is `docs/PLUGIN-API.md` (`api` 1, the
session protocol 1). `EDIT-PLUG-36..49` are the sessions (plugin level 2), `EDIT-PLUG-50..55`
the conditions of an action, `EDIT-PLUG-56..59` the modes of an action and the diff result
(`docs/MODES.md`), `EDIT-PLUG-60` the languages a plugin brings, `EDIT-PLUG-61..64` the plugin
runs of the batch script, which the plugin polygon drives (`docs/POLYGON-PLUGINS.md`),
`EDIT-PLUG-65` the `open` result (0.94), `EDIT-PLUG-66` the machine parameter (0.95),
`EDIT-PLUG-67` the platforms (0.110), `EDIT-PLUG-68` the sources of the recordings (0.115), `EDIT-PLUG-72` the tools of the assistant (0.170), `EDIT-PLUG-70`, `71` the context and
the edits of a session (0.169).

- `EDIT-PLUG-1` MUST [A]: the plugins are looked up in `--plugin-path` (which replaces the
  rest), `$CYBERIADA_PRO_PLUGIN_PATH`, the user folder (moved by `$CYBERIADA_PRO_DATA_HOME`,
  `EDIT-UI-7`) and the system folder, in this order;
  the first folder holding an id wins, a later one with the same id is listed as shadowed.
  *design*
- `EDIT-PLUG-2` MUST [C]: a descriptor that is not valid JSON, has an unknown `api` major or
  breaks a field rule of the contract is rejected with its folder and the reason; the editor
  starts normally. *design*
- `EDIT-PLUG-3` SHOULD [A]: an unknown descriptor field is ignored and listed as a warning.
  *design*
- `EDIT-PLUG-4` MUST [A]: a plugin whose interpreter is not found (the Preferences, then `PATH`)
  is listed as disabled with the reason; its actions are disabled, the reason in the tooltip;
  so is a plugin whose `requires` does not hold (`EDIT-PLUG-50`). *design*
- `EDIT-PLUG-5` MUST [A]: the Plugins menu stands before Help: a submenu per plugin, ending with
  Settings... when the plugin has stored parameters, or a single entry for a plugin with one
  action and none; Output panel and Plugin manager... close the menu. *design*
- `EDIT-PLUG-6` MUST [A]: the actions marked `toolbar` form one toolbar per plugin in the second
  row at the top (`EDIT-UI-11`), after the Panels toolbar (`EDIT-UI-9`, 0.82); View > Plugin toolbars
  shows or hides each, and the choice is kept.
  *design*
- `EDIT-PLUG-7` MUST [A]: an action opens the generated parameter dialog when it has `run`
  parameters, a `document` parameter not set for the document, or a required `persistent`
  parameter without a value, and runs at once otherwise (a machine parameter:
  `EDIT-PLUG-66`); Cancel in the dialog starts nothing. Settings... saves with a required value
  left empty, the action asks for it when run; its Save waits only for well-formed values
  (0.116).
  *design*
- `EDIT-PLUG-8` MUST [A]: the command is the interpreter plus the argv, with no shell; every
  variable expands as the contract says, a conditional element is added only when its
  parameter is true or not empty, a `$` not followed by `{` is kept, and an unknown variable
  fails the run before it starts. *design*
- `EDIT-PLUG-9` MUST [A]: `${input}` holds the active document as Cyberiada 1.0 with its unsaved
  edits (an empty file for an empty document; a text tab: `EDIT-PLUG-57`), `${selection}` the
  selected element ids in the document order; `request.json` is written exactly when the argv
  uses `${request}`. *design*
- `EDIT-PLUG-10` MUST [U]: a secret value never appears in the argv, `request.json`, the Output,
  the dumps, the session log or the settings; only the environment variable named by `export`
  carries it to the plugin process. *design*
- `EDIT-PLUG-11` MUST [A]: a `run` value starts from its default, a `persistent` value is kept
  per user, a `document` value per user and document file — in the settings, never in the
  diagram; the values of an untitled document last for the session. *design*
- `EDIT-PLUG-12` MUST [A]: a `replace` result is one undo step "Plugin: <label>" that keeps the
  file path and the save format; an output equal to the input pushes no step and is reported
  as no changes. *design*
- `EDIT-PLUG-13` MUST [I]: undoing a `replace` step restores the document exactly as it was
  before the run. *design*
- `EDIT-PLUG-14` MUST [A]: a `new-document` result becomes the active modified untitled
  document — in the active tab when that is an empty untitled one (as `EDIT-DOC-2`), in a new
  tab otherwise, titled by its document name (`EDIT-DOC-10`); the source document is untouched.
  *design*
- `EDIT-PLUG-15` MUST [A]: the findings of a run are shown in Diagnostics; a click selects and
  centres the element, a finding whose element is absent has no link, and the findings turn
  grey once the document changes. A finding of another file than the tab's and those of Check
  Project (`EDIT-PROJ-6`) name the file in a File column, shown only then; a row opens its file,
  an edit of the file greys its rows. *design*
- `EDIT-PLUG-16` MUST [A]: a `files` result lists the new and changed files under the action's
  outdir in the path order; a listed file whose extension a text mode knows (`EDIT-MODE-13`)
  is a link that opens it in a text tab, a `.graphml` one in a diagram tab. *design*
- `EDIT-PLUG-17` MUST [A]: the plugin's stdout and stderr stream during the run into the
  plugin's own output tab ("<plugin> output"), one block per run headed by the action and the
  document, capped per tab; a starting run makes its tab current. New text scrolls the tab to
  its tail wherever the user left it, the selection kept. *design*
- `EDIT-PLUG-18` MUST [C]: a failed run — the program does not start, an exit code outside
  `exit_ok`, a crash, a timeout, a missing, empty or unreadable output, a malformed diagnostics
  file, a missing or non-UTF-8 `${open}` or a listed document that does not open
  (`EDIT-PLUG-65`) — leaves the document untouched and reports the reason, the exit code and the end of
  stderr. *design*
- `EDIT-PLUG-19` MUST [A]: the output document is decoded with the action's `load` options
  (`strict`, `reconstruct`) before the document is touched. *design*
- `EDIT-PLUG-20` MUST [A]: a timeout or Cancel terminates the plugin process and kills it after
  the grace period; only the direct child is stopped. *design*
- `EDIT-PLUG-21` MUST [A]: one run per document at a time; the runs of different documents may
  overlap; a result is applied to the document the run started from. *design*
- `EDIT-PLUG-22` MUST [A]: a `replace` run locks its document — editing, undo and redo are
  refused and the canvas takes no input until the run ends. *design*
- `EDIT-PLUG-23` MUST [A]: closing a tab with a run asks, then cancels the run; exiting the
  editor cancels every run; the result for a closed document is never applied. *design*
- `EDIT-PLUG-24` MUST [A]: a tab that is not editable (`EDIT-MODE-4`: read-only, inspection,
  diff) disables the `replace` actions, and a result that arrives after its tab became read-only
  is refused. *design*
- `EDIT-PLUG-25` MUST [A]: an action with `save` or `cwd: document` saves a modified or untitled
  document first — an untitled one asks for a name, a cancel cancels the run, and in batch mode
  an untitled document fails it; `cwd: document` runs the plugin in the document's directory.
  *design*
- `EDIT-PLUG-26` MUST [C]: each run has a fresh run directory, removed after the run unless
  `CYBERIADA_PRO_PLUGIN_KEEP=1`. *design*
- `EDIT-PLUG-27` MUST [A]: in batch mode the plugin stage runs after the script with the
  defaults and the `--plugin-param` values only; the exit code is 0 for a done run, 1 for a
  usage error and 6 for a failed run. *design*
- `EDIT-PLUG-28` MUST [A]: the batch sections `== plugins`, `== plugin` and `== diagnostics` are
  deterministic and name no machine path. *design*
- `EDIT-PLUG-29` MUST [A]: the session log records a run as the comment `# plugin <id>:<action>`
  and starts a new session after a `replace` or `new-document` result and after a diagram an
  `open` result loads, as Open does. *design*
- `EDIT-PLUG-30` MUST [A]: the plugin manager lists every plugin found with its folder and
  state; the enable switch is kept and takes effect at once (0.83): a plugin switched off
  leaves the Plugins menu, its toolbar, View > Plugin toolbars and its languages, and
  comes back when switched on, its toolbar the last plugin one, after Panels
  (`EDIT-PLUG-6`); the other toolbars keep their places. Rescan rebuilds the menu, the
  toolbars and the languages (`EDIT-PLUG-60`). *design*
- `EDIT-PLUG-31` SHOULD [A]: an interpreter path set in the Preferences takes effect at the
  next scan. *design*
- `EDIT-PLUG-32` MUST [A]: the plugin dock is hidden until the first run and shows every
  running plugin with its time and Cancel. *design*
- `EDIT-PLUG-33` MUST [A]: a run gets the interface language as `${language}`, as
  `CYBERIADA_PRO_LANGUAGE` in its environment and as `language` in `request.json`; a
  parameter default may use `${language}`; the batch mode gives `en` (`EDIT-UI-2`). *design*
- `EDIT-PLUG-34` MUST [A]: the metainformation an action declares (`meta`) fills the keys the
  document lacks before the run — before the save of a `save` action — as one undo step; a
  present different value is kept and noted (the platform language compared by its
  aliases); a document without a state machine, or a read-only one, is left as it is.
  *design*
- `EDIT-PLUG-35` MUST [A]: a plugin output tab can be closed, which drops its text, and
  comes back empty with the plugin's next output; its context menu clears the text after a
  confirmation and saves it to a file as plain UTF-8 text. *design*
- `EDIT-PLUG-36` MUST [A]: the session actions of a descriptor (`session.actions`) follow the
  plugin's other actions in its submenu, after a separator, and on its toolbar; the action ids
  are unique across both lists; the one-shot actions a session action `replaces` are hidden
  from the menu and the toolbars, while `--run-plugin` still runs them; a `session.version`
  the editor does not run leaves the session actions out with a warning in the plugin
  manager and `--list-plugins`, and the other actions stay; `actions` stays required
  (`EDIT-PLUG-2`). *design*
- `EDIT-PLUG-37` MUST [A]: a session run is configured, saved and staged as a run
  (`EDIT-PLUG-7..9`, `EDIT-PLUG-25`, `EDIT-PLUG-34`) and is the one run of its document
  (`EDIT-PLUG-21`); the plugin process gets stdin and stdout as the session channel; the
  editor sends `initialize` first, and no answer within `SESSION_INIT_TIMEOUT_MS`, a model
  without a known `kind` or the process ending first fails the session as a failed run
  (`EDIT-PLUG-18`). *design*
- `EDIT-PLUG-38` MUST [A]: the channel carries one JSON-RPC 2.0 object per line in UTF-8; a
  stdout line that is not a JSON object and the stderr go to the plugin's output tab; a
  request with an unknown method gets the error -32601; an unknown notification and the
  unknown fields are ignored. *design*
- `EDIT-PLUG-39` MUST [A]: the controls follow the model: Stop always; Step with the units of
  `steps`, the first one by default; Run with the speeds of `speeds`; Pause and Restart when
  `controls` lists them; the event line when `events` is given, the stream entries when
  `stream`, Save Log when `save`; each control is enabled by the current `status`. *design*
- `EDIT-PLUG-40` MUST [A]: the `active` and `fired` ids of the latest state mark their elements
  Active and Fired on the canvas, unlike the selection; an id the document lacks is ignored; a
  `state` message replaces only the fields it carries; the marks are repainted at most every
  `RUN_MARK_INTERVAL_MS` with the latest values and cleared when the session ends; an export
  draws none. *design*
- `EDIT-PLUG-41` MUST [A]: a session without `edits` (`EDIT-PLUG-71`) locks its document: editing, undo and redo are refused,
  while selecting, zooming, scrolling, the structure tree and the read-only properties keep
  working. *design*
- `EDIT-PLUG-42` MUST [A]: the session tab "<document> session" holds the event line, the
  stream entries and the history — a row per `history` message (the time, the event and its
  parameters, the origin, the outcome, the fired elements; a click selects and centres the
  element) and a pending row per item of a loaded stream, at most `SESSION_HISTORY_LIMIT`
  rows; it opens current with the session and closes only after the session ends. *design*
- `EDIT-PLUG-43` MUST [A]: an `ask` raises the dock and shows the question with an answer line,
  its `choices` as buttons, Answer and Decline; the reply is `accept` with the text, or
  `decline`; the questions are shown one at a time in their order; Stop replies `cancel` to
  every open question. *design*
- `EDIT-PLUG-44` MUST [A]: Post sends `event` with `NAME name=value ...` split into the name and
  the string parameters; Load Stream... and Edit Stream... send `input` with the path or the
  text, and an error reply is shown in the output tab; Save Log... sends `save` with the chosen
  path, `<document name>.log` in the document folder by default. *design*
- `EDIT-PLUG-45` MUST [A]: Stop, closing the tab (after a question) or exiting the editor ends
  the session: `cancel` to the open questions, `shutdown`, stdin closed, then terminate after
  `PLUGIN_KILL_GRACE_MS` and kill after another; the plugin may end the session by exiting; the
  exit code is then checked against `exit_ok` and the action's `result` is applied as a run's,
  a session the editor terminates being a cancelled run; the marks are cleared and the document unlocked in
  every case. *design*
- `EDIT-PLUG-46` MUST [A]: Plugins > Session acts on the session of the current document — Step
  (F10, the last unit chosen), Run (F5), Pause (F6), Restart, Stop (Shift+F5), Post Event (the
  focus to the event line), Load Stream..., Edit Stream..., Save Log... — each entry enabled as
  its dock control, all disabled without a session on the current document. *design*
- `EDIT-PLUG-47` MUST [A]: in batch mode a session action needs `--session-script`, else it is
  a usage error (exit 1); the verbs run in order after the first state; `step` and `restart`
  wait for a state whose status is not `running`, `wait` for the status given (`ended`: the
  plugin's own end), `answer` and `decline` for an open question, each within
  `SESSION_WAIT_S` or the seconds given; a failed `expect`, a timeout or a failed session
  exits 6; the end of the script stops the session. *design*
- `EDIT-PLUG-48` MUST [A]: `--dump-session` prints `== session`: every message both ways in
  the order it went, one line each with the fields sorted — the model, the plugin's
  messages, the editor's prefixed `sent`, the replies; `initialize` without its parameters
  and a path by its file name, so no line depends on the machine. *design*
- `EDIT-PLUG-49` MUST [A]: a `log` message goes to the output tab, `warning` and `error` in the
  stderr colour; a `diagnostics` message replaces the session's findings in Diagnostics
  (`EDIT-PLUG-15`). *design*
- `EDIT-PLUG-50` MUST [A]: a `requires` of the descriptor or of an action holds when every
  `programs` entry is found on `PATH` (a path with `${plugin_dir}`: an executable file) and
  every `env` variable is set and not empty in the editor environment or the descriptor
  `env`; the descriptor `requires` not holding disables the plugin (`EDIT-PLUG-4`), an action
  `requires` that action alone; both are checked at every scan. *design*
- `EDIT-PLUG-51` MUST [A]: a `requires.plugins` entry `<id>` or `<id>>=<version>` holds when
  the plugin of the id is listed as enabled — found, neither shadowed, rejected nor disabled —
  with at least the version given; its manager switch does not count; a plugin disabled this
  way disables the plugins requiring it in turn. *design*
- `EDIT-PLUG-52` MUST [A]: an action with `when` is enabled only while every token holds on the
  current document — `file`, `saved`, `selection`, `sm`, `initial`, `fa`, `fa-valid`,
  `meta:<key>`, `meta:<key>=<value>` as `PLUGIN-API.md` defines them and `git`
  (`EDIT-PLUG-55`), `!` negating a token; an absent key the action's `meta` fills
  (`EDIT-PLUG-34`) counts as holding the action's value; the tokens are checked again after
  every edit, undo, redo, save (Save As included) and selection change. *design*
- `EDIT-PLUG-53` MUST [A]: an unknown `when` token or `requires` key disables the action (the
  plugin, for the descriptor `requires`) with the reason that it needs a newer editor and is
  listed as a warning (`EDIT-PLUG-3`); a `when`, `requires` or `reason` of a wrong type rejects
  the descriptor (`EDIT-PLUG-2`). *design*
- `EDIT-PLUG-54` MUST [A]: the tooltip of a disabled action gives the reason — the action's
  `reason` for a failing `when` token when it has one, else the first condition failing; the
  plugin manager lists the actions disabled by their `requires` with the reasons and
  `--list-plugins` prints them as `unavailable` lines; `--run-plugin` of a disabled action
  fails with the reason (`EDIT-PLUG-27`). *design*
- `EDIT-PLUG-55` MUST [A]: the `git` token holds when the document has a file and a directory
  named `.git` is in the file's directory or in one of its ancestors, the path resolved
  through its links; a `.git` file does not count and no process is started; the lookup is
  made when the document gets its file (open, Save As), at every save and at every scan, and
  kept for the path between them. *design*
- `EDIT-PLUG-56` MUST [A]: an action works in the modes its `modes` lists (`EDIT-MODE-1` ids),
  `["hsm", "fa"]` when it has none; in a tab of another mode it is disabled with the reason
  naming the modes; an unknown id is a warning (`EDIT-PLUG-3`) and an action without a known id
  is disabled as needing a newer editor (`EDIT-PLUG-53`); a `modes` of a wrong type rejects the
  descriptor (`EDIT-PLUG-2`). The mode is checked before the `when` tokens. *design*
- `EDIT-PLUG-57` MUST [A]: in a text tab `${input}` is `<rundir>/input.<ext>` holding the text
  with its unsaved edits in UTF-8, `<ext>` the first extension of the tab's mode, and
  `${output}` is `<rundir>/output.<ext>`; a `replace` result replaces the text as one undo step
  (`EDIT-PLUG-12`), a `new-document` result opens a text tab of the same mode; the tokens of
  `EDIT-PLUG-52` that need a diagram (`sm`, `initial`, `fa`, `fa-valid`, `meta:`) do not hold;
  the text is locked while a `replace` runs, and a finding with a `line` goes to that line of
  the text. *design*
- `EDIT-PLUG-58` MUST [A]: a `diff` result opens a diff tab (`EDIT-MODE-10`): the base is
  `${output}` read in any format the library reads — an empty output is an empty document, not
  a failure — and the target is the run's `${input}`; the base is labelled by the values of the
  action's `string` parameters, else by the action label; the source document is untouched;
  Refresh of the tab runs the action again with the same values on the tab it ran on, and
  fails with the reason when that tab is closed (`EDIT-MODE-12`). In a text mode the base
  is `${output}` read as UTF-8 text and the tab is a text diff tab (`EDIT-MODE-19`, 0.65). A
  `diff` action lists only the diagram modes `hsm`, `fa`, `inspection` and the text modes,
  else the descriptor is rejected. *design*
- `EDIT-PLUG-59` MUST [A]: an action with an unknown `result` is disabled with the reason that
  it needs a newer editor and listed as a warning, the plugin's other actions staying, as an
  unknown `when` token (`EDIT-PLUG-53`). *design*
- `EDIT-PLUG-60` MUST [A]: the files a descriptor's `languages` names in the plugin directory
  add languages, each file in the format of `syntax/*.json` with `extensions`, its id the file
  name without `.json`; they count while the plugin is enabled in the plugin manager, even
  when its interpreter or `requires` keep its actions off (`EDIT-PLUG-4/50`), for the
  highlighting (`EDIT-TEXT-7`), Document > Language (`EDIT-TEXT-9`) and the text modes
  (`EDIT-MODE-1/13`). The built-in languages come first, then the plugins in the search path
  order; a language whose id, name or alias is taken is skipped with a warning, as is a
  missing or malformed file; a `languages` that is not a list of strings rejects the
  descriptor (`EDIT-PLUG-2`). A plugin with `languages` may have no action. The languages are
  read at start, on Rescan and after a switch (`EDIT-PLUG-30`, 0.83); one gone turns its
  text tabs into Plain text and its `platformLanguage` values into unknown ones;
  `--list-plugins` prints a plugin's `languages:`. *design*
- `EDIT-PLUG-61` MUST [A]: the batch verb `plugin <id>[:<action>] [<name>=<value> ...]` runs
  the action on the active tab as `--run-plugin` does (`EDIT-PLUG-27`) and waits for its end:
  no dialog, the defaults and the values given in the `--plugin-param` syntax, a value holding
  spaces double-quoted (`\"` and `\\` inside it); the result is applied as in the GUI, a
  `new-document`, `diff` or `open` result activating its tab, and Refresh of a plugin diff tab runs the
  action again (`EDIT-PLUG-58`). An unknown plugin, action or value and an action disabled on
  the active tab (`EDIT-PLUG-52..56`, with the reason of `EDIT-PLUG-54`) are script errors; a
  failed run is not: the script goes on, and the batch exits 6 at its end unless another
  error ends it. *design*
- `EDIT-PLUG-62` MUST [A]: the `plugin` verb of a session action takes the lines up to a line
  `end` as its session script (`EDIT-PLUG-47`): the session verbs, run in order after the first
  state, `save FILE` inside the block being the session verb; a failed `expect`, a timeout or a
  failed session fails the run (`EDIT-PLUG-61`), and a block without `end` is a script error.
  *design*
- `EDIT-PLUG-63` MUST [A]: `--dump-actions` prints `== actions` before the plugin sections
  (`EDIT-PLUG-64`): every action of every plugin listed `enabled` (`EDIT-PLUG-1`), session
  actions included, in the search path order, one line each — `<id>:<action> enabled`, or
  `<id>:<action> disabled: <reason>` with the reason of `EDIT-PLUG-54`; on a diff tab every
  action is disabled. *design*
- `EDIT-PLUG-64` MUST [A]: `--dump` and `--dump-plugin` print `== plugin <n>` and
  `== diagnostics <n>` for the n-th `plugin` run of the script, and `--dump-session` prints
  `== session <n>` for a session one, in the formats of `EDIT-PLUG-28/48`, where the plugin
  sections stand for every kind of the active tab; the `--run-plugin` stage keeps its
  unnumbered sections, printed after them. The numbered sections and `== actions` are
  deterministic and name no machine path (`EDIT-PLUG-28`). *design*
- `EDIT-PLUG-65` MUST [A]: an `open` result reads `${open}`, `<rundir>/open.txt`: UTF-8 with or
  without a byte order mark, one path per line, the line end (`\r\n` too) and the white space
  around a path dropped, a blank line skipped, a relative path taken against `${outdir}`, a
  path given twice taken once; a missing or non-UTF-8 file fails the run (`EDIT-PLUG-18`), an
  empty one opens nothing. Each listed file then opens in the listed order as Open opens it
  (`EDIT-DOC-2`, `EDIT-MODE-13`): a `.graphml` in a diagram tab, a text of a known mode in a
  text tab of that mode, with its path and unmodified; a file already open gets the focus
  instead of a second tab; the active tab takes the first file when Open would load into it;
  the first document opened is the active tab at the end. A path in the run directory, a path
  that does not exist or is not a file, a file that is neither a diagram nor a text of a known
  mode and a file that fails to load are reported with the reason and fail the run, the other
  files staying open; the output tab lists each opened file as a link to its tab. A session
  action cannot have the result `open` (`EDIT-PLUG-36`). `== plugin` prints `tab: <index>` of
  the first document opened and the `open:` block, a line per listed path: `<tab> <path>`, or
  `- <path>: <reason>` for one not opened, the path being `<outdir>/<path>` under the action's
  outdir, else named as `EDIT-PLUG-28` names a directory, else its file name. *design*
- `EDIT-PLUG-67` MUST [A]: the folders a descriptor's `platforms` names in the plugin directory
  bring platform descriptions, `<folder>/<id>/platform.json` each (`EDIT-PROJ-10`), counted as
  `languages` are (`EDIT-PLUG-60`): while the plugin is enabled, its actions usable or not, in the
  order of the search path, read at start, on Rescan and after a switch; a missing folder or one
  outside the plugin directory is a warning, a `platforms` that is not a list of strings rejects
  the descriptor; a plugin with `platforms` may have no action. *design*
- `EDIT-PLUG-68` MUST [A]: a session action with `record` — `device` or `simulator` — is a source of
  the recordings (`EDIT-DATA-3`) for the platforms its plugin brings: the recording runs it with its
  parameters of the dialog, sends the scenario of a `simulator` as its stream and takes its `line`
  notifications. `initialize` names the session protocol 2; a `line` goes to the output tab as a
  `log` does. Another value of `record` is a warning. *design*
- `EDIT-PLUG-66` MUST [A]: a `string` parameter with `machine` is an editable combo box of the
  state machines of the document in the document order, each by its name, by its id when the
  name is empty or shared; its value is the text. Its default is the current machine — the
  machine of the last selected element, else the first, empty without one — and the default
  replaces an empty stored value or one naming no machine of the document. A document with
  one machine opens no dialog for it (`EDIT-PLUG-7`). A batch run takes the same default, the
  machine of the element a script selected, else the first; `--plugin-param` gives the value
  as is. `machine` on a parameter of another type rejects the descriptor (`EDIT-PLUG-2`).
  *design*
- `EDIT-PLUG-70` MUST [A]: an action with `context` opens its dialog before each run, with the documents it
  gets: the one of the action, *Add Files...*, *From the Assistant* (the items of its dialog and the dialog),
  *Take Out*, the files of the project; they go as the block `context` of `request.json`, copies in the run
  dir with the edits not saved, of a state machine diagram its CyberiadaML-Text too. In batch
  `--plugin-context`. *design*
- `EDIT-PLUG-71` MUST [A]: a session action of protocol 3 with `context` reads and checks the documents of its
  context by `context/*` and `document/*`, and nothing else; one with `edits` changes them by `document/edit`
  as the assistant does (`EDIT-LLM-14..20`), and its document is not locked. The user chooses whether the edits
  wait, are made at once or are not allowed; a waiting one is a question with Show Diff, Apply and Reject, the
  reply its decision. In batch `--plugin-edits` and the session verbs `apply` and `reject`. *design*
- `EDIT-PLUG-72` MUST [A]: a one-shot action with `tool` and the result `log` or `diagnostics` is a tool of the assistant
  once the user allows its plugin in the Plugin Manager, not allowed at first. The model gives the document and the
  parameters but no secret, file or folder; the run changes nothing, Stop cancels it. `tool` on another action
  rejects the descriptor. In batch `assistant plugins on`. *design*
- `EDIT-PLUG-73` SHOULD [A]: a plugin that asks a model tells its use in the file named by `CYBERIADA_PRO_USAGE`,
  read when the run ends in any way (`EDIT-LLM-30`); a malformed one is a line of the output, not a failure. *design*
- `EDIT-PLUG-74` MUST [A]: a one-shot or a session action with `hand_over`, its description for a model, may be handed over by
  the assistant (`EDIT-LLM-38`) with any result; together with `tool` it rejects the descriptor. *design*

### 4.13 Interface language and preferences — UI

The interface translations and their workflow are in `docs/TRANSLATION.md`.

- `EDIT-UI-1` SHOULD [A]: the *Interface language* of the Preferences (General) offers *System
  default* and every bundled language in its own name; the choice is stored per user and takes
  effect at the next start. *System default* takes the first of the system UI languages the
  editor has, else English. *design*
- `EDIT-UI-2` MUST [A]: the batch mode and the command line are English whatever the setting
  and the system locale — the dumps, the saved names of new elements and the messages of a
  batch run do not depend on the interface language. *design*
- `EDIT-UI-3` SHOULD [A]: in the GUI the names of new elements (state machine, state, comment,
  entry/exit point) and the Qt standard dialogs and buttons follow the interface language.
  *design*
- `EDIT-UI-4` SHOULD [A]: the texts a plugin supplies — its name and description, the labels
  and descriptions of its actions and parameters, the shown enum choices — follow the
  interface language through the plugin's `i18n/<lang>.json`; a text without a translation
  is shown as written, and a choice keeps its value. *design*
- `EDIT-UI-5` MUST [A]: the preferences are stored per user under the name `CyberiadaPro`; the
  first start without them adopts once every preference stored under the pre-release name
  *Cyberiada State Machine Editor* and leaves that store unchanged. *design*
- `EDIT-UI-6` MUST [A]: the structure tree, the properties panel, the change list and the
  outline are docks at
  the right of the canvas (as the plugin dock: a title bar with the float and close buttons,
  movable; every dock title is bold, the dock contents keep the regular weight), each with a
  checkable View entry — *Structure tree*, *Properties*, *Changes*, *Outline* — all shown by
  default;
  closing a dock unchecks its entry and the entry shows it again; the choice is kept per user
  between sessions. A dock is shown only in the tabs that have it, as the user chose: a
  diagram tab (HSM, inspection, FA) the tree and the properties, a diff and a text diff tab
  the changes, a Markdown tab the outline (`EDIT-MD-13`, 0.76), another text tab none; in the
  other tabs it is hidden and its View entry greyed, the choice unchanged (0.69). A hidden
  tree or panel keeps following the active document and the canvas selection, so showing it
  again needs no refresh; a tab switch keeps the sizes of the docks, the tree only grows once
  to fit a wider structure. The Repository dock (`EDIT-GIT-3/15`, 0.80), its Files and History
  tabs under its title (0.81), is at the right too, below the others as Inkscape stacks its
  dialogs, apart from the structure tree (0.81); it is in every tab, so a diagram tab shows the
  tree, the properties and the Repository at once. Its View entry is *Repository*, shown by
  default; without a git program or with *Use git* off (`EDIT-GIT-1`) it is hidden and its
  entry greyed. The Project dock (`EDIT-PROJ-2`, 0.105) is right above it, in every tab whose
  file is in a project. Each dock has a button of the Panels toolbar too (`EDIT-UI-9`, 0.82).
  The Interface dock (`EDIT-PROJ-16`, 0.145) of an HSM, an inspection and an architecture tab is a tab
  beside the structure tree, which is in front at first; its View entry is *Interface*; a dock dragged
  out keeps its place. *design*

  ```
  tab                         Structure tree   Interface   Properties   Changes   Outline   Repository
  HSM, inspection, arch             x              x           x                                 x
  FA                                x                          x                                 x
  data, record, records                                        x                                 x
  the JSON of a data description                               x                                 x
  diff, text diff                                                          x                     x
  Markdown                                                                            x          x
  text, a language                                                                               x
  any, its file in a project: Project, above Repository
  ```
- `EDIT-UI-7` MUST [A]: `CYBERIADA_PRO_CONFIG_HOME` keeps the preferences in the ini file
  `<folder>/Cyberiada/CyberiadaPro.ini` and `CYBERIADA_PRO_DATA_HOME` the user data, the user
  plugin folder `<folder>/Cyberiada/CyberiadaPro/plugins`, instead of the places of the system
  (the registry and `%APPDATA%` on Windows, `~/.config` and `~/.local/share` on Linux): a
  separate, portable configuration, the same on every system; the tests set both. *design*
- `EDIT-UI-8` MUST [U]: the scene holds no graphics item that no live owner tracks — every item is
  an element or comment-link item, one of its owner's declared handles/labels/region, or a known
  transient draw item; a handle a rebuild replaces leaves the scene at once, never lingering to be
  painted after it is freed. The editor reports a violation through the `--dump-audit` scene audit
  and the polygon holds it as a standing law. *design*
- `EDIT-UI-9` SHOULD [A]: the *Panels* toolbar (0.82), at the top, the first of the second row
  (`EDIT-UI-11`), before the plugin toolbars (`EDIT-PLUG-6`), has a checkable button per dock: the navigator of the tab —
  *Structure tree*, *Changes* or *Outline* — *Interface* (0.145) and *Properties*, a separator, *Repository* and
  *Output panel*. A button is the dock's View entry (Plugins > Output panel for the plugin
  dock): it is checked while the dock is shown, a click shows or hides the dock and keeps the
  choice as the entry does (`EDIT-UI-6`), the close button of the dock unchecks it. The button
  of a dock the active tab has not is hidden, not greyed: five buttons in a diagram tab (four in FA), three
  in a diff, a text diff and a Markdown tab, two in another text tab; the Repository one is
  hidden without git (`EDIT-GIT-1`); the separator only between two shown groups. The toolbar
  is in every tab, closable and movable as the others; one the user closed stays closed. No
  default keys (`docs/SHORTCUTS.md`) and no batch verb: the docks are a choice of the GUI.
  *Project* (0.105) comes before *Repository*, hidden outside a project.
  *design; open: specified, not built — the docks are shown by their View entries*

  ```
  diagram tab   [Tree Interface Properties | Repository Output][plugins ...]
  diff tab      [Changes | Repository Output][plugins ...]
  Markdown tab  [Outline | Repository Output][plugins ...]
  text tab      [Repository Output][plugins ...]
  ```
- `EDIT-UI-10` MUST [A]: the main toolbar begins with the new documents: New HSM diagram, New project
  (the dialog of `EDIT-PROJ-4`), New Markdown text, New architecture (the dialog of `EDIT-ARCH-1`), then
  Open. They are the actions of the menus, on in every tab. *design*
- `EDIT-UI-11` MUST [A]: the toolbars at the top are in two rows: the document and the drawing -
  *Main*, *Diagram*, then *Zoom* with the Zoom tool - and the window and the plugins - *Panels*
  (`EDIT-UI-9`), the plugin toolbars (`EDIT-PLUG-6`). The break is fixed: a narrower window folds the
  toolbars of a row from its end behind `»`, no button changes its row; a row of no toolbar takes no
  place. *Zoom*, the options of the tool in hand, is the last of its row and is never folded: the others
  fold before it, and showing it moves neither a button nor the canvas. The toolbars are movable. *design*

  ```
  row 1   [Main: new ... open save | undo | clipboard | Read-only][Diagram ...][Zoom, with its tool]
  row 2   [Panels][plugin][plugin] ...
  ```

### 4.14 Document modes — MODE

A tab holds its document in a mode — the format, the access, the tools and the plugins — and
has a read-only flag; the architecture is `docs/MODES.md`. Specified in 0.47, the JSON check
(`EDIT-MODE-26`) in 0.66, implemented by the stages of `docs/MODES.md`.

- `EDIT-MODE-1` MUST [A]: every tab has one mode — `hsm` (HSM diagram), `inspection` (HSM
  inspection), `fa` (FA diagram), `diff` (HSM diff), `text-diff` (Text diff, 0.65), `text` (Plain text), `markdown`
  (Markdown) or a language — a built-in one (`c`, `cpp`, `csharp`, `json`, `python`) or one a plugin
  brings (`EDIT-PLUG-60`) — or `arch` (`EDIT-ARCH-1`) or `data`
  (`EDIT-DATA-9`), `record` (`EDIT-DATA-6`) or `records` (`EDIT-DATA-7`) — and a read-only flag, off in every new or opened tab; changing
  them in one tab leaves the others as they are (`EDIT-DOC-6`). *design*
- `EDIT-MODE-2` MUST [A]: the tab text and the window title carry the mode after the title —
  nothing for HSM, `[inspection]`, `[FA]`, `[diff]`, `[text diff]`, `[text]`, `[Markdown]`, `[<language
  name>]`, `[arch]`, `[table]` for `data`, `[record]`, `[records]` — and the flag as `ro` in the tab, `read-only` in the window: `a.graphml [FA, ro]*`,
  `a.graphml [FA, read-only][*]`, `a.graphml [ro]` for HSM; the window title adds the platform
  before the marker (`EDIT-DOC-19`). *design*
- `EDIT-MODE-3` MUST [A]: Document > Mode lists the modes, the active tab's checked; an entry
  the tab cannot reach is disabled: an HSM or FA tab reaches HSM, FA and HSM inspection
  (`EDIT-MODE-6`), an inspection tab HSM and FA, a text tab every text mode, a diff, a text
  diff, a data, a record or a records tab none.
  *design*
- `EDIT-MODE-4` MUST [A]: Document > Read-only sets the flag of the active tab. A tab is
  *editable* when it is HSM, FA or a text mode without the flag and not locked by a plugin
  (`EDIT-PLUG-22/41`); in a tab that is not, every edit is refused as in `EDIT-INSPECT-1` (a
  text takes no input), Undo, Redo and Save are disabled, and selecting, zooming, scrolling and
  copying keep working. The flag keeps the editing layout and the recovery of a diagram. In an
  inspection, a diff or a text diff tab the entry is checked and disabled. The main toolbar shows the entry
  as a toggle button with the inspection icon; the inspection itself is reached through
  Document > Mode only. *design*
- `EDIT-MODE-5` MUST [A]: HSM to FA sets the metainformation `type` to `fa`, FA to HSM removes
  it, each as one undo step; the mode follows the document: a loaded document with `type/ fa`
  opens in FA, and an undo, a redo, a properties edit or a plugin result that sets or removes it
  switches the tab. File > New > FA diagram opens an untitled FA tab whose document, made by
  the first edit (`EDIT-TEXT-9`), carries `type/ fa`. *EXT-FA 5; design*
- `EDIT-MODE-6` MUST [A]: HSM inspection opens a tab of its own: chosen on an HSM or FA tab it
  opens an inspection tab of the same document — read from its file when the tab is saved,
  else from the tab's snapshot — without the recovery (`EDIT-INSPECT-2`), titled as the source;
  the source tab is untouched; a file with an inspection tab already open activates it. The
  Open dialog's inspection box (off by default) and `--inspect` open the files in inspection
  tabs. HSM or FA on an inspection tab makes it an editing tab in place (`EDIT-INSPECT-4`),
  FA as `EDIT-MODE-5`. *design*
- `EDIT-MODE-7` MUST [A]: in an FA tab the creation tools are State, Initial, Final,
  Transition, Comment and Formal comment; the others — choice, terminate, the histories, the
  submachine state, the entry and exit points, the state machine — are disabled with the
  reason in the tooltip. A paste, a plugin result or a load is not filtered: an FA draft may
  hold any element. *EXT-FA 3; design*
- `EDIT-MODE-8` SHOULD [A]: View > FA symbols (off by default, kept per user) draws the entry
  action of a state in an FA tab as its behaviour alone, without `entry/`; the document is not
  changed. *EXT-FA 3.1; design*
- `EDIT-MODE-9` SHOULD [A]: Document > Check of an FA tab runs the EXT-FA check and shows each
  violation in Diagnostics with its requirement, linked to its element (`EDIT-PLUG-15`), or
  says there is none; it is disabled in the other tabs but a Markdown one (`EDIT-MD-8`), an
  architecture (`EDIT-ARCH-15`) and a program of a described platform (`EDIT-PROJ-13`).
  *EXT-FA 5; design*
- `EDIT-MODE-10` MUST [A]: Document > Compare with... on a diagram tab opens a diff tab: the
  target is the tab's snapshot, the base another open diagram tab, a file, or the tab's saved
  file when it is modified; a plugin opens one with a `diff` result (`EDIT-PLUG-58`). Both
  sides are read as inspected (`EDIT-INSPECT-2`) in any format the library reads, an empty base
  being an empty document; the tab is titled `<target> ↔ <base>`; the source tabs are
  untouched. On a text tab it opens a text diff tab (`EDIT-MODE-19`). *design*
- `EDIT-MODE-11` MUST [A]: a diff tab shows the base and the target side by side, read-only,
  their elements marked added (the target only), removed (the base only) and changed, a state
  machine by its border and title tab; in a changed pair the drawn text of what differs is
  tinted on both sides — the name, the trigger, guard and behaviour of a transition, the
  actions of a state that differ from their pairs (paired by type, the others by trigger, one
  without a pair whole), the body of a comment (0.64). The change list in the Changes dock
  (`EDIT-UI-6`) lists the pairs by state machine with what differs, that column kept in view (the
  element elided, whole in its tooltip, 0.64), a row selecting and centring the element in
  both views. The pairs and what differs are the
  library's revision diff with the geometry option of Document > Geometry (off): without it
  the ids, the geometry and the `cyberiadaEditorView` and `regionGeometry` metainformation
  are not shown; a pair is named as the target names it. *design*
- `EDIT-MODE-12` MUST [A]: Document > Refresh takes both sides of the active diff or text diff
  tab again from their origins: the target from its source tab (kept when the tab is closed), the base from
  its tab, its file, the saved file, or a run of its plugin action with the same values.
  *design*
- `EDIT-MODE-13` MUST [A]: File > New > Text file opens an untitled text tab in Plain text,
  Markdown or a language, the Markdown one also by a button of the main toolbar
  (`EDIT-UI-10`); Open reads a file into a text tab in the mode its extension names
  (the `extensions` of the languages, `.json` for JSON, `.md` and `.markdown`, `.txt`), Plain text for an
  extension no mode names, a diagram for `.graphml`, its dialog offering the CyberiadaML
  graphs, the Markdown files, the text files, the files of each language and all files - the
  type of the active tab chosen first (a diagram or a diff the graphs, a Markdown or a plain text
  tab its own, a language tab its files, a text diff tab its language) and the folder of the
  active tab's file, when it has one, opened first (0.74); the text is UTF-8 and Save writes it back as it is, Save As
  proposing the mode's first extension; Undo and Redo step through the text's own edits; the
  text is highlighted by the language (`EDIT-TEXT-7`) or as Markdown (`EDIT-TEXT-11`) in the
  colors of the current scheme (`EDIT-COLOR-1`), and a switch between the text modes changes
  only the highlighting and the marker. *design*
- `EDIT-MODE-14` SHOULD [A]: a read-only Markdown tab shows the rendered document instead of the
  source; clearing the flag shows the source again. The rendering (`docs/MARKDOWN.md`) reads
  CommonMark with the GitHub tables, task lists and strikethrough; a TeX formula `$..$` stands
  on the text baseline, `$$..$$` is a centred line, one the engine cannot read shows its source
  in red monospace; an image is found relative to the directory of the tab's file (an untitled
  tab has none), an SVG one is drawn as vectors with its markers (the arrowheads), no wider than
  the text, a missing one as its alt text and path; a comment (`[text]: #`, `<!-- … -->` over
  its lines too) shows nothing; a `#anchor` scrolls to its heading, a link to a file the editor
  opens (`EDIT-MODE-13`, `.graphml`) goes to its tab, `file.md#anchor` at its heading
  (`EDIT-MD-10`, 0.72), another link opens outside the editor. A heading has 1.5 text
  lines of space above it and 0.5
  below, a paragraph 0.75 above and below (the larger of two neighbouring spaces counts), an
  item of a tight list 0.15, the first block none; a quote is indented by a level, drawn with a
  bar at the left of each level and in a grey between the text and the background. The page is
  black text on white whatever the color scheme and the theme (`EDIT-COLOR-7`). *design*
- `EDIT-MODE-15` MUST [A]: the parts of the window follow the mode of the active tab
  (`docs/MODES.md`, The modes): a text tab hides the element and the diagram toolbars, showing
  the text toolbar in their place (`EDIT-MD-1`, 0.72), and disables the zoom,
  Language, Markup, Properties..., the geometry actions, Export (a Markdown tab exports its
  rendered PDF, `EDIT-MODE-18`) and the switches of the canvas
  view (the grid, the snap, the service objects, the transition text, the FA symbols, the
  component comments), their menu entries greyed, and the tree and properties docks are
  hidden (`EDIT-UI-6`, 0.69); Geometry and Refresh act on a diff tab, Check on an FA and a
  Markdown tab only (`EDIT-MD-8`). A text diff tab hides the element and the diagram
  toolbars, disables the zoom and Geometry, shows its change list in the
  Changes dock and enables Refresh, Next Change, Previous Change and Ignore Whitespace (0.65).
  *design*
- `EDIT-MODE-16` MUST [A]: the batch verbs `new-document [<mode>]`, `mode <id>` (`inspection`
  opens the inspection tab), `read-only on|off`, `compare <index|title|file>`, `geometry
  on|off` and `refresh` act as the menus do, `compare` on a text tab opening a text diff tab
  (`EDIT-MODE-25`); `--dump-tabs` prints `i <title>[*] <mode>[ ro]
  [active]`, `implicit` in the place of `ro` for an implicit view (`EDIT-ARCH-16`); `--dump` of a text tab prints `== text` (the mode and the lines; a JSON tab also
  `error: none|<line>:<column> <message>`, `EDIT-MODE-26`), of a diff tab
  `== diff` (the base label and the pairs with what differs, by id); `--export <file>.pdf` of a
  Markdown tab writes its rendered PDF (`EDIT-MODE-18`), any other export of a text tab is a
  usage error. The diagram-only dump flags have no text-tab form and are skipped silently rather
  than refused, so a uniform `--dump --dump-audit --dump-stack --dump-text` request still prints
  `== text` on a text tab (`--dump-audit` the scene orphan audit, `--dump-stack` the diagram undo
  stack, `--dump-text` the canvas glyph metrics). *design*
- `EDIT-MODE-17` MUST [A]: the Markdown of `EDIT-MODE-14` and `EDIT-TEXT-14` is read by the
  editor's md4c reader on any Qt, not by Qt's `setMarkdown`: every image is drawn, one without
  an alt text or with a formatted one too; a header cell takes its column's alignment; the text
  inside raw HTML keeps its order, and none is lost after a `<br>`, an unclosed tag or one that
  is not HTML text formatting (`<rundir>`, shown as text). *design*
- `EDIT-MODE-18` MUST [A]: File > Export in a Markdown tab, read-only or not, saves the
  rendered current text as a PDF (`docs/MARKDOWN.md`, PDF): A4 portrait pages, 20 mm margins,
  the page number centred at the bottom; black text on white whatever the theme, the formulas,
  the images and the quote bars as on the rendered page, at its font and resolution; a line
  never splits between two pages; the images are found next to the file. *design*
- `EDIT-MODE-19` MUST [A]: Document > Compare with... on a text tab opens a text diff tab: the
  target is the tab's text with its unsaved edits, the base the tab's saved file when it is
  modified, another text tab, or a file read as UTF-8 — a missing or an empty one an empty
  text; a plugin opens one with a `diff` result in a text mode (`EDIT-PLUG-58`). The tab is
  titled `<target> ↔ <base>`, highlights both sides by the mode of the target tab, and leaves
  the source tabs untouched; Refresh takes the sides again as `EDIT-MODE-12`. Specified in
  0.65. *design*
- `EDIT-MODE-20` MUST [A]: a text diff tab shows the base on the left and the target on the
  right, read-only, each under a label naming it. The lines are compared as `git diff` does
  by default (the Myers difference); in a run of changed lines the base and the target lines
  pair in order while they are similar — at least half of their characters in common — and
  the others are removed (the base) or added (the target). A line and its pair stand on one
  row; the side without a line of a row has an empty filler row without a number; each side
  numbers the lines of its own text; a text without a final line feed loses no line. *design*
- `EDIT-MODE-21` MUST [A]: the removed lines are marked red on the base, the added ones green on
  the target, the pairs blue on both sides with their changed characters, extended to whole
  words, in a stronger blue; the language highlighting stays under the marks. The sides
  scroll together, vertically and horizontally; an overview ruler at the right of the target
  shows where the changes lie in the whole text, a click scrolling both sides there.
  *design*
- `EDIT-MODE-22` MUST [A]: the change list in the Changes dock lists the hunks of a text diff tab —
  a run of rows that are not equal — as `<base lines> → <target lines>` with what they are:
  `changed <n> → <m>`, `removed <n>`, `added <m>`; a row scrolls both sides to its hunk and
  makes it current. Document > Next Change (`Alt+Down`) and Previous Change (`Alt+Up`) make
  the next or the previous row of the change list current, in a text diff and in a diff tab,
  showing it as a click does; they stop at the ends. *design*
- `EDIT-MODE-23` SHOULD [A]: Document > Ignore Whitespace (off, per tab, not stored) compares
  the lines with their runs of spaces and tabs as one space and none at their ends; the lines
  are shown as they are, and the changed characters ignore the spaces too. *design*
- `EDIT-MODE-24` MUST [A]: in a text diff tab Copy and Select All act on the side the focus was
  in last, and Find searches that side — the target before any focus — marking its matches
  over the diff marks (`EDIT-FIND-5`). *design*
- `EDIT-MODE-25` MUST [A]: the batch verbs `compare <index|title|file>` on a text tab,
  `next-change`, `previous-change` and `ignore-whitespace on|off` act as the menus do;
  `--dump-tabs` prints the tab's mode as `text-diff`; `--dump` of a text diff tab prints `==
  text diff`: `base: <label>`, `target: <label>`, `ignore whitespace: yes|no`, `hunks: <n>,
  added: <n>, removed: <n>, changed: <n>` (the lines without a pair and the pairs), `current:
  <n>` (from 1, 0 without a current hunk), then each hunk as `@@ <base lines> | <target
  lines>` (`13`, `13-15`, `.` for none) and its rows `<base number> <target number> <mark>
  <text>` — the marks `=` equal, `-` removed, `+` added, `~` a pair as `<base text> | <target
  text>`, `.` the number of a filler side; of the equal rows only the 3 next to a hunk.
  *design*
- `EDIT-MODE-26` SHOULD [A]: a JSON tab (the built-in `json` language) checks its text as strict
  JSON (RFC 8259: one value, a scalar too; no comment, no trailing comma, no single quote, no
  `NaN`) on load, on a mode switch, on a whole-text replace and 300 ms after an edit; an empty
  or blank text is no error. The first error is shown by a red wavy underline under its token,
  the red number of its line in the margin and a bar under the text, `Line 3, column 7: missing
  comma`, a click on the bar putting the cursor at the error; the find marks (`EDIT-FIND-4`)
  stay. The check never changes the text, the history or the file; another mode drops the
  marks and the bar; a read-only JSON tab shows its source, checked, as the other languages do.
  The rules and the messages are in `docs/MODES.md`, JSON. Specified in 0.66. *design*
- `EDIT-MODE-27` MUST [A]: the source editor of a text tab, the sides of a text diff tab and the
  preview of the color schemes draw in the text editor font, apart from the diagram font: its
  family and size are set on Preferences > Text, *Text editors* (the monospaced families
  offered), the bundled Cyberiada Mono 12 pt by default. A change applies to the open tabs at
  once, the tab stop being 4 spaces of it; the rendered Markdown page, its PDF and the text
  dialogs keep their fonts. The font is stored per user (`display/editorFontFamily`, empty for
  the bundled one, `display/editorFontSize`); Reset of the Preferences restores it. Specified in
  0.67. *design*
- `EDIT-MODE-28` SHOULD [A]: in the source editor of a Markdown tab, highlighted (`EDIT-TEXT-11`),
  the target of a link, of an image, of an autolink and a bare URL is underlined in the link
  color; with Ctrl held the pointer over it is a hand, and a tooltip names it. Ctrl+click opens
  it: a `#anchor` puts the cursor on the line of its heading, a file the editor opens
  (`EDIT-MODE-13`, `.graphml`) goes to its tab (an open one is activated, a failure is a
  warning), `file.md#anchor` to the line of its heading (`EDIT-MD-10`, 0.72), another file
  and a site go to the system (an image to its viewer, a page to the
  browser). A relative path is taken from the directory of the tab's file; in an untitled tab it
  opens nothing. A plain click edits as before. A formula is underlined too and Ctrl+click edits
  it (`EDIT-MD-25`, 0.79). Specified in 0.68. *design*

  ```
  Ctrl+click on a target ─► #anchor            ─► the heading's source line
                           ─► .md .cpp .graphml ─► an editor tab
                           ─► pic.png doc.pdf   ─► the system's viewer
                           ─► https:// mailto:  ─► the browser, the mail client
  ```
- `EDIT-MODE-29` SHOULD [A]: the source editors - the text tabs, the sides of a text diff tab,
  the preview of the schemes - draw the cursor as a line, by default, or as a block over the
  character at the cursor, one space of the editor font wide (a shell, Emacs); the line is in
  the text color, the block in the *Block cursor* color of the scheme with the character in its
  *Text under the cursor* color and its own font (0.88, inverted colors before), a text diff
  side, without a scheme, in its text and background colors; it is chosen on Preferences >
  Text, *Text editors*, `Cursor: Line | Block`, the preview showing the choice before Apply. A change applies to the open editors at
  once and a font change keeps the block one character wide; the choice is stored per user
  (`display/editorCursor`: `line` or `block`), and Reset of the Preferences restores the line.
  The block does not blink: it stays shown while the editor has the focus, as the line it is
  hidden without it; the line blinks as the system sets (0.86). The line edits, the find bar
  and the canvas keep their cursors. Specified in 0.73. *design*
- `EDIT-MODE-30` SHOULD [A]: the long lines of a source editor scroll sideways, by default, or
  are wrapped at its width: a row breaks at any character, a line keeps one number at its first
  row, and a narrow right fringe shows a hook arrow, in the color of the line numbers, at the
  end of each row the line continues from (as the continuation lines of Emacs). It is chosen on
  Preferences > Text, *Text editors*, `Long lines: Scroll | Wrap`, the preview showing it before
  Apply, and by View > Wrap Long Lines, checkable, enabled in a text tab; a change applies to
  the open editors at once; stored per user (`display/editorWrap`: `scroll` or `wrap`), Reset
  of the Preferences restores scroll. The sides of a text diff tab always scroll: their rows
  align. Lines stay lines for Go to Line, Find, the errors and the links. Specified in 0.75.
  *design*
- `EDIT-MODE-31` SHOULD [A]: the source editor of a text tab, also beside the preview, has an
  Emacs-like mode line under its text and its error bar (`EDIT-MODE-26`): one row in the editor
  font, a long one elided at the right, of the parts

  | Part | Shows |
  |---|---|
  | state | `--` saved, `**` modified, `%%` read-only or locked by a plugin run |
  | name | the title of the tab without its marker |
  | `(line,column)` | of the cursor, from 1; the column counts a tab to the next stop of 4, as the text width does (`EDIT-MD-19`) |
  | mode | the name of the mode: `Markdown`, `Plain text`, `C++`, `JSON` |
  | `Fill <width>` | in a Markdown and a Plain text tab: bold while Fill as You Type is on, in the color of the line numbers while off; a click switches it (`EDIT-MD-22`) |
  | `<n> selected` | with a selection only: its characters, a line break one |

  in the line-number colors of the scheme, the text in the text color, a rule above. A
  rendered Markdown page and the sides of a text diff tab have none. View > Mode Line,
  checkable, on by default, shows or hides it in every editor; stored per user
  (`display/showModeLine`), Reset of the Preferences shows it. Specified in 0.78. *design*

  ```
   12 | The light has three states: red, yellow and green; the tim|er
   13 |
  ** notes.md   (12,61)   Markdown   Fill 90   24 selected
  ```

### 4.15 Find — FIND

The find bar searches the text the active tab shows and marks the matches over it; the
document is never changed. The architecture is `docs/FIND.md`. Specified in 0.60.

- `EDIT-FIND-1` MUST [A]: Edit > Find (Ctrl+F) shows the find bar under the document area with
  the focus in its field, all of it selected; the text selected in the active tab fills it when
  it is one line. Esc in the bar or its close button hides it, drops the marks and gives the
  focus back to the page. *design*
- `EDIT-FIND-2` MUST [A]: every change of the field or of an option searches the active tab
  again: the field as written in any case unless *Match case* is on; *Whole words* takes a match
  whose ends cut no word (`/reset` in `entry/reset()`, not `LED` in `LED_BUILTIN`), a word
  being letters, digits and `_` of any script; *Regular expression* reads the field
  as a Perl-compatible expression, an invalid one matching nothing; an empty match is never
  taken. The bar shows `n of m` (`m+` past 10000 matches), or `No matches` with the field
  tinted red. *design*
- `EDIT-FIND-3` MUST [A]: Find Next (F3, Enter in the field, the down arrow) and Find Previous
  (Shift+F3, Shift+Enter, the up arrow) make the next or the previous match current, the last
  wrapping to the first and back; with the bar hidden they show it first. A new search makes
  current the first match at or after the current one, else after the text cursor of a text
  tab or the first selected element of a diagram, else the first match. *design*
- `EDIT-FIND-4` MUST [A]: every match is marked by a yellow background (`#ffeb3b`), the current
  one by an orange one (`#ff9800`), under the glyphs, which a text tab draws black; the marks
  are not a part of the document: its text, its undo history, its modified state and every
  export stay as they are. *design*
- `EDIT-FIND-5` MUST [A]: a text tab searches the page it shows: the source, or the rendered
  document of a read-only Markdown tab (`EDIT-MODE-14`), whose formulas and images are not
  searched. The current match is scrolled into view; hiding the bar leaves it selected. *design*
- `EDIT-FIND-6` MUST [A]: a diagram tab (HSM, FA, inspection) searches the texts its canvas
  draws — the names, the actions, the transition labels, the comment titles and bodies, a
  rendered comment by its rendered text — in the order of `--dump-text`: the document tree,
  the texts of an element top-down. A text the canvas does not draw (the transition text off,
  a hidden component comment, the metainformation) is not searched. *design*
- `EDIT-FIND-7` MUST [A]: on the canvas the mark is a box behind the matched characters, one per
  line of a wrapped match; a match hidden beyond the ellipsis of a cut text (`EDIT-NODE-16`)
  marks the ellipsis. The element of the current match is selected and its mark scrolled into
  view at the current zoom. *design*
- `EDIT-FIND-8` MUST [A]: the marks follow the text: an edit, an undo or redo, a reload, a plugin
  result, a change of the mode, of the font or of the drawn texts searches again; the current
  match becomes the first at or after its old place, and the view, the selection and the text
  cursor stay where they are. *design*
- `EDIT-FIND-9` MUST [A]: the bar and its query are global (`docs/WINDOW.md`): a tab switch drops
  the marks of the tab left and searches the new one. In a diff tab Find, Find Next and Find
  Previous are disabled and the bar is greyed; a text diff tab searches one side
  (`EDIT-MODE-24`). *design*

### 4.16 Keyboard shortcuts — KEYS

Every built-in action has default keys the user may change; a text being edited takes its
keys first. The architecture and the default keys are in `docs/SHORTCUTS.md`. Specified in 0.62.

- `EDIT-KEYS-1` MUST [A]: every built-in action of the menus and the toolbars — the session
  entries and the dock toggles too — has the default keys of `docs/SHORTCUTS.md` or none; the
  menu shows the first key of an action and all its keys act. The entries that come and go
  (the plugin actions, Open Recent, the text modes, Language and Markup) have no keys. *design*
- `EDIT-KEYS-2` MUST [A]: the Shortcuts page of the Preferences lists the actions by their
  menus with their keys, the changed ones in bold; a filter narrows the list by action, menu
  or key. The key field holds the one key pressed last, never a chain of
  keys. A key typed into it replaces the keys of the chosen action (Assign) or
  joins them (Add); Clear leaves it without a key; Reset gives it its default keys, Reset all
  every action. Ok and Apply put the keys to work at once; Cancel changes nothing. *design*
- `EDIT-KEYS-3` MUST [A]: no two actions hold one key: the page names the action that holds
  the key typed and, on a confirmation, takes it from that action. *design*
- `EDIT-KEYS-4` MUST [A]: only the changes are stored, per user (`shortcuts/<action>`): an
  action never changed follows the default keys of the editor it runs in; an action left
  without a key stays so. Reset of the Preferences drops the changes. *design*
- `EDIT-KEYS-5` MUST [A]: a key the focused text takes does not reach its action: while a text
  is edited on the canvas, in a text tab or in a field, the typing and editing keys — a tool
  letter, Del, the clipboard keys of a field — go to the text. *design*
- `EDIT-KEYS-6` MUST [A]: the key of an action shown only on a toolbar (Select, Pan, Zoom, Zoom
  to SM) acts while its toolbar is hidden; a disabled action ignores its key. *design*
- `EDIT-KEYS-7` MUST [A]: Edit > Go to Line (Alt+G) asks a line number of the text tab, the
  current one offered, and puts the cursor at the start of that line, scrolled into view. It
  is disabled in a diagram, a diff and a rendered Markdown tab; the text toolbar has it too
  (`EDIT-MD-1`, 0.72). *design*
- `EDIT-KEYS-8` SHOULD [A]: the default keys follow the platform where Qt names them (Find,
  Find Next, the next document) and keep `Ctrl+Y` beside `Ctrl+Shift+Z` for Redo. *design*
- `EDIT-KEYS-9` MUST [A]: Del on the focused point of a transition removes the point
  (`EDIT-EDGE-9`), not the transition selected with it. *design*
- `EDIT-KEYS-10` MUST [A]: an action that reads or replaces the document — New, Open, Save,
  Save as, Export, Close, Exit, a tab switch, a mode change, Check, Compare, the geometry
  entries, a plugin run, a session start — first ends the edit of a canvas text as a click
  outside does, so the text typed is in the document it works on; a Save after an edit that
  changed nothing writes nothing. *design*
- `EDIT-KEYS-11` MUST [I]: Esc in a canvas text being edited abandons the edit: the text is as
  it was before, the document and its undo history unchanged. Esc there, and in the find bar
  (`EDIT-FIND-1`), does not reach the action it is a key of. *design*
- `EDIT-KEYS-12` MUST [A]: in a text tab the keys of Undo and Redo, whichever they are, drive
  the Undo and Redo of the window (`EDIT-HIST-1/2`), `Ctrl+Y` among them. *design*
- `EDIT-KEYS-13` MUST [A]: View > Close Panel (Esc) steps back one level each time, in this
  order: the find bar or the plugin dock holding the focus is closed; else, in a diagram tab,
  a canvas text being edited is abandoned (`EDIT-KEYS-11`), else an armed tool other than Select
  gives way to Select; else the find bar is closed when shown (`EDIT-FIND-1`), else the plugin
  dock with all its tabs, the *Git output* among them (`EDIT-PLUG-17`, `EDIT-GIT-17`); with
  none of them, nothing. A panel closed while it held the focus gives it back to the page. The
  Select tool has no default key of its own; a key that a focused editor of a tree or a table
  takes (Esc ending a rename) does not reach the action. Specified in 0.89. *design*
- `EDIT-KEYS-14` MUST [A]: in a text tab Ctrl+Down puts the cursor at the start of the next
  paragraph, at the end of the text after the last one; Ctrl+Up at the start of its paragraph,
  of the one before when it is there already, at the start of the text before the first one. A
  paragraph is a run of lines that are not blank, a line of spaces only is blank; Shift selects
  as the cursor moves. The text takes the keys before any action given them (`EDIT-KEYS-5`); a
  platform key of the document start or end (Cmd+Up and Cmd+Down on macOS) stays so. Specified
  in 0.97. *design*

### 4.17 Autoreplace — AUTO

A typed pattern becomes its typographic character in a text for people, never in code. The
architecture, the default rules and the Markdown exclusions are in `docs/AUTOREPLACE.md`.
Specified in 0.62.

- `EDIT-AUTO-1` MUST [A]: when the characters typed complete the pattern of an enabled rule,
  they are replaced by its text at once (`--` by `–`, `<<` by `«`, `(c)` by `©`); of several
  patterns ending at the cursor the longest wins; a pattern is compared as written. *design*
- `EDIT-AUTO-2` MUST [A]: the rules replace only in the names (a state, a state machine, a
  pseudostate, a comment, a document), the bodies of the informal comments, the description
  of the metainformation and the Markdown texts (a comment body in Markdown, a Markdown tab)
  — on the canvas, in a text tab, in the properties panel, the text dialog and the structure
  tree. *design*
- `EDIT-AUTO-3` MUST [U]: nothing is replaced in code and values: the actions, the transition
  labels, the triggers, the guards, the behaviours, the formal and component comments not in
  Markdown, the ids and the other metainformation, the tabs of a language and of Plain text,
  the find field, the fragment of a comment link, the plugin parameters and session lines.
  *design*
- `EDIT-AUTO-4` MUST [A]: in a Markdown text nothing is replaced inside a code span or block, a
  formula, an HTML tag or comment, a link target or URL — an unclosed one counting to the end
  of its line or, a fence and a comment, of the text — nor in a line of a rule or a table
  border, nor the `>` opening a quote. *design*
- `EDIT-AUTO-5` MUST [U]: only typing is replaced: a paste, a drop, an undo or redo, a loaded
  file, a plugin result and the batch `edit-text` leave it as it is; the batch `type` is
  typing. *design*
- `EDIT-AUTO-6` MUST [I]: Undo right after a replacement, or Backspace with the cursor not
  moved, gives back the characters typed, the cursor after them; they then stay as typed.
  *design*
- `EDIT-AUTO-7` MUST [A]: the Autoreplace page of the Preferences has the switch *Replace as
  you type* and the table of the rules: each one switched, changed or removed, new ones added
  in the last row, a pattern never twice; Restore defaults gives the default rules. Ok and
  Apply act on the open texts at once; Cancel changes nothing. *design*
- `EDIT-AUTO-8` MUST [A]: the switch and the rules are stored per user (`autoreplace/enabled`,
  `autoreplace/rules`), the rules only when they differ from the default ones. *design*

### 4.18 Color schemes of the text editors — COLOR

The source editor of a text tab draws in the colors of a scheme; the schemes are edited in
the Preferences. The architecture, the colors and the storage are in `docs/COLOR-SCHEMES.md`.
Specified in 0.63.

- `EDIT-COLOR-1` MUST [A]: the source editor of a text tab (`EDIT-MODE-13`) draws its
  background, its text, the selection, the block cursor (`EDIT-MODE-29`, 0.88), the line
  numbers, the highlighting (`EDIT-TEXT-7/11`), the frames of the quantities (`EDIT-DATA-2`, 0.121)
  and its mode line (`EDIT-MODE-31`, 0.78) in the colors of the current scheme; the canvas, the
  text dialogs, the
  exported images and the rendered Markdown (`EDIT-COLOR-7`) keep the colors of the White
  scheme as built in, whatever the current one. *design*
- `EDIT-COLOR-2` MUST [I]: two schemes are built in: *White*, the default — black text on white
  with the highlighting colors of the canvas — and *Dark* — yellow text (`#ffff00`) on blue
  (`#000099`), the keywords, the types and the operators white, the strings light cyan, the
  numbers and the preprocessor lines green (0.84); the block cursor of both is in the text
  color, the character under it in the background color (0.88); the frames of the quantities of
  both in the color of a link (0.121); a scheme has all the colors of
  `docs/COLOR-SCHEMES.md`, The colors. *design*
- `EDIT-COLOR-3` MUST [A]: Preferences > Text has the group *Text editors* beside the diagram
  font: the editor font (`EDIT-MODE-27`), the list of the schemes, a swatch per color that opens
  a color dialog, and a preview of a Markdown text with a C++ block in the font and the scheme
  shown. Ok and Apply make the scheme shown current and store the changes; Cancel changes
  nothing. *design*
- `EDIT-COLOR-4` MUST [A]: *Copy...* adds a user scheme with the colors shown, under a name
  asked that is not empty and is no other scheme's in any case; *Rename...* and *Delete* act on
  a user scheme only, White taking the place of a deleted one; *Restore* gives a built-in
  scheme its own colors back and is disabled while it has them. *design*
- `EDIT-COLOR-5` MUST [A]: a change of the current scheme or of its colors re-colors every open
  text tab at once; its text, cursor, undo history and find marks stay as they are, the marks
  in their own colors in every scheme (`EDIT-FIND-4`). *design*
- `EDIT-COLOR-6` MUST [U]: the current scheme and the schemes are stored per user
  (`textSchemes/current`, `textSchemes/list`): a built-in scheme by its changed colors only, a
  user scheme by its name and all its colors, the list removed when nothing differs from the
  built-ins. An unknown current scheme is White; a missing or malformed stored color is the
  built-in one's, White's for a user scheme, but the operator and the preprocessor colors of a
  user scheme are its text and keyword ones, the colors they had before 0.84, and its block
  cursor colors its text and background ones, as the inverted block drew a plain text before
  0.88; the quantity color of one stored before 0.121 is its link color. *design*
- `EDIT-COLOR-7` MUST [A]: the rendered page of a read-only Markdown tab (`EDIT-MODE-14`) draws
  black text on white whatever the scheme and the theme, as its PDF does (`EDIT-MODE-18`); the
  frames of the quantities (`EDIT-DATA-2`) in the quantity color of White, as changed by the user.
  *design*
- `EDIT-COLOR-8` SHOULD [A]: Reset of the Preferences restores the built-in schemes, drops the
  user ones and makes White current. *design*

### 4.19 Markdown tools — MD

The authoring tools of a Markdown tab: the text toolbar, the image and the diagram inserts,
the diagram images kept up to date, the link check, the link insert, the live preview, the
outline, the fill of the paragraphs and the formula insert. The architecture is `docs/MARKDOWN.md`,
Tools, Outline, Fill and Insert Formula. Specified in 0.72, the outline (`EDIT-MD-13..17`) in 0.76,
the fill (`EDIT-MD-18..23`, of a Plain text tab too) in 0.77, the formulas (`EDIT-MD-24..27`) in 0.79.

- `EDIT-MD-1` MUST [A]: the toolbars follow the active tab: *Main* (the file, history and
  clipboard actions, Read-only) and *Panels* (`EDIT-UI-9`, 0.82) always; *Diagram* (Delete,
  the geometry, the centring, Grid, Snap, Service objects, Log session) in a diagram or a diff
  tab; *Elements* in a diagram tab;
  *Text* in a text tab, in the place of Elements: Go to Line in every text tab, Fill Paragraph
  in a Markdown and a Plain text one (0.77), Insert Image, Insert Diagram, Insert Link, Insert
  Formula (0.79) and Update Diagram Images in a Markdown one; a text diff tab has none of the
  three. The entries of a hidden toolbar stay in the menus, greyed; a toolbar the user closed
  stays closed. In a rendered (read-only) Markdown tab Go to Line, Fill Paragraph and the
  inserts are greyed, Update Diagram Images is not.
  *design*

  ```
  diagram tab   [Main ............ Read-only][Diagram: Delete Geometry Centre Grid Snap ...]
                [Elements (left)]
  Markdown tab  [Main ............ Read-only]
                [Text (left): Go to Line | Fill Paragraph | Image Diagram Link Formula | Update Diagram Images]
  Plain text    [Text (left): Go to Line | Fill Paragraph]
  ```
- `EDIT-MD-2` MUST [A]: Edit > Insert Image... (`Ctrl+Shift+I`), the text toolbar, an image
  file dropped on the source and an image pasted from the clipboard open the Insert Image
  dialog: the preview, the edits (`EDIT-MD-3`), the alt text (the file's base name proposed),
  the folder and the name it is saved as and the line it inserts. Insert puts `![<alt>](<path>)`
  as a paragraph of its own at the cursor, one undo step. An image inside the directory of the
  tab's file (a subfolder too) and not edited is linked where it is; another one is saved into
  the folder (`images/` by default, the last one used remembered, `markdown/imageFolder`); a
  pasted one as `image-<n>.png`, the first free n. A target that exists with another content
  asks Replace, Keep both (`<name>-<n>.<ext>`) or Cancel, which goes back to the dialog.
  *design*
- `EDIT-MD-3` MUST [A]: a raster image (a format Qt reads) is edited in the dialog: a crop frame
  with eight handles and its numbers, a rotation by 90° either way, a width limit scaling it
  down in its proportions, Reset. The edited image is saved as a new file in the format of its
  source (a JPEG at quality 90), the source file is never written; an image of the directory,
  edited, is proposed as `<name>-<n>.<ext>`. An SVG is copied as it is, without the edits.
  *design*
- `EDIT-MD-4` MUST [A]: the paths are relative to the directory of the tab's file, with `/`; a
  path with a space or a parenthesis is written as `<path>`, a `\`, `[` or `]` of an alt or link
  text with a `\` before it. An untitled tab has no directory: Insert Image, Insert Diagram and Insert Link
  first ask Save and Insert or Cancel; the batch verbs refuse it (exit 4). Insert Formula writes
  no file and inserts into an untitled tab, its verbs too (`EDIT-MD-24`). *design*
- `EDIT-MD-5` MUST [A]: Edit > Insert Diagram... opens the Insert Diagram dialog: the diagram —
  an open diagram tab with a file (its saved file is drawn, a modified tab is told so) or a
  `.graphml` file —, the folder it is copied to when it lies outside the directory of the tab's
  file (`diagrams/` by default, the last one remembered, `markdown/diagramFolder`), the font
  (the export font, `EDIT-IO-2`), the alt text (the document name proposed, else the title of
  the first state machine) and the line it inserts. Insert copies the diagram when outside (a
  file of the same content is reused, another asks as `EDIT-MD-2`), writes `<name>.svg` beside
  it with the source metadata (`EDIT-IO-8`) and puts `[![<alt>](<svg>)](<graphml>)` at the
  cursor, one undo step. A diagram the library cannot read is reported, nothing is written.
  *design*
- `EDIT-MD-6` MUST [A]: a diagram image of a Markdown text is, in this order: an image linked
  to a `.graphml` (`[![…](x.svg)](y.graphml)`, the diagram `y`); an SVG image whose metadata
  names its source (`EDIT-IO-8`); an SVG image beside a `.graphml` of its base name (`x.svg`,
  `x.graphml`). It is up to date when its `cyb:sourceDigest` is the SHA-256 of its diagram
  file, out of date otherwise, without a digest too. *design*
- `EDIT-MD-7` MUST [A]: Document > Update Diagram Images exports again every out-of-date
  diagram image of the text with the source metadata, each in the font of the SVG it replaces
  (its `cyb:font`, else its first `font-family`, else the export font), from the saved diagram
  file; the text stays as it is. The images updated and the ones failed, with the reason, go to
  Diagnostics; with none out of date it says so and offers Re-export All. *design*
- `EDIT-MD-8` SHOULD [A]: Document > Check (`F7`) of a Markdown tab, read-only too, shows in
  Diagnostics each finding with its `line:column`, a click putting the cursor there (in the
  source): an image or a link to a missing local file; a `#anchor` no heading of the text has; a
  `file.md#anchor` no heading of that file has (of its tab's text when it is open); an
  out-of-date diagram image (`EDIT-MD-6`); an image linked to a diagram other than the source
  its metadata names. A site is never fetched. Without a finding it says *The text has no broken
  link.* *design*
- `EDIT-MD-9` SHOULD [A]: Edit > Insert Link... (`Ctrl+K`) opens the Insert Link dialog: the
  text (the selection proposed, replaced by the link), the target — a heading of this text or of
  another Markdown file (this text, the `.md` files under the directory of the tab's file,
  Browse...), a file, or an address — and the line it inserts. The headings are listed by level
  from the text of the file's tab when it is open, else from the file; a heading's anchor is
  the one the rendered view scrolls to (`EDIT-MODE-14`): lower case, the spaces as `-`, the
  letters of any script kept, the other punctuation dropped, a repeated one `-1`, `-2`. Insert
  puts `[<text>](<target>)`, one undo step. *design*
- `EDIT-MD-10` MUST [A]: a link `file.md#anchor` opens the file's tab (an open one is
  activated) at the line of the heading in the source or scrolled to it on a rendered page —
  by Ctrl+click in the source (`EDIT-MODE-28`) and by a click on a rendered page
  (`EDIT-MODE-14`); an anchor no heading has only opens the tab. A link to a data description opens
  its table (`EDIT-DATA-9`). *design*
- `EDIT-MD-11` SHOULD [A]: View > Preview, off by default and remembered
  (`display/markdownPreview`), shows each writable Markdown tab as its source and its rendered
  page side by side in a splitter; the page is rendered again 300 ms after the last edit with
  its scroll kept, and scrolled to the block of the cursor's line when the cursor goes to
  another block. A read-only tab shows the rendered page alone (`EDIT-MODE-14`); Find, Go to
  Line and the inserts act on the source; `--dump` of such a tab adds `preview: yes`. *design*
- `EDIT-MD-12` MUST [A]: the batch verbs act on the active Markdown tab as the dialogs do,
  inserting before line `n` of `line <n>`, else at the end; the trailing text is the alt, the
  link text or the TeX; the diagram is drawn in the `--font` family, the bundled one without it:

  | Verb | Acts as |
  |---|---|
  | `insert-image <file> [crop <x>,<y>,<w>,<h>] [rotate 90\|180\|270] [width <px>] [to <dir>] [line <n>] [<alt>]` | Insert Image |
  | `insert-diagram <graphml> [to <dir>] [line <n>] [<alt>]` | Insert Diagram |
  | `update-diagram-images [all]` | Update Diagram Images; `all` = Re-export All; `== update` and a `<line> updated <svg>` or `<line> failed <svg>: <reason>` per image, or `none`, on stdout |
  | `insert-link <target> [line <n>] [<text>]` | Insert Link; an anchor no heading has is refused (exit 4) |
  | `insert-formula [display] [line <n>] <tex>` | Insert Formula as a paragraph of its own (`EDIT-MD-26`); the TeX is the rest of the line as written, no `\n` escape |
  | `edit-formula <line> <column> [inline\|display] <tex>` | Edit Formula of the formula holding the character at `line`:`column` (from 1), its kind kept unless given; none there is refused (exit 4) |
  | `check` | Check: `== check` and a `<line>:<column> <message>` per finding, or `none`, on stdout |
  | `preview on\|off` | View > Preview |
  | `fill-paragraph [line <n>\|lines <n>-<m>\|all]` | Fill Paragraph: the unit of the cursor, of line `n`, of the lines `n` to `m`, every unit (`EDIT-MD-20`) |
  | `unfill-paragraph [line <n>\|lines <n>-<m>\|all]` | Unfill Paragraph, the same units |
  | `text-width <n>` | the text width for the run, 20..200 (`EDIT-MD-22`) |

  A name clash keeps both (`<name>-<n>.<ext>`); a verb on another tab is refused (exit 4); the
  fill verbs act on a Plain text tab too, a read-only one or a line it has not is refused.
  *design*
- `EDIT-MD-13` SHOULD [A]: the Outline dock of a Markdown tab, read-only too (`EDIT-UI-6`, View >
  Outline, `display/showOutline`), shows the headings of the text as a tree and its images as
  leaves. The top row is the document (the file name, `untitled` without a file); a heading is
  a child of the nearest earlier heading of a lower level, a skipped level allowed; an image is
  a leaf of the heading whose section holds its line, in the order of the lines and the
  columns, an image before the first heading a leaf of the document row. A leaf shows the alt
  text, else the file name; a diagram image (`EDIT-MD-6`) has the diagram icon and, out of
  date, a warning mark; a tooltip gives the line, the anchor or the paths and the diagram
  state. The headings and the anchors are the ones of Check and Insert Link (`EDIT-MD-8/9`),
  so a reference image `![a][ref]`, an HTML `<img>` and a heading in a quote or a list are not
  in the tree. The text is the source of the tree: the tree is read-only (no rename, no drag,
  no edit) and nothing in it changes the text. *design*

  ```
  Outline                                                [_][x]
  ▾ 02-traffic-light-sm.md
    ▾ 2. Машины состояний для управления светофором на Arduino
      ▾ Теоретическая часть
        ▾ 2.3. Машины состояний
          ▾ Что такое машины состояний?
              ◇ Машина состояний для микроволновки  ⚠
      ▸ Практическая часть
  ```
- `EDIT-MD-14` SHOULD [A]: the outline is read from the text at most once a second: the first
  change after a reading starts a one-second wait that the next changes do not restart, so a
  text typed without a pause updates the tree every second. A hidden dock and a tab in the
  background read nothing; their outline is only marked out of date, and is read at once when
  the dock is shown or the tab is activated. A reading keeps a row whose heading or image is
  the same or similar (half of its characters) under the same parent, a heading of another
  level too, so its expanded state and the selection stay; a row that moved under another
  heading (its level changed past a sibling, its section moved) or was retyped beyond similar
  is replaced. *design*
- `EDIT-MD-15` SHOULD [A]: the tree and the text follow each other. A row made current (a click,
  the arrow keys) puts the cursor of the source at the heading's line or the image's
  `line:column`, scrolled into view, the focus kept in the tree; Enter does the same and
  focuses the source; on a rendered page the heading or the block of the line is scrolled to
  (`EDIT-MD-10`). A double click on a diagram leaf opens its diagram in a tab, as a click on
  the link does (`EDIT-MODE-28`); the row's context menu has Go to, Open Diagram, Open Image (the
  system viewer), Expand All and Collapse All. A cursor moved in the source makes the row of
  its section or image current, scrolled into view in the tree, the focus kept; an outline out
  of date does not follow the cursor until it is read. *design*
- `EDIT-MD-16` MUST [A]: a row made current while the outline is out of date reads the text
  first and goes to what the row named, not to the row now under the pointer: to the same
  heading or image when the reading kept it (`EDIT-MD-14`); else to the only heading of the
  same title, or the only image of the same file, that the reading added (a level changed, a
  section moved); else nowhere — the cursor stays, a tooltip at the tree says *The heading
  "<title>" is no longer in the text* (an image: *The image "<file>" is no longer in the text*)
  and the row at the cursor becomes current. A heading of that title that the text had before
  the reading is never chosen. *design*

  | In the text since the last reading | Row after the reading | The row made current |
  |---|---|---|
  | lines added or removed elsewhere | kept | goes to its new line |
  | the heading retitled | kept (similar) | goes to the renamed heading |
  | the heading removed | removed | nowhere, the tooltip |
  | the heading retyped beyond similar | replaced | nowhere, the tooltip |
  | the level changed, the same parent | kept | goes to the heading |
  | the level changed past a sibling, the section moved | replaced | goes to the added heading |
- `EDIT-MD-17` MUST [A]: `--dump-outline` reads the outline of the active tab after the script and
  writes a `== outline` section: the document row, then a line per row indented by two spaces a
  level — `h<level> <line> "<title>" #<anchor>`, `image <line>:<column> "<alt>" <target>`,
  `diagram <line>:<column> "<alt>" <svg> <graphml> up-to-date|out-of-date` — or `(none)` when
  the active tab is no Markdown one. *design*

  ```
  == outline
  document 02-traffic-light-sm.md
    h1 5 "2. Машины состояний для управления светофором на Arduino" #2-машины-состояний-для-управления-светофором-на-arduino
      h2 12 "Теоретическая часть" #теоретическая-часть
        h3 126 "2.3. Машины состояний" #23-машины-состояний
          h4 128 "Что такое машины состояний?" #что-такое-машины-состояний
            diagram 141:1 "Машина состояний для микроволновки" diagrams/2/microwave.svg diagrams/2/microwave.graphml out-of-date
  ```
- `EDIT-MD-18` MUST [A]: a Markdown text is filled by units: a unit is the lines of one
  paragraph, in a list item or a quote too; it ends at a blank line, before a line opening
  another block (a list item, a quote, a heading, a fence, a tag, a rule) and after a hard break
  (two trailing spaces or a `\`). Headings (ATX and setext), fenced and indented code, tables
  (a block with a delimiter row), HTML blocks, thematic breaks, link reference definitions and
  `$$` formulas are never filled. The first line of a unit keeps its prefix; the next ones take
  the quote marks of the first one, then the width of the marker of a list item, else the
  indent of the second line (of the first one when it is alone). *design*
- `EDIT-MD-19` MUST [A]: a line breaks only at a run of spaces outside a code span, a formula, a
  tag, a link target and a URL (as `EDIT-AUTO-4`), and not where the next line would open a
  block: `-`, `*` or `+` and a space, `1.` or `1)` and a space, `#`, `>`, a fence, a tag, a line
  of `=` or `-` alone. A filled line holds at most the text width, a tab counting to the next
  multiple of 4 columns; a longer word stays whole on a line of its own. *design*
- `EDIT-MD-20` MUST [A]: Edit > Fill Paragraph (`Alt+Q`, the text toolbar) fills the unit of the
  cursor, or each unit the selection touches: its words joined by one space and broken again
  at the text width, the cursor at the same character of a word; Edit > Unfill Paragraph
  (`Alt+Shift+Q`) joins each unit into one line. Each is one undo step (`fill paragraph`,
  `unfill paragraph`); a text that stays the same takes none. They act in the writable source
  of a Markdown or a Plain text tab and are greyed in another tab, a rendered, a read-only or a
  locked one. *design*

  ```
  width 30, Alt+Q                           ->
  - A list item whose text runs well           - A list item whose text runs
  past the width and on                          well past the width and on
  > quoted words that go on and on and on      > quoted words that go on and
                                               > on and on
  ```
- `EDIT-MD-21` SHOULD [A]: with Fill as you type, off by default, a Space or a Return typed in
  such a source (after the autoreplace, `EDIT-AUTO-1`) breaks a line longer than the text width
  at its last break point within the width, else at the first one after it before the key
  typed, none: nothing; the rest goes to a new line with the prefix of the unit and the
  following lines are not touched (Fill Paragraph refills them). The break is an undo step of
  its own: Undo right after it joins the line and the key typed stays. Nothing breaks in a
  block never filled, nor by a paste, a drop, an undo or redo, a load, a plugin result or a
  batch verb (as `EDIT-AUTO-5`). *design*
- `EDIT-MD-22` SHOULD [A]: the text width, 90 characters by default (20..200), and the switch
  are set on Preferences > Text, *Text editors*, `Text width: [n] characters [ ] Fill as you
  type`, applied by Ok and Apply; Edit > Fill as You Type, checkable and enabled in a Markdown
  or a Plain text tab, is the same switch. Both are stored per user (`editor/textWidth`,
  `editor/fillAsYouType`); Reset of the Preferences restores 90 and off. The width changes no
  display: Wrap Long Lines (`EDIT-MODE-30`) stays apart. *design*
- `EDIT-MD-23` MUST [A]: a Plain text tab fills the same way without the Markdown rules: a unit
  is the lines between blank lines, a line breaks at any run of spaces, the next lines take
  the indent of the second line (of the first one when it is alone). *design*
- `EDIT-MD-24` SHOULD [A]: Edit > Insert Formula... (`Ctrl+Shift+M`, the text toolbar) opens the
  Insert Formula dialog: the palette (`EDIT-MD-27`), the TeX (the selection proposed), the kind
  — *inline* `$..$` or *display* `$$..$$` —, the preview, black on white as the rendered page
  draws it, 200 ms after the last edit, with the errors of the TeX under it, and the text it
  inserts (`EDIT-MD-26`). Insert, disabled while the TeX is blank, puts the formula at the cursor,
  the selection replaced, one undo step (`insert formula`); a display formula without a
  selection goes as a paragraph of its own after the paragraph of the cursor, as an image does
  (`EDIT-MD-2`). A TeX with errors is inserted too, the page draws it as its red source. With
  the cursor, or an end of the selection, inside a formula (between its first and its last
  dollar) the action edits that formula (`EDIT-MD-25`). Greyed in a rendered, a read-only or a
  locked tab and in the other tabs. *design*

  ```
  Insert Formula ──────────────────────────────────────────────────────
  [Greek][Operators][Relations][Arrows][Structures][Brackets][Matrices][Functions][Other]
  │ α β γ δ ε θ λ μ π σ φ ω  Γ Δ Θ Λ Π Σ Φ Ω │   the buttons drawn as their formulas
  TeX:      [\frac{a}{b} + \sqrt{x^2+y^2}                    ]
  Kind:     (•) inline $..$   ( ) display $$..$$
  Preview:  [          a/b + √(x²+y²)  drawn            ]
            the errors of the TeX, red
  Inserts:  $\frac{a}{b} + \sqrt{x^2+y^2}$
                                                 [Insert] [Cancel]
  ```
- `EDIT-MD-25` SHOULD [A]: in the source editor of a Markdown tab, highlighted (`EDIT-TEXT-11`),
  a formula — its dollars and its TeX, never in code — is underlined in its colors; with Ctrl
  held the pointer over it is a hand and the tooltip says *Ctrl+click to edit the formula*, as
  over a link target (`EDIT-MODE-28`). Ctrl+click opens the dialog as *Edit Formula* with its
  TeX and its kind; Replace puts the new formula in place of the old one, its dollars included,
  one undo step (`edit formula`); Cancel or the same text changes nothing. A locked tab only
  underlines; a plain click edits as before. *design*
- `EDIT-MD-26` MUST [A]: the text of a formula: inline `$<tex>$` on one line, the line breaks of
  the TeX as spaces; display `$$<tex>$$` for a TeX of one line, else `$$`, the lines of the TeX
  and `$$`, each on a line of its own. The TeX is trimmed, its blank lines dropped (a blank line
  ends the paragraph), a `$` without a `\` before it written `\$`, a line Markdown would read as
  the start of a block (a list item, a quote, a heading, a fence, a rule, a setext underline)
  joined to the line before it with a space. A space goes before the formula when the
  character before it in its line is neither a space nor a punctuation or a symbol (Unicode P
  and S, as md4c reads a dollar), or is a `$`; the same after it. *design*

  ```
  at the cursor   TeX      written
  area|is         S        area $S$ is
  «|»             x        «$x$»
  $a$|            b        $a$ $b$
  ```
- `EDIT-MD-27` SHOULD [A]: the palette of the dialog: the tabs *Greek*, *Operators*,
  *Relations*, *Arrows*, *Structures*, *Brackets*, *Matrices*, *Functions* and *Other* of buttons
  drawn as their formulas (their TeX as text in a build without the formulas), the TeX in the
  tooltip. A click puts the entry's TeX at the cursor of the TeX field: the selection of the
  field goes into the first slot of a template (`a+b` selected, `\frac{}{}` gives
  `\frac{a+b}{}`), the cursor to the first empty slot, else after the entry; a command ending
  the entry takes a space before a letter (`\alpha b`, not `\alphab`). An entry is a
  command of LaTeX math as MathJax and KaTeX read it (`\mathbb{R}`, never JKQTMathText's own
  `\bbR`) that JKQTMathText draws without errors. *design*

### 4.20 Git — GIT

The git repository of the active tab in the editor itself: the Repository dock with its Files
and History
docks, the Git menu, the commit, the compares with a revision and the local branches. The
architecture is `docs/GIT.md`. Specified in 0.80; it supersedes the git plugin of
cybersphere-git-plugin, whose textconv driver is `cybparser listing` of libcyberiadaml. The
icons of the files with the status markers instead of the Index and Tree columns, the bold
open files, the icon tools of the dock in one row, the image kind, *Ignored* off at every
start, the dock apart from the structure tree, the History a tab of it and its alternating rows in
0.81; the *Untracked* tool in 0.83. The branch line of its own, the actions bar apart from the
filters, the remotes (*Fetch*, *Pull*, *Push*) and *Merge* with its review and conflicts in the
diff tabs in 0.92 (`EDIT-GIT-24..31`); rebase and stash stay in File > Open Terminal.

```
 File Edit Document View Git Plugins Help
                         Stage File                      Ctrl+Alt+A
                         Unstage File
                         Discard Changes of the File...
                         -------------------------------------------
                         Compare with HEAD               Ctrl+D
                         Compare with the Index
                         Compare with a Revision...
                         File History
                         -------------------------------------------
                         Commit...                       Ctrl+Shift+K
                         -------------------------------------------
                         Fetch
                         Pull
                         Push
                         Merge...
                         Abort Merge
                         -------------------------------------------
                         Branch                        > [x] devel
                         Refresh                           main
                                                           -------------
                                                           New Branch...
                                                           Delete Branch...

 +- Repository ------------------------------------------+
 | hsm-arduino-course                                    |   the folder line (EDIT-GIT-3)
 | [⎇ devel v] → origin/devel ↑1 ↓2                      |   the branch line (EDIT-GIT-18)
 | + - K | F P U M v | R                                 |   the actions (EDIT-GIT-3)
 | [Files] [History]                                     |   the tabs
 | T G | C U I                                           |   the filters of Files
 | v [folder:go] diagrams                                |
 |     [diagram:o] blink.graphml ●       bold: open      |
 |     [diagram:g] traffic.graphml                       |
 |   v [folder:g] 6                                      |
 |       [diagram:g+] greenhouse.graphml                 |
 |   [markdown:o?] notes.md                              |
 |   [markdown] README.md                                |
 |   [code] blink.ino                                    |
 |   [text] LICENSE                                      |
 +-------------------------------------------------------+
 actions: + Stage, - Unstage, K Commit... | F Fetch, P Pull, U Push, M Merge... (v: Merge...,
          Abort Merge) | R Refresh
 filters: T Tree, G Groups | C Changed only, U Untracked, I Ignored
 [kind:marker]: the icon of the kind (EDIT-GIT-4) and its marker — g green, o orange, go both
 halves, r red, then the glyph
```

- `EDIT-GIT-1` MUST [A]: the git program is the one of Preferences > Git, else `git` found in
  `PATH`; a git before 2.23 counts as not found. The Git page has the program (a path, empty
  for `PATH`, with Browse...), the line of the program found — `git version 2.43.0
  (/usr/bin/git)` or `git is not found` — and *Use git*, on by default; both are stored per user
  and act at Ok and Apply. Without a program or with *Use git* off the editor starts no git
  process: the Repository dock is hidden (`EDIT-UI-6`) and the Git menu greyed with the reason.
  *design*
- `EDIT-GIT-2` MUST [A]: the repository of a tab is the work tree of its file — `git rev-parse
  --show-toplevel` in the folder of the file, so a linked work tree and a submodule are
  repositories of their own; a diff and a text diff tab have the repository of the file of
  their target. An untitled tab and a file outside any work tree have none. The work tree of
  a folder is looked up once and kept; a Save As and the window activation look it up again.
  *design*
- `EDIT-GIT-3` MUST [A]: the Repository dock shows the repository of the active tab: its title
  stays `Repository`; its lines are (0.92) the folder of the work tree, the branch line
  (`EDIT-GIT-18`) and the actions — the icon buttons *Stage*, *Unstage*, *Commit...*, *Fetch*,
  *Pull*, *Push*, *Merge...* (its arrow: *Merge...*, *Abort Merge*) and *Refresh* — then the
  tabs *Files* and *History* (`EDIT-GIT-15`), the three lines serving both tabs. *Files*
  starts with the filters — the icon buttons *Tree*, *Groups*, *Changed only*, *Untracked* and
  *Ignored* (0.81, a row apart from the actions in 0.92). Each row of buttons fits in the dock
  as it opens, their names in the tooltips. A long name never widens the dock: the folder and
  the upstream of the branch line are cut with `…` (the full text in the tooltip), the branch
  button keeps its text first, and in a narrower dock the buttons that do not fit go behind
  `»`. Without a repository the folder and the branch lines and the actions are hidden. A switch
  to a tab of the same repository keeps the dock as it is, the tab's file made the current row
  and scrolled into view; a switch to another repository shows it with the folders expanded
  and the scroll it had when last shown. Without a repository the dock holds one line:
  `<file> is not in a git repository`, `The document has no file`, `git is not found` or
  `git is off` in *Files*, the same reason in *History*. *design*
- `EDIT-GIT-4` MUST [A]: the rows are the files of the work tree: the tracked ones (`git
  ls-files`), with *Untracked* the untracked ones (`git status --untracked-files=all`) and,
  with *Ignored*, the ignored ones. A file has two letters of `git status --porcelain=v2`,
  the index and the work tree: `M` modified, `T` type changed, `A` added, `D` deleted, `R`
  renamed, `C` copied, `U` conflicted (both letters), `?` untracked, `!` ignored, none unchanged. The tree is one column
  (0.81): the letters are a marker on the icon of the row, the icon tells the kind of the file
  by its name, the case of a suffix aside — *diagram* `.graphml` (the page of New Diagram),
  *markdown* `.md`, `.markdown` (the page of New Markdown), *code* (a page with `</>`): `.c .h
  .cc .cpp .cxx .hh .hpp .hxx .ino .py .pyw .js .mjs .ts .tsx .jsx .cs .java .kt .lua .rs .go
  .rb .pl .php .swift .sh .bash .bat .cmd .ps1 .cmake .qml .json .xml .yaml .yml .toml .sql`
  and the names `Makefile`, `makefile`, `GNUmakefile`, `CMakeLists.txt`, `Dockerfile`; *image*
  (the picture of Insert Image): `.png .jpg .jpeg .gif .bmp .svg .webp .ico .tif .tiff .xpm`;
  *text* (a page with lines) the rest; a folder. The marker is a disk in the lower right corner of the
  icon: green when the change is staged only (an index
  letter), orange when it is in the work tree only (a work tree letter, an untracked file),
  green and orange halves when both, red when conflicted; its glyph is the kind of the change —
  `+` added, `−` deleted (in the index or the work tree), `→` renamed or copied, `?`
  untracked, `!` conflicted, none modified or type changed. An unchanged file has no marker,
  an ignored one a greyed icon. The row of a file open in a tab is bold, with unsaved edits
  it ends with `●`. The tooltip of a file has its path and the status in words — `Staged:
  added`, `Not staged: modified`, `Untracked`, `Ignored`, `Conflicted`, `Renamed from <old>`,
  `Open`, `Open, unsaved edits`. *design*
- `EDIT-GIT-5` MUST [A]: the tools of the dock switch the layout. *Tree*: the folders and the
  files, the folders first, the changed entries before the unchanged ones, then by name; a
  folder holding a change has the marker of the changes under it, without a glyph — green,
  orange, both halves or red (`EDIT-GIT-4`), its tooltip saying which. *Groups*: *Conflicts*,
  *Staged*, *Changes*, with *Untracked* *Untracked* and, with *Ignored*, *Ignored*, the
  paths flat in each, a file staged and changed again in both Staged and Changes, the empty groups and the unchanged files left
  out; the icon of a group is its marker alone — red `!`, green, orange, orange `?`, a grey
  disk — so the groups are the legend of the markers. *Changed only* keeps in the tree the
  changed files and the folders holding them. *Untracked* (0.83), on by default, shows the
  untracked files; off, they leave the tree, the groups and the markers of the folders, and a
  folder or a group stands only for the files shown — the status itself is read as before,
  since git refuses `--ignored=matching` with `--untracked-files=no`. The layout, *Changed
  only* and *Untracked* are stored per user; *Ignored* is not (0.81): every start of the
  editor shows no ignored files. *design*
- `EDIT-GIT-6` MUST [A]: the status is read again after a save of a tab of the repository,
  after every git command of the editor, when the git folder changes (the index, `HEAD`, the
  refs), on the window activation and on Refresh (the dock toolbar, Git > Refresh): at most
  once a second, only while the Repository dock is shown, never blocking the
  window — the rows change when the read ends, and a read of a repository no longer shown is
  dropped. The reads pass `--no-optional-locks`, so they never hold the index lock against a
  git the user runs. *design*
- `EDIT-GIT-7` MUST [A]: a double-click, Return or *Open* on a file row opens it as Open does
  (`EDIT-DOC-2`) — a diagram or a text of a known mode — or activates its tab; another file
  opens in the program of the system. On a folder or a group they expand or collapse it.
  *design*
- `EDIT-GIT-8` MUST [A]: the context menu of the dock acts on the selected rows, a folder or a
  group standing for its files: *Open*; *Stage*, *Unstage*, *Discard Changes...*; *Compare with
  HEAD*, *Compare with the Index*, *Compare with a Revision...*, *History*; *Rename...* (F2),
  *Delete...* (Del); *Copy Path*, *Copy Relative Path*. An entry with nothing to act on is
  greyed: Stage without a changed or untracked file, Unstage without a staged one, Discard
  without a change in the work tree, the compares without exactly one file the editor opens,
  History and Rename without exactly one file. Stage, Unstage, Commit... and Refresh are also
  actions of the dock (`EDIT-GIT-3`), Stage and Unstage on the selected rows of *Files*. A
  conflicted file adds its entries (`EDIT-GIT-30`). *design*
- `EDIT-GIT-9` MUST [A]: Stage runs `git add -- <files>`: the files as saved — the unsaved edits
  of a tab are not staged and its row keeps `●`; Unstage runs `git restore --staged --
  <files>`, before the first commit `git rm --cached -q -- <files>`. Neither changes a file on
  disk. *design*
- `EDIT-GIT-10` MUST [A]: Discard Changes... asks first, No the default, naming the files and
  the open tabs whose unsaved edits are lost too; Yes runs `git restore -- <files>` — the work
  tree back to the index, the staged changes kept — and deletes the untracked files. The open
  tabs of the files are read again, their edits dropped (`EDIT-DOC-14`); a tab of a deleted
  file gets the bar of `EDIT-DOC-16`. A conflicted file is not discarded. *design*
- `EDIT-GIT-11` MUST [A]: Rename... asks the new name, a path relative to the folder of the
  file; a tracked file moves by `git mv`, another file is renamed, the folder made; a name
  taken or outside the work tree is refused. The tab of the file follows it: the title, the
  Save target, the repository; a text tab keeps its edits, a diagram tab with unsaved edits
  is refused with `save it before renaming it` (the library writes the file it read). Delete... asks first, No the default, naming the files and the open tabs it
  closes; a tracked file is removed by `git rm -q`, which refuses a file with changes not
  committed, another file is deleted; the tabs of the deleted files close without a question.
  The Markdown links and the submachine references to the file are not changed (`docs/GIT.md`,
  Later). *design*
- `EDIT-GIT-12` MUST [A]: Compare with HEAD, with the Index and with a Revision... open the diff
  tab of the file (`EDIT-MODE-10`), a text diff tab for a text (`EDIT-MODE-19`): the base is the
  file in the revision (`git cat-file blob <revision>:<path>`) or in the index (its stage 0
  entry), the target the file's tab, opened first when it is not open. A file the base lacks is
  compared with an empty document, a staged rename with its old path; a conflicted file has no
  index base, so Compare with the Index is greyed for it. The tab is labelled `<name> ↔ HEAD`,
  `<name> ↔ index` or `<name> ↔ <the revision as typed>`; Document > Refresh reads the base
  again, `HEAD` resolved anew. A side may also be a stage of a conflicted file — `base` (stage
  1), `ours` (2), `theirs` (3) — or the merge base of `HEAD` and a revision, and both sides may
  come from git, the tab then labelled `<name> @ <target> ↔ <base>` (0.92, `EDIT-GIT-28/30`).
  *design*
- `EDIT-GIT-13` MUST [A]: Compare with a Revision... asks the revision in an editable list of the
  last commits of the file, `HEAD` first, then `ORIG_HEAD` when it exists — the commit before
  the last merge or pull (0.92); a branch, a tag, a hash or `HEAD~1` is taken as
  typed; a revision starting with `-` or one git does not know keeps the dialog open with the
  reason. *design*
- `EDIT-GIT-14` MUST [A]: Git > Commit... and Commit... of the dock open the commit dialog,
  titled `Commit to <branch>` (`Commit at <hash>` when detached): the staged files with their
  letters, a rename as `old → new`; a warning for each tab of the repository with unsaved edits
  (they are not committed); a message of several lines; *Amend the last commit*, which fills an
  empty message with the last one and names the commit it amends. Commit is greyed with a
  blank message, with nothing staged and Amend off, and with a conflicted file; during a merge
  the dialog says the commit concludes it, an empty message is filled with git's (`MERGE_MSG`),
  Commit is not greyed with nothing staged, and a warning names each staged diagram the library
  does not read (0.92, `EDIT-GIT-29`). Commit runs `git commit -F -` (`--amend`), the
  message on stdin, the hooks without a terminal; a failure keeps the dialog open with git's
  message, a success closes it and reads the status. A message not committed is offered again
  at the next open, until the editor exits. *design*

  ```
  +- Commit to devel -----------------------+
  | Staged (2):                              |
  |   M  diagrams/traffic.graphml            |
  |   A  diagrams/6/greenhouse.graphml       |
  | ! blink.graphml has unsaved edits        |
  | Message:                                 |
  | +--------------------------------------+ |
  | | traffic light: night mode            | |
  | +--------------------------------------+ |
  | [ ] Amend the last commit                |
  |                      [Commit] [Cancel]   |
  +------------------------------------------+
  ```
- `EDIT-GIT-15` MUST [A]: the History tab of the Repository dock (0.81; a dock of its own in
  0.80) lists the commits — the short hash, the date, the author, the subject — of the file of
  the current row of *Files*, else of the active tab, its renames followed (`git log
  --follow`), a staged rename by its old path; with *Repository* those of the whole
  repository; read when the tab is shown and again after each status read while it is. It
  lists the last 100, a *More...* row adds 100. A double-click on a commit, or
  *Compare with This Revision* of its menu, compares the file — in the Repository scope the
  active tab's — with it (`EDIT-GIT-12`); *Copy Hash* copies the full hash. Without commits it
  holds `no commits`; Git > File History and History of the context menu of *Files* show the
  dock with this tab on the file. The rows
  alternate the base color and a light grey (the base 10% darker), and the commit of the
  current version is bold: `HEAD` in the Repository scope, in the File scope the newest commit
  of the file, the one its `HEAD` version comes from (0.81). *design*
- `EDIT-GIT-16` MUST [A]: the Git menu (Alt+T: Alt+G is Go to Line), between View and Assistant, acts on the file of the active
  tab, a diff tab on the file of its target: *Stage File* (Ctrl+Alt+A), *Unstage File*,
  *Discard Changes of the File...*; *Compare with HEAD* (Ctrl+D), *Compare with the Index*,
  *Compare with a Revision...*, *File History*; *Commit...* (Ctrl+Shift+K); *Fetch*, *Pull*,
  *Push*, *Merge...*, *Abort Merge* (0.92, no keys by default, `EDIT-GIT-25..31`); *Branch*
  (`EDIT-GIT-18`), *Refresh*. In a tab without a repository the entries are greyed, the reason
  in the tooltip. *design*
- `EDIT-GIT-17` MUST [A]: every git command of the editor that may change the repository, and
  every one that fails, is written with its output into the *Git output* tab of the plugin dock
  (`EDIT-PLUG-17`), headed `== git <command> - <work tree>`; a failure outside the commit and
  the branch dialogs is also shown with git's message in a message box. git runs with stdin
  closed (the commit message aside), `GIT_TERMINAL_PROMPT=0` and `GIT_LITERAL_PATHSPECS=1`;
  only its `-z` output is read, its messages are passed on as they are. *design*
- `EDIT-GIT-18` MUST [A]: the branch line of the Repository dock (its own line in 0.92) is the
  branch button and its upstream. The button — framed, bold, the branch icon — shows the
  branch: `devel`, `detached at 3f2a9c1`, `devel (no commits)`; after it the upstream with the
  commits the branch is ahead and behind, the counts not zero only: `→ origin/devel ↑1 ↓2`,
  `no upstream`, none when detached; `, merging` or `, rebasing` ends the line while one is in
  progress, and its tooltip says the same in words (`devel → origin/devel: 1 ahead, 2
  behind`). The button and Git > Branch, one menu, list the local branches, the current one
  checked, then *New Branch...* and *Delete Branch...*; New Branch... is greyed before the
  first commit, Delete Branch... with no branch but the current one. *design*
- `EDIT-GIT-19` MUST [A]: a click on another branch switches to it: the tabs of the work tree
  with unsaved edits are named in `Save <n> documents before switching?` — *Save and Switch*,
  *Cancel* — then `git switch <branch>` runs; a refusal (the local changes it would
  overwrite) shows git's message and changes nothing; after the switch the status is read
  and the open tabs are checked against the disk, a tab without edits read again
  (`EDIT-DOC-13..16`). The branches are greyed
  while a merge or a rebase is in progress, the reason in the tooltip, and while a command of
  `EDIT-GIT-24` runs. *design*
- `EDIT-GIT-20` MUST [A]: New Branch... asks the name, the start — the current commit or a local
  branch — and *Switch to it*, on by default: `git switch -c <name> <start>`, or `git branch
  <name> <start>` without the switch; a start other than the current commit asks the question
  of `EDIT-GIT-19` first; a name git refuses keeps the dialog open with git's message. Delete
  Branch... lists the local branches but the current one and deletes the chosen one by `git
  branch -d`: a branch not merged is refused with git's message. *design*
- `EDIT-GIT-21` MUST [A]: the batch verbs act as the GUI without a dialog — a verb is the
  confirmed action — and wait for git; a verb without a repository, a refused one and a git
  failure are script errors (4), git's message on stderr. *design*

  | Verb | Does |
  |---|---|
  | `git refresh` | looks the repository of the active tab up again and reads its status |
  | `git stage <path>...`, `git unstage <path>...` | `EDIT-GIT-9`; a path relative to the work tree |
  | `git discard <path>...` | `EDIT-GIT-10`, the open tabs read again |
  | `git mv <from> <to>`, `git rm <path>...` | `EDIT-GIT-11` |
  | `git commit "<message>" [amend]` | `EDIT-GIT-14`; `\"`, `\\` and `\n` in the message |
  | `git compare <path> <side> [<side>]` | `EDIT-GIT-12`: the base, then the target, the tab of the file when left out; a side is `head`, `index`, `base`, `ours`, `theirs`, `merge-base` (of `HEAD` and the target, or `MERGE_HEAD`) or a revision (0.92: `base`..`merge-base`, the target) |
  | `git history <path>\|repository` | `EDIT-GIT-15` |
  | `git switch <branch>` | `EDIT-GIT-19`, the unsaved tabs of the work tree saved |
  | `git branch <name> [from <start>] [switch]`, `git branch-delete <name>` | `EDIT-GIT-20` |
  | `git fetch` | `EDIT-GIT-25` |
  | `git pull` | `EDIT-GIT-26`, the unsaved tabs of the work tree saved |
  | `git push [<remote>]` | `EDIT-GIT-27`; without an upstream it sets one at the remote, `origin` or the only remote when left out |
  | `git merge <revision>` | `EDIT-GIT-28/29`, the unsaved tabs of the work tree saved |
  | `git take <path>... ours\|theirs`, `git merge-abort` | `EDIT-GIT-30`, `EDIT-GIT-31` |
  | `repository layout tree\|groups`, `repository filter all\|changed`, `repository untracked on\|off`, `repository ignored on\|off` | `EDIT-GIT-5` |
- `EDIT-GIT-22` MUST [A]: `--dump-repository` writes `== repository` of the active tab:
  `root <the folder of the work tree>`; `branch <name>`, ` (no commits)` before the first one,
  or `detached <short hash>`; `upstream <name> ahead <n> behind <n>` and `state
  merging|rebasing` when they apply; a line per local branch, `* ` before the current one;
  `remote <name>` per remote and `remote-branch <name>` per remote-tracking branch (0.92);
  then a line per file of the status in the order of the paths, `<index letter><tree
  letter> <path>` with `.` for no letter, ` from <old path>` after a rename, ` open` and
  ` unsaved` after the path of an open file, the ignored files only with *Ignored*, the
  untracked ones whatever *Untracked* and *Changed only* (they filter the rows only); `none
  <the line of the dock>` without a repository. `--dump-history` writes `== history`, a line
  `<short hash> <subject>` per row, `more` for the *More...* row, `none <the title>` without a
  commit. *design*
- `EDIT-GIT-23` MUST [A]: the plugin token `git` keeps its `.git` lookup (`EDIT-PLUG-55`): the
  plugins do not depend on the git of the editor, nor on *Use git*. *design*
- `EDIT-GIT-24` MUST [A]: Fetch, Pull and Push reach the remotes in the background (0.92): one
  at a time in the window; while it runs, a line under the actions shows `git <command>:` and
  the last progress line of git (`--progress`) with *Stop*, which ends the process, and
  Commit..., Fetch, Pull, Push, Merge..., Abort Merge and the branches are greyed; the window,
  the status reads and the other actions go on. At its end the line goes and the status is
  read. git asks no password: the terminal prompt is off, stdin closed, and ssh runs with
  `BatchMode=yes` unless `core.sshCommand` or `GIT_SSH_COMMAND` is set; the credentials come
  from the credential helpers, ssh-agent and Git Credential Manager as in a terminal. A
  failure shows git's message and `if git needs a password: the editor asks none, set up a
  credential helper or ssh-agent, or run the command in File > Open Terminal`. The batch
  waits for the command. *design*
- `EDIT-GIT-25` MUST [A]: Fetch runs `git fetch --all --progress`: every remote; the upstream
  counts (`EDIT-GIT-18`) and the remote-tracking branches are read again; no file of the work
  tree changes. Greyed without a remote. *design*
- `EDIT-GIT-26` MUST [A]: Pull brings the upstream into the branch: the tabs of the work tree
  with unsaved edits are named in `Save <n> documents before pulling?` — *Save and Pull*,
  *Cancel* — then `git pull --no-rebase --no-edit --no-commit --progress` runs, its end as a
  merge (`EDIT-GIT-29`): a fast-forward when the branch has no commits of its own, else the
  merge stops before its commit. `pull.rebase` is not followed: a rebase stays in the
  terminal. Greyed without an upstream (`<branch> has no upstream: Push sets one`), when
  detached, during a merge or a rebase. *design*
- `EDIT-GIT-27` MUST [A]: Push runs `git push --progress` to the upstream. Without an upstream
  it asks `<branch> has no upstream. Push it to <remote> and track it?` — the remote chosen in
  a list, `origin` first, when there are several — *Push*, *Cancel*, then `git push
  --progress -u <remote> <branch>`. A rejection (the upstream has commits the branch has not)
  shows git's message; the editor never forces a push. No file of the work tree changes.
  Greyed without a remote, when detached and before the first commit. *design*
- `EDIT-GIT-28` MUST [A]: Merge... opens the non-modal dialog `Merge into <branch>`: the
  revision in an editable list — the upstream first, the local branches but the current one,
  the remote-tracking ones (`<remote>/HEAD` aside); a tag or a hash is taken as typed; under it
  `<n> commits to merge` (`git rev-list --count HEAD..<revision>`) or `already merged`, and the
  files the revision changed since the merge base (`git diff --name-status HEAD...<revision>`)
  with their letters, `⚠` before a file the branch changed too (a conflict is possible). A
  double-click on a file, or *Their Changes*, opens the diff tab of the file in the merge base
  ↔ the file in the revision (`EDIT-GIT-12`); *Compare with Mine* the tab of the file ↔ the
  revision. A line names the tabs of the work tree with unsaved edits, which Merge saves
  first. Merge runs `git merge --no-edit --no-commit <revision>` and closes the dialog; a
  refusal — the local changes it would overwrite, a revision git does not know or starting
  with `-` — keeps it open with git's message. Greyed when detached, before the first commit,
  during a merge or a rebase. *design*

  ```
  +- Merge into devel ----------------------------+
  | Revision: [origin/devel                  v ]  |
  | 2 commits to merge                            |
  |   M  diagrams/traffic.graphml                 |
  | ⚠ M  diagrams/blink.graphml                   |
  |   A  notes/night.md                           |
  | blink.graphml has unsaved edits: saved first  |
  | [Their Changes] [Compare with Mine]           |
  |                           [Merge] [Cancel]    |
  +-----------------------------------------------+
  ```
- `EDIT-GIT-29` MUST [A]: a merge of Merge and Pull ends in one of three ways, said in a message
  box and in the Git output. `Already up to date`: nothing changes. A fast-forward: the branch
  moves to the revision, `ORIG_HEAD` names the commit before. Otherwise the merge stops before
  its commit: the branch line ends with `, merging`, the merged files are staged and the
  conflicted ones red (`EDIT-GIT-4`); the message box names the conflicted files and the
  staged diagrams the editor cannot open and says `review the files (Compare with HEAD) and
  Commit, or Abort Merge`. A conflicted diagram (`.graphml`) has its ours version written to
  the work tree (`git checkout --ours`), the conflict kept in the index, so it opens; a text
  keeps the conflict markers of git. After each the open tabs are checked against the disk, a
  tab without edits read again (`EDIT-DOC-13..16`); Commit concludes the merge
  (`EDIT-GIT-14`). *design*
- `EDIT-GIT-30` MUST [A]: the context menu of a conflicted file, and of the Conflicts group,
  adds *Compare with Theirs* (the tab ↔ theirs), *Compare with the Base* (the tab ↔ base),
  *Their Changes* (base ↔ theirs), *Take Ours* and *Take Theirs*: `git checkout
  --ours|--theirs -- <files>` and `git add -- <files>`, `git rm -q -- <files>` for a file the
  side deleted; the open tabs are read again. A side the file lacks is compared as an empty
  document. Stage marks a file resolved as it is edited (`EDIT-GIT-9`). The three-way merge
  of a diagram, change by change, belongs to later (`docs/GIT.md`). *design*
- `EDIT-GIT-31` MUST [A]: Abort Merge, while a merge is in progress, asks first, No the
  default: `Abort the merge? The files and the index go back to <branch> as before it; the
  resolutions are lost.`, then `git merge --abort`; the open tabs are checked against the disk.
  Greyed otherwise; a rebase in progress stays in the terminal. *design*

### 4.21 Indentation — INDENT

The source editors indent as Emacs does: Return puts the new line at its place, Tab moves a
line there, the indent written in spaces, or tabs, of one width. Nothing but spaces and tabs is
ever inserted - no closing bracket, no comment star, no quote mark - but the marker of the next
item a Return in a Markdown list starts (`EDIT-INDENT-11`). The rules and the architecture are in
`docs/INDENT.md`. Specified in 0.85; the Tab cycle of every language and the code blocks of
Markdown in 0.87; the list items of Markdown in 0.93.

- `EDIT-INDENT-1` MUST [A]: a text tab of a language with indent rules - the `indent` of its
  language file: `braces` (C, C++, C#), `brackets` (JSON), `offside` (Python) - computes the
  column of each line (`EDIT-INDENT-5`). With *Indent automatically* (`EDIT-INDENT-7`) Return
  breaks the line, the spaces and tabs around the cursor go and the new line starts at its
  column; Tab moves the line of the cursor to its column wherever the cursor is, the cursor
  kept at its character, from the leading whitespace at the first character of the text; Tab
  with a selection re-indents each line it touches (`EDIT-INDENT-6`); Shift+Tab moves the
  line, or each selected line, one indent width left. Tab on a line already at its column, or
  repeated on the same line with nothing else typed or moved, moves it to the next level of its
  cycle (Emacs `python-indent-line`, in every language): the column, then the indents of the code
  lines above smaller than it, nearest first, each smaller than the one before, the left edge
  last (0, the fence's indent in a Markdown block, `EDIT-INDENT-10`), then the column again; a
  Python dedenter cycles the indents of the openers it may follow. A line of one level stays,
  no undo step. A line starting in a block comment, a
  string, a continued preprocessor line or the header of a code dialog stays as it is; after
  Return there the new line takes the indent of the line above. *design*

  ```
  if (ready) {               Tab on each line          if (ready) {
  foo(a,                     ----------------->            foo(a,
  b);                                                          b);
          }                                            }

  def f():                   Tab on y, again, again
      if a:                  y at 8 -> 4 -> 0 -> 8
          y
  ```
- `EDIT-INDENT-2` SHOULD [A]: with *Indent automatically* a character that changes the column of
  its line re-indents it as it is typed, one undo step with it: `}`, `]`, `)` and `{` typed as
  the first character of a line, `#` too in C and C++; the `:` ending a label (`case 1:`,
  `default:`, `public:`); in Python the `:` of a line starting with `else`, `elif`, `except` or
  `finally`. *design*
- `EDIT-INDENT-3` MUST [A]: a Markdown and a Plain text tab, and a language without indent
  rules, have no column to compute; a code block of a Markdown tab by its language aside
  (`EDIT-INDENT-10`). Return in the text of a Markdown list item starts the next item
  (`EDIT-INDENT-11`); elsewhere it starts the new line with the whitespace of the
  continuation prefix its line takes in the fill (`EDIT-MD-18/23`): the indent of the
  paragraph, the text column of an item in a quote, in a quote the whitespace before its marks -
  they are not repeated; outside a unit, the indent of the line. A line left
  blank by it is emptied; the trailing spaces of a hard break stay. Tab works as Emacs
  `indent-relative`: in the leading whitespace it moves the line to the next indent point of
  the non-blank line above - its indent and the start of each of its words - past the last
  one to the next stop of the width; after the text it inserts the whitespace up to the next
  point or stop at the cursor; Shift+Tab moves the line back to the previous point or stop;
  with a selection Tab and Shift+Tab move each line it touches one width right or left. *design*

  ```
  A paragraph that goes on|     Return  ->  A paragraph that goes on
                                            |
  - a                           Tab on b   ->  - a
  - b                                            - b
  ```
- `EDIT-INDENT-4` MUST [A]: an indent is written in the form of *Indent with*: *Spaces*, spaces
  only, or *Tabs*, a tab for each stop of 4 columns from the start of the line (`EDIT-MODE-27`)
  and spaces for the rest. A line moved is rewritten in the form, so its tabs become spaces
  under *Spaces*; a line already at its column in the form is not edited. Return with its
  indent is one undo step, as is each of `indent`, `unindent`, `indent region` and `convert
  tabs`; an edit that changes nothing takes none. Nothing is indented in a read-only, a
  rendered or a locked tab. *design*
- `EDIT-INDENT-5` MUST [A]: the columns (`docs/INDENT.md`, Rules; the line-up functions of Emacs
  cc-mode and python-mode), the comments and the strings aside - the raw strings of C++, the
  verbatim ones of C#, the triple-quoted ones of Python among them:

  | Style | Line | Column |
  |---|---|---|
  | all | in a bracket with code after the opener on its line | the column of that code; the closing bracket first: the column of the opener |
  | | in a bracket ending its line | the indent of the opener's line plus the width; the closing bracket first: that indent |
  | | an argument continued | under the start of the argument (Python: of the first one); a keyword argument under its value; `.arg()`, `->next()` under the first |
  | `braces` | a statement of a block | the indent of the line starting the statement holding `{` plus the width; a `namespace` block (`indentFlat`) without the width |
  | | `}` first | the indent of that line |
  | | a label (`indentLabels`: `case`, `default`, `public`...) | the width less than the statements |
  | | the statement after `if (...)`, `for (...)`, `while (...)`, `else`, `do` | the indent of the header's line plus the width; a `{` first: that indent |
  | | a statement continued | under the code after its first `=` or after `return`; `:` under the `?`, `<<` under the first `<<`; `.arg()` the width in; a declaration of the top level (a return type above its function) and one under a `template <...>` header at its first line; else its first line plus the width; a `{` first: its first line |
  | | a preprocessor line | 0 |
  | `brackets` | outside a bracket | 0 |
  | `offside` | after a line ending `:` | its indent plus the width |
  | | after `return`, `pass`, `break`, `continue`, `raise` | the level of the block holding it |
  | | `else`, `elif`, `except`, `finally` first | the nearest `if`, `elif`, `for`, `while`, `try` or `except` around it |
  | | after a `\` | the indent of the statement plus the width, two widths for the header of a block (PEP 8) |
  | | in a bracket ending the header line of a block | two widths in (PEP 8) |
  | | else | the indent of the code line above |

  A macro alone on its line without `;`, `Q_OBJECT`, is a statement; a comment under the comment
  after the code of the line above stays there.

  ```
  switch (state) {            namespace {           if (a &&
  case STATE_INIT:            int counter;              b) {
      set_state(STATE_DAY);   }                         bar(x,
      break;                                                y);
  }                                                 }
  ```
- `EDIT-INDENT-6` SHOULD [A]: Edit > Indent Region (`Ctrl+Alt+\`, Emacs `C-M-\`) re-indents each
  line the selection touches, the whole text without one, in a tab of a language with indent
  rules, each line after the ones above it as re-indented, and in a Markdown tab the lines of
  its code blocks of such a language (`EDIT-INDENT-10`), the other lines kept; in Python, whose indent tells the
  blocks, a line at one of its levels keeps it and another goes to the nearest level, the
  deeper of two; Edit > Convert Tabs to Spaces (Emacs `untabify`) turns each tab of the selection, of
  the whole text without one, into the spaces up to its stop, the columns kept, in any text
  tab. Each is one undo step, the cursor and the selection kept at their characters; both are
  greyed in a read-only, a rendered or a locked tab, Indent Region in a Plain text tab and a
  language without rules too. *design*
- `EDIT-INDENT-7` MUST [A]: the width, 4 columns by default (1..8), the form, *Spaces* by
  default, and the switch, on by default, are set on Preferences > Text, *Text editors*,
  `Indent: [n] columns with [Spaces|Tabs] [x] Indent automatically`, applied by Ok and Apply;
  Edit > Indent Automatically, checkable and enabled in a text tab, is the same switch. They are
  stored per user (`editor/indentWidth`, `editor/indentWith`: `spaces` or `tabs`,
  `editor/autoIndent`); Reset of the Preferences restores them. With the switch off Return
  only breaks the line, no character re-indents, Tab inserts the whitespace up to the next stop
  at the cursor and moves the selected lines one width right; Shift+Tab, Indent Region and
  Convert Tabs to Spaces stay. *design*
- `EDIT-INDENT-8` SHOULD [A]: the code editors of a diagram indent by the language of the
  document as a text tab of it does: the New action and New internal transition dialogs and the
  text dialog of a behaviour and of a formal comment body (`EDIT-TEXT-8/10`). The header of an
  action, `entry/` or `EVENT [guard] /`, is no code: the code after it starts from column 0.
  Without a language they indent as a language without rules does; the informal comment bodies,
  the descriptions and the other dialogs are not indented. *design*
- `EDIT-INDENT-9` MUST [A]: the batch verbs of a text tab (`EDIT-MD-12`; a script error in
  another tab and as `EDIT-INDENT-6` greys them) and the setting verbs:

  | Verb | Does |
  |---|---|
  | `indent-region [line <n>\|lines <n>-<m>]` | Indent Region of the lines, of the whole text without an argument, in a Markdown tab of its code blocks; a line the text has not is refused |
  | `untabify [line <n>\|lines <n>-<m>]` | Convert Tabs to Spaces of the lines, of the whole text without an argument |
  | `indent-width <n>` | the indent width for the run, 1..8 |
  | `indent-with spaces\|tabs` | the form for the run |

  A batch run indents by 4 columns with spaces unless set. *design*
- `EDIT-INDENT-10` SHOULD [A]: in a Markdown tab the code lines of a fenced block - the lines
  between its fences, ```` ``` ```` or `~~~` up to 3 spaces in, as the highlighter reads them
  (`EDIT-TEXT-11`) - whose tag names a language with indent rules, by its name or an alias
  (`cpp`, `arduino`, `c`, `cs`, `json`, `py`, a plugin language), indent by that language:
  Return, Tab and its cycle, Shift+Tab, the characters of `EDIT-INDENT-2`, Indent Region. The
  left edge of the code is the indent of the opening fence, so a block in a list item lines
  up with its item. A selection within the code of one block takes its language, another one
  is moved one width as Markdown. The fences, a block without a tag or of another language,
  a fence in a quote and the rest of the text indent as Markdown (`EDIT-INDENT-3`); `#` and `:`
  typed there move no line. *design*

  ````
  1. Build it:                 the left edge 3: `def` at 3, `return` at 7
     ```python
     def f():
         return 1
     ```
  ````
- `EDIT-INDENT-11` SHOULD [A]: in a Markdown tab, Return with the cursor in the text of a list
  item - on the line of its marker past the marker and its spaces, or on a following line of
  its paragraph past the indent - starts the next item: the new line takes the indent of the
  item and its marker, the same bullet (`-`, `*`, `+`) or the next number with the same
  delimiter (`1.` -> `2.`, `9)` -> `10)`), the spaces after it as written (one when the item
  has more than 4), and an open task box after a task (`- [x] ` -> `- [ ] `); the text after
  the cursor goes to the new item, the items below are not renumbered. Return on an item with
  nothing after its marker (and its box) ends the list: the marker goes, the line left empty
  and no new line. Return before the text on the line of an item's marker breaks the line at
  the item's indent, so the item moves down whole, not nested. A list in a quote, in a code
  block or a comment, and a Plain text tab take no marker (`EDIT-INDENT-3`); with *Indent
  automatically* off Return is a plain break. One undo step, as every Return. Specified in
  0.93. *design*

  ```
  - one|            Return  ->  - one
                                - |
  3. three|         Return  ->  3. three
                                4. |
  - [x] done|       Return  ->  - [x] done
                                - [ ] |
  - one             Return  ->  - one
    * nested|                     * nested
                                  * |
  - long text       Return  ->  - long text
    wrapped|                      wrapped
                                - |
  - t|wo            Return  ->  - t
                                - |wo
  - |               Return  ->  |                 the list ends
  |- one            Return  ->
                                |- one            moved down, not nested
  ```

### 4.22 Projects — PROJ

A Cyberiada project is a git work tree with `CYBERIADA.md`: the overview and the links to the
ontology, the architecture, the programs and the data description by role. The vision and the
interface are `docs/PROJECT.md`, the architecture `docs/ARCH.md`. Specified in 0.98; the
element library (`EDIT-PROJ-8`, `EDIT-PROJ-11`) implemented in 0.99; 0.105 details and 0.106
implements stage 5:
`EDIT-PROJ-1..5`, `EDIT-PROJ-12`, and of `EDIT-PROJ-9` `project open`, `project new` and
`--dump-project`. The entries of the later stages came with them: Sync Configuration... (stage 7c),
Record Measurements... (7e), Records (7f).

- `EDIT-PROJ-1` MUST [A]: the project of a file is the nearest `CYBERIADA.md` up from its
  folder, not above the root of its work tree (without git: in its folder only). Its entries
  are the links whose title is a role — `architecture`, `program`, `ontology`, `data` — the
  link text the entry's title, the text after it in its list item the description; the other
  links are ordinary. The title of the project is the first heading, else the folder's name. A
  change on the disk of the file or of a target, a save and a tab switch read them again.
  *PROJECT.md; design*
- `EDIT-PROJ-2` MUST [A]: the Project dock, at the right above the Repository dock with a
  button of the Panels toolbar (`EDIT-UI-9`), is shown while the active tab's file is in a
  project: the title with the button `CYBERIADA.md`, which opens the overview and has a warning
  icon when a link has an unknown role, then the entries grouped by role (Ontology,
  Architecture, Programs, Data) with the markers *missing*, *findings*, *out
  of sync* and, of a data description, *outdated* (`EDIT-DATA-15`); the files open in tabs are bold, the tooltip gives the path, the description and
  the findings; a double click or Enter opens an entry in its mode (an architecture in `arch`,
  a program as a diagram, an ontology in Markdown at its heading, a data description as its table),
  a missing one tells so. A bar under the title has the commands of the menu that keep the files
  together: Update Data..., Sync Configuration..., Check Project, greyed as there. View > Project hides and shows it as the others (`EDIT-UI-6`).
  *design*
- `EDIT-PROJ-3` MUST [A]: the Project menu (Alt+P), after Document: New Project...,
  Open Project..., Overview, Architecture, Data Description, Records, Programs ▸, Create
  Architecture..., Update Data... (`EDIT-DATA-15`), Sync Configuration... (Ctrl+Shift+Y), Record Measurements... (Ctrl+Shift+R),
  Check Project (Shift+F7). Data Description opens the first entry of its role, Programs lists
  the programs; an entry of no file is greyed. Architecture opens the architecture of the project
  that runs the active program; when none does, the implicit view of the program
  (`EDIT-ARCH-16`); in another tab the first architecture of the project. Outside a project only
  New Project..., Open Project... and, in a program of a platform with a board, Architecture and
  Create Architecture... are enabled. *design*
- `EDIT-PROJ-4` MUST [A]: New Project... asks for the folder, the name, the title, the platform
  and its board, with the boxes of the files (architecture, program, data description,
  ontology) and of git (init, `.gitignore` of the build outputs); it refuses a name that is no
  folder name and a folder that is not empty, the reason shown while typing and Create
  disabled; it writes `CYBERIADA.md` with the links of the files it makes, the architecture (a
  block diagram, `EDIT-ARCH-43`) with the board and `run/` of the program, the program with `platform/`, an initial state and
  a state, `data.json` with the `local` store, the ontology with its heading; it commits
  nothing, its git box is off inside a work tree and greyed without git; a failure removes what
  was made; then the architecture opens and `CYBERIADA.md` in front of it. The platforms listed
  are the described ones (`EDIT-PROJ-10`), each with the title of its board (`MicrobitV1 · BBC
  micro:bit v1`, `LinuxConsole · no board`), the empty field `(none)`, another may be typed; with
  none described a line under the list says so; the board follows the platform: the list keeps
  `(none)` and the board a described platform names, all the boards while the platform is empty or
  not described, and a board chosen while it is empty chooses the one platform that names it;
  the program takes its language and `.gitignore` its build outputs, else `build/`.
  *PROJECT.md; design*
- `EDIT-PROJ-5` MUST [A]: Open Project... picks a `CYBERIADA.md` and opens it as the overview in
  a Markdown tab; the batch verb takes its folder too and refuses one without the file with the
  reason. File > Open Recent names a `CYBERIADA.md` with its folder. *design*
- `EDIT-PROJ-6` MUST [A]: Check Project runs the checks of `CYBERIADA.md` (an unknown role, a
  missing target, a target of the wrong kind, a path outside the work tree), of every
  architecture (`EDIT-ARCH-15`) and program (`EDIT-PROJ-13`), linked or run by an architecture, of
  every data description (`EDIT-DATA-1`), of the programs out of sync with the
  architecture (PROG-4); a file open in a tab is checked as edited; the findings go to the Diagnostics with a File column, a
  row opening the file at its element or line, and mark the entries of the dock until the next
  check or a change of the project. *PROJECT.md, ARCH.md; design*
- `EDIT-PROJ-7` MUST [A]: Sync Configuration... shows the rows file, component, parameter,
  now, new and source of every change the architecture and the data make to the programs —
  the part instances, the built-in settings, the constants — and of the timers the boards lack
  (`EDIT-PROJ-15`), or says there is none; Apply
  edits each file with the ticked rows as one undo step in its tab, opened when needed and left
  unsaved; a renamed element renames its instance only. An instance the program lacks is ticked
  when its texts use the name; one the architecture lacks is never removed; the lines of an instance
  the sync does not compute stay. A row that cannot be applied has no tick and tells the reason.
  A program of the dock is marked *out of sync* while it has such rows, its tooltip tells them.
  *PROJECT.md, ARCH.md; design*
- `EDIT-PROJ-8` MUST [A]: the element library is read from the project's `elements/` first,
  then the folders of `--element-path` alone when given (they replace the rest, as
  `--plugin-path`), else `CYBERIADA_ELEMENT_PATH`, the user's folder and the system's; the
  first definition of an id wins, a later one is shadowed; the ports, the parameters and the
  internal hardware keep the order of the file; a broken definition is reported with the rules
  of ELEMENTS.md (Reading a definition), never repaired. *ELEMENTS.md; design*
- `EDIT-PROJ-9` MUST [A]: the batch verbs `project open <dir>`, `project new <dir> [title="..."]
  [platform=<id>] [board=<type>] [without=<part>,...]`, `project check`, `project sync
  [dry-run]`, `project architecture`, `project create-architecture [<file>] [link=no]` act as the
  menu, `check` as F7, and the option
  `--dump-project` prints the project of the active tab's file (`== project`): the entries with
  their places and descriptions, the findings, the programs out of sync; `none`
  outside a project. *ARCH.md; design*
- `EDIT-PROJ-10` MUST [A]: the platform descriptions, `<folder>/<id>/platform.json`, are read from
  the folders of `--platform-path` alone when given, else of `CYBERIADA_PLATFORM_PATH` and of the
  plugins (`EDIT-PLUG-67`); the first description of a platform wins, a broken one is reported and
  not used. `hal/<id>.json` of the folder of a diagram, else of its parent, adds the drivers and
  the modules of the project. `--dump-platforms` prints them (`== platforms`). *design*
- `EDIT-PROJ-11` MUST [A]: the batch option `--dump-elements` prints the element library of the
  active tab's file (`== elements`): the folders of the search path, every definition by the
  path and the id with its file, kind, title, ports, parameters, headers, internal hardware,
  symbol and findings, and the files it shadows; the paths are relative to the current folder.
  *ELEMENTS.md; design*
- `EDIT-PROJ-12` MUST [A]: Document > Check (F7) in the tab of a `CYBERIADA.md` reports the
  entries of its text with the broken links of `EDIT-MD-8`, by the rules of PROJECT.md: an
  unknown role (PROJ-1, a warning), a missing target (PROJ-2), a target of another kind
  (PROJ-3), a target outside the work tree (PROJ-4); one finding per link, linked to its line.
  *PROJECT.md; design*
- `EDIT-PROJ-13` MUST [A]: what a program sees is computed from its platform, its project HAL and
  its `CGML_COMPONENT` comments: the modules, the built-in instances and the instances with
  their events and methods, a method of a module with `call` as of its object (`clock.now()`),
  one without as the C function it names (0.131); the Properties of its metainformation show it
  read-only (*Execution context*, a module with `inputEvents` as *module, events typed in*) and
  `--dump-context` prints it (`== context`). Document > Check (F7) of the program
  finds a component of a type the platform has not (PROG-2), a wrong alias (PROG-5, `EDIT-PROJ-17`) and an event nothing raises nor
  `events/` of a module with `inputEvents` lists, the nearest event named (PROG-3, an error, 0.130), an event of a pin (`PIN0_DOWN`) that is a port of
  the program among them, the events of the port named (0.159);
  a platform without a description, or of another language than the program's, is told
  once (PROG-1) and no part and no event is checked. A program of the project is compared with its
  architectures (PROG-4) and data descriptions (DATA-10, DATA-11), its timers with those of the
  board (`EDIT-PROJ-15`); a name of its code that nothing declares is a warning (PROG-6, 0.147).
  *ARCH.md; design*
- `EDIT-PROJ-14` MUST [A]: the value of a driver parameter that follows from the wiring (`wiring`
  of the platform: `activeHigh` of a button, `activeLow` of an LED) is computed from the pins and
  the supplies its ports are on, the parts in series passed, and synced as the pin number; the
  pin may be on any of the ports the driver names, so an LED with its cathode on the pin is no
  error (ARCH-12). A wiring that tells no value leaves the line of the author. The implicit
  view (`EDIT-ARCH-16`) wires such a part by the value its program has. *ARCH.md; design*
- `EDIT-PROJ-15` MUST [A]: Sync Configuration... compares the timers of a board and of the program it
  runs both ways: one the program lacks is added to the program, one the board lacks to the board,
  ticked when the program uses its name; a differing title follows the architecture; nothing is
  removed on either side. A row names the file it changes, which the dock marks *out of sync*; the
  architecture is edited as a program is, one undo step in its tab, unsaved. The implicit view and Create
  Architecture... take the timers of the program, PROG-4 tells a timer of one side only. Stage 8c.
  The same holds for the built-ins and the ports of the board: a program that uses a built-in by
  its name has it without a comment; a port goes with its pin, the number in the program and the name in the
  architecture; a number of no pin and a pin in use leave the row without a tick, with the reason.
  *ARCH.md; design*
- `EDIT-PROJ-16` MUST [A]: the Interface dock, a tab beside the structure tree (`EDIT-UI-6`), lists what
  the program of the tab may use (`EDIT-PROJ-13`): the aliases, then by part and by module the events
  and the methods, the events typed in, and the names of its triggers nothing raises with the nearest
  event; a name in use is bold with the number of its uses, the others gray; the filter takes the rows
  with its text. The row of the trigger of the selected transition is current. A double click or Enter on
  an event puts its name at the cursor of a text being edited, else makes it the trigger of the selected
  transition, its guard and action kept, else adds an internal transition to the selected state; on a
  method it puts the call at the cursor of a text being edited; where there is no place for it a note at the
  pointer tells what to select. In an inspection tab the double click shows the uses. A click on the list ends
  no edit of a text. Show Uses searches the names of the row
  by the find bar (`EDIT-FIND-6`). Each edit is one undo step; an inspection tab has no edits. Without a
  described platform the dock lists the aliases and the names in use. The batch verb `insert-event
  <name>` acts as the double click, `--dump-context` prints the uses. *ARCH.md, The interface of a
  program; design*
- `EDIT-PROJ-17` MUST [A]: an alias is a name the author gives an event in the program, stored in its
  `CGML_COMPONENT aliases` (`START/ ok.CLICK`), made when the first is added and removed with the last.
  Add Alias... of an event asks for the name and, unless unticked, puts it into the triggers of the event;
  Rename (F2) changes the triggers too, Change Event... leaves them, Delete (Del) puts the event back
  into them, each one undo step. A name that is no C identifier, an event of the platform or of `events/`, a
  reserved one or another alias is refused with the reason while typing. No alias is made by itself.
  The uses, the checks and the sync take the event for the alias; PROG-5 tells a wrong alias, an error,
  and one no trigger uses, a warning. The batch verbs are `new-alias`, `rename-alias`, `set-alias`,
  `delete-alias`. *hsm-to-c SPECIFICATION, Aliases; ARCH.md; design*
- `EDIT-PROJ-18` MUST [A]: in an architecture the Interface dock lists, read-only, the events and the
  methods of its driven elements, of its boards (the timers, the ports, the built-ins) and of the platform,
  with the uses and the aliases in the programs its boards run, each with the name of the program. A selected
  block makes its group current, a click on a group selects the block; a double click on a name in use opens
  the program with the find bar on it, a menu asks which of several. The architecture stores no alias.
  *ARCH.md; design*
- `EDIT-PROJ-19` MUST [A]: a constant of a data description of the project that a program of C uses is the
  data's (DATA.md, The names of the programs). Before each action of a plugin that brings platforms on the
  program (before the save of a `save` action, after `EDIT-PLUG-34`) the editor writes its line into
  `CGML_COMPONENT constants` as one undo step, the component made when missing, and the output of the plugin
  tells each line; a read-only tab is left as it is and noted. An edit of the component that changes or removes
  such a line keeps the data's, with a note at the pointer of where the value is changed. The Diagnostics give a
  finding its fix by its context menu: DATA-10 *Write the Constants* (the lines of its program), DATA-11 of a
  name not declared *Declare `<name>` in Global Initialization*, PROG-6 *Describe `<name>` in the Data* (the table of the
  project's data description at the row of the name). The batch verb `project write-constants` writes them
  in the active program. *DATA.md, ARCH.md; design*

### 4.23 The architecture mode — ARCH

An architecture is a document of the dialect `Cyberiada-GraphML-Architecture-1.0`
(cyberiadaml-compat-tests `docs/ARCH-extension.md`) drawn of the elements of the library
(`docs/ELEMENTS.md`); the architecture is `docs/ARCH.md`. Specified in 0.98; 0.99 implements
the reading (stage 3), read-only: `EDIT-ARCH-1` but File > New > Architecture..., `EDIT-ARCH-2`
but the execution context, `EDIT-ARCH-4..7`, `EDIT-ARCH-11`, the display of `EDIT-ARCH-12` and
the opening of `EDIT-ARCH-13`, the dump of `EDIT-ARCH-17`. 0.100 specifies the editing
(stage 4): `EDIT-ARCH-1`, `3`, `5`, `6`, `8..10`, the editing of `EDIT-ARCH-12`, `13`, `14`,
`17`; the checks (`EDIT-ARCH-15`), the implicit view (`EDIT-ARCH-16`), the execution context and
the instances in the programs come with the platform catalog (stage 6). 0.101 implements the
edits through the batch verbs (stage 4b) and the `new-architecture` verb of `EDIT-ARCH-1`; 0.102
the tools, the drags, the dialogs and the Properties editing (stage 4c): the stage 4 edits
are implemented but those of the checks, the implicit view and the execution context. 0.103
specifies the sub-architectures (stage 4d): `EDIT-ARCH-18..21`; 0.104 implements them. 0.110
details the checks, the implicit view and the execution context (stage 6); 0.111 implements the
last one (stage 6c), 0.112 the checks (stage 6d), 0.113 the implicit view (stage 6e). 0.149
specifies the block diagram and the circuit of one system (stage 8h): `EDIT-ARCH-38..43`, which
withdraw the two views of stage 8e (`EDIT-ARCH-35..37`); 0.150 implements `EDIT-ARCH-38` and the verb
`new-architecture ... scheme=block` of `EDIT-ARCH-43` (stage 8h1); 0.151 `EDIT-ARCH-39` and `40` (stage 8h2); 0.152 `EDIT-ARCH-41` and `42` (stage 8h3); 0.153 the rest of `EDIT-ARCH-43` (stage 8h4).

- `EDIT-ARCH-1` MUST [A]: a file of the architecture `gFormat` opens in the mode `arch`,
  marked `[arch]`; Document > Mode offers it alone; File > New > Architecture... asks for the
  scheme (`EDIT-ARCH-43`), the platform (none: an architecture of other systems) and the board (the one of the platform, else
  the boards of the library, or none), the two lists as in New Project (`EDIT-PROJ-4`), and opens
  an untitled tab with the board placed. *ARCH-extension 3; design*
- `EDIT-ARCH-2` MUST [A]: the root is drawn without a border and a title, on the HSM canvas
  with nothing painted on it but the items; the document's name and platform are its
  metainformation, a node of the tree with its Properties (`EDIT-META-1..4`), whose read-only
  *Execution context* section lists what its programs see (`EDIT-PROJ-13`): the built-ins of the
  platform and an instance per driven element with its type, pins, events and methods. *design*
- `EDIT-ARCH-3` MUST [A]: the element tools are Select, Pan, Zoom, Wire, Junction, Power, Ground,
  Level, Comment, the board of the platform, the types the platform drives and those of the document,
  and More... (the library with a search); a click of an element tool places the element there
  with an id proposed from its type (`button1`) and selected for editing. Without a described
  platform the element tools are the whole library. *design*
- `EDIT-ARCH-4` MUST [A]: an element is a block with its id and title on top, its symbol and
  its `show` parameters inside and its ports on the border by `side` and order; a board shows
  its headers, its internal hardware as small blocks and the `▣ run` chip; an element of an
  unknown type is a dashed block marked `?`. A block is drawn no smaller than its id (a system: its title
  too), its port names (a port with an alias: `A4 / SDA`, its tooltip and Properties too) and a readable symbol (a board: its pin names, title, internal blocks and chip),
  grown round its centre. The names of its lone side ports, beside the symbol, make it wider at most
  one and a half times, else they are left to the tooltip; the symbol is on the line of these ports; the
  parameter lines that do not fit in the block go under it. The items
  after the block are pushed to keep the file's room (their texts included; a text running into the
  next item keeps one clearance), an item stored at its drawn place not pushed again; a level holds its
  content under its title; a note grows down to the end of its text. *ELEMENTS.md; design*
- `EDIT-ARCH-5` MUST [U]: a port lies on the border of its element and stays on it when the
  port is moved (as `EDIT-NODE-14`) or the element is moved or resized: a resize keeps the distance
  of a stored port from the top left corner, within its side. *ARCH-extension 5; design*
- `EDIT-ARCH-6` MUST [A]: every port of the definition is drawn; a port is stored only when it
  is wired, moved or linked by a comment, and dropped with its last wire when it is neither of the
  others; a board pin without a wire is dimmed, and View > Compact pins hides it. *ARCH-extension 5; design*
- `EDIT-ARCH-7` MUST [U]: every segment of a wire is horizontal or vertical and its ends lie
  on its ports or junctions; a wire of no stored polyline is routed round the blocks, their
  texts and the level titles, beside the wires of the other nets, and a dot marks where the
  routes of one net branch. *design*
- `EDIT-ARCH-8` MUST [A]: the Wire tool starts on a port or a junction, adds a bend by a click
  (the segment horizontal or vertical by the longer axis of the move) and ends on a port, a
  junction or a wire, the last making a junction; a click on the block it started from adds no bend;
  Esc cancels; an end on a port of a kind that
  cannot be wired to the start (ARCH-10) is refused with the reason in the tooltip. *ELEMENTS.md;
  design*
- `EDIT-ARCH-9` MUST [A]: moving an element keeps its wires on its ports and re-routes their end
  segments orthogonally; dragging a wire segment moves it across itself, the neighbours
  stretching. A segment ending on a port leaves a stub of a clearance out of it, one ending on a
  junction turns at it: the end keeps its place. Dragged into line with its neighbour it joins it, the
  bends between them dropped. *design*
- `EDIT-ARCH-10` MUST [A]: a junction is a black dot over the wires; the Junction tool placed on
  a wire breaks it at the point into two connections meeting at the junction, a click off a
  wire placing nothing; a wire may start or end on a junction. Deleting a wire keeps its
  junctions; deleting a junction of two wires joins them into one, of more wires removes them
  with it. A double click on a junction of two wires joins them too, the joined wire selected; of fewer
  or more wires it changes nothing, the reason at the cursor. *ARCH-extension 5.2; design*
- `EDIT-ARCH-11` SHOULD [A]: selecting a port, a wire or a junction highlights its net; hovering
  a board pin shows its number, its capabilities and its net. *design*
- `EDIT-ARCH-12` MUST [A]: the properties of an element show its id, type (with the file of its
  definition), title, parameters, ports with their nets and its instance in the programs; a
  parameter is edited as its definition says (a number with a unit chooser, a choice, a text),
  a required one marked and a default greyed; only the set values are stored. *ARCH-extension
  4.1; ELEMENTS.md; design*
- `EDIT-ARCH-13` MUST [A]: renaming an element (F2, a double click on its title band, the
  Properties) takes a formal name unique in the document, else it is refused with the reason;
  the Level tool draws a band whose dropped elements become its children; a double click on
  the run chip or on the body of an element with `architecture/` opens the file (its title band
  renames).
  *ARCH-extension 4, 8, 9; design*
- `EDIT-ARCH-14` MUST [I]: every edit is one undo step; save and reopen keep the document but
  the dropped ports (`EDIT-ARCH-6`). *design*
- `EDIT-ARCH-15` MUST [A]: Document > Check (F7) of an architecture tab runs ARCH-1..16 with the
  element library and the platform (the pin of a device is found through the parts in series too:
  an LED has its resistor on either side), checks its board and its `run/` against the platform, and
  warns of a junction with fewer than two wires and of a wire its bends take through a block; the findings go to the Diagnostics linked to
  their elements; until the next edit an element with an error or a warning, of its own, of its
  ports or of its wires, has a red outline, never exported. Without a description of the platform
  the rules that need it are left out with one finding (PROG-1). *ARCH-extension 12; design*
- `EDIT-ARCH-16` MUST [A]: the implicit view of a program without an architecture, in a project or
  not, is a read-only tab `[arch, implicit]`: the platform's board, an element per part instance
  wired to the board pin of its driver's pin parameter and to the only pin with the capability a
  port requires, the parameters the element's definition has, the built-in settings on the board;
  nothing the program does not say is added. Asked again it is made again in its tab. It is never
  saved nor made editable. Its bar names the parts that cannot be shown, with the reasons, and
  offers Create Architecture..., which writes the view, a block diagram (`EDIT-ARCH-43`), beside the program with `run/` of it,
  refusing a file that exists, links it in `CYBERIADA.md` (an option, on; greyed outside a
  project) and opens it in the place of the view. *PROJECT.md; design*
- `EDIT-ARCH-17` MUST [A]: the batch verbs `new-architecture [<platform> [<board type>]]`,
  `new-element`, `new-part`, `rename-element`, `set-title`, `set-param`, `set-run`, `set-architecture`, `set-implements`, `new-wire`,
  `rewire`, `route`, `new-junction`, `move-port` and `new-level`, with `move`, `delete` and the comment verbs of
  HSM (`docs/ARCH.md`, Editing) act as the tools, a refusal exiting 4; the dump lists the
  elements, the ports (stored or virtual), the junctions, the connections and the levels, and
  their scene items. *design*
- `EDIT-ARCH-18` MUST [A]: a block with `run/` shows the program icon (a board in the chip of the
  program), a block with `architecture/` the architecture icon at the right end of its title band; a
  left press and release in place on an icon with the Select tool opens the file, in a read-only
  tab too; the cursor over it is a hand and the tooltip names the file; a drag from it moves the
  block; the block is wide enough for its icons. *design*
- `EDIT-ARCH-19` MUST [A]: an element of the type `system` has the ports of the `boundary` elements
  of the document in its `architecture/`, as saved on the disk: the name from the id, the kind and
  the voltage from the inner net, the side from the half of the diagram; its `power` and `ground`
  ports join other nets by wires only. A missing, unreadable, foreign or cyclic reference leaves
  the stored ports, dims the icon and gives the reason in the tooltip and the Properties; an
  architecture of no file yet is asked to be saved first. A
  document changed on the disk is read again when the tab is activated. The System tool asks for
  the file; `set-architecture` and the Architecture row of the Properties change it.
  *ARCH-extension 10; ELEMENTS.md; design*
- `EDIT-ARCH-20` MUST [A]: `level/` and `time/` of the metainformation are the level of the whole
  diagram, edited in its Properties (Diagram Level, Diagram Time); a `system` block shows the level of its document; the Level tool
  and `new-level` are refused in a document with it. *ARCH-extension 9; design*
- `EDIT-ARCH-21` MUST [A]: the architecture has its icon (`arch-root`) as the state machine has its
  own: the root of the tree and the link icons; its page icon is File > New > Architecture.... A
  junction has an icon of its own (`junction`) in the tree and in the Properties. *design*
- `EDIT-ARCH-22` MUST [A]: the wires are routed again only when a block, a text outside one, an
  end of a routed wire or a net has changed: an edit of a text that keeps the sizes and an undo of
  the last edits route nothing, a move of an element routes once. *design*
- `EDIT-ARCH-23` MUST [A]: with snap on (`EDIT-TOOL-8`; `Alt` suspends it, `EDIT-TOOL-9`) the
  gestures of the canvas lie on the grid, in the preview too: an element, a comment and a level by
  the top left corner, a power or ground symbol by its port, a dragged junction by its point, the
  Level band by its top and bottom, a bend of a drawn wire and a dragged segment by the
  coordinate that is free, the line of a neighbouring segment taken when it is nearer than the grid, a
  resized item by its right and bottom sides. A port slides to the nearest grid line within its side, a junction
  placed on a wire and an end drawn onto one to the nearest grid line within its segment; where
  there is no line, the point is kept. A neighbour grown to its texts does not push a snapped
  item off the grid. The batch verbs take the coordinates as given. *design*
- `EDIT-ARCH-24` MUST [A]: a wire alone selected has a handle at each of its ends; a handle
  dragged onto another port, a junction or another wire (a junction made there) moves the end
  there by the rules of a new wire (`EDIT-ARCH-8`), a refusal giving its reason at the cursor; a
  release anywhere else changes nothing. The wire keeps its id, label and comment links and is
  routed again, its stored bends and label place dropped; the port it left is stored no more when
  nothing holds it (`EDIT-ARCH-6`), a junction it left stays. A press on a port without the handle selects the port
  and slides it. The Source and the Target of the Properties and the verb `rewire` do the same.
  *design*
- `EDIT-ARCH-25` MUST [A]: a comment of an architecture links to an element, a stored port, a
  junction, a level or a connection, never to another comment or the metainformation
  (ARCH-extension 11); a name fragment is taken from the name of the target, there are no data
  fragments. The comment selected shows its links in the Properties, the targets listed as in the
  wires (`uno.D7`); the list, the handles of a selected link (`EDIT-EDGE-20`) and the verbs of the
  subjects retarget it. A dragged handle of a link moves nothing under it. A link ends on the drawn
  border of a block, the dot of a port or a junction and the route of a wire; a press on that dot
  is the port's or the junction's, as under a wire. Delete removes a selected link alone. *design*
- `EDIT-ARCH-26` MUST [A]: a save of an architecture whose `boundary` elements got other ids names
  the diagrams that store the old ones as ports of this document, the open tabs and the
  architectures of its project, and offers to rename them there too, the wires kept. A tab takes it
  as one undo step and is saved when it had no other edits; a closed file is saved. A read-only tab
  or file is left with the reason. A rename undone before the save asks nothing, a boundary port
  deleted or made is no rename. The batch mode renames without asking and names the files on
  stderr. *ARCH-extension 10; design*
- `EDIT-ARCH-27` MUST [A]: the routed wires of two nets do not look joined: they cross straight or
  stay apart, never meeting at a bend nor running along each other nearer than half a track, as far
  as the blocks and the ports leave room. The title and the parameters of a block are not crossed
  by the line to a port on its top. *design*
- `EDIT-ARCH-28` MUST [A]: an element, a level and a comment resize as a state (`EDIT-NODE-5`): a
  drag of the right or bottom border, or of the corner between them, moves that side, the top left
  corner kept; a power or ground symbol has one size. A port or a link icon under the cursor takes the
  press. An element stops at the size it is drawn at least (`EDIT-ARCH-4`), a level at its content,
  which keeps its place. The stored bends of its wires keep their places; one the block would cover is
  moved a clearance out of it with its segment. The Properties edit the rect of an element and a level
  as that of a comment. *design*
- `EDIT-ARCH-29` MUST [A]: Route Again, beside Geometry Reconstruction, and the verb `route <wire>`
  drop the stored bends and the label place of the selected wires, routed then as `EDIT-ARCH-7` says,
  in one undo step; off when no selected wire has stored bends. *design*
- `EDIT-ARCH-30` MUST [A]: the preview of a gesture - a drag, a resize, a drawn wire, the Level
  band - is a black dashed line 2 pixels wide at any zoom. *design*
- `EDIT-ARCH-31` MUST [A]: a block of a full-geometry document (`geometry/ full`) is drawn at its
  stored size, the texts fit into it, so the host fonts move nothing and the drawing reproduces
  across Qt and compiler versions (as the HSM screen stores its geometry). A block of a document
  without full geometry has nominal sizes and grows to its texts as before. An edit that changes a
  size (a new block, a resize) stores the drawn, fitted size. The verb `normalize-geometry` (no
  argument) fits every block and stores the drawn geometry, so a hand-authored file is migrated to
  full geometry in one step. *design*
- `EDIT-ARCH-32` MUST [A]: a board shows its timers (the parts of the `software` drivers of the
  platform) in a row under its internal hardware; a double click on `+ timer` adds one, its id
  proposed and open for editing; a click selects a timer with its own Properties, F2 renames it,
  Delete removes it, each one undo step, as the verb `new-part` and those of the elements do. The
  timers are records of the board (`blink.type/ timer`); an id is a formal name unique in the document
  and no name of a module or of a built-in instance. `+` is never exported; a board without timers is
  drawn as before. Stage 8c. *ARCH-extension 4.4, ARCH.md; design*
- `EDIT-ARCH-33` MUST [A]: a board draws what it can give a program gray and what the system uses bold:
  the hardware blocks the platform maps, `+ timer`, the pins. A click selects any of them with its
  Properties, the settings of a built-in among them; a double click on a gray one adds it (a built-in at
  once, a timer by its id), on a timer or a port renames it, as F2; Delete removes its records, each one
  undo step. `+` is a drawn mark of an editable tab with a described platform, never exported, and no
  button. An added block has the name the program uses. The use is stored in
  the board (`serial.type/ serial`); a setting without it tells the same. Stage 8d.
  *ARCH-extension 4.4, ARCH.md; design*
- `EDIT-ARCH-34` MUST [A]: a double click on a numbered pin opens New Port: the id and the use, of those
  the capabilities of the pin allow (digital input, digital output, analog input, PWM output, touch input, tone, servo); a pin has one
  port at most, of a pin a device uses the dialog tells by what. The port is named on its pin (`A1 · in15`) and stored in the board
  (`in15.type/ analog-in`, `in15.pin/ A1`); its Properties change the use, the pin and the parameters, and show
  the settings common to its kind (the period of the PWM of the micro:bit). A use over the limit of
  the platform, of its own or shared (the PWM outputs and the servos), is disabled with the reason. The verb is `new-part <board> <type> <id> <pin>`. Stage
  8d. *ARCH-extension 4.4, 4.6, ARCH.md; design*
- `EDIT-ARCH-35` WITHDRAWN (0.149): the Devices and the Circuit view of one file (stage 8e); the two
  files of `EDIT-ARCH-38` and `39` replace them.
- `EDIT-ARCH-36` WITHDRAWN (0.149): the links of the Devices view; the net they were drawn by serves
  ARCH-18 and Sync Schemes... (`EDIT-ARCH-40`, `41`).
- `EDIT-ARCH-37` WITHDRAWN (0.149): the dim outlines of the hidden blocks.
- `EDIT-ARCH-38` MUST [A]: an architecture is a block diagram (`scheme/ block`, marked `[arch, block]`) or
  a circuit (`scheme/ circuit` or none, `[arch]`). A block diagram has no circuit elements (the `passive`
  elements of electrical ports alone, `power`, `ground`) and no junctions: no tools for them, the batch
  refuses them (exit 4). Its device is a square, the title band and the symbol at `BLOCK_SYMBOL_SIZE`,
  with the ports with `requires` or `block`, the ports of a bus as one bus port (`I2C`, `SPI`, `UART`), its
  title and `show` parameters under it; its board draws its numbered pins and bus ports, no supply pins.
  A line from a device port to a board pin or bus port is a connection as a wire is, and gives the pin of
  the device. The Properties of the metainformation show Scheme, read-only. Stage 8h.
  *ARCH-extension 3.4, ARCH.md, ELEMENTS.md; design*
- `EDIT-ARCH-39` MUST [A]: a circuit with `implements/` (the Properties Implements, the verb `set-implements [<file>]`;
  `update-meta implements` is refused) stores the types, the ports, the wires and the circuit elements. The titles and the parameters of the
  devices, `run/`, the settings, the timers and the ports of a board are drawn from its block diagram as
  saved, read-only in the Properties under the row Drawn From, which tells *Open the Block Diagram*; a gesture that would store one
  is refused with a note at the pointer. A device the block diagram lacks keeps its own until Sync
  Schemes.... Document > Open the Circuit, in a circuit Open the Block Diagram, opens the other file of the
  pair, greyed without one; the circuit of a block diagram is the architecture implementing it among the
  architecture entries of its project, else of its folder. A double click on a line of a block diagram
  opens the circuit with the parts its net passes selected, with its wire when there are none. Stage 8h.
  *ARCH-extension 3.4, ARCH.md; design*
- `EDIT-ARCH-40` MUST [A]: F7 in either file of a pair and Check Project report ARCH-17 and ARCH-18
  (ARCH.md, Checks), a finding in the file of its element: an element the circuit lacks on the block
  diagram's, an element the block diagram lacks and a pin that differs on the circuit's; the pin of a device
  is on any port its block variant leaves out too (the cathode of an LED for its anode). Stage 8h.
  *ARCH-extension 12; design*
- `EDIT-ARCH-41` MUST [A]: Document > Sync Schemes... in a file of a pair shows the rows file, element,
  what, now, new and source with a tick. To the circuit: an element it lacks, placed beside its board with
  the ports of its lines wired straight to the pins; a renamed element; another type when every wired port
  stays. To the block diagram: an element it lacks but a circuit element, with lines to the pins its nets
  reach and its title and parameters moved from the circuit; a pin that differs, not ticked. Nothing is
  deleted; a row that cannot be applied (of a read-only tab, of both for a new element of the block
  diagram) has no tick and tells why. Apply edits each file as one undo step
  in its tab, opened when needed and left unsaved. The verb `sync-schemes [dry-run]` prints the rows and
  applies the ticked ones. Stage 8h. *ARCH.md; design*
- `EDIT-ARCH-42` MUST [A]: Document > Create Circuit..., in a block diagram no circuit implements, writes
  `<name>-circuit.graphml` (asked) with `scheme/ circuit`, `implements/`, the platform and every element as
  Sync Schemes... adds it. Create Block Diagram..., in a circuit without `implements/`, writes
  `<name>-blocks.graphml` with `scheme/ block`: every element but the circuit ones at its centre in the
  circuit (an overlapping one at the nearest free place of the grid), lines to the pins its nets reach, the records the block diagram owns moved
  from the circuit, which gets `implements/` as one undo step of its tab. Both refuse a file that exists, link
  the new file in `CYBERIADA.md` as `architecture` next to the entry of the other (an option, on; greyed
  outside a project) and open it. The verbs `create-circuit [<file>] [link=no]`, `create-block-diagram
  [<file>] [link=no]`. Stage 8h. *ARCH.md; design*
- `EDIT-ARCH-43` MUST [A]: File > New > Architecture... offers the block diagram first, then the circuit;
  New Project... makes a block diagram; the implicit view is a block diagram and Create Architecture...
  writes one, the values of the wiring (`activeLow/ 1`) left in the program. Sync Configuration... reads the
  block diagram with `run/` of the program, or a circuit without `implements/`, and the active level from the
  circuit implementing the block diagram, none without it. The verb `new-architecture` makes a circuit unless
  `scheme=block` is given. Stage 8h. *ARCH.md; design*

### 4.24 Data and records — DATA

The data description and the records of the measurements (`docs/DATA.md`); the architecture
is `docs/ARCH.md`. Specified in 0.98, the table and the plots in 0.115. Implemented: `EDIT-DATA-1`
(stages 7b and 7d), `EDIT-DATA-9..13` (stage 7d), `EDIT-DATA-3..6` (stage 7e), `EDIT-DATA-7`, `8` and `14` (stage 7f),
`EDIT-DATA-2` (stage 8), `EDIT-DATA-15`, `16`, DATA-16 to DATA-19 (stage 8b), `EDIT-DATA-18..20` (stage 9).

- `EDIT-DATA-1` MUST [A]: Document > Check (F7) of a tab of a data description, its JSON or its
  table, runs DATA-1..14 and 16..19 on the text as edited (DATA-2 of a lowercase constant a warning, 0.147); the findings go to the Diagnostics with their
  lines, the programs out of sync with their files (`EDIT-PROJ-6`), a row goes to the line or to the
  cell, and the cells with findings are marked until the next edit. A text with a JSON error
  (`EDIT-MODE-26`) has this one finding. Outside a project, and for a description the project does not
  link, the rules that need one are left out. *DATA.md; design*
- `EDIT-DATA-2` SHOULD [A]: in the Markdown files of a project a symbol of a TeX formula is
  framed when a data description has a quantity of that `tex` (the rule of DATA-9: the `k` of
  `k^2`, no `T` in `T_0`; the longest symbol, none inside another), in the rendered view with the live
  preview and in the source, each switched in Preferences > Text (both on by default), in the color of
  the scheme role `quantity`. A frame moves nothing: the formula and the lines keep their places.
  The hover shows the id and the title, the kind with the value, its uncertainty, its unit and its source,
  and a line per code name; Ctrl+click opens the table of the data description at the quantity,
  the rest of a formula in the source stays `EDIT-MD-25`. The frames follow the edits of a data
  description open in a tab, its own kept while its text is no valid JSON; the exports draw the formulas as
  written. `--dump-quantities` writes `== quantities`: the quantities of the active Markdown tab
  with their hover texts, then the framed symbols of its source and of its rendered formulas by
  their lines, `(none)` for another tab. *PROJECT.md, MARKDOWN.md; design*
- `EDIT-DATA-3` MUST [A]: Record Measurements... asks for the program, the source (the device
  on a port, the connected board when empty; the simulator with a scenario; a file to import with
  its build, the one it tells or a commit), the store and a note; a source no plugin of the platform gives (`EDIT-PLUG-68`) is
  greyed with the reason; Record is enabled when the program, the architecture and the data description are
  committed, else [Commit...] opens the commit with them. One
  recording goes on at a time. *DATA.md; design*
- `EDIT-DATA-4` MUST [A]: a recording runs the session action of the source, takes the program's
  lines from its `line` notifications, writes the header
  (`Cyberiada-Record-0.1`: the build the device reports, the project commit, the files, the
  source, the start and the constants), the columns before the header of their table, and appends the
  lines as they come; Stop, the close of the tab or the end of the scenario ends the session and writes
  `stopped`. A program that prints nothing leaves no record. *DATA.md; design*
- `EDIT-DATA-5` MUST [C]: the CSV store writes each line when it comes: a crash of the editor or
  of the session leaves a readable record of the lines received. *DATA.md; design*
- `EDIT-DATA-6` MUST [A]: a record opens read-only in the mode `record`, marked `[record]`: the
  bar with its build, source and start, the rows by table with the quantities and units of their
  columns, the device text lines apart, its whole header in the Properties; while recording the rows
  grow and the tab shows their count. A
  record taken at another project commit whose data description, architecture or program
  changed since shows it with Compare. A `.csv` file opens as a record by its first line. It is not
  edited and not saved, Copy takes its cells or its text. *DATA.md; design*
- `EDIT-DATA-7` MUST [A]: Project > Records opens the one tab of the project in the mode `records`,
  without a file and never modified: the records of the stores, the newest first (the program, the
  start, the rows, the build, the source, the note), the reason of a mark in the tooltip; the
  selected record shows its header in the Properties, a double click or Enter opens it. The tick of a
  row, by the mouse or Space, draws the record (`EDIT-DATA-14`), eight at most, the newest one at first;
  a ticked record keeps its color. The stores are read again when the tab is shown, the ticks stay.
  *DATA.md; design*
- `EDIT-DATA-8` MUST [A]: the batch verbs `project record --simulator <scenario>`, `project
  import-record <file>`, `project records` and the option `--dump-record` (of the active record)
  act as the menu; the device source is GUI only. *DATA.md; design*
- `EDIT-DATA-9` MUST [A]: a data description opens in two tabs, its JSON and its table (the mode
  `data`), views of one document: an edit in one shows in the other at once, the unsaved mark,
  Save, Undo, the read-only flag and the bar of the disk (`EDIT-DOC-15`) are common, closing one of
  them asks nothing; Compare compares the text. Document > Open as Table and Open as Text go to the other one.
  A JSON whose `format` names a data description opens as its table wherever the user opens it: File > Open
  and the recent files, the command line, the Project and Repository docks, the list of a plugin, a finding and a link of a
  Markdown tab (`EDIT-MD-10`; `data.json#k` at the quantity `k`); one that is no valid JSON opens as
  its text. The text tab opens by Open as Text only. While the text is not valid JSON the table keeps its last rows, read-only, with a bar that
  names the error and goes to it. In batch `open-table` and `open-text`. *DATA.md; design*
- `EDIT-DATA-10` MUST [A]: the table has a row per quantity in the order of the file (the id, the
  symbol, the title, the value with its uncertainty or its `from`, the unit, the kind, the
  programs), expanded to its other fields and its code names with their role, type, unit,
  scale and, for a constant, the literal of the sync. *DATA.md; design*
- `EDIT-DATA-11` MUST [A]: Enter, a double click or typing edits a cell, Tab goes to the next, Esc
  leaves it as it was; F2 is not taken. The last rows add a quantity and a code name, Del removes the
  selected ones. A renamed id is renamed in the code entries. A cell the kind does not allow is
  read-only, a kind without a value removes the value; a value that cannot be taken keeps the cell
  open with the reason. *DATA.md; design*
- `EDIT-DATA-12` MUST [A]: an edit of the table or of the Properties is one undo step that changes
  only the characters of its value: the order, the spaces and the lines of the other members stay
  as written. The batch verbs (`docs/DATA.md`, The batch verbs of the data) make the same edits in
  either tab. *DATA.md; design*
- `EDIT-DATA-13` MUST [A]: the programs that contain a code name show as their icons, the name, the
  code name and the value in the tooltip, marked when out of sync; a click opens the program
  and selects the element with the name. The Properties of both tabs show the format and the stores of
  the file, edited there, whatever is selected in the table. *DATA.md; design*
- `EDIT-DATA-14` MUST [A]: the ticked records of the Records tab are drawn on one plot: lines or
  points of a quantity over another one or the number of the row, or a histogram with the number,
  the mean and the standard deviation; the axes named by the symbols and the units, the records
  by their start and build, in the colors of the list, with the units of the data description; a
  record being recorded grows on it. The wheel and a drag zoom, Fit shows everything, the zoom stays
  while the axes do; the point under the mouse tells its values. File > Export writes it on white as
  SVG or PNG; `plot` and the dump act in batch. A build without the formulas has the list without
  the plot. *DATA.md; design*
- `EDIT-DATA-15` MUST [A]: Project > Update Data... compares the ontology pages of the project with its data
  descriptions, the open tabs as edited, and shows the differences for a review (DATA.md, The data from
  the ontology): the changes of the quantities there - the section, the value, the symbol, the symbol gone - with what is
  now and what is new, and the new quantities - the symbols introduced that no quantity has. The section is
  ticked at first, the others are not; a row that cannot be applied has no tick and tells the reason. Apply writes the
  ticked rows as one undo step of each table, opened when needed and left unsaved; nothing is deleted. Without a
  difference the command tells so; it is greyed without an ontology or a data description. In batch
  `project update-data` and `project add-quantity`. *DATA.md; design*
- `EDIT-DATA-16` MUST [A]: a new quantity has its id, title, kind, value and unit in cells edited as those of the
  table. The kind is chosen of the constants (`given`, `measured`, `method`) and the variables (`observed`,
  `derived`), the value of a variable is closed. The text proposes the kind, the value and the unit: a number
  after the symbol a constant, a law of the symbol a variable; `\pi` is never offered. A row without a kind or a
  unit cannot be ticked, a row completed by hand gets its tick. *DATA.md; design*
- `EDIT-DATA-17` MUST [A]: the table ends with the grey group *In the programs*: a row per name that the
  programs of the project have and no data description has (a line of `constants`, a variable declared
  outside the functions, a column printed, a name of PROG-6), with its programs and the role, the type, the
  value, the unit and the quantity proposed. Its cell Kind (`→ k`) lists the proposed quantity, the
  quantities, the new symbols of the ontology and `new <id>`; a choice writes the code entry, a new quantity
  and the value of a literal as one undo step, and the row goes under its quantity. The batch verb
  `describe-name <name> [<quantity> | new:<id>]` does the same. *DATA.md; design*
- `EDIT-DATA-18` MUST [A]: *Calibrate...* of the Records tab and of a `measured` quantity of the table opens the
  calibration: a law written in the ontology of the project, the quantities it finds and its points. A point is a
  stretch of the rows of a record, selected by a drag on its plot, with the reference typed in; an unticked point is
  a check. A law that cannot be used is grey with the reason. *DATA.md; design*
- `EDIT-DATA-19` MUST [A]: the found quantities are those of the least squares over the ticked points, for a law
  linear in them, with their standard errors and the deviation of each point; without a result the reason is
  told. Apply writes a new calibration file and then the value, the uncertainty and the source of the ticked
  quantities as one undo step of the table, left unsaved. In batch `calibrate` and `--dump-calibration`.
  *DATA.md; design*
- `EDIT-DATA-20` MUST [A]: a quantity that differs from the calibration file its `source` names is a warning
  (DATA-20), as is a file that cannot be read, a law gone from the ontology and a known quantity changed since.
  *DATA.md; design*

### 4.25 The language model assistant — LLM

The dialog with a language model and what the plugins share of it (`docs/ASSISTANT.md`). Specified in
0.162; stage 1 implemented: `EDIT-LLM-1`, `2`, `21` (the settings) and `25`; stage 2: `3..5`, `8..13` and
`22..24`; stages 3 and 4: `6`, `7`, `14..20`;
stage 5: the context of `21`.

- `EDIT-LLM-1` MUST [A]: Preferences > Models keeps the profiles of the model servers per user: the
  name, the protocol (`chat-completions`, `messages`), the URL, the model, the key as `env:NAME` or
  `file:PATH`, the limits; one is the default. A profile without a name takes that of its model, a
  repeated name gets a number. Reset of the Preferences keeps the profiles. *design*
- `EDIT-LLM-2` MUST [A]: the key is read when it is used; it is in no setting, dump, log, saved dialog,
  shown request or `request.json`. *design*
- `EDIT-LLM-3` MUST [A]: nothing is sent without a message of the user or a run of a plugin; the first
  request of a project to a server that is not local asks for a permission, kept per project and
  profile. *design*
- `EDIT-LLM-4` MUST [A]: the Assistant dock holds one dialog at a time: its context, the messages, the
  profile, the mode; the dialogs are kept (`EDIT-LLM-29`) and listed in History, which deletes them. The dock is at the right in a column of its own, closed until it is opened, and stays when the tabs
  change. *design*
- `EDIT-LLM-5` MUST [A]: a constructed context is the items the user chose; the model reads and edits
  nothing else. A new dialog has the active document. The selection comes with its document; a tab without a
  file leaves the dialog when it is closed. *design*
- `EDIT-LLM-6` MUST [A]: a project context starts with `CYBERIADA.md`, the list of its files and the
  active document; the model reads any file `CYBERIADA.md` lists, the programs its architectures run too, and
  none outside the work tree, by a link neither. *design*
- `EDIT-LLM-7` SHOULD [A]: Extend to Project makes a constructed context a project one, the messages
  kept. The button is seen while a document of the dialog is in a project. *design*
- `EDIT-LLM-8` MUST [A]: a request takes the current text of each item, the unsaved edits included; a
  changed item replaces its older text. *design*
- `EDIT-LLM-9` MUST [A]: every part of a request - the instructions, the items, the reads and the edits
  of the model - is a block of the dialog, closed at first, with the exact text sent, its size and
  whether it is new, changed, the same or no longer sent. *design*
- `EDIT-LLM-10` MUST [A]: Show Request opens the next request as a read-only text tab. *design*
- `EDIT-LLM-11` MUST [U]: a state machine diagram is sent in CyberiadaML-Text, with no identifiers and no
  geometry. *TEXT-notation.md*
- `EDIT-LLM-12` MUST [A]: an answer is shown as it comes; Stop ends the request and keeps what came.
  A message ends at the limit of the requests of the profile with a note; Send Again goes on from the calls
  done, repeating none. *design*
- `EDIT-LLM-13` MUST [C]: a failed request - no server, no TLS, a refused key, a broken answer - is
  told in the dialog and changes no document. *design*
- `EDIT-LLM-14` MUST [A]: the operations of one edit are applied all or none; a refused one names its
  number, the reason and the nearest names. The answer to a done one tells the lines changed and the new findings
  of Check. *design*
- `EDIT-LLM-15` MUST [I]: an applied edit is one undo step, and undo returns the document exactly.
  *design*
- `EDIT-LLM-16` MUST [U]: an edit obeys the rules of the editor (`EDIT-STRUCT`, `EDIT-SEM`) as the edits
  of the user do. *design*
- `EDIT-LLM-17` MUST [I]: an edit places the elements it made and moves no other, but for the growth of
  a container (`EDIT-NODE-2`). *design*
- `EDIT-LLM-18` MUST [A]: an edit of a revision that is not the current one is refused, a proposal of it
  is outdated until undo brings the revision back; the document is not locked by a dialog. A move on the canvas
  does not change the revision. *design*
- `EDIT-LLM-19` MUST [A]: in the mode Ask the model cannot edit; in Review, the default, an edit waits
  for Apply or Reject and is shown by the diff tab of its kind; a later one goes on from it (`EDIT-LLM-31`); in
  Direct it is applied at once and its elements are selected. An edit of a file not open opens its tab, and saves
  nothing. *design*
- `EDIT-LLM-20` MUST [A]: a read-only document and one locked by a plugin refuse the edits. *design*
- `EDIT-LLM-21` MUST [A]: the `llm` block of a plugin fills its parameters from the profile chosen, and
  `request.json` carries the settings and the context (`PLUGIN-API.md`, The model and the context). The
  dialogs of the plugin show one list of the profiles in place of these parameters, and *Models...*; the
  choice is kept per plugin, the default profile followed until another is chosen; a renamed profile
  stays chosen, a deleted one gives way to the default. The own values of the plugin are not
  overwritten and are used, shown as before, while there is no profile. *design*
- `EDIT-LLM-22` MUST [A]: in batch `assistant`, `--llm-profile` and `--dump-assistant`; without a
  profile given nothing is sent by the assistant and a plugin uses its own values; the profiles of the user
  are not read. A `--plugin-param` goes before the profile. *design*
- `EDIT-LLM-23` SHOULD [A]: the instructions are in English or Russian by the first message of the dialog,
  else by the interface language, and stay so; a profile may fix one. They ask for new names and
  comments in the language of the diagram. *design*
- `EDIT-LLM-24` MUST [A]: a dialog near the limit of the model offers a summary of its older messages or a new
  dialog with the same context, and shortens nothing by itself. The summary is a block, shown and editable,
  sent only once accepted; the messages it stands for stay, marked no longer sent, and come back when it is
  removed. *design*
- `EDIT-LLM-26` MUST [A]: the server log shows the HTTP requests and answers as they went: the address, the
  headers, the JSON sent, the status and the bytes that came, each repeated request apart; of one answer by its
  link, of the dialog by the menu, as a read-only text tab. The key is masked, the data of a picture is told by
  its size. It is in memory only, until another dialog is opened. An answer that has not begun is told as
  waited for; the totals tell the requests whose tokens are not known. *design*
- `EDIT-LLM-27` MUST [A]: `--mcp` with documents, a `CYBERIADA.md` or its folder serves the tools of the assistant over
  the standard streams by the Model Context Protocol, without a window: reading ones, and `edit` with `--mcp-edits`,
  written to the file at once, the view stored in it kept. The description of a tool is enough to call it, of `edit` with its operations. Nothing out of the scope is given; stdout has the messages
  only. *design*
- `EDIT-LLM-28` MUST [A]: the model makes a new text document by a file name inside the folder of the project or of the
  first document: a proposal in Review, then a tab, saved by the user only. A file that exists is never
  written over: the name is refused when proposed and on Apply, and the save asks when the file came later. *design*
- `EDIT-LLM-29` MUST [A]: a dialog is kept in `.cyberiada/dialogs` of its project, else of the folder of its first
  document, else - no document with a file, or a folder that cannot be written - in the user data folder; Extend to
  Project moves it. The paths inside are relative to that folder, and git does not see it unless the user lets it.
  History shows the dialogs of the active document or its project first, then all the known ones, each with its place.
  Preferences > Models turns the keeping off, on at first; the files already kept stay. A dialog another
  user kept gives up the items outside of its folder and the mode Direct. *design*
- `EDIT-LLM-30` MUST [A]: the requests and the tokens - read, of them from the cache of the server, written - are summed
  per server and model, day and asker, the assistant or a plugin, in the user data folder, whatever becomes of the
  dialogs. Preferences > Models shows them for a period with the total of each model and of all; with the prices of a
  profile, the cost at these prices. The requests whose tokens are not known are told. The batch mode counts nothing.
  *design*
- `EDIT-LLM-25` SHOULD [A]: the first profile is made from the values of a plugin with the `llm` block that
  has a server and a model, one with values set by the user first; once the profiles were stored, an
  empty list stays empty. *design*
- `EDIT-LLM-31` MUST [A]: in Review the edits of a document add up in one draft: a later edit goes on from it, `read`,
  `check` and `interface` give it, its diff is from the document; Apply is one undo step, Reject drops all of it. An edit of another revision than the
  one of the draft is refused. The edits of a plugin session do not add up (`EDIT-PLUG-71`). *design*
- `EDIT-LLM-32` MUST [A]: a line of the text the model reads names its element in an operation: an initial as it is written, a
  transition without its guard when one only fits; the refusal of several gives their guards. *design*
- `EDIT-LLM-33` MUST [A]: an edit that makes an element in a diagram without geometry lays it out as a whole; the operation `lay-out` does so with a
  drawn one; the routes are orthogonal. Without it `EDIT-LLM-17` holds. *design*
- `EDIT-LLM-34` MUST [A]: the model makes a new diagram by a file name and the operations, under the rules of
  `EDIT-LLM-28`. *design*
- `EDIT-LLM-35` SHOULD [A]: the boxes of the elements on a picture of the dialog, given by the model, arrange the new
  diagram as the picture, told with a new element (`at`) or after it (`place`); bad and missing boxes are left to the
  layout, a state without one is around its elements. *design*
- `EDIT-LLM-36` MUST [A]: a draft with findings of Check tells them on its card; the requests of a turn stay limited by the
  profile. *design*
- `EDIT-LLM-37` MUST [A]: the result of an edit tells the new findings of Check or that there are none; `interface` is
  offered in a project or for a diagram with a platform only. *design*
- `EDIT-LLM-38` MUST [A]: an action with `hand_over` of an allowed plugin is a tool whose call makes a card: proposed, running,
  asks, done, failed or rejected, kept with the dialog. Not in Ask, not by the MCP server. *design*
- `EDIT-LLM-39` MUST [A]: only the user starts the run of a card, in Direct too, by *Run...*, which opens the dialog of the plugin with
  the values of the model; a parameter of a type it may not give or a wrong value refuses the call. A document with an open proposal
  refuses the start. *design*
- `EDIT-LLM-40` MUST [A]: the outcome - the output or the findings, the files made, the reason of a failure - is on the card and goes
  to the model with the next message, never by itself. Stop on the card ends the run, which is told too; the dialog goes on meanwhile.
  *design*
- `EDIT-LLM-41` MUST [A]: a question of a session is on its card with *Answer...*; *Propose an Answer* asks the model and fills
  the field, the user sends it. The proposal is no message of the dialog, its use is counted. *design*
- `EDIT-LLM-42` SHOULD [A]: in batch `assistant run [parameter=value...]` starts the open card, `assistant answer <text>` answers its question; both
  wait for its end or its next question.
  *design*

### 4.26 Collapsed states — COLL

A composite state may be drawn with its decomposition hidden (PNST 984 7.12.7.3); the file keeps the
mark of it (`dCollapsed`, PNST 1044 8.4). Only the drawing changes: the model, its geometry and the
execution stay as they are. Specified in 0.173, implemented in 0.174.

```
   expanded                                     collapsed
          ┌──────────────────────────┐                 ┌──────────────────────────┐
          │[-]     Composite         │                 │[+]                       │
          ├──────────────────────────┤                 │                          │
 ┌────┐   │  ┌──────┐      ┌──────┐  │        ┌────┐   │                          │
 │Idle├─GO┼─►│InnerA├─NEXT►│InnerB│  │        │Idle├─GO►        Composite         │
 └────┘   │  └──────┘      └──────┘  │        └────┘   │                          │
          └──────────────────────────┘                 └──────────────────────────┘
```

- `EDIT-COLL-1` MUST [A]: a collapsed state keeps its rect and draws its name in the centre and a
  *plus* in its top-left corner; its actions, its region and its nested elements are not drawn.
  A state without nested elements is drawn as a simple one whatever its mark. *PNST 984 7.12.7.3,
  PNST 1044 8.4*
- `EDIT-COLL-2` MUST [A]: an entry or exit point of the collapsed state whose circle touches its
  border stays drawn, with the transitions that reach it from outside, and moves along the border
  only. The others are hidden with the nested elements. *PNST 984 7.12.7.3, PNST 1044 8.4.2*
- `EDIT-COLL-3` MUST [I]: collapsing and expanding change the mark only: every stored rect, point,
  polyline and label stays as it was. The mark round-trips through save and reopen. *PNST 1044 8.4*
- `EDIT-COLL-4` MUST [U]: a transition between a hidden element and one outside the collapsed state
  is drawn by its own route cut at the border: at the first crossing from the outside, or at the
  border point nearest to its hidden end when nothing crosses. With nested collapsed states the
  outermost one cuts. *PNST 1044 8.4.2*
- `EDIT-COLL-5` MUST [U]: a transition is hidden when one of its ends is nested in a collapsed state
  and the other is nested in the same state or is that state itself. *PNST 1044 8.4.2* A drag of a
  drawn end never makes such a transition. *design*
- `EDIT-COLL-6` MUST [A]: a label whose place is inside the collapsed state is drawn at the middle of
  the drawn part of its transition; the stored place is kept until the label is moved or edited.
  *design*
- `EDIT-COLL-7` MUST [A]: dragging the cut end of a transition slides it along the part of the border
  the line reaches from outside (snapped by `EDIT-EDGE-15`) and stores it as a polyline point there;
  a further drag moves the same point. The transition keeps its nested end and the point of that end.
  Released over another element, the end is rebound to it (`EDIT-EDGE-7`) without the points hidden
  under the collapsed state; released over the
  collapsed state, a state around it or the empty canvas, it stays on the border. *design*

```
   collapsed:  ┌────┐   ┌───────────┐      expanded:  ┌────┐   ┌──────────────┐
               │Idle├─┐ │ Composite │                 │Idle├─┐ │  ┌──────┐    │
               └────┘ └─►           │                 └────┘ └─●─►│InnerA│    │
                        └───────────┘                          │  └──────┘    │
                                                               └──────────────┘
                                                               ● an ordinary polyline point
```

- `EDIT-COLL-8` MUST [U]: a link of a hidden comment and a link to a hidden transition are hidden; a
  link of a drawn comment to a hidden element is cut as a transition, and its end is not moved along
  the border. *design*
- `EDIT-COLL-9` MUST [A]: *Collapse* and *Expand* of the context menu of a composite state, a click on
  the *plus* or the *minus* (`EDIT-COLL-15`), the row *Collapsed* of the properties and the verbs `collapse <id>` and `expand <id>`
  change the mark in one undo step. Refused for a state without nested elements, in an FA diagram
  (`EDIT-MODE-8`) and in a read-only tab, which draws the marks as the file stores them. *design*
- `EDIT-COLL-10` MUST [U]: a state that loses its last nested element loses the mark in the same undo
  step, as the format requires the nested elements of a marked state. *PNST 1044 8.4.2*
- `EDIT-COLL-11` MUST [A]: a collapsed state is resized and moved as an expanded one: it holds its
  nested elements and never shrinks below them (`EDIT-NODE-5`). It takes no element dropped on the
  canvas - the element lands in the collection around it and the state makes room (`EDIT-NODE-6`) -
  and a creation tool creates nothing over it. The element tree moves elements into it. *design*
- `EDIT-COLL-12` MUST [A]: a hidden element is selected in the element tree only. The properties show
  and edit it, *Delete* removes it (`EDIT-TOOL-19`), *Cut* and *Copy* are off, and the collapsed state
  around it gets a dashed border in the selection colour without being selected. *Expand to Show* of
  the tree menu expands every collapsed state around it in one undo step; nothing expands a state by
  itself. Collapsing a state with a nested element selected selects the state. *design*
- `EDIT-COLL-13` MUST [A]: a mark of a plugin session or of a diff tab on a hidden state or pseudostate
  is shown on the collapsed state around it: active as active, added, removed and changed as changed,
  unless the state has a mark of its own. *design*
- `EDIT-COLL-14` MUST [A]: Find searches no hidden text (`EDIT-FIND-6`); an export and the scene dump
  have no hidden element, and the dump names a collapsed state `collapsed: yes`. *design*
- `EDIT-COLL-15` MUST [A]: an expanded composite state with nested elements draws a *minus* in the
  top-left corner of its header, where the *plus* of the collapsed one is; a click collapses the
  state. It is a control, not a part of the notation: an export has none, nor has a state
  without geometry or one `EDIT-COLL-9` refuses to collapse. *design*

## 5. Coverage

Every requirement is covered by at least one case, named by the requirement id,
following the compat suite's discipline: an editing case that drives one
operation and asserts the requirement's law, plus a polygon standing law that
holds it over every exploratory run. A violation names both the requirement and
the operation that broke it.
