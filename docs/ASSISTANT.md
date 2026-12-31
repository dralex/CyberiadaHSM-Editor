# The Language Model Assistant — Architecture

**Document version:** 0.6 (2027-01-01), the server log; 0.5 (2026-12-31), the dialog of stage 2 implemented: the client, the dock, the constructed
context, the summary; 0.4 (2026-12-31), stage 1 implemented; 0.3 (2026-12-31), the summary of a long dialog,
TLS on Windows; 0.2 (2026-12-31), the language of the instructions; 0.1 (2026-12-31), specified

The editor talks to a language model itself: a dialog about a file, a diagram or a project, whose
answers may change the open documents. The connection, the context and the edits are shared with
the plugins, so an agent brings only its own logic.

**The editor owns the connection, the context, the dialog and the edits; an agent owns its loop, its
prompts and its formats.**

This document is for the developers of the editor. The requirements are `EDIT-LLM-1..26` in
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
| May edit | the documents among the items | the open documents of the project |
| Outside a project | yes | no |

* The constructed context is the base; the project one adds the automatic items and the scope.
* *Extend to Project* widens the context and keeps the messages. There is no way back: the model has
  read the rest already.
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
|   [-] edit lift.graphml: +1 transition, 1 action changed   |
|       | new-transition DoorsOpen timer1.TIMEOUT -> Idle    |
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

*New*: About This Document, About the Selection, With Files..., and with stage 4 About the Project. The list of
the modes comes with stage 3, *Extend to Project* with stage 4: until then every dialog is an Ask about a
constructed context.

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

## The edits

The tool `edit` takes a document, the revision it was read at and a list of operations. They are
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
| `new-state`, `new-pseudostate`, `new-comment`, `new-machine` | parent, kind, name, text, on |
| `new-transition` | source, target, event, guard, flag, action |
| `set-transition` | transition; the fields to change, source and target included |
| `set-behaviour`, `delete-behaviour` | element, `entry`, `exit` or event and guard; action |
| `rename`, `move`, `delete` | element; name; parent |
| `set-text` | comment, text, on |
| `set-meta` | name, value |

* The operations are JSON objects, called by the tools of the protocol; a server without tools gets
  them asked for in a fenced block.
* An element is named by its full address of `TEXT-notation.md` (`Lift::Moving::Up`; the machine left
  out when the document has one), a transition by its reference. The names are those of the document as
  read, then those the call itself made. No identifiers.
* No coordinates: the new elements are placed by the geometry update of `libcyberiadaml`, the others
  stay. A document without geometry stays without it.
* The operations go through the functions of the model the batch verbs use, so the rules of the
  editor (`EDIT-SEM`, `EDIT-STRUCT`) refuse what they refuse a user.
* A failure tells the operation, the reason and the nearest names.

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
| `interface` | the events and the methods of the program (`ProgramInterface`) | both, with a platform |
| `check` | the findings of F7 for a document | both |
| `edit` | the operations above | both, not in Ask |

No tool runs a program, uses git or the network, deletes or saves a file.

## Trust

* The first request of a project to a server that is not local asks, naming the server and the items;
  the answer is kept per project and profile.
* A text of the project may hold instructions for the model: hence Review by default and tools that
  reach nothing outside the scope. A path out of it is refused, a link followed included.
* The dialogs are kept in the user data folder with the texts sent, not in the project; History deletes
  them. *Save as Markdown* writes one on request.

## The plugins

| | One-shot | Session |
|---|---|---|
| the profile | the `llm` block of `plugin.json` fills the parameters of the plugin | the same |
| the settings, the context | `request.json` | `request.json`; `context/list`, `context/read` |
| the edits | the result, as now | `document/edit`, `document/check` |

A session with `document/edit` does not lock its document. `llm/complete`, a request sent by the editor
for a plugin without a client, is left for later: the plugins get the key.

## Batch mode and tests

| Verb | |
|---|---|
| `assistant new [files <file>...\|selection\|project]` | a new dialog; `project` with stage 4 |
| `assistant ask <text>` | sends a message and waits for the end |
| `assistant mode ask\|review\|direct` | stage 3 |
| `assistant add\|remove <file>`, `assistant extend` | the context; `extend` with stage 4 |
| `assistant apply\|reject` | the open proposal, stage 3 |
| `assistant summarize` | makes the summary and uses it |

* `--llm-profile <file>`: a profile as JSON, its fields those of the `llm` block of `request.json` with
  `name` and `key`; without it the assistant sends nothing, a plugin uses its own values. The profiles of the
  user are not read.
* `--dump-assistant`: the context, the messages, the blocks with their texts (the instructions by name), the
  totals; later the tool calls and the proposals.
* `--dump-server-log`: the server log without the times; the answers of `replay` in it are those of the file.
* The batch mode keeps no dialog and asks for no permission: the profile is given for the run.
* The protocol `replay` answers from a file, the `url` of the profile: a JSON list, an item per request, a string
  or `{"text", "error", "too_long", "truncated", "input", "output"}`. The tests need no server and no key. The client itself is tested against a server on localhost.

## Code layout

| File | |
|---|---|
| `assistant/en.md`, `assistant/ru.md` | the instructions, in the resources |
| `llm_profiles.*`, `llm_client.*` | the profiles; the protocols, the stream, `replay` |
| `dialogs/models_page.*` | Preferences > Models |
| `assistant_context.*` | the items, the scope |
| `assistant_tools.*`, `document_operations.*` | the tools; the operations |
| `assistant_dialog.*`, `assistant_loop.*` | the dialog and its file; the loop |
| `assistant_view.*`, `dialogs/assistant_history_dialog.*`, `smeditor_window_assistant.cpp` | the dock; History; the window |
| `batch_assistant.*` | the verbs, the dump |

All but the page and the last two rows are free of the GUI. The writer of CyberiadaML-Text is a module of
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
| 2 | the writer in `libcyberiadaml`, the client, the dock, the constructed context, the mode Ask, the summary, OpenSSL 3.5 in the MXE image: done |
| 3 | the operations of the state machine diagrams, Review and Direct |
| 4 | the project context |
| 5 | session protocol 3: the context and the edits for the plugins |
| 6 | the edits of the architectures, the data and the texts; the plugins as tools; MCP |

`cybersphere-hsm-maker` moves to CyberiadaML-Text on its own, any time after stage 2.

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
