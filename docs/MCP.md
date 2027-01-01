# The Diagrams for Other Agents (MCP)

**Document version:** 0.3 (2027-01-01), a new diagram by `create`; 0.2 (2027-01-01), `create`

An agent that speaks the Model Context Protocol reads, checks and changes the diagrams by the tools of CyberiadaPro.
This is the guide for its user; how the server works inside is in `ASSISTANT.md`, The MCP server.

```
 the agent, with its model <--- stdin, stdout ---> CyberiadaPro --mcp <files> ---> the files
```

The agent starts the server and ends it. The server has no window, opens no network port and needs no model.

## Setup

Add the server to the settings of the agent. Most clients take this form; the file and its place are in their
documentation:

```json
{
  "mcpServers": {
    "cyberiada": {
      "command": "CyberiadaPro",
      "args": ["--mcp", "--mcp-edits", "/home/me/box/CYBERIADA.md"]
    }
  }
}
```

| Argument | |
|---|---|
| `CYBERIADA.md` or its folder | the files of the project listed there |
| `<file> ...` | these files only |
| `--mcp-edits` | allows the changes; without it the agent only reads |

Give full paths: the agent may start the server in any folder. When the program is not in `PATH`, give its full
path as `command`.

## The tools

| Tool | |
|---|---|
| `read` | a document with its revision, a state machine diagram as text |
| `check` | the problems the editor finds, as F7 |
| `interface` | the events and the functions of the platform of a diagram |
| `list` | the files of the project by role; with a project only |
| `edit` | the changes by operations; with `--mcp-edits` only |
| `create` | a new document, a state machine diagram by the operations of `edit` or a text, by its name in the folder of the project or of the first file; with `--mcp-edits` only. An existing file is never written over |

The server tells the agent the notation and the operations itself. `CYBERIADA.md` is what it learns of the project, so
describe the project there (`PROJECT.md`).

## The rules of the agent

An agent that also works on files may change a `.graphml` by hand and break it. Put this into its rules file
(`AGENTS.md` or the like):

```
- Read and change the .graphml diagrams by the cyberiada tools only, never as files.
- Read a diagram before an edit; after it run `check` and correct the problems it finds.
- Look into `interface` before using a new event or function of the platform.
```

## The limits

* An edit is written to the file at once: no review, no undo. Keep the project in git and look at the difference there
  or by the diagram comparison of the editor.
* The server sees the files, not the editor open beside: save there before the agent works. The editor tells when a
  file of an open tab was changed on the disk.
* An edit of a document changed since it was read is refused: the agent reads it again.
* A file made by `create` is in the scope until the server ends; to keep it there, give it a role in `CYBERIADA.md`.
* The files outside of the scope and the plugins are not available.

## When it does not work

Start the server by hand: `CyberiadaPro --mcp <files>` waits silently for messages, Ctrl+D ends it (Ctrl+Z and Enter on
Windows). A wrong file is told at once, with the exit code 1.
