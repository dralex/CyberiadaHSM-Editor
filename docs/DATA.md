# The Data Description and the Records — Format

**Document version:** 0.14 (2026-12-28), the calibration implemented; 0.13 (2026-12-28), the calibration by a law of the ontology specified (stage 9): the points, the calibration file, DATA-20; 0.12 (2026-12-28), the unit `lx`; 0.11 (2026-12-21), the names of the programs implemented: the variables of the formal comments only, the fixes named by their name; 0.10 (2026-12-20), the names of the programs (stage 8g): a described constant is the data's, written into the programs before an action of a platform plugin and kept there; the names the programs have and the data has not listed in the table, bound to a quantity by one cell; the constants in upper case (DATA-2); the fixes of DATA-10 and DATA-11; 0.9 (2026-12-18), the update of the data from the ontology implemented (stage 8b): the constants and the variables, Update Data..., DATA-16 to DATA-19; 0.8 (2026-12-18), the same specified; 0.7 (2026-12-18), a data description opens as its table from everywhere; 0.6 (2026-12-17), the Records tab with the plots implemented (stage 7f): the colours
of the records, the intervals, the batch verb `plot`; 0.5 (2026-12-17), the recordings, the record tab and the checks DATA-14 and
DATA-15 implemented (stage 7e): the lines of a device exact, the scale of a column, the import; 0.4
(2026-12-17), the table, the Properties and the batch verbs implemented (stage 7d); 0.3 (2026-12-17), the two tabs of a data description with the table, the
Records tab with the plots, the columns of a record written with their table; 0.2 (2026-12-15),
`from` in a project of several architectures; 0.1 (2026-12-13), the records and the stores. The
checks, the sync of the constants, the two tabs, the recordings and the Records tab are implemented
(the stages 7b to 8b of [ARCH.md](ARCH.md)).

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
database and the cybersphere service later.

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
* Edited as text or as a table (The two tabs), checked by F7 in both.

## Quantities

| Field | Value |
|---|---|
| the key | the quantity id: a formal name (`k`, `R1`, `U_in`), the reference of the code entries |
| `tex` | the symbol as the ontology writes it (`k`, `R_1`, `\alpha`); required, the frame of the Markdown views (PROJECT.md) |
| `title` | a short description (`Цена отсчета АЦП`) |
| `unit` | the unit: ARCH-extension 4.2 (`mV`, `kOhm`, `ms`, `lx`, `%`) or `1` for a dimensionless quantity; required |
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

* **Constants go in.** The editor writes each constant as a line of the open
  `CGML_COMPONENT constants` (hsm-to-c: a `#define` in `cyb_config.h`) of every program of the
  project that uses its name in its texts (The names of the programs). A constant of an
  `observed` or `derived` quantity is an error: there is no value to write.
* **Constants are in upper case** (`SAMPLE_MS`): a constant is a macro of C, and a lowercase
  one would replace each identifier of its name in the generated code (`pin` that of
  `in15.pin`). Another case is a warning (DATA-2).
* **Variables come out.** The author declares a variable in the program (`long k_uv =
  K_UV_DEFAULT;`); the registry says what it holds, for the checks now and for the logging,
  the traces and the simulation of the data screen later.
* **A calibration** is a constant (the default) plus a variable the program may change:
  `K_UV_DEFAULT` and `k_uv` of one quantity `k`.
* **Columns are recorded.** A column is a name the program prints in the header of a table
  (`hal_println("# t_ms;N;U_mV")`); its entry gives the quantity and the unit of the values,
  copied into the header of every record. The editor proposes the entries from the names
  `<symbol>_<unit>` (`U_mV`: `U` in `mV`, The names of the programs).
* Only scalars; arrays (`PERIODS`) stay with the author.

## The names of the programs

The author writes the code; the editor finds the names in it. Each name has one owner.

```
 program code ──► the names: used, declared, the lines of CGML_COMPONENT constants, the columns
                     │                          + the data descriptions + the platform (names, modules, instances)
     ┌───────────────┼──────────────────────────────┬────────────────────────────────────┐
 described in a data description          written in the program only          used, declared nowhere
 the DATA owns it: a constant's line      the PROGRAM owns it: a grey row      PROG-6 at the code (ARCH.md),
 is written into the program, kept        In the programs of the table,        a grey row too
 there as the data has it                 bound to a quantity by one cell
```

**A described constant** is a code entry `constant` of a quantity with a value; a program that
uses its name gets its line.

* **When.** Before each action of a plugin that brings platforms (`platforms` of `plugin.json`:
  the check, the build, the run, the export of hsm-to-c) on a program of C in a project, as one
  undo step; the output of the plugin tells each line written. Sync Configuration... writes them
  too, and F7 tells a program behind (DATA-10) with the fix *Write the Constants*.
