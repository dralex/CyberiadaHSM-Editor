# The Element Library — Format

**Document version:** 0.14 (2026-12-28), the `photoresistor` element; 0.13 (2026-12-25), the capability `touch`; 0.12 (2026-12-21), the bus port kinds in the table of the kinds (stage 8h1); 0.11 (2026-12-21), the block diagram: the ports of a device on its block, the field `block`, the bus ports (stage 8h); 0.10 (2026-12-20), the elements of the circuit (stage 8e); 0.9 (2026-12-20), the hardware of a board added to a system, the ports on its pins (stage 8d); 0.8 (2026-12-18), the `alias` of a port: a second name drawn after its own
(`A4 / SDA`); 0.7 (2026-12-17), the pin on any of the ports a driver names, the supply
behind a resistor; 0.6 (2026-12-16), the field `series`: a resistor between a device and its pin;
0.5 (2026-12-15), the kind `system`, the `boundary` element and the port
kind `any`: an element described by another architecture; 0.4 (2026-12-14), the search path settled, the reading of a definition
and its findings, the symbols drawn, read by the editor (`ElementLibrary`, ARCH.md); 0.3
(2026-12-14), the first set written (`elements/`), the LCD address required; 0.2, the speaker
of hsm-box in the first set; 0.1 (2026-12-13), specified.

The element library describes the **hardware** an architecture is built from: boards, devices,
passive parts and the virtual elements of a drawing. It says what a part *is* (its ports, its
physical parameters, its look), never how a program drives it: the drivers are the
platform's (hsm-to-c `platform.json`, under the same type names). The architecture refers to a
definition by its id in `type/` (cyberiadaml-compat-tests `docs/ARCH-extension.md`); the
projects are described in [PROJECT.md](PROJECT.md).

```
 ELEMENT LIBRARY (this document)        ARCHITECTURE (.graphml)             PLATFORM (platform.json)
 button.json: ports 1, 2;  symbol       ok   type/ button   1 ── D7          driver "button": pin from
 arduino-uno-r3.json: pins with         uno  type/ arduino-uno-r3            port 1, events CLICK, LONG
   numbers and capabilities             R1   type/ resistor  R/ 22 kOhm      built-ins mapped from the
 resistor.json: R (Ohm, required)                                             board's internal hardware
        │  ports, kinds, parameters             │ checks (ARCH-9..14)              │ drivers
        └──────────────────────────────► the editor: canvas, Properties, checks ◄──┘
```

The library is read by the editor only; it moves to a repository of its own when another tool
needs it, so this document stands alone.

## Files and the search path

```
elements/                       system:  share/cyberiada-pro/elements (beside the plugins)
  resistor.json  button.json    user:    the editor's data folder, elements/
  arduino-uno-r3.json  ...      project: <project root>/elements
  symbols/resistor.svg  ...     the circuit symbol of an element
  i18n/ru.json                  the translations of the texts of this folder
```

* One file per element, named by its id: `<id>.json`, UTF-8 JSON.
* The search path:

  ```
  project   <project root>/elements       always first: the project was drawn with them
  ─ --element-path <dir> [...]            when given, alone: it replaces the rest (as --plugin-path)
  ─ otherwise:  CYBERIADA_ELEMENT_PATH    the folders of the variable (`:`, `;` on Windows)
                user                      <the editor's data folder>/elements (CYBERIADA_PRO_DATA_HOME)
                system                    share/cyberiada-pro/elements beside the program
  ```

  The project root is the folder of the nearest `CYBERIADA.md` up from the document, not above
  its work tree (PROJECT.md). The first definition of an id wins; a later one is shadowed, so a
  project or a user file overrides a system one. The Properties of an element show the file
  its definition comes from.
* The texts (titles, descriptions) are written in English; `i18n/<lang>.json` of the same
  folder maps them to the interface language (`{"Resistor": "Резистор"}`).

## The element

```json
{"format": "Cyberiada-Element-0.1", "element": "resistor", "kind": "passive",
 "title": "Resistor", "description": "A fixed resistor", "symbol": "symbols/resistor.svg",
 "ports": {"1": {"kind": "pin", "side": "left"}, "2": {"kind": "pin", "side": "right"}},
 "series": ["1", "2"],
 "parameters": {"R": {"unit": "Ohm", "required": true, "show": true, "title": "Resistance"},
                "tolerance": {"unit": "%", "default": 5, "title": "Tolerance"}}}
```

