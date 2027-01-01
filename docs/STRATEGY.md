# The Editor and the Plugins — Strategy

**Document version:** 0.2 (2027-01-01), `hand_over`; 0.1 (2027-01-01), the three kinds of work, the border, the destiny of HSM Maker

What belongs to the editor, what to a plugin, and why. How the plugins work is in `PLUGINS.md`, the assistant in
`ASSISTANT.md`, the documents of a project in `PROJECT.md`. This document decides only where a new function goes.

**The editor is the place of the user's activity: it holds the documents, translates between its own languages and lets a
model take part. A plugin brings another language, a process or an activity of its own.**

```
        the aim ----------------- ACTIVITY: what to do next, is the aim reached? -----------------+
                                                                                                  |
 +- the editor ------------------------------------------------------------------+                |
 |  ontology <-----> data <-----> architecture <-----> program      words        |                |
 |  what is true     measured     what is built        how it is controlled      |                |
 |                   ^       TRANSLATION between the own languages               |                |
 +-------------------|------------------------------------|----------------------+                |
                     |                                    | TRANSLATION into another language     |
                     | new data                           v                                       |
                     |                               C, Python, a ROS 2 package, a firmware       |
                     |                                    |                                       |
                     +---------- PROCESS -----------------+  <------------------------------------+
                         in the world, real or virtual
```

## The documents

The project has four domains, each with its screens and its languages: the ontology, the data, the architecture, the
program (`PROJECT.md`). Ordinary words are a language of the editor too: the ontology, the comments and `CYBERIADA.md` are
written in them.

| | |
|---|---|
| **source document** | edited by the user: a diagram, an architecture, `data.json` |
| **derived document** | made from a source and made again when it changes: the C code, the package, the firmware |

Generated code is the same program in another language, so it is a document, not a product. A product is the result of a
process: new data, a changed state of the world.

## The three kinds of work

| | Translation | Process | Activity |
|---|---|---|---|
| is about | an object: a model, a plan, a code | what happens in time | an aim |
| takes | documents | documents and a part of the world | an aim, the documents, the other two kinds |
| gives | a document in another language | new data, a changed state of the world | a result judged by the aim |
| is right when | the meaning is kept | it has happened | the aim is reached |
| made again | gives the same | gives new data | may go another way |
| now | one-shot actions | the sessions `driven` and `observed`; an upload, a scenario | the sessions `supervised` of the agents |

* They are nested: an activity uses processes and translations, a process needs translations before it.
* A good translation improves its source: the contradictions come out.
* An upload begins a process: the firmware enters the world there.
* The names of the routes - a target, a runner - are only names. There is no fixed list of roles, and a plugin may take
  several routes: `hsm-to-c` translates into C and runs the program on this computer and on the board.

## The border

| Work | Kind | Whose |
|---|---|---|
| Create Architecture, Sync, the calibration by a law | translation between the own languages | the editor |
| a description or a picture into a diagram | the same | the editor |
| a diagram into C, Python, a ROS 2 package; the checks of a platform | translation into another language | a plugin |
| build, upload, run, monitor, test on a tape or a fake robot | translation, process | a plugin |
| a Cybersphere agent | activity | a plugin |
| git, compare, the checks of the standard and the project | the care of the documents | the editor |

For a new function ask in this order:

1. Has it an aim of its own, for which it chooses its steps? A plugin.
2. Does it act on the world, real or virtual? A plugin.
3. Does it need a language, a compiler or a platform the editor does not know? A plugin.
4. Else it is the editor's.

The functions are not all moved into the editor, since the languages, the boards and the tools have their own programs and
releases, and their number grows.

## The assistant

The assistant is in the editor by its nature, not for speed only:

* It has no aim of its own. It takes part in the activity of the user, who decides the next step and the end.
* It translates between the words and the formal languages.
* It works with the relations between the domains, and only the editor holds them all.

| | The assistant | An agent |
|---|---|---|
| whose activity | the user's | its own, for the user |
| the next step | the user's, message by message | its own, by its diagram |
| the end | when the user is satisfied | when the task is done |

The reasons are for the dialog, the context, the tools and the review. The mind is outside: a model on a server, or another
agent through MCP.

**The limit of its growth: whose aim is it?** A function by which the assistant would set its next step itself, work
long alone or run chains of processes makes it an agent and belongs to a plugin.

## The trust

The kind decides it, not the name of the plugin, so a plugin never seen before is treated rightly.

| Kind | The assistant |
|---|---|
| translation | may run it once the user allowed the plugin: it changes only its own output |
| process | prepares it, the user starts it |
| activity | passes a part of the aim on, the user starts it, answers its questions and reviews its edits |

## What follows

| | |
|---|---|
| HSM Maker | its drawing is in the editor (`ASSISTANT.md`, The diagrams drawn); its plugin is out of the packages, as the one of git. The command line program stays |
| the descriptor | `tool` is a translation the assistant runs, `hand_over` a process or an activity the user starts (`EDIT-PLUG-74`). From what and into what is to be specified; the actions of now stay valid |
| the menus | may follow the kinds and the routes instead of the names of the plugins. To be discussed |
| several plugins for one route | the platform of the document chooses; else the user, once. Where the choice is kept is open |

## Open

* **The aim.** It is about the whole system, not one more domain, so its first place is `CYBERIADA.md`: in free words, with
  how to see that it is reached. There is no experience yet: it is tried in a project before anything is specified.
* **Simulation and measurement.** They are not the same: the data of a virtual process are not those of the world. What
  this means for the domain of the data is left for the discussion of the screens.

## Decisions of 0.1

* The plugins stay, with a stricter border; the editor does not take all their functions.
* Three kinds of work in place of a fixed set of roles.
* The words: translation, process, activity; a source and a derived document.