* **Kept.** The line is the data's. An edit of the component that changes or removes it keeps the
  data's line, and a note at the pointer tells where the value is changed (`SAMPLE_MS is of
  data.json: T = 10 ms`); the tooltip of the component lists such lines. The other lines of the
  component stay the author's.
* A constant the data cannot write (no value, DATA-5; out of its type, DATA-7; two values) is left
  as the program has it.

**In the programs.** The table of a data description ends with a grey group of the names that the
programs of the project have and no data description of the project has:

| Name | Proposed role | Proposed type | Value |
|---|---|---|---|
| a line of `constants` | `constant` | of the suffix of its literal: `10U` unsigned, `4883L` long, `4.88f` float, `4.88` double, `10` int | the literal |
| a variable of C the program declares outside the functions (in a formal comment: an action is the body of a function), a scalar | `variable` | of the declaration | – |
| a column the program prints (`# t_ms;N;U_mV`) | `column` | – | – |
| a name declared nowhere (PROG-6) | `constant` in upper case, else `variable` | `long` | – |

* **The unit and the scale** come from the parts of the name after the first `_`, from the last: a
  unit of the format matched without case, the one with more lowercase letters first (`MS` ms,
  `UV` uV, `MV` mV), or `X<number>`, a scale (`DIV_X1000`).
* **The quantity** proposed is the one whose id or symbol is the first part of the name without
  case (`K_UV_DEFAULT`, `k_uv`: `k`); else a symbol the ontology introduces that no quantity has
  (Update Data...); else a new quantity named by the first part.
* **Binding.** The cell Kind of the row shows `→ k`, grey. Its list has the proposed quantity
  first, the quantities of the description, the new symbols of the ontology (`T (ontology)`) and
  `new <id>`. A choice writes, as one undo step of the table:
  * the code entry with the role and the type proposed; its unit and scale when they differ from
    the quantity's and from 1;
  * a new quantity: as Update Data... adds it for a symbol of the ontology, else with the unit
    proposed and the kind `given` for a constant, `observed` for a variable or a column;
  * of a constant, the value of the literal (`quantityValue`) when the quantity has none and takes
    one: `given`, `measured`, `method` without `from`.
  From then on the data owns the value; a literal it gives another is written over.
* The column Programs shows the programs that have the name; a click opens one at the element.
* **Variables** stay the author's: DATA-11 of a name not declared has the fix *Declare `<name>` in Global
  Initialization*, which adds `<type> <name>;` to the formal comment `Global Initialization` of the
  machine (hsm-to-c), made when the machine has none.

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
| `source` | `device <board>` with what the source says of itself (`/dev/ttyACM0 at 115200 baud`), `simulator <scenario>` or `import <file>`; the board is the element of the architecture that runs the program |
| `started`, `stopped` | ISO 8601 with the offset |
| `column` | one per column of a table, before the header of the table: `<name> = <quantity> [<unit>] x<scale> <title>`, the scale only when it is not 1; `<name> = ?` for a column without an entry |
| `constant` | one per constant of the program at `build`: `<name> = <literal> <quantity> [<unit>] x<scale>`; none when the build is no commit of the repository |
| `note` | the user's text |

The commits are full hashes (shortened in this document). The lines of the device:

| Line | Meaning |
|---|---|
| `# cyberiada <program> <revision>` | the build line, printed by the program at start (hsm-to-c) |
| `# a;b;c` (names) | the header of a table: its columns; a single word only when the data description has a column of this name |
| `1;2;3` | a row of the current table; a single number only in a table of one column |
| `# 1;2;3` (numbers) | a summary row of the current table (the course prints the mean so) |
| `# text` | a comment |
| another line | the text of the device (an LCD line of the simulator) |

The fields are separated by `;`, as in the course (a comma is the decimal separator of a
Russian spreadsheet); the values are kept as printed, an empty field is a value the program did not
print.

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
# source: device uno /dev/ttyACM0 at 115200 baud
# started: 2026-12-13T10:12:03+03:00
# constant: K_UV_DEFAULT = 4883L k [uV]
# constant: DIV_X1000 = 3200L m [1] x1000
# note: батарейка AA, гнездо 5 В
# cyberiada instrument.graphml 2edb105
# column: t_ms = t [ms] Время от начала записи
# column: N = N [1] Отсчет АЦП
# column: U_mV = U [mV] Измеряемое напряжение
# t_ms;N;U_mV
0;307;1499
10;306;1494
#> LCD 0 |U=1.49 V        |
# stopped: 2026-12-13T10:14:41+03:00
```

* The header is the leading `# <key>: <value>` lines of the keys above; the device lines
  follow as printed, its text lines as `#> <line>`, and so a comment of the device that looks as a
  key (`#> # note: ...`).
* The columns are known when the device prints the header of a table: their lines stand before it.
* The header is written when the build is known: at the build line, or at the first table or
  after `RECORD_BUILD_WAIT_MS` without one (`unknown`). Then the file is written as the lines
  come, so a crash keeps the rows; `stopped` is the last line.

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
* The stores are edited in the Properties of the data description (The two tabs).

## The two tabs

A data description opens as text (`[JSON]`) and as a table (`[table]`): two tabs, two views of
one document.

```
 data.json [table]                        ONE DOCUMENT                       data.json [JSON]
 the quantities, their code names  ──►  the text, the undo history,  ◄──  the source, every
 Properties: the whole file              the unsaved mark, the file         rare case
```

* An edit in one tab shows in the other at once. The unsaved mark, Save, Undo, the read-only
  flag and the bar of a file changed on the disk are common. Closing one of the two asks
  nothing; the last one asks as any tab.