| Field | Value |
|---|---|
| `format` | `Cyberiada-Element-0.1` (required) |
| `element` | the id: the file name without `.json`, no spaces (`lcd1602-i2c`); the `type/` of the architecture and the driver name of the platform (required) |
| `kind` | `board`, `device`, `passive`, `virtual` or `system` (required) |
| `title`, `description` | the texts shown in the tools and the Properties |
| `symbol` | an SVG relative to the file, drawn inside the block and used as the tool icon |
| `ports` | the ports by name (required, may be empty; a `system` has none) |
| `series` | a `passive` part: the two `pin` ports the signal passes between (a resistor) |
| `parameters` | the physical parameters by name |
| `headers`, `internal` | a board's pin layout and internal hardware |

The ports, the parameters and the internal hardware keep the order of the file: it orders the
ports on a side, the rows of the Properties and the inner blocks of a board.

The kinds:

| Kind | Meaning | In a program |
|---|---|---|
| `board` | runs programs (`run/`): Arduino Uno, micro:bit, a ROS node | its built-ins (the platform maps its internal hardware) |
| `device` | expects a driver of the platform: a button, an LED, an LCD | an instance of a component (`ok.CLICK`); no driver on the platform is a finding (ARCH-11) |
| `passive` | never driven: a resistor, a socket, a battery, a computer | nothing |
| `virtual` | no hardware, a part of the drawing: the named `pin`, `power`, `ground`, `boundary` | the named `pin` is an instance; `power` and `ground` join nets |
| `system` | a system described by another architecture (`architecture/`); its ports are the boundary ports of that document, so its definition has none | nothing: its programs are in its own architecture |

**The circuit.** The `passive` elements whose ports are all `pin`, `power` or `ground` (a resistor, a
potentiometer, a socket, a battery), `power` and `ground` are the circuit: a block diagram has none of
them (ARCH.md, The block diagram and the circuit). A computer (`usb`) is none of it. The kind and the ports tell
this, there is no field; a logic part with a program of its own needs a kind of its own later.

## Ports

| Field | Value |
|---|---|
| `kind` | one of the port kinds below (required) |
| `side` | the default side on the block: `left`, `right`, `top`, `bottom`; the user may move a port along the border |
| `title` | a text for the Properties (`"Serial data"`) |
| `alias` | a second name drawn after the port's own (`A4 / SDA`), in the tooltip and the Properties too; the files, the wires, the checks and the programs name the port by its key |
| `voltage` | a `power` port: its voltage (`"5 V"`) |
| `number`, `capabilities` | a board pin: the number programs use and what it can do |
| `requires` | a device port: the capability the board pin in its net must have |
| `shared` | a device port of a bus: several devices may put it on one net |
| `block` | `true`: a port without `requires` that the block of a block diagram shows too (the `VCC` of the speaker, which a board pin may switch) |

The port kinds and what may be wired to what (ARCH-10):

| Kind | Meaning | Wires to |
|---|---|---|
| `pin` | an electrical terminal | `pin`, `power`, `ground` |
| `power` | a supply terminal | `pin`; `power` of the same voltage |
| `ground` | ground | `pin`, `ground` |
| `usb` | a USB connector, a data link | `usb` |
| `serial` | a UART connector, a data link | `serial` |
| `any` | a boundary port: it takes the kind of its net | every kind |
| `i2c`, `spi`, `uart` | a bus port of a block diagram (Presentation), made of the ports of a bus, never in a file of the library | the same kind |

The capabilities of a board pin: `digital`, `analog`, `pwm`, `touch`, `interrupt`, `i2c-sda`, `i2c-scl`,
`spi-mosi`, `spi-miso`, `spi-sck`, `uart-rx`, `uart-tx`. A device port's `requires` names one
of them; the check (ARCH-12) finds a servo on a pin without `pwm` or an LCD off the I2C pins. A
board pin is used by one device port at most (ARCH-13), except the `shared` ports of a bus.

