# Cyberiada Projects in the Editor — Architecture

**Document version:** 0.2 (2026-12-13), the architecture format decided (`set/`, `run/`, the
implicit root, the junction, its own `gFormat`); 0.1, the vision: specified, not implemented.
The formats are detailed in their own documents (see Documents); the requirements will be
`EDIT-PROJ-n` and `EDIT-ARCH-n` in `EDITOR-SPEC.md`.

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
   +--------------+-------------+-------------+-----------------------+----------------------+
   v              v                           v                       v                      v
 ONTOLOGY .md   ARCHITECTURE .graphml       PROGRAMS .graphml       DATA data.json          JOURNAL .md
 concepts,      gFormat ...Architecture-1.0 state machines          quantity registry
 laws, TeX      platform/ -> its HAL        the author's variables  code representations
 quantities     elements, ports, wires      and formulas            variable bindings
                board pins, internal parts  CGML_COMPONENT <hal>    (logging, plots: later)
                bindings set/ comp.param    CGML_COMPONENT
                run/ -> programs              constants
                levels (optional)
                      |  Sync Configuration... (explicit, reviewed): HAL values + constants -> programs
                      v
              the platform tool (hsm-to-c) reads only the diagram -> cyb_config.h -> build, flash, run
  program first: the implicit architecture (the platform board + the component values) -> Create
```

## The screens

| Role | File | Tab mode | Holds |
|---|---|---|---|
| (overview) | `CYBERIADA.md` | Markdown | the title, the purpose, the links by role; informal |
| `ontology` | `.md` | Markdown | the concepts, the laws, the formulas; quantities as TeX inlines (`$k$`, `$R_1$`) |
| `architecture` | `.graphml`, `gFormat` `Cyberiada-GraphML-Architecture-1.0` | Architecture (new) | the construction: elements, ports, wires, parameters, bindings, allocation |
| `program` | `.graphml` | HSM or FA | the state machines |
| `data` | `.json` | JSON (a table view later) | the quantities formally, their representations in code |
| `journal` | `.md` | Markdown | the lab journal or the project log |

The data screen (logging, storage, plots) is a later design; its quantity registry comes now,
because the architecture and the sync need it.

## CYBERIADA.md

* The name is exactly `CYBERIADA.md`, UTF-8, the Markdown of the editor (md4c).
* It marks the folder it is in as a project; a file belongs to the nearest `CYBERIADA.md` up
  its path inside the work tree. Nested projects are allowed (a course repository holding
  several instruments).
* A **project entry** is a link whose title is a role: `[text](path "role")`. The roles are
  fixed English words: `architecture`, `program`, `ontology`, `data`, `journal`. A link
  without a title is an ordinary link.
* The target is a relative path inside the work tree; the role fixes its kind (the table
  above). The link text is the entry's title; the rest of its list item is its description.
* One `architecture` per project; the other roles take any number.
* The editor reads the entries without interpretation of the prose: md4c gives the link,
  its title and its item.

```markdown
# Вольтметр-регистратор

Прибор модуля 1: 0–5 В напрямую, 0–16 В через делитель, серии, запись, калибровка.