* The table opens wherever the file is opened: File > Open, the recent files, the command line, the docks,
  a finding, a quantity Ctrl+clicked in the ontology, a link in a Markdown page
  (`[values](../data.json)`, `../data.json#k` at the quantity `k`). The editor tells the file by its
  `format`; one with a JSON error opens as text. In batch `open` opens the text, `open-table` the table.
  Document > Open as Table and Open as Text go to the other tab and open it when it is closed.
* While the text is not valid JSON, the table keeps its last rows, grey and read-only; its bar
  names the error, [Show] goes to it in the text tab.

### The table

```
┌ data.json [table] ─────────────────────────────────────────────────────────────────┬ Properties ────────────────────┐
│ Id              Symbol    Title             Value          Unit  Kind     Programs │ data.json                      │
│ ▾ k             k         Цена отсчета АЦП  4.883 ± 0.005  mV    measured [▣]      │   Format  Cyberiada-Data-0.1   │
│    range                  –                                                        │ ▾ Stores                       │
│    source                 record:instrument-2026-12-10-153012                      │   ▾ local        (default)     │
│    ontology               docs/ontology.md#шкала                                   │       Driver   csv       ▾     │
│    K_UV_DEFAULT constant  long              4883L          uV             [▣]      │       Path     data     […]    │
│    k_uv         variable  long                             uV             [▣]      │       Records  12              │
│    + new code name                                                                 │     + new store                │
│ ▸ R1            R₁        Верхнее плечо     22 ← R1.R      kOhm  given             │                                │
│ ▸ U             U         Напряжение                       V     derived  [▣]      │                                │
│ + new quantity                                                                     │                                │
└────────────────────────────────────────────────────────────────────────────────────┴────────────────────────────────┘
```

| Column | A quantity | A field under it | A code name under it |
|---|---|---|---|
| Id | the id | `range`, `source`, `ontology`, `storage` | the code name |
| Symbol | `tex`, drawn as a formula | | `role` |
| Title | `title` | the value of the field | `type` |
| Value | `value` ± `uncertainty`, or the value `from` the architecture | | the literal of a constant, computed |
| Unit | `unit` | | `unit` |
| Kind | `kind` | | `scale` (`×1000`) |
| Programs | the programs of all its code names | | the programs that contain it |

* The rows keep the order of the file. An expanded quantity shows `range`, `source` and
  `ontology`, the empty ones as `–` (`storage` only when it is set), then its code names.
* **Editing.** Enter, a double click or typing edits the cell, Tab goes to the next one, Esc
  leaves it as it was. F2 is kept for other commands. A cell the kind does not allow is grey.
  The rows are selected, one cell is current: the arrows go over the cells, Left and Right fold
  the row in its first one. Copy takes the text of the current cell, of several rows all their
  cells apart by tabs. A cell open at Save is taken first.
* The kind, the role, the type and `storage` are lists. The units, the parameters of the
  architectures, the headings of the ontology and the ids of the records are completed.
* **Value** takes a number (`4.883`), a number with its uncertainty (`4.883 ± 0.005`, `+-` too) or
  a parameter of the architecture (`R1.R`), which is written as `from`. A kind without a value
  removes the value in the same step, a kind that is not `given` the `from`. `range` takes
  `0 ... 1023` or `[0, 1023]`.
* An emptied cell removes its field; the symbol, the unit and the kind stay.
* `+ new quantity` asks the id: the symbol is the id, the unit `1`, the kind `given` until they
  are edited. `+ new code name` adds a variable. Del removes the selected rows, a quantity with
  its code names.
* An id renamed is renamed in the code entries too. A code name renamed is not followed in the
  programs: their texts are the author's, the checks find them (DATA-10..12).
* A value that cannot be taken (an id in use, a text for a number) keeps the cell open with the
  reason; a click elsewhere leaves the cell as it was.
* The cells with findings are marked by Check until the next edit, the message in the tooltip.
* The table ends with the grey group *In the programs*: the names the programs have and the data
  has not, each bound to a quantity by its cell Kind (The names of the programs).

**The text stays the author's.** An edit of the table changes only the characters of its value,
as one undo step. A new member goes after the last one of its object, written as its neighbours
(on their line, or on a line of its own with their indent); a removed one takes its comma, and
its line when it stands alone there.

**The programs.** The icon of a program (the one of its block on an architecture) stands for each
program of the project that contains the code name: a constant in its `constants` or its texts,
a variable it declares, a column it prints.

```
 [▣]   instrument.graphml: K_UV_DEFAULT 4883L
 [▣!]  instrument.graphml: K_UV_DEFAULT 4880L, out of sync: 4883L here
```

* The tooltip names the program, the code name and its value; `!` marks a program out of sync
  (DATA-10). No icon: no program has it (DATA-12).
* A click opens the program and selects the component `constants`, the element with the
  declaration or the one that prints the column.

### The Properties

The Properties of both tabs show the whole file, whatever quantity is selected: the format and
the stores. The first store is the default one, *Make Default* of its menu moves it there. A
file without `stores` shows the implied `local`, written by its first edit. `+ new store` asks the
id: the driver is `csv`, the path a folder of its name. An id renamed is renamed in the sources
that name it. A store removed keeps its records on the disk.

### The batch verbs of the data