**Parts in series.** The pin of a device port is the board pin of its net. When the net has none,
it is looked for behind the parts with `series`, so an LED may have its resistor on either side:

```
 D2 ───────────► anode  LED  cathode ──[ R1 ]── GND      the pin in the net of the port
 D2 ──[ R1 ]───► anode  LED  cathode ────────── GND      the pin behind R1
 D8 ──[ R8 ]── 5V ──[ R7 ]── anode                       no pin: a supply net is never passed
 5V ──[ R1 ]── anode  LED  cathode ──────────── D2       the pin on the cathode, the anode on 5V behind R1
```

* A driver may take its pin on several ports (an LED: the anode or the cathode). The supply a port
  is on is found in the same way; the two tell the driver its active level (ARCH.md).

* A net with board pins ends the search; several pins found are an error (ARCH-12).
* The named `pin` labels its own net, so nothing is passed for it. A potentiometer, a socket and
  a battery have no `series`: they make a voltage, they do not pass one.

## Parameters

| Field | Value |
|---|---|
| `unit` | the unit of a numeric parameter, from the list of ARCH-extension 4.2 (`Ohm`, `V`, `%`, ...) |
| `default` | the value when the architecture does not set one |
| `required` | the architecture must set it (ARCH-9) |
| `choices` | the allowed values (`["0x27", "0x3F"]`) |
| `min`, `max` | the range of a numeric value, in the unit |
| `show` | drawn on the block (`R1 22 kOhm`); the others are in the Properties only |
| `title`, `description` | the texts of the Properties |

A parameter of a device that its driver needs (the LCD `address`) has the same name in the
driver; the platform takes the value from the element (ARCH-extension 4.5).

## Boards

```json
{"format": "Cyberiada-Element-0.1", "element": "arduino-uno-r3", "kind": "board",
 "title": "Arduino Uno R3",
 "headers": [{"name": "digital", "side": "top",    "pins": ["D0", "D1", "...", "D13"]},
             {"name": "analog",  "side": "bottom", "pins": ["A0", "...", "A5"]},
             {"name": "power",   "side": "bottom", "pins": ["IOREF", "RESET", "3V3", "5V", "GND", "VIN"]},
             {"name": "usb",     "side": "left",   "pins": ["USB"]}],
 "ports": {"D0":  {"kind": "pin", "number": 0,  "capabilities": ["digital", "uart-rx"]},
           "D2":  {"kind": "pin", "number": 2,  "capabilities": ["digital", "interrupt"]},
           "D3":  {"kind": "pin", "number": 3,  "capabilities": ["digital", "interrupt", "pwm"]},
           "A1":  {"kind": "pin", "number": 15, "capabilities": ["digital", "analog"]},
           "A4":  {"kind": "pin", "number": 18, "alias": "SDA", "capabilities": ["digital", "analog", "i2c-sda"]},
           "5V":  {"kind": "power", "voltage": "5 V"}, "GND": {"kind": "ground"},
           "USB": {"kind": "usb"}, "...": "..."},
 "internal": {"led13":     {"title": "LED", "element": "led", "ports": ["D13"]},
              "usbSerial": {"title": "USB serial", "ports": ["D0", "D1", "USB"]},
              "adc":       {"title": "ADC", "parameters": {"bits": 10}}}}
```

```
 ┌──────────────────────────── uno · Arduino Uno R3 ─────────────────────────────┐
 │   D0  D1  D2  D3  D4  D5  D6  D7  D8  D9  D10 D11 D12 D13                      │
 ●USB  [LED D13]  [USB serial]  [ADC 10 bit]      ▣ run instrument.graphml         │
 │   A0  A1  A2  A3  A4  A5      IOREF RESET 3V3 5V GND VIN                       │
 └──────────────────────────────────────────────────────────────────────────────┘
   unused pins dimmed; View > Compact pins hides them
```

* `headers` orders the pins on the sides of the block; a pin outside every header is not
  drawn. The editor draws a logical view, not a photo of the board.
* `alias` is the other marking of a pin on the board: the Uno's A4 and A5 are its I2C pins SDA
  and SCL, drawn `A4 / SDA`. The shipped boards give it to their I2C pins alone, so the headers
  stay readable; it is a marking, not translated.
