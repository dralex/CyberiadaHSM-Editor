# Cyberiada Projects in the Editor — Architecture

**Document version:** 0.30 (2027-01-02), `refines/` renamed `implements/`; 0.29 (2026-12-21), the block diagram and the circuit of one system (stage 8h): two files, the circuit refining the block diagram; 0.28 (2026-12-20), the names of the programs (stage 8g): the constants of the data written before an action of a platform plugin and kept in the program, the names of the programs listed in the data table; 0.27 (2026-12-20), the Interface dock and the aliases implemented (stage 8f); 0.26 (2026-12-20), the Interface dock and the aliases of the events specified (stage 8f); 0.25 (2026-12-20), the components and the ports of a board done (stage 8d); 0.24 (2026-12-20), the components of a board added by the author, its ports (stage 8d, specified); 0.23 (2026-12-20), the boards of New Project limited to the one of the platform chosen; 0.22 (2026-12-20), the timers of a board, synced both ways, implemented (stage 8c); 0.21 (2026-12-20), the same specified; 0.20 (2026-12-19), a timer part is of the program only; 0.19 (2026-12-19), an event nothing raises is an error, the events typed in listed in `events/`; 0.18 (2026-12-18), Update Data... from the ontology and the bar of the Project dock implemented (stage 8b); 0.17 (2026-12-18), the button of a new project on the main toolbar; 0.16 (2026-12-18), the platforms of New Project with their boards, `(none)`, a board choosing its platform; 0.15 (2026-12-17), the frames of the formalised quantities implemented (stage 8); 0.14 (2026-12-17), the frames of the formalised quantities in detail (stage 8); 0.13 (2026-12-17), Records with the plots implemented (stage 7f); 0.12 (2026-12-17), Record Measurements... implemented (stage 7e); 0.11 (2026-12-17), the table of `data.json` implemented (stage 7d); 0.10 (2026-12-17), Sync Configuration... implemented (stage 7c); 0.9 (2026-12-17), the data screen decided and specified (stage 7): the
table of `data.json`, the records with their plots, the active level of a part taken from its
wiring; 0.8 (2026-12-16), the checks, the implicit view and Create Architecture
implemented (stage 6); 0.7 (2026-12-16), they are specified in detail; 0.6 (2026-12-15), the project dock and menu, New Project and Open Project
implemented; 0.5 (2026-12-15), the reading of `CYBERIADA.md` with its findings
(`PROJ-1..4`), New Project and Open Project in detail (stage 5); 0.4 (2026-12-15), the levels against the composition decided: a document per
system, linked by `architecture/`; 0.3 (2026-12-14), the examples written by hand in their repositories;
0.2 (2026-12-13), the architecture format decided (named part instances, the three meanings
of a platform, `run/`, the implicit root, the junction, its own `gFormat`); 0.1, the vision:
specified, the parts by the stages of [ARCH.md](ARCH.md).
The formats are detailed in their own documents (see Documents); the requirements are
`EDIT-PROJ-n` and `EDIT-ARCH-n` in `EDITOR-SPEC.md`, the stages in [ARCH.md](ARCH.md).

A **Cyberiada project** is a git work tree whose files describe one controlled system: what
is true in the domain (the ontology), what is built (the architecture), how it is controlled
(the programs) and what is measured (the data). A `CYBERIADA.md` file marks the project and
links its files by role. The editor reads the links by fixed rules, shows the project in a
dock, writes the values of the architecture and the data into the programs on request and
checks that they agree. Today the editor knows only the work tree ([GIT.md](GIT.md)); a
repository may exist without a project.