| Verb or option | Effect |
|---|---|
| `open-table`, `open-text` | Document > Open as Table, Open as Text |
| `new-quantity <id>`, `rename-quantity <id> <new id>` | |
| `set-quantity <id> <field> [<value>]` | a field of the format (`tex`, `kind`, `range` ...), `value` as its cell takes it; without a value the field is removed |
| `new-code <name> <quantity> <role> [<type>]`, `rename-code <name> <new name>`, `set-code <name> <field> [<value>]` | |
| `describe-name <name> [<quantity> \| new:<id>]` | binds a row of *In the programs* as its cell Kind does: to the quantity, to a new one, else to the one proposed |
| `new-store <id> <driver> <path>`, `rename-store <id> <new id>`, `set-store <id> <field> <value>`, `default-store <id>` | |
| `delete-quantity <id>`, `delete-code <name>`, `delete-store <id>` | |
| `project update-data [dry-run] [<quantity>...]` | Update Data...: prints the rows (`== data from the ontology`, or `none`): `[x] <file> <quantity> <change>: <now> -> <new> (<section>)`, `[ ]` not ticked, `[-]` one that cannot be applied, with its reason, `[ ] new <symbol>: <id> <kind> <value> <unit> (<section>)`; without `dry-run` applies the ticked changes, or those of the quantities named |
| `project add-quantity <symbol> [kind=<kind>] [unit=<unit>] [value=<value>] [id=<id>] [title="..."] [to=<file>]` | adds one of the new quantities with what the text proposes, to the first data description or to the file |
| `undo`, `redo` | of the active tab, one step |
| `--dump` of a table tab | `== data`: the rows as shown, the greyed texts in brackets, the programs of each code name with their state, then the rows of *In the programs*; `== properties`: the format and the stores |

## The data from the ontology

The ontology introduces the quantities in its formulas; the data description says what they are: a
constant or a variable, the value, the unit. **Project > Update Data...** compares the two and lists the
differences for a review. It is run again after every edit of the ontology; nothing is written without it.

```
 ONTOLOGY ──Update Data... (reviewed)──► DATA ──Sync Configuration... (reviewed)──► PROGRAMS
 $U_0$, $T$ = 10 ms                      U0, T                                     SAMPLE_MS/ 10U
```

```
┌ Update Data from the Ontology ─────────────────────────────────────────────────────┐
│ Changes                                                                            │
│   Quantity  Change     Now                     New                 Section         │
│ ☑ R1        section    –                       ontology.md#div...  The divider     │
│ ☐ T         value      10 ms                   20 ms               The series      │
│ ☐ k         symbol     k                       q                   The scale       │
│   W         gone       W                       –                   the ontology... │
│ New quantities                                              Add to [data.json ▾]   │
│   Symbol  Id   Title          Kind                 Value  Unit     Section         │
│ ☐ U₀      U0                  –                           –        The scale       │
│ ☐ T       T                   Constant: given      10     ms       The series      │
│ ☐ U       U                   Variable: derived    ░░░░   –        The scale       │
│ Choose the kind and the unit of U0.                                                │
│                                                                [Cancel]  [Apply]   │
└────────────────────────────────────────────────────────────────────────────────────┘
```

### Constants and variables

The difference is the `kind` of the quantity, not a mark of the ontology: a period is a constant of one
project and is measured in another.

| In the ontology | `kind` | Value | In a program | In a record |
|---|---|---|---|---|
| a constant: `k`, `R_1`, `T`, `g` | `given`, `measured`, `method` | here, or `from` the architecture | the sync writes it | no column |
| a variable: `N`, `U`, `t` | `observed`, `derived` | none, a `range` | the author declares it | a column |
| a mathematical constant: `\pi` | no quantity | – | a part of the formula | – |

The role of a code name is another thing: the constant `k` has the constant `K_UV_DEFAULT`
and the variable `k_uv` the calibration changes.

### The symbols

* **A symbol** is one letter (`k`, `\alpha`), with an accent (`\bar{x}`) or a subscript (`R_1`,
  `U_{in}`, `x_\text{out}`), but `\pi`. The symbols are compared as the checks do.
* **It is introduced** where it stands alone in a formula (`$k$ – the step of the converter`) or equals a
  number there (`$g = 9.8$`). A symbol only used in the laws is not: `$U = k N + b$`, `$k^2$`,
  `$U_0 / 1024$`.
* **The section** is the nearest heading above the first place it is introduced at; above the first
  heading the file only.
* **The value** is the number that follows the symbol: `$T$ = 10 ms`, `$T = 10$ ms`,
  `$T = 10\,\text{ms}$`, `$R_1$ = 2,2 kΩ`. The unit is one of the format, in the Russian
  letters too (`мс`, `кОм`, `лк`); a number before a punctuation mark has the unit `1`.
* **The law** of a symbol is a formula it is alone on the left of, with other symbols on the right:
  `$U = k N + b$`.

### The new quantities

A row per symbol introduced that no quantity has.

* **The kind** is chosen of two groups, *Constant: given, measured, method* and *Variable: observed, derived*. The
  text proposes it: a symbol with a value is a constant, `given`, with its value and unit; one with a law
  and no value is a variable, `derived`; another one has none.
