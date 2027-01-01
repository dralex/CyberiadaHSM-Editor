# The Language Model Assistant — Architecture

**Document version:** 0.18 (2027-01-01), the runs handed over (stage 8); 0.17 (2027-01-01), fewer requests (`EDIT-LLM-37`), the comparison with HSM Maker repeated; 0.16 (2027-01-01), the drawing implemented (stage 7): `place`, the marks and the states without a box; 0.15 (2027-01-01), the drawing of the diagrams in detail (stage 7); 0.14 (2027-01-01), the strategy followed: the editor draws the diagrams, the runs are processes and agents; 0.13 (2027-01-01), the runs handed over to the plugins, a design; 0.12 (2027-01-01), the dialogs beside their files, the use of the models; 0.11 (2027-01-01), `create`, a new text document; 0.10 (2027-01-01), the operations in the description of `edit` of the MCP server, its own instructions; 0.9 (2027-01-01), stage 6 implemented: the plugins as tools, the MCP server; 0.8 (2027-01-01), stage 5 implemented: the context and the edits of the plugins; 0.7 (2027-01-01), stages 3 and 4 implemented: the edits with Review and Direct, the project context; 0.6 (2027-01-01), the server log; 0.5 (2026-12-31), the dialog of stage 2 implemented: the client, the dock, the constructed
context, the summary; 0.4 (2026-12-31), stage 1 implemented; 0.3 (2026-12-31), the summary of a long dialog,
TLS on Windows; 0.2 (2026-12-31), the language of the instructions; 0.1 (2026-12-31), specified

The editor talks to a language model itself: a dialog about a file, a diagram or a project, whose
answers may change the open documents. The connection, the context and the edits are shared with
the plugins, so an agent brings only its own logic.

**The editor owns the connection, the context, the dialog and the edits; an agent owns its loop, its
prompts and its formats.**

This document is for the developers of the editor. Why the assistant is a part of it, and where it ends, is in
`STRATEGY.md`. The requirements are `EDIT-LLM-1..36` in
`EDITOR-SPEC.md` §4.25; what a plugin gets is in `PLUGIN-API.md`, The model and the context; the text
a model reads a diagram in is `docs/TEXT-notation.md` of `cyberiadaml-compat-tests`.

```
 CyberiadaSMEditorWindow
+--------------------------------------------------------------------------------------+
| Assistant dock, Assistant menu       Preferences > Models      Plugins menu, dialogs |
+--------------------------------------------------------------------------------------+
     | message, Apply                      | profiles                | runs
     v                                     v                         v
+----------------------------+      +----------------+      +--------------------------+
| AssistantDialog            |      | LlmProfiles    | ---> | PluginRunner             |
|  the context, the messages,|      |  QSettings; the|      |  the profile, the context|
|  the proposals, the blocks |      |  key reference |      | PluginSession, protocol 3|
+----------------------------+      +----------------+      +--------------------------+
     | the request         ^ text, tool calls    |                   | context/*,
     v                     |                     v                   | document/*
+----------------------------+      +----------------+               |
| AssistantLoop              | ---> | LlmClient      | --> server    |
|  send, run the tools,      | <--- |  QtNetwork,    |               |
|  repeat up to the limit    |      |  the protocols |               |
+----------------------------+      +----------------+               |
     | tool calls                                                    |
     v                                                               v
+--------------------------------------------------------------------------------------+
| AssistantTools: one table of tools for the dialog, the plugins and later MCP         |
|   AssistantContext (read): items, scope   |   DocumentOperations (write)             |
+--------------------------------------------------------------------------------------+
     | CgmlText, files, ProgramInterface,          | the edits of the model, one
     | ProjectChecks                               | DocumentStep, the diff
     v                                             v
  the open tabs, the project                    the open tabs
```

## The context

A dialog has one context: the **items**, sent to the model, and the **scope**, what it may read by
itself.

| | Constructed | Project |
|---|---|---|
| Items at the start | chosen by the user; by default the active tab | `CYBERIADA.md`, the list of its files by role, the active tab |
| Added later | by the user | by the user and by the reads of the model |
| Scope | the items | the files of the project, the platform, the findings of Check |
| May edit | the documents among the items | the files of the project, opened in a tab by the edit |
| Outside a project | yes | no |

* The constructed context is the base; the project one adds the automatic items and the scope.
* *Extend to Project* widens the context and keeps the messages. There is no way back: the model has
  read the rest already.
* The files of a project are those its `CYBERIADA.md` lists by role and the programs its architectures run,
  inside the work tree; a link out of it is not followed. Other files of the folder are not in the scope.
* The item `project` is this list, live as the others. The model reads a file of it by `read`, unopened.
* An item is a file, a tab not saved yet, the selection, a picture, a finding of Check or an earlier
  dialog.
* An item is **live**: each request takes the current text, the unsaved edits included.

| Item | Sent as |
|---|---|
| a state machine diagram | CyberiadaML-Text (`TEXT-notation.md`), without the view state of the editor |
| the selection | the references of the elements, after their diagram |
| an architecture | its CGML without the geometry, until it has a text notation |
| a text, a data description | the text |
| a picture | the picture, PNG or JPEG; refused by a profile without pictures |
| an earlier dialog | its messages, without its items |