* `number` is the pin number the programs use (Arduino: `A1` is 15). A platform whose HAL
  numbers the pins otherwise overrides the numbers in its `board` section.
* `internal` is the hardware on the board (an LED, a USB serial bridge, an ADC, the buttons
  and the matrix of a micro:bit), drawn as small blocks inside; `ports` names the pins it
  occupies. The platform maps it to its built-ins (`usbSerial` to `serial`). A mapped block is gray until
  the system uses it (ARCH.md, The components of a board); then its pins are taken (ARCH-13).
* `capabilities` tell the uses of a pin offered by New Port: `digital`, `analog`, `pwm`, `touch`.

## Virtual elements

| Element | Ports | Parameters | Meaning |
|---|---|---|---|
| `pin` | `1` (`pin`) | | names a board pin with no device on it (`in15`); an instance of the platform's generic `pin` driver; a port on the pin itself does the same with its use told (ARCH.md, The components of a board) |
| `power` | `1` (`power`) | `voltage` (required) | a supply symbol: every `power` of one voltage is one net with the board's power pins of that voltage |
| `ground` | `1` (`ground`) | | a ground symbol: every `ground` is one net with the board's `GND` pins |
| `boundary` | `1` (`any`) | | a port of the whole architecture: its id is the name of the port on the `system` element that refers to this document |

## Presentation

* Every element is a block: its id and title on top, the `show` parameters, the ports on the
  border. A board draws its headers and internal hardware; a device or a passive part draws
  its `symbol` inside; `power` and `ground` are drawn as their symbols only.
* The symbols are drawn for the project in the style of GOST 2.7xx and IEC 60617, under the
  editor's licence; one SVG serves the block (scaled) and the tool icon.
* A symbol is an SVG of the view box `0 0 24 24`: black strokes of width 1, no fill but the
  solid marks (an arrowhead, a plate), no text.

  ```
     0                       24     the resistor: ports 1 (left) and 2 (right)
     ┌───────────────────────┐
     │      ┌─────────┐      │      a part with one port on a side draws the terminal of
   1 ├──────┤         ├──────┤ 2   that port to the middle of the side; the block joins it
     │      └─────────┘      │      to the port on its border by a straight line
     └───────────────────────┘
  ```

  A module, with several ports on a side or a data port (the LCD, the speaker, the computer),
  is a glyph without terminals: its ports are on the border of the block only.
* A port's position is stored by the architecture only when the user moves it
  (ARCH-extension 5.1); otherwise it comes from `side` and the order of the ports.

**In a block diagram** (`scheme/ block`, ARCH-extension 3.4) a device is a square of its symbol, and
a board shows what the programs use of it:

```
 ┌ lamp ──┐   ┌ display ─┐       ┌ uno · Arduino Uno R3 ──────────────────────────┐
 │        │   │          │       │ D2 D3 D4 D5 ... D13       [LED D13] [USB serial] │
 │   ◉    ●   │    ▤     ●       │ ▣ run box.graphml                                ● I2C
 │        │   │          │       │ A0 A1 A2 A3 A4 A5                                │
 └────────┘   └──────────┘       └──────────────────────────────────────────────────┘
  Лампа        address 0x27        the numbered pins and the bus ports, no supply pins
```

* The ports of a device's block are its ports with `requires` or `block`, in the order of the file,
  the ports of one bus as one port named by the bus:

  | Bus port | The ports of the capabilities |
  |---|---|
  | `I2C` | `i2c-sda`, `i2c-scl` |
  | `SPI` | `spi-mosi`, `spi-miso`, `spi-sck` |
  | `UART` | `uart-rx`, `uart-tx` |

  A device has a bus port when its ports require every capability of the bus (the LCD: `SDA`,
  `SCL`), a board when its pins have them (the Uno: `A4`, `A5`). The bus port is on the side of its
  first port; of a board, after the pins of that header.
* The block is the title band with the id and the symbol under it; the title and the `show`
  parameters are under the block. The fit is that of every block (ARCH.md).
* A board draws its numbered pins and its bus ports; its supply pins (`5V`, `GND`) are of the
  circuit.