* **The id** is proposed from the symbol: `R_1` gives `R1`, `U_{in}` `U_in`, `\alpha` `alpha`, `\bar{x}`
  `x_bar`; one in use gets a number.
* The id, the title, the kind, the value and the unit are edited in their cells as in the table; a variable has no
  value. A row without a kind or a unit, or with a value that cannot be taken, cannot be ticked, the line under the
  tables tells why. No row is ticked at first; a row completed by hand gets its tick.
* *Add to* is shown when the project has several descriptions.

### The changes

| Change | Row | Ticked |
|---|---|---|
| section | a quantity without `ontology`, or one whose file, heading or symbol there is gone (DATA-9), while the ontology has the symbol: its place now, the one it is introduced at first | yes |
| value | a `given` or `method` quantity whose value the text gives another: the two in the unit of the quantity | no |
| symbol | the only quantity of a section whose symbol is gone from the ontology, while the section introduces one new symbol: the new `tex`, the id stays | no |
| gone | another quantity with an `ontology` whose symbol is gone; the reason names the new symbols of its section | none |

* The two sides of a value are seen, not which one is right: the author ticks the row or corrects
  the text. The text may round the value: `22 kOhm` is no change of 21.96. A `measured` value is
  not compared: the text tells its nominal. A value `from` the architecture differs without a tick: it is
  changed there.
* The numbers of the section the quantity is linked to count first; one that agrees is enough.
* The new symbol of a *symbol* row is not among the new quantities.
* A quantity that is gone is deleted in the table, if at all.
* While a data description cannot be read, no new quantity is shown: it may be there.

Apply writes the ticked rows as one undo step of each table, opened when needed and left unsaved.

* The pages are the entries of the role `ontology`, the open tabs as edited.
* The command is on the bar of the Project dock too. It is greyed without an ontology or a data description
  in the project; without a difference it tells so.
* The dock marks a data description *outdated* while it has rows of the changes, which its
  tooltip tells with the new symbols. These do not mark it: not every symbol is a quantity.
* DATA-9, 16, 17 and 19 are the same rows, so the dialog and the checks never differ.

## Recording

The Project menu gets **Record Measurements...** (`Ctrl+Shift+R`, after Sync Configuration)
and **Records** (The Records tab).

```
┌ Record Measurements ──────────────────────────────────────────────────────────────┐
│ Program  [instrument.graphml ▾]                                                   │
│ Source   (•) Device     port [                ]  empty: the connected board        │
│          ( ) Simulator  scenario [programs/1-6/instrument.in        ] [ … ]       │
│          ( ) Import     file [                         ] [ … ]  build [2edb105 ▾] │
│ Store    [local (csv, data/) ▾]                                                   │
│ Note     [батарейка AA, гнездо 5 В                                             ]  │
│ Project  2edb105 ✓ committed       (or: data.json modified  [Commit...])          │
│ Build    the device reports it at the start                                       │
│                                                             [Cancel] [Record]     │
└───────────────────────────────────────────────────────────────────────────────────┘
```

* **Record** needs the program, the architecture and the data description committed;
  [Commit...] opens the commit of the Git menu with these files.
* The sources are the session actions of the plugin of the platform that say `record`
  ([PLUGIN-API.md](PLUGIN-API.md)): `device`, the serial port (hsm-to-c: `monitor`), and
  `simulator`, the program run on this computer (hsm-to-c: `run`). The fields of the dialog are the
  parameters of the action: the port. A source no plugin gives is greyed with the reason.
* The editor sends the scenario to the simulator as the stream of the session (`input`), runs it as
  fast as possible and ends the recording with the stream. What the program printed before it got the
  scenario is not of the recording.
* Both send the lines of the program as `line` notifications, protocol 2 of the sessions. The
  program is locked while it records, as in any session.
* **Import** wraps a CSV saved elsewhere (the serial monitor of the Arduino IDE); the build is the
  one the file tells in its build line, or the user's choice from the history of the program, and the
  header says `source: import <file>`. The time of the record is the time of the file. A record is not
  imported again.
* A build that differs from the project's commit is shown in the record tab: Upload first, or
  go on with the data of the device's build.

```
┌ instrument-2026-12-13-101203 [record ● 412 rows] ─────────────────────────────────┐
│ instrument.graphml 2edb105 · device uno /dev/ttyACM0 at 115200 baud ...    [Stop] │
│   t_ms      N      U_mV                                                           │
│   t, ms     N      U, mV                                                          │
│ 1 4100      307    1499                                                           │
│ 2 4110      306    1494                                                           │
├───────────────────────────────────────────────────────────────────────────────────┤
│ # cyberiada instrument.graphml 2edb105                                            │
│ LCD 0 |U=1.49 V        |                                                          │
└───────────────────────────────────────────────────────────────────────────────────┘
```

* The rows are above, the tables one after the other: the names of the columns, their quantities,
  the rows, a summary row marked `#`. The comments and the texts of the device are below.
* **Stop** ends the session and closes the record, as closing its tab does; the tab stays read-only,
  its whole header in the Properties. A record opens again from Records or as a `.csv` file with the
  record header.
* A bar tells the findings of the record (DATA-15).
* A record taken with an older model shows it: `Changed since 1a9c09e: data.json [Compare]`
  (the comparison of the Git menu), of the program, the architecture and the data description, as they
  are on the disk when the tab is shown.