## The blocks

Everything a request holds is a block of the dialog, closed by default; an open block shows the exact
text sent.

```
+- Assistant ------------------------------------------------+
| [New v]  [deepseek-flash v]  [Review v]          [History] |
| [lift.graphml x] [notes.md x] [+]      [Extend to Project] |
|------------------------------------------------------------|
| You: add a timeout to DoorsOpen                            |
|   [+] Instructions               0.9k   same as before     |
|   [+] lift.graphml               1.4k   changed            |
|   [-] notes.md                   0.3k   new                |
|       | The doors close after 5 s unless the sensor ...    |
| Assistant:                                                 |
|   [+] read: platform events      0.6k                      |
|   The doors close after 5 s, so I propose ...              |
|   [-] edit lift.graphml: new-transition    proposed        |
|       | Proposed: it waits for the user ...                |
|       | +     TIMEOUT -> Idle / close_doors()              |
|       | {"op":"new-transition","source":"DoorsOpen", ...}  |
|       [Show Diff]  [Apply]  [Reject]                       |
|------------------------------------------------------------|
| Next request: 3 parts, about 4.1k           [Show Request] |
| [ message ...                                    ] [Send]  |
| 12.4k in, 0.8k out, 3 requests                     [Stop]  |
+------------------------------------------------------------+
```

* The sizes are estimates in tokens, by the bytes of the text; the totals are those the server tells.
* A changed item replaces its older text in the request. The older block stays, marked *no longer
  sent*: the server gets the whole dialog each time, and an old diagram would cost and mislead.
* *Show Request* opens the next request as a read-only text tab, without the key.
* The context menu of a block takes it out of the later requests.

*New*: About This Document, About the Selection, About the Project, With Files... *Extend to Project* is seen
while a document of the dialog is in a project and the dialog is not.

* An open proposal is open at first, every other block closed. Its state is *proposed*, *applied*, *rejected*,
  *in the draft* that a later edit goes on from, or *outdated*.
* The answers of one message, one a request, are drawn as one.

* The dock is one for the window and stays when the tabs change; it is closed until it is opened first, and the
  first dialog starts then, about the active document. It stands at the right in a column of its own.
* Return sends, Shift+Return starts a new line. A message not sent stays in the input.
* The selection comes with its document. A comparison and a record are not taken.
* The item of a tab without a file follows the tab, and its file once it is saved; the tab closed without a file
  leaves the dialog. A closed tab with a file gives the text of the file.
* The answers are Markdown. They load no pictures, and a link is opened only after its address was shown.

## The server log

*Show Request* shows what will be sent, readable. The server log shows what went over the wire, for the search of
a problem of a server, a model or the editor: `[Server Log]` under an answer opens its requests, *Assistant > Show
Server Log* all of the dialog, a running one too.

```
===== request 1 =====
2027-01-01 12:01:05.123
POST https://api.example.com/v1/chat/completions
Content-Type: application/json
Authorization: Bearer ***

{ "messages": [ ... ], "model": "...", "stream": true }     the JSON sent, indented

===== answer 1 =====
HTTP 200 OK
first bytes after 0.6 s
ended after 3.2 s
Content-Type: text/event-stream

data: {"choices":[{"delta":{"content":"The"}}]}             the bytes as they came
```

* A request repeated after 429 or 5xx is one of its own. What the network library adds itself (Host,
  Content-Length) is not seen.
* The key is `***` wherever it stands; the data of a picture is `<N bytes>`.
* It is in memory only, 32 MB of a dialog, the oldest dropped first; not in the kept dialogs nor in *Save as
  Markdown*.

## A long dialog

A dialog near the limit of its model is summarized, in the open: nothing is shortened or dropped unless the
user asks.

```
|------------------------------------------------------------|
| This dialog takes 58k of the 64k tokens of the model.      |
|   [Summarize...]   [New Dialog with This Context]          |
|------------------------------------------------------------|
          | Summarize...: one request, its text shown
          v
|   [-] Summary of messages 1-14   0.6k   made by the model  |
|       | Agreed: the doors close after 5 s (timer1).        |
|       | Applied: the transition DoorsOpen -> Idle.         |
|       | Open: the door sensor.                             |
|       [Use]  [Edit]  [Discard]                             |
|   messages 1-14                  no longer sent            |
```

* The bar comes at `ASSISTANT_LIMIT_WARN` of the context size, or when the server refuses a request as too
  long; a message that would not fit is not sent.
* The summary is a block as any other: its exact text is seen, it may be edited, and it is sent only after
  *Use*. The older messages stay in the dialog, marked *no longer sent*; removing the summary sends them
  again.
* The last messages of the user and the open proposals are not summarized; nor are the items of the
  context, which are sent in full.
* The summary keeps what was agreed, what was applied and what is open, in the language of the dialog.

## The instructions

The text the editor adds to a request: the role and the rules, the notation, the descriptions of the
tools, the refusals of the operations. The messages of the user are never translated.