```
                       CYBERIADA.md  marker + informal overview; links with roles in their titles
                                |    (nested allowed, the nearest one wins)
   +--------------+-------------+-------------+-----------------------+
   v              v                           v                       v
 ONTOLOGY .md   ARCHITECTURE .graphml       PROGRAMS .graphml       DATA data.json
 concepts,      gFormat ...Architecture-1.0 state machines          quantity registry
 laws, TeX      platform/ -> board, drivers the author's variables  code representations
 quantities     named parts, ports, wires   and formulas            variable bindings
                  ok: button -- D7          CGML_COMPONENT ok       records; plots
                board pins, built-ins         type/ button  pin/ 7
                run/ -> programs            CGML_COMPONENT constants
                levels (optional)
                      |  Sync Configuration... (explicit, reviewed): part instances + constants -> programs
                      v
              the platform tool (hsm-to-c) reads only the diagram -> cyb_config.h -> build, flash, run
  program first: the implicit architecture (the platform board + the component values) -> Create
```

## The screens

| Role | File | Tab mode | Holds |
|---|---|---|---|
| (overview) | `CYBERIADA.md` | Markdown | the title, the purpose, the links by role; informal |
| `ontology` | `.md` | Markdown | the concepts, the laws, the formulas; quantities as TeX inlines (`$k$`, `$R_1$`) |
| `architecture` | `.graphml`, `gFormat` `Cyberiada-GraphML-Architecture-1.0` | Architecture (new) | the construction: named elements, ports, wires, parameters, allocation |
| `program` | `.graphml` | HSM or FA | the state machines |
| `data` | `.json` | its table; File > Open the JSON | the quantities formally, their representations in code, the stores of the records |

The data screen has the quantity registry, needed by the architecture and the sync, and the
**records** of the measurements, each bound to the revision of the project it was taken with
([DATA.md](DATA.md)). Project > Records
shows the collected data: plots of the records, live, compared across revisions, exported for the
journal.

## CYBERIADA.md

* The name is exactly `CYBERIADA.md`, UTF-8, the Markdown of the editor (md4c).
* It marks the folder it is in as a project; a file belongs to the nearest `CYBERIADA.md` up
  its path inside the work tree. Nested projects are allowed (a course repository holding
  several instruments).
* A **project entry** is a link whose title is a role: `[text](path "role")`. The roles are
  fixed English words: `architecture`, `program`, `ontology`, `data`; each is a file the
  editor processes. A link without a title is an ordinary link: a lab journal, a README, a
  photo of the setup.
* The target is a relative path inside the work tree; the role fixes its kind (the table
  above). The link text is the entry's title; the rest of its list item is its description.
* Every role takes any number of entries: a project of several systems links an architecture per
  system, the first one the top.
* The editor reads the entries without interpretation of the prose: md4c gives the link,
  its title and its item.
* The **project title** is the first heading of the file, else the name of its folder.
* The **description** of an entry is the text after its link in the same list item, up to the
  next entry, without the dash before it; an entry outside a list has none.
* A target may name a heading (`docs/ontology.md#scale`): the entry opens there.

```markdown
# Вольтметр-регистратор

Прибор модуля 1: 0–5 В напрямую, 0–16 В через делитель, серии, запись, калибровка.

* [Измерение напряжения АЦП](docs/ontology.md "ontology") – $U = k N + b$, делитель
* [Прибор на Arduino Uno](instrument-arch.graphml "architecture") – гнезда, делитель, LCD
* [Программа прибора](instrument.graphml "program") – измерение, серия, калибровка
* [Величины](data.json "data") – k, b, R1, R2, U, N и их представления в коде
* [Лабораторный журнал](journal.md) – прогноз, таблицы, графики, выводы
```

The findings (F7 in the tab of `CYBERIADA.md`, the markers of the Project dock):

| Rule | Severity | Finding |
|---|---|---|
| PROJ-1 | warning | an unknown role: the title of a link to a file is none of the four words (`"Architecture"`, `"journal"`) |
| PROJ-2 | error | a missing target |
| PROJ-3 | error | a target of another kind: an `architecture` whose `gFormat` is not the architecture's, a `program` that is an architecture or no GraphML, an `ontology` that is not Markdown, `data` without the format `Cyberiada-Data-...` |
| PROJ-4 | error | a target outside the work tree: an absolute path, a web address, a path above its root |

A web address with any other title and an image with a title are ordinary. The kind is told by
the head of the file; its contents are checked by the checks of its own kind.

## The architecture

