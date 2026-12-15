# The Data Description and the Records — Format

**Document version:** 0.2 (2026-12-15), `from` in a project of several architectures; 0.1
(2026-12-13), the records and the stores; specified, not implemented.

The data description (`data.json`, the `data` role of `CYBERIADA.md`) is the registry of the
**quantities** of a project and of their **representations in code**. It holds facts: the
values, their units, sources and accuracy. The laws and the formulas stay in the ontology;
the programs compute what is derived. The **records** keep the measurements taken with the
project, each bound to the revision of the model it was taken with, so that it can be
interpreted later (PNST 982-2024, 7.5, the cybersphere). The projects are described in
[PROJECT.md](PROJECT.md), the architecture in cyberiadaml-compat-tests
`docs/ARCH-extension.md`.

```
 ONTOLOGY (.md)               DATA (data.json)                      PROGRAMS (.graphml)
 $U = k N + b$  ◄── tex ───── quantities                            constants go in (build time):
 the laws, the formulas        k  4.883 mV ± 0.005, measured ──┐     CGML_COMPONENT constants
                               m  3.2, measured (exp. 1.4)  ───┤ sync  K_UV_DEFAULT/ 4883L
 ARCHITECTURE (.graphml)       R1 ◄── from R1.R ───────────────┤ ───►  DIV_X1000/ 3200L
 R1  type/ resistor            N  observed, 0..1023            │
     R/ 22 kOhm                U  derived (the program)        │     variables come out (run time):
                              code                             │     long k_uv = K_UV_DEFAULT;
                               K_UV_DEFAULT  constant long µV ─┘     int n;  long u_mv;
                               k_uv, n, u_mv variables ◄── checked: declared, of that type
```

The records are kept by a store driver: local CSV files in this version, a local sqlite
database and the cybersphere service later. The visualisation of the records (below) and a
table view of the data description are later designs.

## The file

```json
{"format": "Cyberiada-Data-0.1",
 "quantities": {"k": {"tex": "k", "unit": "mV", "kind": "measured", "value": 4.883, "...": "..."}},
 "code": {"K_UV_DEFAULT": {"quantity": "k", "role": "constant", "type": "long", "unit": "uV"}},
 "stores": {"local": {"driver": "csv", "path": "data"}}}
```

* UTF-8 JSON, linked in `CYBERIADA.md` with the role `data`; a project may have several. The
  quantity ids, the TeX symbols and the code names are unique in the project.