| | Language |
|---|---|
| the instructions | English or Russian, by the letters of the first message; when it does not tell, the interface language; fixed for the dialog |
| of a user of another language | English, with the request to answer in the language of the user |
| the keywords of the notation, the names of the tools and their fields | always as they are |
| new names and comments | that of the diagram, not of the message; of an empty diagram, that of the message |

* `auto` of the profile is this rule; English or Russian keeps one language, for a model weak in the
  other.
* A fixed language keeps the beginning of the requests the same, so a server may reuse its cache.
* The two texts have the same sections and name the same tools; a test compares them.

## The menu

| Assistant (Alt+A) | |
|---|---|
| Show Assistant | the dock |
| New Dialog > | the kinds above |
| Ask about the Selection | adds the selection to the dialog and moves to the input |
| Explain the Finding | the current row of the Diagnostics |
| Show Server Log | the HTTP requests and answers of the dialog |
| Models... | Preferences > Models |

*Explain the Finding* adds the finding with its document and proposes a message; the user sends it.

## The profiles

| Field | |
|---|---|
| name | shown in the lists, unique |
| protocol | `chat-completions` or `messages`; `replay` in the tests |
| url, model | |
| key | `env:NAME` or `file:PATH`; empty for a local server |
| max tokens, timeout, effort | of one request |
| context size | the limit of the model in tokens; empty when not known |
| requests | the limit of one message of the user, the tools included |
| pictures | the model reads pictures |
| instructions | their language: auto, English, Russian |
| prices | of a million tokens read, read from the cache, written; for the cost only |

```
 Preferences > Models: ModelsPage --- a copy --- apply() ---> LlmProfiles ---> QSettings
                                                                 |             models/profiles, models/default
   PluginParameterDialog: one list <--- the profiles ------------+             plugins/<id>/model
            | the choice                                         |
            v                                                    v
   the parameters named by the llm block of plugin.json,  the llm block of request.json
```

The key is read when a request is sent or a plugin starts and is never stored, shown or logged. The
answers come as a stream; a request is repeated on 429 and 5xx with a growing pause.

HTTPS needs a TLS library of Qt. Without it the profile shows the reason and the servers over HTTP still
work. The proxy of the system is used.

| Build | TLS |
|---|---|
| Linux, macOS | the system one |
| Windows, MXE (the installer) | OpenSSL 3.5 linked by the Qt of the image (3.0.2 in an image built before December 2026) |
| Windows, MSVC with the Qt of vcpkg | OpenSSL 3.5, linked by default and copied into the zip by `build-toolchain.bat` |
| Windows, MSVC with the official Qt 5.15.2 | none: it takes OpenSSL 1.1.1 only, no longer supported; HTTP only |

OpenSSL 3.5 is supported until April 2030, 3.0 has not been since September 2026. The image build puts it over
the snapshot of MXE; the package build stops without it and prints its version; the MSVC build notes its
absence. A release with the assistant is tried once over HTTPS on Windows 10 and Windows 7 (the root
certificates are those of the system).

## The dialogs kept

```
box/                                                        the user data folder/
  CYBERIADA.md                                                assistant/*.json   dialogs without a file
  box.graphml                                                 usage.json         the use of the models
  .cyberiada/.gitignore          "*", written once
  .cyberiada/dialogs/2027-01-01-add-a-timeout.json
```

| The dialog is | Its folder |
|---|---|
| about a project, or its first document is in one | of `CYBERIADA.md` |
| about other files | of the first document |
| without a file, or the folder cannot be written | the user data folder, `assistant` |

* The place is chosen by the first message and stays; *Extend to Project* moves the file to the project.
* The paths inside are relative to the folder, so the dialogs move with it. Delete the `.gitignore` to share them.
* *History*: the dialogs about the active document or its project, or all; the place of each, *Show in Folder*. The
  folders are remembered per user, so the dialogs of a folder never used here are seen from its own files.
* Preferences > Models, *Keep the dialogs of the assistant*: on at first. Off writes nothing; the files there stay.

## The use of the models

```
 AssistantLoop --- each answer ------------------------> LlmUsage ---> usage.json ---> Preferences > Models
 PluginRunner <--- CYBERIADA_PRO_USAGE, a file --- plugin    ^
      +------------- at the end of the run ------------------+
```

A row is a day, a server, a model and who asked; the key and the texts are not in it. The tokens from the cache of the
server are a part of the input. The profile may have the prices of a million tokens: the cost is counted at the prices of
now, without a currency. The batch mode counts nothing. Two editors write one after another, by a lock.

## The edits

The code is `DocumentOperations`: no GUI, a class of operations for a kind of documents. The tool `edit` takes a document, the revision it was read at and a list of operations. They are
applied to a copy, all or none.