A construction the user builds from elements: what is deployed and connected (a board, a ROS
node, a device, a robot, a simulator). A library compiled into a program is not an element:
the Arduino HAL stays hidden and comes from the chosen platform.

The "platform" in this context should not be confused with other entities. The
**platform** itself is a board, its built-ins (clock, serial) and the part types it drives
(`button`, `led`, `pin`) - see PNST 984 "target platform" with its language, the platform
description (hsm-to-c `platform.json`). The **target system** is the board with named,
wired parts: the box, the instrument (PNST 1044 `target`), the architecture. And **what a
program sees**: the built-ins plus the instances of the parts (PNST 984 "execution
context") like `ok.CLICK`, `in15.analog_read()`. It is computed from the two above, feeds
completion and checks.

The main features of the architecture:

* **One platform per architecture** (`platform/` of its meta); an architecture of other systems
  has none and combines architectures of different platforms.
* **Elements** are blocks; an electrical part shows its circuit symbol inside the block. The
  key parameters are shown, all of them are in the properties.
* **Ports** sit on the block border (as entry and exit points); a **board** shows all its pins
  grouped by header (the unused dimmed), its internal components and the chip of the program it
  executes (`run/`).
* **Wires** are orthogonal, with junctions, power and ground symbols, data links dashed;
  comments and comment links as on a state machine.
* **Parts are named**: an element's id (`ok`, a formal name) is its instance id in the
  program, its `name/` the domain term ("Кнопка запуска игры"). A part the platform drives
  becomes `CGML_COMPONENT ok` (`type/ button`, `pin/ 7` from the wire to D7) in the program of
  its board, used as `ok.CLICK`; nothing else is written. A board pin without a device is named
  by a `pin` element, drawn as a net label (`in15` on A1 -> `in15.analog_read()`). The board's
  built-ins are the platform's singletons; their settings are board parameters
  (`serial.baud/ 9600`). Events are in CAPITALS, ids and functions lowercase (`ok.CLICK`,
  `in15.analog_read()`). The parts carry tags of their events (View > Instances).
* **Levels** are optional bands: planning, scenario, reaction by default (E. Gat, the three
  layer architecture), user-defined ones allowed. Connections go between adjacent levels:
  goals, activation and parameters down, events up; each level documents its time scale. A
  document of one level names it in its metainformation instead.
* **Systems of systems** are separate documents, not nested levels: a `system` block refers to
  the architecture of its inside, whose `boundary` elements are the ports of the block, so the
  links survive between the two diagrams (a renamed `boundary` is renamed around too) and one
  document serves several equal systems:

  ```
   lab-arch.graphml      [left ⧉]──usb── pc1      [right ⧉]──usb── pc2
                            └──────────┬────────────┘   architecture/
   instrument-arch.graphml    Arduino, R1, R2, the sockets, usb ▷      run/ ──► instrument.graphml
  ```

* **Two schemes of one system** (GOST 2.701): the **block diagram** says what is on which pin, the
  **circuit** how it is wired. The block diagram is the master: the programs are synced from it, the
  circuit names it (`implements/`) and is checked against it (the same elements, the same pins), and Sync
  Schemes... carries the differences either way. A block diagram alone is enough for the programs; a
  circuit alone is complete as before. A robot will add the schemes above and beside (ARCH.md, The
  block diagram and the circuit):

  ```
   box-blocks.graphml   [uno]──D5──[◉ lamp]   [uno]──I2C──[▤ display]        scheme/ block
          ▲ implements/
   box-circuit.graphml  uno.D5 ──[R1]── lamp.anode, lamp.cathode ── ⏚ ...    scheme/ circuit
  ```

The document is a graph in the dialect `Cyberiada-GraphML-Architecture-1.0` of CyberiadaML
(a draft, cyberiadaml-compat-tests `docs/ARCH-extension.md`; a standard of its own later, as
PNST 1044 covers the state machines only). Its own `gFormat` keeps the readers of state
machines from opening it:

| Concept | GraphML | As in CyberiadaML |
|---|---|---|
| the document | `gFormat` `Cyberiada-GraphML-Architecture-1.0`; one unmarked root graph; `CGML_META` with `name/`, `platform/`, `scheme/ block` or `circuit`, of a circuit `implements/` | the meta |
| element | `node`: `dName` the code id (`ok`), `dData` `type/ button`, `name/ Кнопка запуска игры`, the parameters (`R/ 22 kOhm`), on a board `serial.baud/` and `run/` | a state; the body as of `CGML_COMPONENT` |
| port | `node` with `dVertex` `port` in the element's subgraph; only the used ones | entry and exit points |
| junction | `node` with `dVertex` `junction`, a point joining wires into a net | (none: point-based, like a choice) |
| wire, data link | `edge` between ports or junctions, the kind from the ports, `label/` | a transition |
| comment, link | `dNote` node, `edge` with `dPivot`/`dChunk` | the same |
| level | `node` with `level/ scenario`, `time/ 10 ms`, its elements in its subgraph | a composite state |

No `CGML_COMPONENT` is used in the architecture; each driven part becomes one in the program
of its board: one element, one instance. The passive parts (resistors, sockets) stay in the
architecture.

## The catalogue

* The **element library**: JSON definitions on a search path (ELEMENTS.md: the project's
  `elements/` first, then `--element-path` or `CYBERIADA_ELEMENT_PATH`, the user, the system).
  The external elements
  (resistor, button, LED, LCD, socket, battery) are shared by all boards.
* A **board** is an element with its pins (their numbers, `D2 -> 2`, `A1 -> 15`, and
  capabilities: digital, analog, PWM, I2C) and its internal components (Uno: the D13 LED,
  the USB serial, the ADC; micro:bit: buttons A and B, the 5x5 matrix, the accelerometer, the
  compass, the radio).
* A **platform description** (hsm-to-c `platform.json`) names its board, gives the drivers
  of its built-ins and of the part types it drives, under the element library's type names
  (`button`: the events `CLICK`, `LONG`...; its `pin` from the port `1`), and overrides the pin
  numbers only if its HAL numbers them differently. A part without a driver on the platform is
  passive, or a finding if its definition says it is driven.

## The values and the sync

`data.json` (with the format version `Cyberiada-Data-0.1`, [DATA.md](DATA.md)) is the
quantity registry: the TeX symbol, the unit, the kind (given, measured, method, observed,
derived), the value with its source and uncertainty or the architecture parameter it comes
`from`, the range, the ontology anchor, the storage (`build` or `persistent`); and the code
representations of the quantities. It holds no formulas: the laws are in the ontology, a
derived quantity is computed by the programs.

```
 constants go in (build time)                          variables come out (run time)
 architecture R1, R2 --+                               the author declares them in the program:
 data k = 4.883 mV ----+-> representation ----------> long k_uv = K_UV_DEFAULT;
                       |   (C type, unit, scale)       the registry binds them to quantities
                       v                               for logging, traces, simulation
   CGML_COMPONENT constants  K_UV_DEFAULT/ 4883L  DIV_X1000/ 3200L
   CGML_COMPONENT buttonA    type/ button  pin/ 2  (the parts of the architecture)
```

* **Sync Configuration...** writes the part instances, the built-in settings and the
  constants into the programs:
  a review table first, then one undo step per program; the program tab opens, unsaved.
* **The constants of the data are the data's.** They are written into a program without a review
  before each action of a platform plugin (a check, a build, a run of hsm-to-c) and kept there; the
  names a program has and the data has not are listed in the table of the data, each bound to a
  quantity by one cell ([DATA.md](DATA.md), The names of the programs).
* The instance follows the wiring: the number of the pin, and whether the part is on when the pin is
  high or low (`activeHigh/ 1` of a key to 5 V, `activeLow/ 1` of an LED with its cathode on the
  pin). The driver says which wiring means what; what it does not say stays the author's.
* A calibration parameter is a synced default constant plus the author's variable (the
  program may change k until a restart; a persistent storage replaces the initializer later).