* [Измерение напряжения АЦП](docs/ontology.md "ontology") – $U = k N + b$, делитель
* [Прибор на Arduino Uno](instrument-arch.graphml "architecture") – гнезда, делитель, LCD
* [Программа прибора](instrument.graphml "program") – измерение, серия, калибровка
* [Величины](data.json "data") – k, b, R1, R2, U, N и их представления в коде
* [Лабораторный журнал](journal.md "journal")
```

Findings (Check): an unknown role, a missing target, a target of another kind, a path
outside the work tree, a second `architecture`.

## The architecture

A construction the user builds from elements: what is deployed and connected (a board, a ROS
node, a device, a robot, a simulator). A library compiled into a program is not an element:
the Arduino HAL stays hidden and comes from the chosen platform.

* **One platform per architecture** (`platform/` of its meta); a later hierarchy combines
  architectures of different platforms.
* **Elements** are blocks; an electrical part shows its circuit symbol inside the block. The
  key parameters are shown, all of them are in the properties.
* **Ports** sit on the block border (as entry and exit points); a **board** shows all its pins
  grouped by header (the unused dimmed), its internal components and the chip of the program it
  executes (`run/`).
* **Wires** are orthogonal, with junctions, power and ground symbols, data links dashed;
  comments and comment links as on a state machine.
* **Bindings** say what an element is for the program (which HAL parameter or program
  constant it sets), written in the architecture (the HAL description is not extended). A wire
  says where a part is; only a binding says that this button is `buttons.pinA`. A port binding
  `set/ buttons.pinA` takes the number of the board pin (its own, or the one in the port's
  net); an element binding `set/ lcd.address = self.address` takes the element's parameter or
  a literal. The bound ports carry tags (View > Bindings).
* **Levels** are optional bands: planning, scenario, reaction by default (E. Gat, the three
  layer architecture), user-defined ones allowed. Connections go between adjacent levels:
  goals, activation and parameters down, events up; each level documents its time scale.

The document is a graph in the dialect `Cyberiada-GraphML-Architecture-1.0` of CyberiadaML
(a draft, cyberiadaml-compat-tests `docs/ARCH-extension.md`; a standard of its own later, as
PNST 1044 covers the state machines only). Its own `gFormat` keeps the readers of state
machines from opening it:

| Concept | GraphML | As in CyberiadaML |
|---|---|---|
| the document | `gFormat` `Cyberiada-GraphML-Architecture-1.0`; one unmarked root graph; `CGML_META` with `name/`, `platform/` | the meta |
| element | `node`: `dName` the instance, `dData` `type/ resistor`, `R/ 22 kOhm`, `set/`, `run/` | a state; the body as of `CGML_COMPONENT` |
| port | `node` with `dVertex` `port` in the element's subgraph; only the used ones | entry and exit points |
| junction | `node` with `dVertex` `junction`, a point joining wires into a net | (none: point-based, like a choice) |
| wire, data link | `edge` between ports or junctions, the kind from the ports, `label/` | a transition |
| comment, link | `dNote` node, `edge` with `dPivot`/`dChunk` | the same |
| level | `node` with `level/ scenario`, `time/ 10 ms`, its elements in its subgraph | a composite state |

No `CGML_COMPONENT` is used in the architecture; the programs keep theirs as the target of the
sync. Elements and components are linked by bindings, not one to one: five buttons set one
`buttons` component.

## The catalogue

* The **element library**: JSON definitions on a search path (the system, the user, the
  project `elements/`; `--element-path`, `CYBERIADA_ELEMENT_PATH`). The external elements
  (resistor, button, LED, LCD, socket, battery) are shared by all boards.
* A **board** is an element with its pins (their numbers, `D2 -> 2`, `A1 -> 15`, and
  capabilities: digital, analog, PWM, I2C) and its internal components (Uno: the D13 LED,
  the USB serial, the ADC; micro:bit: buttons A and B, the 5x5 matrix, the accelerometer, the
  compass, the radio).
* A **platform description** names its board and binds the internal components to its HAL
  modules: hsm-to-c `platform.json` gets a `board` section; it overrides the pin numbers only
  if its HAL numbers them differently. The events of the HAL components are the platform's
  too; the link of a pin parameter to its events (`pinA -> BUTTON_A`) is to be described there.

## The values and the sync

`data.json` (`cyberiada-data/0.1`) is the quantity registry: the TeX symbol, the unit, the
kind (given, measured, derived, method, observed), the value with its source, the formula or
the architecture parameter it comes `from`, the ontology anchor, the storage (`build` or
`persistent`); and the code representations of the quantities.

```
 constants go in (build time)                          variables come out (run time)
 architecture R1, R2 --+                               the author declares them in the program:
 data k = 4.883 mV ----+-> representation ----------> long k_uv = K_UV_DEFAULT;
                       |   (C type, unit, scale)       the registry binds them to quantities
                       v                               for logging, traces, simulation
   CGML_COMPONENT constants  K_UV_DEFAULT/ 4883L  DIV_X1000/ 3200L  PIN_IN_15V/ 1
   CGML_COMPONENT buttons    pinA/ 2  pinB/ 3        (bindings of the architecture)
```

* **Sync Configuration...** writes the bound HAL values and the constants into the programs:
  a review table first, then one undo step per program; the program tab opens, unsaved.
* A calibration parameter is a synced default constant plus the author's variable (the
  program may change k until a restart; a persistent storage replaces the initializer later).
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
  Overview  Architecture  Data Description  Programs >
  -
  Create Architecture...             from the implicit view of the active program
  Sync Configuration...  Ctrl+Shift+Y
  Check Project          Shift+F7    every project check -> Diagnostics
```

The **Project dock** (right, above Repository; shown while the active tab's file is in a
project) lists the entries by role with markers: out of sync, missing, findings.

```
+ Project ----------------------------------------+
| Вольтметр-регистратор              CYBERIADA.md |
| v Ontology      Измерение напряжения АЦП        |
| v Architecture  Прибор на Arduino Uno           |
| v Programs      Программа прибора  ! out of sync|
| v Data          Величины                        |
| v Journal       Лабораторный журнал             |
+-------------------------------------------------+
```

The **architecture tab** (mode Architecture, marker `[arch]`): the left toolbar holds Select,
Pan, Zoom, Wire, the board, the frequent elements and More... (the rest of the library); the
Properties dock shows an element's parameters (typed by its definition), its ports with
their nets and its bindings; the canvas background shows the configuration table (every HAL
parameter, its value and the element setting it, or the default).