```
 model            AssistantTools          DocumentOperations           tab
   | edit(doc, rev, ops)  |                      |                       |
   |--------------------->| rev is current?      |                       |
   |   no: "read again" <-|                      |                       |
   |                      |--- the copy, ops --->| resolve the names,    |
   |                      |                      | apply, place the new  |
   |                      |<-- result or the ----| elements, check       |
   |<-- operation 2: no --|    first failure     |                       |
   |    element "Idel"    |                      |                       |
   |                      |  Review: a proposal, applied by the user     |
   |                      |  Direct: at once ------- one DocumentStep -->|
```

| Operation | Fields |
|---|---|
| `new-state`, `new-pseudostate`, `new-comment`, `new-machine` | parent, kind, name, text, on; entry, exit, of (a submachine) of a state |
| `new-transition` | source, target, event, guard, flag, action |
| `set-transition` | transition; the fields to change, source and target included |
| `set-behaviour`, `delete-behaviour` | element, `entry`, `exit` or event and guard; action |
| `rename`, `move`, `delete` | element; name; parent |
| `set-text` | comment, text, on |
| `set-meta` | name, value |
| `lay-out` | |
| `place` | element, at; `at` of a new element too |

* The operations are JSON objects, called by the tools of the protocol; a server without tools gets
  them asked for in a fenced block.
* An element is named by its full address of `TEXT-notation.md` (`Lift::Moving::Up`; the machine left
  out when the document has one), a transition by its reference. The names are those of the document as
  read, then those the call itself made: by their path, or by a label (`"as": "x"`, then `$x`). No identifiers.
  The quotes and the outer part of a path may be left out where one element only fits.
* The revision is a hash of the text the model read, an attribute of its `<item>`. The view state and the places
  are not in the text, so a move on the canvas outdates nothing.
* No coordinates: the new elements are placed by the geometry update of `libcyberiadaml`, the others
  stay. A document without geometry is laid out as a whole by an edit that makes an element (The diagrams drawn).
* The operations go through the functions of the model the batch verbs use, so the rules of the
  editor (`EDIT-SEM`, `EDIT-STRUCT`) refuse what they refuse a user.
* A failure tells the operation, the reason and the nearest names. A done edit tells the lines changed and the
  findings of Check that were not there before it.
* A proposal keeps its operations, not its result: Apply runs them on the document as it is then, so it works from
  History too. The edits of a document add up in one proposal, its draft (The diagrams drawn); of a plugin session each
  one is a request of its own, and a later one takes the place of the one before it.

| Mode | An edit |
|---|---|
| Ask | is not offered to the model |
| Review (default) | is a proposal: Show Diff opens the diagram diff tab, Apply makes it one undo step |
| Direct | is applied at once, one undo step, and its elements are selected |

* The document is not locked during a dialog. A proposal of an older revision is marked outdated and
  is not applied.
* A read-only tab, an inspection and a tab locked by a plugin refuse the edits.

## The tools

| Tool | Gives | Context |
|---|---|---|
| `read` | an item or a file of the scope, with its revision | both |
| `list` | the files of the project by role | project |
| `interface` | the events and the methods of the program (`ProgramInterface`) | both; refused without a platform |
| `check` | the findings of F7 for a document | both |
| `edit` | the operations above | both, not in Ask |
| `create` | a new document of a name: a diagram by operations, or a text | both, not in Ask |
| `<plugin>-<action>` | the output or the findings of an action of an allowed plugin | both |

`create` takes the file name and the whole text, Markdown, a program or a data file, or the operations of a new state machine
diagram (`.graphml`).

* The name is relative to the folder of the project, in a constructed context to that of its first document; its folders
  may be new. Refused: a name outside the folder, by a link too, a hidden one, an extension the editor does not open, and a file or an open tab that is there already.
* A proposal in Review, with its text in the block and Show Diff. Apply, or Direct at once, makes a tab of the file; the
  disk is changed by the user's save only. The dialog goes on with the document as its item.
* The file is looked for again on Apply: one that came meanwhile makes the proposal outdated. One that came before the
  save is asked about, as any file changed on the disk.
* The project lists the file once `CYBERIADA.md` has a link to it with one of its roles: the instructions ask for an
  `edit`. A text of no role gets a link without a title, which is for the reader only.

No tool of the editor runs a program, uses git or the network, deletes or saves a file. The answers of the tools are in English
whatever the language of the instructions: a model reads them, the user sees them in the blocks.

```
 user ---> request ---> answer with calls ---> the tools run ---> request with their results ---> ... ---> answer
                |                                                      |
                +---- the limit of the profile, requests per message --+--> a note and [Send Again], which goes on
```