* A timer belongs to the board of the architecture and its period to the data or the program. It has
  no wiring, so the sync takes it both ways: from the board to the program and from the program to the
  board (stage 8c, [ARCH.md](ARCH.md), The timers of a board).
* The architecture says what the system uses of its board: the built-ins, the timers, the ports of the
  pins (`in15`, an analog input on A1). Each is gray on the board until it is added, and is synced both
  ways (stage 8d).
* Only scalars are synced; arrays stay with the author.
* The sync target is the platform's: hsm-to-c reads `CGML_COMPONENT` (its built-in open
  `constants` component gives `#define`s in `cyb_config.h`); a ROS platform would get a
  parameter file.

## The interface

```
Project (Alt+P)                                       after Document
  New Project...                     folder, CYBERIADA.md, git init, .gitignore, the stubs
  Open Project...                    a folder or CYBERIADA.md: the overview opens
  -
  Overview  Architecture  Data Description  Records  Programs >
  -
  Create Architecture...             from the implicit view of the active program
  Update Data...                     the ontology -> data.json, reviewed (DATA.md)
  Sync Configuration...  Ctrl+Shift+Y
  Record Measurements... Ctrl+Shift+R  the device or the simulator -> a record (DATA.md)
  Check Project          Shift+F7    every project check -> Diagnostics
```