* One recording goes on at a time. A program that prints nothing leaves no record.

| Batch verb or option | Effect |
|---|---|
| `project record --simulator <scenario> [--store <id>] [--note <text>]` | records a run of the simulator (the device source is GUI only) |
| `project import-record <file> [--build <revision>] [--store <id>] [--note <text>]` | wraps a CSV saved elsewhere; without `--build` the one the file tells |
| `--dump-record` | `== record`, of the active record tab (`--dump` prints it too): the header, the tables with the quantities of their columns, the first and the last rows, the changed files, the findings |

The program of the batch verbs is the one of the active tab, else the first of the project.

## Checks

F7 in a tab of `data.json`, Shift+F7 for the project; the findings go to the Diagnostics, a row
goes to its line in the text tab or to its cell in the table. The cells with findings are marked
until the next edit.

| Rule | Severity | Finding |
|---|---|---|
| DATA-1 | error | the JSON; the schema: the format, a missing required field, a field of another JSON type, an unknown kind, a role, a type or a storage; a code entry of no quantity of the file; a `value` of an `observed` or `derived` quantity; a `from` of a quantity that is not `given`, or together with `value`; an unknown field is a warning |
| DATA-2 | error | an id or a code name that is not a formal name; a quantity id, a symbol or a code name used twice in the project; a warning: a constant whose code name has a lowercase letter |
| DATA-3 | error | an unknown unit; a code unit of another dimension than its quantity's; a `from` parameter of another dimension |
| DATA-4 | error | `from` naming an element or a parameter no architecture of the project has; a short `from` whose element several of them have; a file that is not an architecture of the project |
| DATA-5 | error | a constant of a quantity without a value |
| DATA-6 | warning | a value outside its `range` |
| DATA-7 | warning | an overflow: a constant's literal, or a variable over its quantity's `range`, out of its type on the platform |
| DATA-8 | warning | a rounding: the literal differs from the value by more than its `uncertainty` |
| DATA-9 | warning | a missing `source` file; a missing `ontology` file or anchor; the symbol absent from that section |
| DATA-10 | warning | a program out of sync: a constant it uses missing or of another value; the fix *Write the Constants* |
| DATA-11 | warning | a variable the programs do not declare with its type (the text `long k_uv` in a C program); of one not declared, the fix *Declare `<name>` in Global Initialization* |
| DATA-12 | info | a constant no program uses |
| DATA-13 | error | a store with an unknown driver or a missing `path` |
| DATA-14 | warning | a `record:` source naming no record of its store, or a store the description has not |
| DATA-15 | warning | a record: a column without an entry; the build `unknown` or with `+`; the build differing from the project's commit |
| DATA-16 | info | the symbols an ontology page introduces that no quantity has: one finding a page, at the first of them |
| DATA-17 | info | a quantity without `ontology` whose symbol the ontology has |
| DATA-18 | info | a constant quantity without a value, unless DATA-5 tells it |
| DATA-19 | warning | a value the ontology gives another |

* DATA-15 is told where a record is seen: in its tab, in the Records tab and in `--dump-record`; a
  record is a result, not a file to correct, so F7 and Check Project leave it out.
* The symbols are compared after dropping spaces and the braces of a one-token group: `R_{1}`
  is `R_1`. A symbol is looked for in the formulas of its section, its subsections included, not in
  the subscripts and the words of other symbols: `T` is neither in `T_0` nor in `x_T` nor in
  `\mathrm{TTL}`.
* A `source` is a file when it is a path without spaces that ends with a suffix (`data/cal.csv`);
  another text (`опыт 1.4`) is not checked.
* The names are looked for in the code of the programs: the actions, the guards and the formal
  comments that are no components, without the comments and the strings of the language.
* DATA-7 takes the sizes of `int` and `long` from the platforms of the programs that use the name,
  of every program when none does, the smallest one; without a described platform only the types of a
  fixed size are checked.
* DATA-10 and DATA-11 are told in the program: at its `constants`, at the code with the name. A
  variable that no program names is told in the data description. The constants and the types are
  checked in the C programs; a constant that does not fit its type (DATA-7) is not compared.
* The programs are the entries of the project and those of `run/` of its architectures. Outside a
  project DATA-4, DATA-10, DATA-11 and DATA-12 are left out, and a quantity with `from` has no value.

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

## The Records tab

Project > Records lists the records of the stores of the project and draws the ticked ones.

```
┌ Вольтметр-регистратор [records] ─────────────────────────────────┬───────────────────────────────────┐
│     Program      Started         Rows Build    Source    Note    │ ━ 12-13 14:30:05 1a9c09e          │
│ ☑ ━ instrument   12-13 14:30:05  380  1a9c09e  uno       9 В     │ ━ 12-13 10:12:03 2edb105          │
│ ☑ ━ instrument   12-13 10:12:03  412  2edb105  uno       AA      │ U, mV                             │
│ ☐ ! instrument   12-12 18:40:11  400  2edb105+ simulator         │  1500 ┤━━..                       │
│                                                                  │       │    ''━━..                 │
│                                                                  │     0 ┼──────────────────► t, ms  │
│                                                                  │                                   │
│                                                                  │ X [t ▾]  Y [U ▾]  [lines ▾] [Fit] │
└──────────────────────────────────────────────────────────────────┴───────────────────────────────────┘
```