* A server that refuses the tools gets the calls asked for as ```` ```tool ```` blocks (the section Calls of the
  instructions); this is found out by its refusal and kept while the profile stays.
* What a model thought before its calls is sent back to the same server and model only: some require it.
* A document read again replaces its older reading in the request, as an item does.

### The plugins as tools

An action with `tool` in `plugin.json`, its description for a model, is a tool once the user has checked *The
assistant may run it* of its plugin in the Plugin Manager (not checked at first; a plugin is a program with the
rights of the user).

* It only reads: one-shot, the result `log` or `diagnostics`, without `save`, `cwd` and `meta`. What it finds the
  model changes by `edit`.
* The model gives `document` and the parameters of the types string, text, int, double, bool and enum. The secrets,
  the files and the folders are the user's: the stored values are taken, and a required one without a value
  refuses the call.
* The calls of an answer go one after another, as a document has one run at a time. Stop cancels the run and leaves
  the calls after it.
* A document that is not open is opened in a tab, as for an edit.

### The diagrams drawn

Stage 7 (`EDIT-LLM-31..36`), done. A description or a picture into a diagram is a translation between the
languages of the editor (`STRATEGY.md`), so the assistant draws by itself, by the operations of `edit`. There is no second
format: the model reads CyberiadaML-Text and answers by operations, for a new diagram too.

```
 model                 AssistantTools                                     user
   | create(lift.graphml, |                                                |
   |   operations)        |                                                |
   |--------------------->| DRAFT: a copy of the document, revision r1     |
   |<- r1, findings ------|   no places yet: laid out as a whole           |
   | read, check -------->| of the draft                                   |
   | edit(r1, operations) |                                                |
   |--------------------->| the draft goes on, revision r2                 |
   |<- r2, findings ------|                                                |
   | the answer --------->| one card, one diff from the document --------->| Apply: one undo step
   |                      |                                                | Reject: the draft is dropped
```

**The tries before it** (2027-01-01, `deepseek-flash`, one run each):

| Task | Mode | What came | What is missing |
|---|---|---|---|
| `lift` redrawn by guidelines | Direct | right, 6 requests | 2 edits refused: an initial named as its line is read, a transition named without its guard |
| a coffee machine in an empty machine, 9 states, 15 transitions | Direct | complete, no findings | 1 edit refused: `initial`; the document has no geometry, so the elements lie on each other |
| the same | Review | complete, 6 requests | the second edit replaced the first, so all the operations were sent again; `check` looked at the document, not at the proposal |

**The draft.** In Review the edits of a document add up:

* The first edit opens a draft, the later ones go on from it; each returns the new revision. `read`, `check` and `interface` give
  the draft and say so.
* The card of the draft shows one diff, from the document to the draft. Apply is one undo step, Reject drops all of it. The
  next edit after either begins from the document.
* The draft keeps the operations of its edits; Apply runs them in turn on the document. The document changed by the user makes
  the draft outdated, as a proposal now.
* An edit of the revision of the document is refused while a draft is open, its reason tells the revision of the draft.
* In Direct each edit is applied at once. An edit that goes on from one of the same message that laid the whole diagram out
  lays it out again.

**The names.** Everything the model reads, it may write back:

| Read | Taken now | To be taken too |
|---|---|---|
| `initial -> Idle`, `initial init -> Idle` | `#initial -> Idle`, `init -> Idle` | the line as read, its container before it: `Ready::initial` |
| `FLOOR_SENSOR [floor == target] -> DoorsOpen` | with the guard | without it, when one transition only fits; else the refusal gives the guards |

**The places.** The model gives no coordinates.

| | |
|---|---|
| a document without geometry, a new one | the full layout |
| a document with geometry | the elements keep their places, the new ones are laid out around them, as now |
| the operation `lay-out` | the full layout again: when the user asks to lay out or to redraw the diagram as a whole |

The routes of an edit are orthogonal. The places are chosen once for a draft, after its last edit.

**A new diagram.** `create` takes a name with the extension `graphml` and the operations instead of the text. The document begins as
*New diagram* of the menu does, with a machine named as the file until `new-machine` names it; `set-meta` chooses the language
and the platform. It is a draft with the diff from an empty one,
then a tab, not saved (`EDIT-LLM-28`).

**A picture.** The user adds it to the dialog (as now). For a drawn diagram the operation of a new element may have `at`: its box
in the pixels of the picture, `[left, top, right, bottom]`. The boxes are the seed of `arrange_geometry`: the order, the
directions and the proportions are of the picture, the sizes and the routes of the layout. The elements without a box are laid in by
the flow; no box at all gives the full layout. `place` gives the box of an element made before. A model that sees no picture is told to say so and to draw nothing.

* The result of `create` asks to compare the lines with the picture, and for the boxes when there are none: the instructions
  alone were not enough in the tries.
* The layout pushes apart what overlaps, and the whole drawing with it. So a state without a box gets the one around its
  elements, and the box of a mark on a state beside it is dropped: one such mark made a diagram 2.3 times as wide.

**The correction.** An edit returns the findings of Check it caused, as now, and the instructions ask to correct them before the
answer and to compare a drawn picture once more with the diagram. The number of requests of the profile limits it: a draft
with findings left stays a draft, its card tells them.

**Against HSM Maker** (2027-01-01, `deepseek-flash`). Exact: the same states, transitions and actions as in the reference
diagram. Tokens are the mean of a run, in / out:

| Task | HSM Maker | | The assistant, before `EDIT-LLM-37` | | The assistant | |
|---|---|---|---|---|---|---|
| a diagram by a description | 5 of 5 | 2.9k / 2.5k | 5 of 5 | 21.9k / 4.4k | 3 of 5 | 14.9k / 6.4k |
| a change of `lift` | 5 of 5 | 2.3k / 1.7k | 5 of 5 | 16.9k / 1.4k | 5 of 5 | 8.6k / 1.5k |
| the picture of `lift` | 2 of 10 | 9.8k / 23.6k | 5 of 10 | 46.7k / 18.0k | 8 of 10 | 30.7k / 13.9k |
| the picture of the coffee machine | 7 of 10 | 11.0k / 28.4k | 3 of 10 | 38.5k / 9.2k | 4 of 10 | 18.4k / 9.6k |

* A third to a half of the input is saved, one or two requests of a message: the check is not asked for any more. The self-transition drawn as an
  internal one is left in 1 run of 10 of `lift`; HSM Maker makes it in 7.
* The description once more, 20 runs of each: 15 exact before (24.9k in), 17 now (15.6k in). The 3 of 5 is the spread, the
  shorter dialog costs nothing. What is missed: the action of an initial moved into the entry of its state.
* The coffee machine by its picture is a matter of the size: 3052 x 1882 pixels, small texts, `=` read as `+=`, underscores lost.
  9 exact of 20 by the whole picture (the two series), 4 of 10 with more advice in the message, 10 of 10 with the
  picture and its four overlapping parts, for 56k in and 29k out in place of 19k and 10k. *Open: the editor cuts a large
  picture itself.*
* HSM Maker gave no diagram in 2 runs of 20 by a picture, the assistant in none after the change, in 1 before it.
* More tokens do not make a better diagram by themselves: the assistant sends its instructions, tools and dialog with each
  request; most of it may come from the cache of a server.

**The plugin of HSM Maker** is out of the packages, as the one of git: of its deb, of the Windows zip and installer, of the
macOS image. The command line program stays, in its deb and its wheel; `hsm-maker --install-editor-plugin` of the wheel adds
the plugin for who wants it.

| Part | |
|---|---|
| 7a, done | the draft, the names |
| 7b, done | the places: the layout of a new drawing, `lay-out`, the orthogonal routes |
| 7c, done | `create` of a diagram |
| 7d, done | the picture with `at` and `place` |
| 7e, done | the comparison with HSM Maker, its plugin retires |

### The runs handed over

Stage 8 (`EDIT-LLM-38..42`, `EDIT-PLUG-74`). The assistant writes the task of a process or of an agent, the user starts it, the
outcome comes back to the dialog.

```
 user            assistant                 window                         plugin
  | "try it on the  |                         |                              |
  |  slow motor"    |                         |                              |
  |---------------->| <plugin>-<action>       |                              |
  |                 |   (document, values) -->| a card: proposed             |
  |<------------------------------------------|                              |
  | Run... ---------------------------------->| the dialog of the plugin,    |
  |  (the values may be corrected)            | filled in; OK -------------->| the process
  |                 |                         |                              | or the agent
  |  the dialog with the model may go on      |<------ the questions --------|
  |<-- the card: done, the outcome -----------|<------ the outcome ----------|
  | the next message ->| the outcome          |                              |
```

```
|   [-] hsm-to-c-scenario lift.graphml       proposed        |
|       | main: Lift                                         |
|       [Run...]  [Reject]                                   |
|   [-] cybersphere-agents-session dev.graphml   asks        |
|       | May I change the file main.c?                      |
|       [Answer...]  [Stop]                                  |
```

**The descriptor.** A one-shot or a session action with `hand_over`, its description for a model, is handed over: any result, with
`save`, `cwd` and `meta` too, since the user starts it. `tool` stays for what the model runs by itself; an action has one of
the two. An editor without it ignores the field. There is no field of the kind: a process and an activity get the same card.

**The card** is the call of the tool, so its state is kept and sent with the dialog as the one of an edit:

| State of a card | Buttons | The model reads |
|---|---|---|
| proposed | Run..., Reject | the user has not started it yet |
| running | Stop | it is running |
| asks | Answer..., Stop | the same |
| done | | the outcome: the output or the findings, the files made |
| failed | Run..., Reject | the reason |
| rejected | | the user rejected it |

* Only the user starts a run, in Direct too. Nothing is sent to the model when it ends: the outcome goes with the next
  message, in place of the answer of the call. No chain of runs is approved at once.
* Run... always opens the dialog of the plugin: stored values, those of the model over them. What the model may not give (the
  files, the folders, the secrets, the parameters of the `llm` block: the server and the model) is the user's. Cancel leaves the card as it is.
* The plugin gets the values and the document. The dialog itself is not given unless the user adds it in the dialog of the
  plugin.
* The document is the one in the tab when the run starts, so a draft is to be applied first: the card refuses to start
  while its document has an open proposal.
* The run is an ordinary one: its output, its session and its marks are in the Plugins dock. Closing the editor or Stop ends it.
  A card of a dialog opened again whose run is gone is failed, *the run was not followed to its end*.
* The tools are offered once the user allowed the plugin (*The assistant may run it* becomes *The assistant may use it*), and
  not in Ask. The MCP server gives none.