* Overview opens `CYBERIADA.md`; Data Description opens the first entry of the role as its table
  (the text is the other tab of the same document, [DATA.md](DATA.md)), the others
  are in the dock; Programs lists all of them. Records lists the measurements and draws them.
* Architecture opens the architecture that runs the active program, its implicit view when none
  does, and in another tab the first entry.
* An entry without a file of its role is greyed. Outside a project New, Open and, in a program of
  a platform with a board, Architecture and Create Architecture... are enabled.

The **Project dock** (right, above Repository; shown while the active tab's file is in a
project) lists the entries by role with markers: out of sync, outdated, missing, findings.
Its bar has Update Data..., Sync Configuration... and Check Project. The button
`CYBERIADA.md` opens the overview, with a warning icon when a link has an unknown role; the
description of an entry and its findings are in its tooltip; a double click opens the entry.

```
+ Project ----------------------------------------+
| Вольтметр-регистратор              CYBERIADA.md |
| [Update Data] [Sync] [Check]                    |
| v Ontology      Измерение напряжения АЦП        |
| v Architecture  Прибор на Arduino Uno           |
| v Programs      Программа прибора  ! out of sync|
| v Data          Величины                        |
+-------------------------------------------------+
```

The **Interface dock**, a tab beside the Structure tree, lists the events and the methods of a program by
their parts, the author's own names of the events (`MEASURE` is `timer.ELAPSED`) and where they are used;
a double click puts an event into the selected transition. In an architecture it lists what the devices
and the board offer to the programs they run, read-only ([ARCH.md](ARCH.md), The interface of a program).

**Open Project...** picks a `CYBERIADA.md` (the file dialog shows no other file, so the folders
that are projects are seen) and opens it as the overview; the batch verb takes the folder too.

**New Project...**, also a button of the main toolbar (`EDIT-UI-10`), makes a folder with the files chosen:

```
+ New Project ---------------------------------------------------------------+
| Folder    [~/projects                              ] [...]                  |
| Name      [voltmeter                               ]  the folder, the files |
| Title     [Вольтметр-регистратор                   ]  # of CYBERIADA.md     |
| Platform  [ArduinoUno · Arduino Uno R3            v]  empty: (none)         |
| Board     [Arduino Uno R3                         v]                        |
| Files     [x] Architecture [x] Program [x] Data description [x] Ontology    |
| Git       [x] Initialize a repository   [x] .gitignore                      |
| ! ~/projects/voltmeter exists and is not empty                              |
|                                                       [Cancel] [Create]     |
+-----------------------------------------------------------------------------+
```

```
voltmeter/
  CYBERIADA.md              # the title; a list of the links, a role each
  docs/ontology.md          # the title, empty
  voltmeter-arch.graphml    platform/ ArduinoUno, the board with run/ voltmeter.graphml
  voltmeter.graphml         platform/ ArduinoUno, the initial state and one state
  data.json                 Cyberiada-Data-0.1, no quantities, the store `local`
  .gitignore                build/
  .git/                     git init; nothing is committed
```