* The newest record is the first. The tick draws it, in the colour of its line; the tab opens with the
  newest one ticked. `!` marks a record with findings (DATA-15), taken with another model or not
  readable, the reason in the tooltip.
* Eight records at most are drawn together, the number of colours told apart by everyone. A record
  keeps its colour until it is unticked. The colours are of a light or a dark window, fixed, not of the
  color scheme of the texts.
* The selected record shows its header in the Properties: the build, the commit, the files, the
  source, the times, the columns, the constants, the note. A double click or Enter opens its tab, Space
  ticks it.
* X is a quantity of the columns or the number of the row, Y a quantity; a column without an
  entry goes by its name. At first they are the first and the last column of the longest table of the
  first ticked record. A quantity recorded in different units is drawn in the unit of the data
  description. The symbols of the axes are drawn as formulas.
* The rows of every table with both columns are drawn, each table a line of its own; the summary rows
  are not.
* *lines* and *points* draw Y over X, the points of each record of their own shape; *histogram* counts
  the values of Y in common intervals, the legend then gives the number, the mean and the standard
  deviation of each record.
* The intervals are 1, 2 or 5 · 10ⁿ steps of the values wide, about as many as the square root of the
  number of the values of the longest record, so every interval takes the same number of the steps of
  an ADC.
* The legend names a record by its start and its build: the records of several revisions are
  compared on one plot.
* A drag or the wheel zooms, the other button moves the plot, *Fit* shows everything; the point under
  the mouse tells its values. File > Export writes the plot as it is seen, on white, as SVG or PNG (a
  picture of the journal, put in by Insert Image).
* The stores are read again when the tab is shown. A record being recorded is in the list, its rows
  growing; ticked, it is drawn as it grows.

| Batch verb or option | Effect |
|---|---|
| `project records` | Project > Records |
| `plot [x=<quantity>\|row] [y=<quantity>] [draw=lines\|points\|histogram] [[<store>/]<record id>...]` | in a Records tab: the records ticked, when given, and drawn; the axes by the id of the quantity or the name of the column, those left out as they were |
| `--dump` of a Records tab | `== records`: the list, then the plot: the axes and, for each record, the number of the points and the range of X and Y, or the intervals with their counts, the mean and the standard deviation |
| `--export <file>.svg`, `.png` of a Records tab | the plot |

The plots are drawn by JKQtPlotter 5.0.0-beta2, the library of the formulas (`3rdparty/`,
LGPL-2.1+). Its Qt XML and printing parts are left out, so the editor needs no other Qt library.
A build without the formulas (`CYBERIADA_WITH_MATH` off) has the list without the plot.

## The calibration

A calibration finds the quantities of a law from the records and the readings of a reference instrument.
**The law is the one the ontology writes**, never a model of the editor; the data description keeps no
formula. Implemented (stage 9 of [ARCH.md](ARCH.md)).

```
 ONTOLOGY   $$U = k N + b$$ ─────────────────┐
 RECORDS    the rows of N ──► points: N ± s ─┤
 MULTIMETER U, typed in ─────────────────────┼─► least squares ─► k ± , b ± ─► review ─► data.json ─► Sync
 DATA       the known quantities ────────────┘         │
                                                       └─► data/calibration-U-....json: the points, the result
```

```
┌ Calibration ─────────────────────────────────────────────────────────────────────────────┐
│ Law    [U = k N + b · Шкала прибора                        ▾]   Find  ☑ k  ☑ b           │
│ Record [volts 12-13 10:12:03                               ▾]                            │
│  N │              ▓▓▓▓▓                    │  U │            ∙ ─ the law                 │
│    │       ▓▓▓▓▓ ─                         │    │       ∙        ∙ the points            │
│    │ ▓▓▓▓ ─                                │    │  ∙             ▲ the checks            │
│    └────────────────────────► row          │    └────────────────► N                     │
│ Rows [230] – [270]  N = 676.0 ± 0.3                      [Add Point] [Remove Point]      │
│     Record                 Rows      N              U, mV     Deviation, mV              │
│  ☑  volts 12-13 10:12:03   1-40      0.0 ± 0.0      1         0.7                        │
│  ☑  volts 12-13 10:12:03   55-90     160.4 ± 0.1    783       -0.5                       │
│  ☑  volts 12-13 10:12:03   110-150   320.2 ± 0.2    1563      -0.7                       │
│  ☑  volts 12-13 10:12:03   170-210   641.1 ± 0.2    3131      0.5                        │
│  ☐  volts 12-13 10:12:03   230-270   676.0 ± 0.3    3303      2.1                        │
│     Quantity   Now         Found                                                         │
│  ☑  k          4.883 mV    4.8826 ± 0.0018 mV                                            │
│  ☑  b          0 mV        0.30 ± 0.65 mV                                                │
│ the uncertainty is without the error of the reference instrument                         │
│                                                                  [Cancel]  [Apply]       │
└──────────────────────────────────────────────────────────────────────────────────────────┘
```

