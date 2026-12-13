# The Data Description — Format

**Document version:** 0.1 (2026-12-13), specified, not implemented.

The data description (`data.json`, the `data` role of `CYBERIADA.md`) is the registry of the
**quantities** of a project and of their **representations in code**. It holds facts: the
values, their units, sources and accuracy. The laws and the formulas stay in the ontology;
the programs compute what is derived. The projects are described in [PROJECT.md](PROJECT.md),
the architecture in cyberiadaml-compat-tests `docs/ARCH-extension.md`.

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

The data screen (logging, storage, plots, a table view) is a later design; it adds sections
to the same file.

## The file

```json
{"format": "Cyberiada-Data-0.1",
 "quantities": {"k": {"tex": "k", "unit": "mV", "kind": "measured", "value": 4.883, "...": "..."}},
 "code": {"K_UV_DEFAULT": {"quantity": "k", "role": "constant", "type": "long", "unit": "uV"}}}
```

* UTF-8 JSON, linked in `CYBERIADA.md` with the role `data`; a project may have several. The
  quantity ids, the TeX symbols and the code names are unique in the project.
* The texts (`title`, `source`) are in the language of the project; they are not translated.
* The paths (`source`, `ontology`) are relative to the file.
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
| `source` | where the value comes from: a data file (`data/cal-2026-12-10.csv`), a datasheet, an experiment |
| `from` | `<element>.<parameter>` of the project's architecture: the value is taken from it |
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
* `storage: persistent` marks a calibration kept on the device (EEPROM, flash). Until a
  platform has a storage module, the sync writes the value as for `build`; then it becomes
  the default the device starts with.

## Code representations

| Field | Value |
|---|---|
| the key | the code name: an identifier of the program language (`K_UV_DEFAULT`, `k_uv`) |
| `quantity` | the quantity id; required |
| `role` | `constant` (written by the sync) or `variable` (declared by the author); required |
| `type` | a type of the platform language: C `int`, `long`, `unsigned`, `unsigned long`, `float`, `double`, `int8_t` ... `uint32_t`; required |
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
* Only scalars; arrays (`PERIODS`) stay with the author.

## Checks

F7 in the tab of `data.json`, Shift+F7 for the project; the findings go to the Diagnostics.

| Rule | Severity | Finding |
|---|---|---|
| DATA-1 | error | the schema: the format, a missing required field, an unknown kind, a role or a type; a `value` of an `observed` or `derived` quantity; `value` together with `from` |
| DATA-2 | error | an id or a code name that is not a formal name; a quantity id, a symbol or a code name used twice in the project |
| DATA-3 | error | an unknown unit; a code unit of another dimension than its quantity's; a `from` parameter of another dimension |
| DATA-4 | error | `from` naming an element or a parameter the architecture does not have |
| DATA-5 | error | a constant of a quantity without a value |
| DATA-6 | warning | a value outside its `range` |
| DATA-7 | warning | an overflow: a constant's literal, or a variable over its quantity's `range`, out of its type on the platform |
| DATA-8 | warning | a rounding: the literal differs from the value by more than its `uncertainty` |
| DATA-9 | warning | a missing `source` file; a missing `ontology` file or anchor; the symbol absent from that section |
| DATA-10 | warning | a program out of sync: a constant it uses missing or of another value |
| DATA-11 | warning | a variable the programs do not declare with its type (the text `long k_uv` in a C program) |
| DATA-12 | info | a constant no program uses |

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
          "value": 4.883, "uncertainty": 0.005, "source": "data/cal-2026-12-10.csv",
          "ontology": "docs/ontology.md#шкала"},
   "b":  {"tex": "b", "title": "Смещение", "unit": "mV", "kind": "measured",
          "value": 0, "uncertainty": 5, "source": "data/cal-2026-12-10.csv"},
   "m":  {"tex": "m", "title": "Коэффициент делителя", "unit": "1", "kind": "measured",
          "value": 3.2, "uncertainty": 0.02, "source": "опыт 1.4",
          "ontology": "docs/ontology.md#делитель"},
   "R1": {"tex": "R_1", "unit": "kOhm", "kind": "given", "from": "R1.R"},
   "R2": {"tex": "R_2", "unit": "kOhm", "kind": "given", "from": "R2.R"},
   "T":  {"tex": "T", "title": "Период измерений", "unit": "ms", "kind": "method", "value": 10}},
 "code": {
   "K_UV_DEFAULT": {"quantity": "k", "role": "constant", "type": "long", "unit": "uV"},
   "B_UV_DEFAULT": {"quantity": "b", "role": "constant", "type": "long", "unit": "uV"},
   "DIV_X1000":    {"quantity": "m", "role": "constant", "type": "long", "scale": 1000},
   "SAMPLE_MS":    {"quantity": "T", "role": "constant", "type": "unsigned"},
   "k_uv":         {"quantity": "k", "role": "variable", "type": "long", "unit": "uV"},
   "b_uv":         {"quantity": "b", "role": "variable", "type": "long", "unit": "uV"},
   "n":            {"quantity": "N", "role": "variable", "type": "int"},
   "u_mv":         {"quantity": "U", "role": "variable", "type": "long", "unit": "mV"}}}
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

## Open questions

* The data screen: the logging sections (what is logged, the columns, the storage), plots.
* The storage module of a platform for `persistent` quantities.
* Representations for other languages (Python, the ROS parameters).