* The name is a folder name on every system: not empty, not `.` or `..`, none of
  `/ \ : * ? " < > |` and no control characters; the folder is made when missing and refused
  when not empty. The line over the buttons tells the reason and Create waits.
* The title is the name until it is typed. The list has the described platforms with the titles
  of their boards (ARCH.md, PlatformCatalog), another one may be typed; a platform chosen gives its
  board, the only one listed then (a board chosen with no platform, the platform naming it), the
  language of the program and the lines of `.gitignore`; without a board the architecture is empty
  and runs nothing.
* Inside a work tree (an instrument of a course repository) the git box is off: the project
  belongs to that repository. Without git it is greyed with the reason.
* A failure leaves nothing behind: the files written and the folders made are removed.
* Then the architecture opens and the overview in front of it.

The **architecture tab** (mode Architecture, marker `[arch]`): the left toolbar holds
Select, Pan, Zoom, Wire, Junction (a black dot breaking a wire in two), the board, the
frequent elements and More... (the rest of the library); the Properties dock shows an
element's id and name, its parameters (typed by its definition), its ports with their nets
and, for a driven part, its instance (the events and functions of its driver); the Properties
of the metainformation show what the program sees (the built-ins and the instances). The items, the
input and the services are in [ARCH.md](ARCH.md).

```
+ instrument-arch.graphml [arch] -------------------------------------+ Properties --------+
|Select| Гнездо 5 В  o------------------------+                       | R1 . resistor      |
|Pan   | Гнездо 15 В o--[ R1 22 кОм ]--+------+--+                    | R      [22][kOhm]  |
|Zoom  |                          [ R2 10 кОм ]  |                    | Ports 1 -> 15 В    |
|Wire  |                               |  +------A0--A1--D2--D3---+   |       2 -> A1      |
|Board |                               =  | uno . Arduino Uno R3  |   | passive: no inst.  |
|R LED |                                  | [run instrument]      |   |                    |
|More  |                                  +-----------------------+   |                    |
+---------------------------------------------------------------------+--------------------+
```

For a program without an architecture, in a project or not, Project > Architecture opens the
**implicit view**: read-only, the platform's board and the program's instances as parts wired to
their pins (`CGML_COMPONENT ok`, `type/ button`, `pin/ 7` -> a button `ok` on D7); **Create
Architecture...** in the bar above it or in the menu turns it into a document beside the program,
linked in `CYBERIADA.md`. The power, the ground and the parts the program does not know are drawn
by the author; what the view cannot show is named in the bar.

```
+ hsm-box.graphml [arch, implicit] ---------------------------------------------------------+
| The architecture as hsm-box.graphml tells it, read-only          [Create Architecture...] |
+-------------------------------------------------------------------------------------------+
| keyRed o---- D5 +--------------------+ D2 ----o ledRed                                     |
| keyOk  o---- D7 | uno                | D4 ----o ledGreen                                   |
| ...             | [run hsm-box]      | A4 A5 =o display                                    |
|                 +--------------------+                                                     |
+-------------------------------------------------------------------------------------------+
```

**Formalised quantities** are framed in the Markdown files of the project, in the rendered
view and in the source alike. A symbol of a TeX formula (a letter or a command with its
subscript: `k`, `R_1`, `\alpha`) is framed when the data description has a quantity of that
symbol (`"tex": "k"`): `$U = k N + b$` frames all four when all four are registered, `k^2`
frames the `k`, `T_0` is no `T` (as DATA-9 reads the symbols). The files stay as written: the frames are computed from the
data descriptions of the project, one open in a tab as edited there; while the text of one is not valid
JSON the frames of its quantities stay as they were.

```
 rendered:    [U] = [k][N] + [b], где [k] – цена отсчета          ([ ] - a blue frame)
 source:      $[U] = [k] [N] + [b]$, где $[k]$ – цена отсчета
 hover k:     k: The step of the converter
              measured: 4.883 ± 0.005 mV, data/cal-2026-12-10.csv
              K_UV_DEFAULT: constant, long, uV
              k_uv: variable, long, uV
              Ctrl+click to open data.json
 Ctrl+click:  the table of data.json opens at the quantity
```