## Changes of a definition

The architecture refers to a definition by its id, without a version. A changed definition
shows as findings: a port or a parameter of the architecture missing from the definition, a
required parameter not set, a value out of its choices (ARCH-9). Renaming a port or an id is a
breaking change of the library.

## The first set

| Id | Kind | Ports | Parameters |
|---|---|---|---|
| `arduino-uno-r3` | board | D0-D13, A0-A5, power, USB | |
| `bbc-microbit-v1` | board | P0-P20 of the edge connector, 3V, GND, USB; internal buttons A and B, the 5x5 matrix, the accelerometer, the compass, the radio | |
| `button` | device | 1, 2 | |
| `led` | device | anode, cathode | `color` |
| `lcd1602-i2c` | device | VCC, GND, SDA (`i2c-sda`, shared), SCL (`i2c-scl`, shared) | `address` (0x27, 0x3F), required: it depends on the adapter chip |
| `speaker` | device | IN (`digital`: a square wave), VCC (`power`: a board pin may switch it), GND | |
| `resistor` | passive | 1, 2 (`series`) | `R`, `tolerance` |
| `potentiometer` | passive | 1, W, 2 | `R` |
| `photoresistor` | passive | 1, 2 (`series`) | `R_light` (at 10 lx), `R_dark`; neither is required: a threshold is calibrated by the readings themselves |
| `socket` | passive | + | `U_max` |
| `battery` | passive | +, - | `U` |
| `pc` | passive | USB | |
| `pin` | virtual | 1 | |
| `power` | virtual | 1 | `voltage` |
| `ground` | virtual | 1 | |
| `boundary` | virtual | 1 (`any`) | |
| `system` | system | those of its architecture | |

It covers module 1 of the physics course (both boards), hsm-box and the Arduino and micro:bit
examples of [PROJECT.md](PROJECT.md). The definitions are the files of `elements/` in this
repository with `i18n/ru.json` and `symbols/`: every element but the boards has a symbol.

## Reading a definition

A definition is read whole when its id is first used. A broken file is reported, never
repaired; the findings show in the Properties of its elements and in the checks.

| Rule | Severity | When | The definition |
|---|---|---|---|
| `element-json` | error | not a JSON object (the line and the column) | not read: its id is an unknown type (ARCH-9) |
| `element-format` | error | `format` is missing or another | not read |
| `element-id` | error | `element` is missing or not the file name | not read |
| `element-kind` | error | `kind` is not one of the five | not read |
| `element-ports` | error | `ports` is missing (but of a `system`, which has none) or not an object | not read |
| `element-value` | error | a field of the wrong JSON type | the field left out |
| `element-field` | warning | an unknown field, `headers`/`internal` outside a board or `series` outside a passive part | the field left out |
| `element-series` | error | `series` is not two different ports of the kind `pin` | the field left out |
| `element-port-kind` | error | a port kind not of the table | the port left out |
| `element-side` | warning | a side not of the four | the side of the order |
| `element-capability` | error | a capability or a `requires` not of the list | the name left out |
| `element-number` | error | a pin `number` not a non-negative integer | the number left out |
| `element-unit` | warning | a unit not of ARCH-extension 4.2 (a base unit with an SI prefix or none) | kept |
| `element-default` | error | a `default` out of the `choices` or of `min`..`max` | the default left out |
| `element-header` | error | a header pin that is not a port, or a pin in two headers | the pin left out |
| `element-internal` | error | a port of the internal hardware that is not a port | the port left out |
| `element-symbol` | warning | the `symbol` file is missing or not an SVG | drawn without a symbol |
| `element-i18n` | warning | `i18n/<lang>.json` is not an object of strings | the texts of its folder untranslated |

A port of a device, a passive part or a virtual element without a `side` takes the sides in
turn, left, right, top, bottom, by its place in the file; a board places its pins by its
headers.

## Open questions

* The power ports of a device left unwired: findings, or joined to the net of their voltage
  as the hidden power pins of circuit tools.
* Elements of other platforms: ROS nodes, robots, simulators (after the turtle examples).
* A library manifest (an id, a version, an author) when libraries are shared as units.