**The questions.** A question of a session is on the card as well as in the dock. *Answer...* opens a small dialog: the question, its
choices or a field, and *Propose an Answer*, which asks the model with the dialog and puts its answer into the field. The user
sends it. The proposal is a request of its own, not a message of the dialog; its use is counted.

```
+- Cybersphere Agents asks ----------------------------------+
| May I change the file main.c?                              |
| [ yes, but keep the comments                             ] |
| [Propose an Answer]                     [Send]  [Cancel]   |
+------------------------------------------------------------+
```

**The plugins**

| Action | |
|---|---|
| `hsm-to-c` scenario; build | a run of the program on this computer by a scenario; a build |
| `hsm-to-python` run | the program run with its events |
| `fa-dispatcher` test | the tapes of a tests file |
| `cybersphere-agents` session | a task for the agent of the diagram |

An upload to a board is not handed over at first: it changes a thing in the world, and the port is the user's anyway.

| Batch | |
|---|---|
| `assistant run [parameter=value...]` | starts the open card and waits for its end or its question |
| `assistant answer <text>` | the answer to the question of the card, then the same wait |
| `assistant reject` | as for an edit |
| `--dump-assistant` | the cards with their states and outcomes |

| Part | |
|---|---|
| 8a, done | `hand_over`, the card, the run and its outcome |
| 8b, done | the questions on the card, Propose an Answer |
| 8c, done | the plugins |

### The MCP server

```
 another agent <--- stdin, stdout: a JSON-RPC message a line ---> CyberiadaPro --mcp <scope>
                                                                    McpServer ---> AssistantTools ---> files
```