* The rendered view (the read-only tab and the live preview) draws the formula as without the
  frames, then the frames over it (`docs/MARKDOWN.md`, The frames of the quantities); the source view draws them
  around the symbol's characters inside `$..$`.
* In the source, Ctrl+click on a framed symbol opens its quantity, on the rest of the formula
  *Edit Formula* (`EDIT-MD-25`).
* The place of a framed symbol is the first quantity of that `tex`; the longest symbol is
  framed, none inside another (`\bar{x}`, not its `x`, when both are described).
* Preferences > Text, *Text editors*: `Formalised quantities: [x] Frame in the Markdown view
  [x] Frame in the source` (both on by default); the frame color is a role of the color
  scheme (`quantity`: blue in White), set by its swatch. The rendered view, black on white in
  every scheme, takes the one of White.
* The exports (PDF, HTML) draw the formulas as written.
* One symbol names one quantity in a project; a symbol without a quantity is not framed (not
  every letter is a quantity: π, indices, function names).

**Checks** (F7 in a tab, Shift+F7 for the project; the Diagnostics tab with a File column; a
red outline on an element with findings):

| Where | Findings |
|---|---|
| architecture | an unknown element; a required parameter missing; a driven part without a driver on the platform; a driver's port not reaching exactly one numbered board pin; a pin used by two parts; a wire on I2C pins in use; the level rules; a board or a program of another platform |
| program | a component of a type the platform has not; an event nothing raises and no `events/` lists (`ok.CLICK` without `ok`, `TIMER_TICK_1S`); a constant that differs from the data (DATA-10), a bound variable missing or of another type (DATA-11); an instance or a setting that differs from the architecture, a timer of one side only (PROG-4); a wrong alias of an event (PROG-5) |
| `CYBERIADA.md` | the entries (see above) |
| `data.json` | the schema; the units; a representation out of its type over the range; a rounding over the uncertainty; one symbol for two quantities; a quantity's symbol missing from its ontology section; a symbol of the ontology without a quantity, a value it gives another |

**Batch**:

| Verb or option | Effect |
|---|---|
| `--dump-project` | the roles, the files, the kinds, the sync state of the opened file's project |
| `project open <dir>`, `project check`, `project sync [dry-run]` | the menu verbs |
| `project update-data [dry-run]`, `project add-quantity <symbol> ...` | Update Data... (DATA.md) |
| `project new <dir> [title="..."] [platform=<id>] [board=<type>] [without=<part>,...]` | New Project...; the parts are `architecture`, `program`, `data`, `ontology`, `git`, `gitignore` |
| `project architecture` | Architecture: the one that runs the active program, else its implicit view |
| `project create-architecture [<file>] [link=no]` | from the active program |
| `check` | F7 of an architecture, an automaton, a program or a data description tab |
| `--dump-platforms`, `--dump-context` | the platforms found; what the active program sees and uses |
| `insert-event <name>`, `new-alias <name> <event>`, `rename-alias`, `set-alias`, `delete-alias` | the Interface dock of a program |
| `--dump-quantities` | the quantities framed in the active Markdown tab and where |
| `project record --simulator <scenario>`, `project import-record <file>`, `project records`, `plot`, `--dump-record` | the records (DATA.md) |
| `new-element <type> <id> [x y]`, `new-part <board> <component>`, `new-part <board> <type> <id> [<pin>]`, `rename-element <id> <new id>`, `set-param <element> <name> <value>` | the architecture |
| `new-wire <element>.<port> <element>.<port>` | |
| `--element-path`, `--platform-path` | the search paths |

## Examples

The examples are written by hand, as the editor will write them; the element definitions are
the files of `elements/`.