It opens by *Calibrate...* of the Records tab, at the first ticked record, and of the menu of a `measured`
quantity in the table, with the laws that can find the quantity. When the `source` of the quantity is a calibration
file, its law and its points are there, to be continued.

### The law

* The laws offered are the formulas of the ontology pages of the project with one symbol alone on the left
  (`$U = k N + b$`, `$U = m (k N + b)$`), inline ones too, whose symbols all are quantities of one data description
  and that have on the right an `observed` quantity some record has a column of. A law that is left out is
  listed grey with the reason: `U_0 is no quantity`, `no record has a column of N`.
* What is read of TeX: numbers, symbols, `+`, `-`, a product written side by side or by `\cdot`,
  `\times`; `/`, `\frac`; the brackets with `\left` and `\right`; a power; `\sqrt`, `\exp`, `e^{...}`,
  `\ln`, `\sin`, `\cos`; `\pi`. Anything else is the reason of a grey law, with the part not read.
* The role of a symbol follows from the data description:

| Symbol | Its value |
|---|---|
| on the left | the reference, typed in for each point |
| `observed` | the mean of its column over the rows of the point |
| ticked in *Find* | found; the `measured` ones are offered, at first all of them when the law is linear in all together, else the quantity the window opened with, else the first one |
| another one with a value | known, from the data description, `from` included |
| another one | the law cannot be used: the reason names it |

* **The law must be linear in what is found**: `k` and `b` of `m (k N + b)` with `m` known, or `m` with
  `k` and `b` known; not `m` and `k` together (`m and k are multiplied: one of them must be known`), nor
  `\tau` of `e^{-t/\tau}`. It may be of any form in the others.
* The values are calculated in the base units (V, Ohm, s) and shown in the units of the quantities.

### The points

* A drag over the plot of the record, or its first and last row typed in, selects a stretch of rows of one table while the input was steady;
  *Add Point* makes it a point. One record may give all of them. With several observed quantities in the law the
  stretch gives the mean of each.
* A point keeps the mean, the standard deviation and the number of the rows; the table shows the mean with its
  standard error. The reference is typed in, in the unit of the quantity on the left. A point
  without one takes no part and has no tick.
* **An unticked point is a check**: not in the fit, its deviation is shown. Without one the window says that the
  calibration is not checked.
* The column the program computes with the old values (`U_mV`) is not the reference and is never proposed as one.

### The result

* The unweighted least squares over the ticked points. The uncertainty of a found quantity is its
  standard error by the scatter of the points; with as many points as found quantities there is none
  and the window says so. The error of the reference instrument is not in it.
* Too few points, or points that do not tell the quantities apart (one voltage twice), give no result, with
  the reason.
* **Apply** writes the calibration file, then the ticked quantities as one undo step of the table of the data
  description, opened when needed and left unsaved: `value` and `uncertainty`, rounded to two digits of the
  uncertainty, and `source`, the path of the file. Undo leaves the file. The programs then
  are out of sync and Sync Configuration... updates them, as after any edit.

### The calibration file

`calibration-<symbol on the left>-<YYYY-MM-DD-HHMMSS>.json` in the folder of the default store, else in
`data/`; committed with the records. Apply writes a new file, an old one is never changed.

```json
{
    "format": "Cyberiada-Calibration-0.1",
    "data": "../data.json",
    "law": {"tex": "U = k N + b", "ontology": "../docs/ontology.md#шкала-прибора"},
    "reference": "U",
    "points": [
        {"record": "volts-2026-12-13-101203", "table": 1, "rows": [55, 90], "used": true,
         "observed": {"N": {"mean": 160.4, "deviation": 0.6, "count": 36}},
         "reference": 783}
    ],
    "known": {},
    "found": {"k": {"value": 4.8826, "uncertainty": 0.0018, "unit": "mV"},
              "b": {"value": 0.30, "uncertainty": 0.65, "unit": "mV"}},
    "units": {"U": "mV", "N": "1"}
}
```

* The example shows one point of several. The paths are relative to the file. `known` holds the values the fit took from the data description, so
  the result can be repeated when they change.
* The means are kept: a calibration whose record is gone is still read, its stretch is not drawn.

| Rule | Severity | Finding |
|---|---|---|
| DATA-20 | warning | a quantity whose `source` is a calibration file: the file is not readable as one or did not find the quantity, its value is another than the found one, the law is no longer in the ontology, a known quantity has another value now |

| Batch verb or option | Effect |
|---|---|
| `calibrate law=<tex> [find=<id>,...] <record>:[<table>.]<from>-<to>=<reference>[:check] ...` | the window filled and applied, for the table of the active tab, else the first data description; `law=` is the whole formula, quoted, or its left symbol when one usable law has it; the first table when none is given; refused with the reason of the window |
| `--dump-calibration` | `== calibration`: the laws with the reasons of the grey ones, then of the last `calibrate` the points with their deviations and the result |

## Open questions

* The `sqlite` and `cybersphere` drivers.
* A calibration of a law not linear in what is found (`\tau` of `e^{-t/\tau}`); the error of the reference
  instrument and the weights of the points; the units of a law checked.
* The implicit records: the traces of the states and the events of a session.
* The storage module of a platform for `persistent` quantities.
* Representations for other languages (Python, the ROS parameters).