* The texts (`title`, `source`) are in the language of the project; they are not translated.
* The paths (`source`, `ontology`, a store's `path`) are relative to the file.
* Edited as text in a JSON tab with its check (F7); a table view comes with the data screen.

## Quantities

| Field | Value |
|---|---|
| the key | the quantity id: a formal name (`k`, `R1`, `U_in`), the reference of the code entries |
| `tex` | the symbol as the ontology writes it (`k`, `R_1`, `\alpha`); required, the frame of the Markdown views (PROJECT.md) |
| `title` | a short description (`Цена отсчета АЦП`) |
| `unit` | the unit: ARCH-extension 4.2 (`mV`, `kOhm`, `ms`, `%`) or `1` for a dimensionless quantity; required |
| `kind` | where the value comes from, below; required |
| `value` | a JSON number in `unit` |
| `uncertainty` | the absolute uncertainty in `unit` (the rounding check) |
| `range` | `[min, max]` in `unit`: the values the quantity takes (the overflow check) |
| `source` | where the value comes from: a record (`record:<id>`, below), a file, a datasheet, an experiment |
| `from` | `[<architecture file>#]<element>.<parameter>`: the value is taken from the architecture, below |
| `ontology` | `<file>#<anchor>`: the ontology section that introduces the quantity |
| `storage` | `build` (default) or `persistent`: a value kept on the device (reserved, below) |

The kinds:

| Kind | Meaning | Value | In code |
|---|---|---|---|
| `given` | set by the design or a datasheet | `value`, or `from` an architecture parameter | constants, variables |
| `measured` | found by an experiment (a calibration) | `value` and `source`; `uncertainty` | constants, variables |
| `method` | a constant of the protocol: a period, a count | `value` | constants, variables |
| `observed` | read at run time: the reading of a sensor, the time | none; `range` | variables |
| `derived` | computed by the programs from other quantities; the law is in the ontology | none; `range` | variables |

* No formulas: a derived quantity has no stored value. A program computes it at run time
  (`U` from `N`) or once from the synced inputs; the C compiler folds a constant expression:

  ```
  "R1": {"tex": "R_1", "unit": "kOhm", "kind": "given", "from": "R1.R"}
  "R1_OHM": {"quantity": "R1", "role": "constant", "type": "long", "unit": "Ohm"}
  CGML_COMPONENT constants   R1_OHM/ 22000L   R2_OHM/ 10000L                  (the sync)
  const long div_x1000 = (R1_OHM + R2_OHM) * 1000L / R2_OHM;                 (the author)
  ```

* `from` converts the architecture value into `unit` (`22 kOhm` is `22000` in `Ohm`); a
  `given` quantity with `from` has no `value`.
* The short form `R1.R` names the element of the only project architecture that has an `R1`,
  whichever it is: a setup and the instrument in it have different ids. When several
  architectures have one, the full form names the file, relative to `data.json` as the other
  paths: `instrument-arch.graphml#R1.R`. A short form that fits several architectures is a
  finding (DATA-4), never a guess.
* `storage: persistent` marks a calibration kept on the device (EEPROM, flash). Until a
  platform has a storage module, the sync writes the value as for `build`; then it becomes
  the default the device starts with.

## Code representations

| Field | Value |
|---|---|
| the key | the code name: an identifier of the program language (`K_UV_DEFAULT`, `k_uv`) |
| `quantity` | the quantity id; required |
| `role` | `constant` (written by the sync), `variable` (declared by the author) or `column` (printed by the program into a record); required |
| `type` | a type of the platform language: C `int`, `long`, `unsigned`, `unsigned long`, `float`, `double`, `int8_t` ... `uint32_t`; required for a constant and a variable |
| `unit` | the unit of the code value, of the dimension of the quantity (`uV` for `mV`); default the quantity's |
| `scale` | a multiplier after the unit conversion (`1000` for `DIV_X1000`); default 1 |

A constant's literal is the value converted into `unit`, multiplied by `scale`, rounded to
the nearest integer for an integer type, with the C suffix of the type:

| Type | Literal |
|---|---|
| `int`, `int8_t` ... `int32_t` | `4883` |
| `long` | `4883L` |
| `unsigned`, `uint8_t` ... `uint32_t` | `10U` |
| `unsigned long` | `10UL` |
| `float` | `4.883f` |
| `double` | `4.883` |

The sizes of the types are the platform's (hsm-to-c `platform.json`): `int` has 16 bits on
the Arduino Uno and 32 bits on the micro:bit.

* **Constants go in.** The sync writes each constant as a line of the open
  `CGML_COMPONENT constants` (hsm-to-c: a `#define` in `cyb_config.h`) of every program of the
  project that uses its name in its texts. A constant of an `observed` or `derived` quantity
  is an error: there is no value to write.
* **Variables come out.** The author declares a variable in the program (`long k_uv =
  K_UV_DEFAULT;`); the registry says what it holds, for the checks now and for the logging,
  the traces and the simulation of the data screen later.
* **A calibration** is a constant (the default) plus a variable the program may change:
  `K_UV_DEFAULT` and `k_uv` of one quantity `k`.
* **Columns are recorded.** A column is a name the program prints in the header of a table
  (`hal_println("# t_ms;N;U_mV")`); its entry gives the quantity and the unit of the values,
  copied into the header of every record. The editor proposes the entries from the names
  `<symbol>_<unit>` (`U_mV`: `U` in `mV`).
* Only scalars; arrays (`PERIODS`) stay with the author.

## Records

```
 DEVICE or SIMULATOR             PLATFORM PLUGIN              EDITOR CORE                 STORE
 instrument, built at 2edb105    session "monitor"            Record Measurements...      local (csv)
 # cyberiada instrument.graphml  (pyserial) or "scenario"     checks the build and the    data/instrument-
   2edb105                       ── line {text} ────────────► commit, writes the header,  2026-12-13-101203.csv
 # t_ms;N;U_mV                                                the columns, the constants
 0;307;1499 ...                                               ─────────────────────────►
```

A record is the data of one recording together with what is needed to read it later: the
revision of the program that produced it, the commit of the project, and a copy of the
meaning of its columns and of the constants in force. The header:

| Key | Value |
|---|---|
| `format` | `Cyberiada-Record-0.1` |
| `id` | `<program>-<YYYY-MM-DD-HHMMSS>`, unique in the project |
| `build` | the program and the revision the device reports; `unknown` without a build line; `+` after the revision: built from uncommitted files |
| `project` | the commit of the project when the recording starts; the program, the architecture and the data description are committed |
| `program`, `architecture`, `data` | the paths of these files in the project |
| `source` | `device <board> <port> <baud>`, `simulator <scenario>` or `import <file>` |
| `started`, `stopped` | ISO 8601 with the offset |
| `column` | one per column of the device: `<name> = <quantity> [<unit>] <title>`; `<name> = ?` for a column without an entry |
| `constant` | one per constant of the program at `build`: `<name> = <literal> <quantity> [<unit>]` |
| `note` | the user's text |

The commits are full hashes (shortened in this document). The lines of the device:

| Line | Meaning |
|---|---|
| `# cyberiada <program> <revision>` | the build line, printed by the program at start (hsm-to-c) |
| `# a;b;c` (names) | the header of a table: its columns |
| `1;2;3` | a row of the current table |
| `# 1;2;3` (numbers) | a summary row of the current table (the course prints the mean so) |
| `# text` | a comment |
| another line | the text of the device (an LCD line of the simulator) |

The fields are separated by `;`, as in the course (a comma is the decimal separator of a
Russian spreadsheet); the values are kept as printed.

**The CSV driver** keeps a record as one UTF-8 file, read by gnuplot, the spreadsheets and the
Markdown plots as before (the `#` lines are comments):

```
# Cyberiada-Record-0.1
# id: instrument-2026-12-13-101203
# build: instrument.graphml 2edb105
# project: 2edb105
# program: instrument.graphml
# architecture: instrument-arch.graphml
# data: data.json
# source: device uno /dev/ttyACM0 115200
# started: 2026-12-13T10:12:03+03:00
# column: t_ms = t [ms] Время от начала записи
# column: N = N [1] Отсчет АЦП
# column: U_mV = U [mV] Измеряемое напряжение
# constant: K_UV_DEFAULT = 4883L k [uV]
# constant: DIV_X1000 = 3200L m [1] x1000
# note: батарейка AA, гнездо 5 В
# cyberiada instrument.graphml 2edb105
# t_ms;N;U_mV
0;307;1499
10;306;1494
#> LCD 0 |U=1.49 V        |
# stopped: 2026-12-13T10:14:41+03:00
```

* The header is the leading `# <key>: <value>` lines of the keys above; the device lines
  follow as printed, its text lines as `#> <line>`.
* The file is written as the lines come, so a crash keeps the rows; `stopped` is the last line.

## Stores

```json
"stores": {"local": {"driver": "csv", "path": "data"},
           "lab":   {"driver": "sqlite", "path": "data/records.sqlite"}}
```

| Driver | Keeps the records | Status |
|---|---|---|
| `csv` | one file per record in the folder `path`, committed with the project | this version |
| `sqlite` | one database file: a table of the records with their headers, a table of the rows | planned |
| `cybersphere` | the service of PNST 982-2024, 7.5, outside the work tree; the project refers to the records by id | planned |

* Without `stores`, a project has `local`: `csv` in `data/` beside the data description. The
  first store is the default of a recording.
* The record (the header, the tables, the lines) is one model for every driver. A driver lists
  the records with their headers, reads a record, and appends to the one being recorded.
* A quantity's `source` names a record as `record:<id>` or `record:<store>/<id>`.
* The credentials of a remote store are the user's settings, never a file of the project.
* The drivers are an interface of the editor core; `sqlite` will use Qt SQL, a remote driver
  may come as a plugin.

## Recording

The Project menu gets **Record Measurements...** (`Ctrl+Shift+R`, after Sync Configuration)
and **Records** (a tab listing the records of the stores).

```
┌ Record Measurements ──────────────────────────────────────────────────────────────┐
│ Program  [instrument.graphml ▾]                                                   │
│ Source   (•) Device     [uno  /dev/ttyACM0 ▾]  115200 (serial.baud of uno)        │
│          ( ) Simulator  scenario [programs/1-6/instrument.in        ] [ … ]       │
│          ( ) Import     file [                         ] [ … ]  build [2edb105 ▾] │
│ Store    [local (csv, data/) ▾]                                                   │
│ Note     [батарейка AA, гнездо 5 В                                             ]  │
│ Project  2edb105 ✓ committed       (or: data.json modified  [Commit...])          │
│ Build    the device reports it after the reset                                    │
│                                                             [Cancel] [Record]     │
└───────────────────────────────────────────────────────────────────────────────────┘
```

* **Record** needs the program, the architecture and the data description committed;
  [Commit...] opens the commit of the Git menu with these files.
* The device source is the `monitor` session of the platform plugin (`observed`: the serial
  port, reset on connect, as the Arduino does); the simulator source is its `scenario` run
  (`driven`). The plugin sends the program's lines as `line` notifications `{text}`, a new
  notification of the session protocol (PLUGIN-API, with the hsm-to-c part).
* **Import** wraps a CSV saved elsewhere (the serial monitor of the Arduino IDE); the build is
  the user's choice from the history and the header says `source: import <file>`.
* A build that differs from the project's commit is shown in the record tab: Upload first, or
  go on with the data of the device's build.

```
┌ instrument-2026-12-13-101203 [record ● 412 rows] ─────────────────────────────────┐
│ build 2edb105 · device uno /dev/ttyACM0 115200 · started 10:12:03          [Stop] │
│   t_ms      N      U_mV                                                           │
│   t, ms     N      U, mV                                                          │
│   4100      307    1499                                                           │
│   4110      306    1494                                                           │
│ #> LCD 0 |U=1.49 V        |                                                       │
└───────────────────────────────────────────────────────────────────────────────────┘
```

* **Stop** ends the session and closes the record; the tab stays read-only. A record opens
  again from Records or as a `.csv` file with the record header.
* A record taken with an older model shows it: `data.json changed since 1a9c09e [Compare]`
  (the comparison of the Git menu).

| Batch verb or option | Effect |
|---|---|
| `project record --simulator <scenario> [--store <id>] [--note <text>]` | records a run of the simulator (the device source is GUI only) |
| `project import-record <file> --build <revision>` | wraps a CSV saved elsewhere |
| `--dump-record <file>` | the header, the tables with the quantities of their columns, the findings |

## Checks

F7 in the tab of `data.json`, Shift+F7 for the project; the findings go to the Diagnostics.

| Rule | Severity | Finding |
|---|---|---|
| DATA-1 | error | the schema: the format, a missing required field, an unknown kind, a role or a type; a `value` of an `observed` or `derived` quantity; `value` together with `from` |
| DATA-2 | error | an id or a code name that is not a formal name; a quantity id, a symbol or a code name used twice in the project |
| DATA-3 | error | an unknown unit; a code unit of another dimension than its quantity's; a `from` parameter of another dimension |
| DATA-4 | error | `from` naming an element or a parameter no architecture of the project has; a short `from` whose element several of them have; a file that is not an architecture of the project |
| DATA-5 | error | a constant of a quantity without a value |
| DATA-6 | warning | a value outside its `range` |
| DATA-7 | warning | an overflow: a constant's literal, or a variable over its quantity's `range`, out of its type on the platform |
| DATA-8 | warning | a rounding: the literal differs from the value by more than its `uncertainty` |
| DATA-9 | warning | a missing `source` file; a missing `ontology` file or anchor; the symbol absent from that section |
| DATA-10 | warning | a program out of sync: a constant it uses missing or of another value |
| DATA-11 | warning | a variable the programs do not declare with its type (the text `long k_uv` in a C program) |
| DATA-12 | info | a constant no program uses |
| DATA-13 | error | a store with an unknown driver or a missing `path` |
| DATA-14 | warning | a `record:` source naming no record |
| DATA-15 | warning | a record: a column without an entry; the build `unknown` or with `+`; the build differing from the project's commit |

The symbols are compared after dropping spaces and the braces of a one-token group: `R_{1}`
is `R_1`.

## Example: module 1

```json
{"format": "Cyberiada-Data-0.1",
 "quantities": {
   "U":  {"tex": "U", "title": "Измеряемое напряжение", "unit": "V", "kind": "derived",
          "range": [0, 16], "ontology": "docs/ontology.md#шкала"},
   "N":  {"tex": "N", "title": "Отсчет АЦП", "unit": "1", "kind": "observed",
          "range": [0, 1023], "ontology": "docs/ontology.md#ацп"},
   "k":  {"tex": "k", "title": "Цена отсчета", "unit": "mV", "kind": "measured",
          "value": 4.883, "uncertainty": 0.005, "source": "record:instrument-2026-12-10-153012",
          "ontology": "docs/ontology.md#шкала"},
   "b":  {"tex": "b", "title": "Смещение", "unit": "mV", "kind": "measured",
          "value": 0, "uncertainty": 5, "source": "record:instrument-2026-12-10-153012"},
   "m":  {"tex": "m", "title": "Коэффициент делителя", "unit": "1", "kind": "measured",
          "value": 3.2, "uncertainty": 0.02, "source": "опыт 1.4",
          "ontology": "docs/ontology.md#делитель"},
   "R1": {"tex": "R_1", "unit": "kOhm", "kind": "given", "from": "R1.R"},
   "R2": {"tex": "R_2", "unit": "kOhm", "kind": "given", "from": "R2.R"},
   "T":  {"tex": "T", "title": "Период измерений", "unit": "ms", "kind": "method", "value": 10},
   "t":  {"tex": "t", "title": "Время от начала записи", "unit": "ms", "kind": "observed"}},
 "code": {
   "K_UV_DEFAULT": {"quantity": "k", "role": "constant", "type": "long", "unit": "uV"},
   "B_UV_DEFAULT": {"quantity": "b", "role": "constant", "type": "long", "unit": "uV"},
   "DIV_X1000":    {"quantity": "m", "role": "constant", "type": "long", "scale": 1000},
   "SAMPLE_MS":    {"quantity": "T", "role": "constant", "type": "unsigned"},
   "k_uv":         {"quantity": "k", "role": "variable", "type": "long", "unit": "uV"},
   "b_uv":         {"quantity": "b", "role": "variable", "type": "long", "unit": "uV"},
   "n":            {"quantity": "N", "role": "variable", "type": "int"},
   "u_mv":         {"quantity": "U", "role": "variable", "type": "long", "unit": "mV"},
   "t_ms":         {"quantity": "t", "role": "column"},
   "N":            {"quantity": "N", "role": "column"},
   "U_mV":         {"quantity": "U", "role": "column", "unit": "mV"}},
 "stores": {"local": {"driver": "csv", "path": "data"}}}
```

```
 the sync -> instrument.graphml          CGML_COMPONENT constants
                                           K_UV_DEFAULT/ 4883L   B_UV_DEFAULT/ 0L
                                           DIV_X1000/ 3200L      SAMPLE_MS/ 10U
 the checks                              k: 4.883 mV -> 4883 uV exactly (DATA-8 clean)
                                         u_mv: up to 16000 mV, fits long (DATA-7 clean);
                                           a u_uv int on the Uno would not (16000000)
                                         R1, R2: no code, shown on hover in the ontology
```

The micro:bit project has the same quantities with its own values (`m` 5.7 for 47k / 10k,
its own `k`).

## Visualisation (planned)

The data of a project is collected to be seen: CyberiadaPro and the project will use
visualisation tools on the records.

```
 records (any store)          header: columns -> quantities, units, build, project
        |                                   |
        v                                   v
 PLOT   U, mV                    axes titled from the header (U, mV against t, ms)
  1500 |  ....                   several records on one plot, marked by the revision
       |      ''..               they were taken with; live while recording
     0 +-----------> t, ms       on the data screen and in the journal (Markdown)
```

* The tools: plots of a column against the time or another column, histograms (the noise of
  a series), the comparison of records across revisions; the data screen, the journal and
  the record tab draw them.
* The candidates: JKQtPlotter (its JKQTMathText is already in the editor), gnuplot (the
  course), plot plugins. The design is a later round.

## Open questions

* The table view of the data description; the `sqlite` and `cybersphere` drivers.
* The implicit records: the traces of the states and the events of a session.
* The storage module of a platform for `persistent` quantities.
* Representations for other languages (Python, the ROS parameters).