```
+ instrument-arch.graphml [arch] -------------------------------------+ Properties --------+
|Select| Гнездо 5 В  o------------------------+                        | R1 . resistor     |
|Pan   | Гнездо 15 В o--[ R1 22 кОм ]--+------+--+                     | R      [22][kOhm] |
|Zoom  |                          [ R2 10 кОм ]  |                     | Ports 1 -> 15 В   |
|Wire  |                               |  +------A0--A1--D2--D3--+   |       2 -> A1     |
|Board |                               =  | Uno . Arduino Uno R3  |   | Sets  -   [Bind]  |
|R LED |                                  | [runs instrument]     |   |                   |
|More  |                                  +-----------------------+   |                   |
+-------------------------------------------------------------------+-------------------+
```

For a program without an architecture, Project > Architecture opens the **implicit view**:
read-only, the platform's board and the component values of the program, no wires;
**Create Architecture...** turns it into a document, and the found values become the
suggested wires of the bindings.

**Checks** (F7 in a tab, Shift+F7 for the project; the Diagnostics tab with a File column; a
red outline on an element with findings):

| Where | Findings |
|---|---|
| architecture | an unknown element; a required parameter missing; a pin in two nets; a bound pin without a number; a wire on I2C pins in use; an unbound HAL parameter (the default is used); the level rules; an event of the program no element raises |
| program | a synced value differs from the architecture or the data; a bound variable missing or of another type |
| `CYBERIADA.md` | the entries (see above) |
| `data.json` | the schema; the units; an overflow (`k_uv * N_max`); a rounding over the error budget |

**Batch**:

| Verb or option | Effect |
|---|---|
| `--dump-project` | the roles, the files, the kinds, the sync state of the opened file's project |
| `project open <dir>`, `project check`, `project sync [dry-run]` | the menu verbs |
| `project create-architecture [file]` | from the active program |
| `new-element <type> <name> [x y]`, `set-param <element> <name> <value>` | the architecture |
| `new-wire <element>.<port> <element>.<port>`, `bind <element>[.<port>] <comp>.<param> = <source>`, `unbind` | |
| `--element-path`, `--platform-path` | the search paths |

## Examples

**Module 1 of the physics course** (Arduino Uno): two sockets, the divider 22 kΩ / 10 kΩ on
A1, buttons on D2 and D3, the LCD on I2C 0x27. Before, the program carried `DIV_X1000 3200`
and `K_UV 4883` copied by hand and the wiring lived in ASCII drawings; with a project:

```
 R1 R/ 22 kOhm, R2 R/ 10 kOhm --> data: m = (R1 + R2) / R2 --> constants DIV_X1000/ 3200L
 data: k = 4.883 mV, measured, data/cal-2026-12-10.csv     --> constants K_UV_DEFAULT/ 4883L
 Кнопка A set/ buttons.pinA, wired to D2                    --> buttons pinA/ 2
 Uno.A1   set/ constants.PIN_IN_15V                         --> constants PIN_IN_15V/ 15
```

The student keeps the formula (`to_mv()` with `k_uv`, `b_uv`): writing it is the lesson.

**The micro:bit variant**: another project of the same quantities; the sockets on P0 and P1
through 47 kΩ / 10 kΩ (`DIV_X1000/ 5700L`); the buttons and the matrix are internal, bound by
the platform, nothing to wire.

**hsm-box** (program first): its diagram already sets `light`, `buttons`, `display`,
`audio` by `CGML_COMPONENT`; the implicit view shows the Uno and these values; Create
Architecture lets the user place five buttons, two LEDs, the LCD and the player, and binding
`buttons.pinRed` offers the wire to D5.

**The turtle** (HSM-ROS2): the controller runs `turtle-square.graphml` on the scenario level,
the robot API is hidden as a HAL, turtlesim with `turtle1` is the plant. A program waiting
for `RIGHT_OPEN_SPACE` gets a finding: the turtle has no scanner.

## Open questions

* The levels against the composition (several robots, mixed platforms): decided on a real
  multi-unit example.
* ROS topics and services on the canvas: after it is decided whether ROS stays behind the
  HAL API; several robots need namespaces and addressed events in the ROS stack first.
* The simulation: v1 inverts the static chain (1.5 V on a socket -> `@ANALOG 0 307`); plant
  models from the ontology formulas later.
* The data screen: logging, storage, plots, the table view of `data.json`.

## Documents

| Document | Where | Contents |
|---|---|---|
| this document | `docs/PROJECT.md` | the vision, `CYBERIADA.md`, the interface |
| the architecture dialect | cyberiadaml-compat-tests `docs/ARCH-extension.md` | the format, a draft extension |
| the element library | `docs/ELEMENTS.md` | the element and board definitions, the search path |
| the data description | `docs/DATA.md` | `cyberiada-data`: quantities, representations, bindings |
| the architecture mode | `docs/ARCH.md`, `EDITOR-SPEC.md` | the canvas, the tools, the properties; `EDIT-PROJ`, `EDIT-ARCH` |
| the platform side | hsm-to-c `docs/SPECIFICATION.md` | the `board` section, the `constants` component |

The element library and the data description are read by the editor only; they move to a
repository of their own when another tool needs them.