**Module 1 of the physics course** (Arduino Uno; hsm-physics-course `projects/voltmeter/`):
two sockets, the divider 22 kΩ / 10 kΩ on A1, buttons on D2 and D3, the LCD on I2C 0x27. The
setup is the architecture above it (`setup-arch.graphml`): the instrument as a `system` with
the ports `usb`, `probe5`, `probe15`, `gnd`, the measured battery and the computer. Before, the program carried `DIV_X1000 3200` and `K_UV 4883` copied by hand
and the wiring lived in ASCII drawings; with a project:

```
 data: m = 3.2, measured, experiment 1.4                   --> constants DIV_X1000/ 3200L
 data: k = 4.883 mV, measured, experiment 1.2              --> constants K_UV_DEFAULT/ 4883L
 buttonA: button "Кнопка A", wired to D2                   --> buttonA  type/ button  pin/ 2
 in15: pin "Вход 15 В", on the divider, the net with A1     --> in15  type/ pin  pin/ 15
```

The project's `instrument.graphml` is the lesson 1.6 program after the sync: only the names of
`in5` and `in15` come from the architecture; the course test runs it on the scenario of 1.6.

The student keeps the formula (`to_mv()` with `k_uv`, `b_uv`): writing it is the lesson.

**The micro:bit variant**: another project of the same quantities; the sockets on P0 and P1
through 47 kΩ / 10 kΩ (`DIV_X1000/ 5700L`); the buttons and the matrix are built-ins of the
board, named by the platform, nothing to wire.

**hsm-box** (the repository root is the project): the architecture holds the keys `keyRed`,
`keyGreen`, `keyOk`, `keyLeft`, `keyRight` on D5-D9, the LEDs `ledRed`, `ledGreen` on D2 and
D4, the `display` and the `speaker` (D3, its amplifier powered by D10), joined by the `power`
and `ground` symbols; the program waits for `keyOk.DOWN`. The project HAL keeps only the
`speaker` driver. `data.json` gives `TIME_LIMIT_S/ 3300` (an `int`, no suffix).

What the examples showed:

* The sync writes only the parameters it computes; the other lines of an instance stay: the
  keys of the box keep the `stableMs/ 50` of the author.
* `activeHigh` follows the wiring: the keys of the box go to 5 V with a pull-down, those of the
  voltmeter to the ground. The sync takes it from there.
* A parameter whose value differs between the variants of a part is required, so it is
  stored even when it equals the usual value: the LCD `address`.
* Unknown hardware is a comment, never an invented value: the resistors of the box.
* The build line names the program relative to its project: `instrument.graphml <commit>`.

**The turtle** (HSM-ROS2): the controller runs `turtle-square.graphml` on the scenario level,
the robot API is hidden as a HAL, turtlesim with `turtle1` is the plant. A program waiting
for `RIGHT_OPEN_SPACE` gets a finding: the turtle has no scanner.

## Open questions

* The values that differ between the systems of one document (the calibration of two equal
  instruments).
* ROS topics and services on the canvas: after it is decided whether ROS stays behind the
  HAL API; several robots need namespaces and addressed events in the ROS stack first.
* The simulation: v1 inverts the static chain (1.5 V on a socket -> `@ANALOG 0 307`); plant
  models from the ontology formulas later.
* The `sqlite` and `cybersphere` stores of the records (DATA.md).

## Documents

| Document | Where | Contents |
|---|---|---|
| this document | `docs/PROJECT.md` | the vision, `CYBERIADA.md`, the interface |
| the architecture dialect | cyberiadaml-compat-tests `docs/ARCH-extension.md` | the format, a draft extension |
| the element library | `docs/ELEMENTS.md` | the element and board definitions, the search path |
| the data description | `docs/DATA.md` | `Cyberiada-Data-0.1`: quantities, code representations, records, stores, checks |
| the architecture mode and the project services | `docs/ARCH.md`, `EDITOR-SPEC.md` | the canvas, the tools, the properties, the services; `EDIT-PROJ`, `EDIT-ARCH`, `EDIT-DATA` |
| the platform side | hsm-to-c `docs/SPECIFICATION.md` | the `board` section, the part drivers, component instances, the `constants` component, the build line, the `monitor` session |

The element library and the data description are read by the editor only; they move to a
repository of their own when another tool needs them.