`CyberiadaPro --mcp [--mcp-edits] <files...>`, or the `CYBERIADA.md` of a project or its folder, gives the tools
above to a program that speaks the [Model Context Protocol](https://modelcontextprotocol.io/specification). It
opens no window, asks nothing and ends with its stdin. A client starts it by its settings:

```json
{"mcpServers": {"cyberiada": {"command": "CyberiadaPro", "args": ["--mcp", "/home/me/box/CYBERIADA.md"]}}}
```

* The scope is that of a dialog: the documents given or the files of the project.
* `read`, `check`, `interface`, `list`; `edit` and `create` with `--mcp-edits` only, written to the file at once: there is nobody to
  review it here, the client asks its own user. The file of the disk is the document, a tab of an editor open beside
  tells of the change as of any other.
* The plugins are not given: a client runs programs by its own means.
* The revision 2026-07-28 (each request with its version, `server/discover`), and those with `initialize`:
  2025-11-25, 2025-06-18, 2024-11-05.
* `instructions` are the sections Server of `assistant/en.md` and the notation, nothing of the dialog or the review. A
  client may leave them out, so the description of `edit` has the operations itself.
* For a user: `docs/MCP.md`.

## Trust

* The first request of a project to a server that is not local asks, naming the server and the items;
  the answer is kept per project and profile.
* A text of the project may hold instructions for the model: hence Review by default and tools that
  reach nothing outside the scope. A path out of it is refused, a link followed included.
* A dialog beside its project holds the texts sent; a `.gitignore` keeps it out of the commits.
* A dialog may come with a folder from another person: a dialog tells by a random id who kept it. In one of
  another user the items outside of the folder are left out and Direct becomes Review: a text of another hand must not send or change files.

## The plugins

| | One-shot | Session |
|---|---|---|
| the profile | the `llm` block of `plugin.json` fills the parameters of the plugin | the same |
| the settings, the context | `request.json` | `request.json`; `context/list`, `context/read` |
| the edits | the result, as now | `document/edit`, `document/check`, `document/interface` |

`PluginContext` answers them by the tools of the assistant. A session action declares its `edits`; it does not
lock its document, and the user chooses the mode in its dialog. `llm/complete`, a request sent by the editor
for a plugin without a client, is left for later: the plugins get the key.

## Batch mode and tests

| Verb | |
|---|---|
| `assistant new [files <file>...\|selection\|project]` | a new dialog |
| `assistant ask <text>` | sends a message and waits for the end |
| `assistant mode ask\|review\|direct` | what the model may do |
| `assistant plugins on\|off` | the actions with `tool` or `hand_over` of all the plugins found; off at first |
| `assistant add\|remove <file>`, `assistant extend` | the context |
| `assistant apply\|reject` | the last open proposal |
| `assistant summarize` | makes the summary and uses it |

* `--llm-profile <file>`: a profile as JSON, its fields those of the `llm` block of `request.json` with
  `name` and `key`; without it the assistant sends nothing, a plugin uses its own values. The profiles of the
  user are not read.
* `--dump-assistant`: the context, the messages, the blocks with their texts (the instructions by name), the
  totals, the calls with their answers and states.
* `--dump-server-log`: the server log without the times; the answers of `replay` in it are those of the file.
* The batch mode keeps no dialog and asks for no permission: the profile is given for the run.
* The protocol `replay` answers from a file, the `url` of the profile: a JSON list, an item per request, a string
  or `{"text", "calls", "error", "too_long", "truncated", "input", "output"}`, a call being
  `{"name", "arguments"}`. The tests need no server and no key. The client itself is tested against a server on localhost.

## Code layout

| File | |
|---|---|
| `assistant/en.md`, `assistant/ru.md` | the instructions, in the resources |
| `llm_profiles.*`, `llm_client.*` | the profiles; the protocols, the stream, `replay` |
| `llm_usage.*` | the use of the models |
| `dialogs/models_page.*`, `dialogs/usage_view.*` | Preferences > Models |
| `assistant_context.*` | the items, the scope |
| `assistant_tools.*`, `document_operations.*` | the tools; the operations |
| `assistant_dialog.*`, `assistant_loop.*` | the dialog and its file; the loop |
| `assistant_view.*`, `dialogs/assistant_history_dialog.*`, `smeditor_window_assistant.cpp` | the dock; History; the window |
| `mcp_server.*`, `batch_mcp.*` | the MCP protocol; the mode `--mcp` |
| `batch_assistant.*` | the verbs, the dump |

All but the page, the dock, the window and the batch files are free of the GUI. The writer of CyberiadaML-Text is a module of
`libcyberiadaml` (`cyb_text.c`), wrapped by `libcyberiadamlpp`:

```c
int cyberiada_encode_text(CyberiadaDocument* doc, int flags, char** buffer, size_t* buffer_size);
int cyberiada_find_text_reference(CyberiadaDocument* doc, const char* reference,
                                  CyberiadaNode** node, CyberiadaEdge** edge);
```

Both are experimental until the notation is approved; the reader comes later.

## Stages

| Stage | |
|---|---|
| 1, done | the profiles, the `llm` block; `cybersphere-hsm-maker` (its descriptor only) and `cybersphere-agents` (its model is `provider:name`, so it learns to take a URL) moved to them |
| 2, done | the writer in `libcyberiadaml`, the client, the dock, the constructed context, the mode Ask, the summary, OpenSSL 3.5 in the MXE image |
| 3, done | the operations of the state machine diagrams, Review and Direct |
| 4, done | the project context |
| 5, done | session protocol 3: the context and the edits for the plugins |
| 6, done | the edits of the architectures, the data and the texts; the plugins as tools; MCP |
| 7, done | the diagrams drawn: the draft, new ones, redrawn ones, by a picture; the plugin of HSM Maker retires |
| 8, done | the runs handed over: the card, the processes, an agent with its questions |

## Decisions of 0.1

* The loop runs in the editor, in C++, and stays small; a complex agent is a plugin.
* The model edits by operations and reads a text notation. The notation is a draft standard in
  `cyberiadaml-compat-tests`; the format of HSM Maker is not kept.
* The writer goes into `libcyberiadaml`, not into a library of its own: it needs the document and the
  action code of that library, and nobody needs the notation without them.
* The plugins get the key, the settings and the context.
* Two kinds of context over one model; a new dialog starts with the active document; the items are
  live and everything sent is seen in the blocks; no named sets of items at first.
* Review is the default mode.
* A block `llm` in `plugin.json`, not a parameter type: an editor before it refuses a plugin with an
  unknown type and only warns of an unknown field.

## Decisions of 0.2

* The instructions follow the language of the user, as those of HSM Maker do, instead of English only: the
  answers and the new names stay in one language, and the block shown is readable to the user.
* The new names follow the diagram: a Russian question about an English diagram gives English names.

## Decisions of 0.3

* A long dialog is summarized, explicitly: asked by the user, seen and editable before it is used.
* OpenSSL on Windows, not the TLS of the system: Windows 7 has no TLS 1.3 there. The MSVC build gets it from
  vcpkg.

## Decisions of 0.7

* A proposal is its operations with a revision, not a stored document: the places the user moved the elements to
  meanwhile are kept.
* The scope of a project is what `CYBERIADA.md` lists, not its folder: the user sees the whole of it in one block.
* An edit of a file that is not open opens it in a tab, not saved. The spec before allowed the open ones only; the
  user decides by Apply anyway, and in Direct sees the tab.
* The tools are offered in the mode Ask too, but for `edit`.

## Decisions of 0.9

* The plugins as tools only read. A plugin that changes the document locks it and brings its own window of the
  result; the edits of a model go one way, by `edit` with its review.
* The permission is of a plugin, not of a run: a question at each call would be answered without reading.
* The MCP server is a run of its own, not a port of the open editor: no address to guard, and the agent works on
  files as on the rest of its project.

## Decisions of 0.13

* The user is between the assistant and a plugin: the assistant writes the task, the user starts each run.
* The first case is a diagram redrawn by the guidelines of the dialog.
* The user answers the questions of an agent; the assistant may propose the answer.

## Decisions of 0.14

* The assistant draws all the diagrams; 0.13 gave them to HSM Maker. A description into a diagram needs no other language, process
  or aim, so it is the editor's.
* A card is for a process or an activity. A translation is a tool, as now.

## Decisions of 0.15

* The operations draw a new diagram too: the tries made a whole one without a fault, and a reader of CyberiadaML-Text would be a
  second way to change a document, which has to guess what was renamed.
* The edits of Review add up in a draft instead of replacing each other.
