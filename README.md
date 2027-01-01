# CyberiadaPro — the Cyberiada Professional IDE and Hierarchical State Machines Editor

![The Cyberiada Logo](images/logo.png)

The IDE and the visual editor program for Cyberiada HSM graphs based on the Qt Framework.

The code is distributed under the GNU Public License (version 3), the documentation -- under
the GNU Free Documentation License (version 1.3).

## The Editor

The editor is able to create HSM diagrams and edit Cyberiada GraphML files.
It suports multiple HSM formats and has many drawing tools - HSM diagram
elements (states, pseudostate, transitions, etc.), view management (zoom,
pan), copy/paste, undo/redo, etc. Several documents are open at once in tabs,
with the clipboard shared between them.

The code in the actions, guards and formal
comments is highlighted by the `platformLanguage` of the document (C, C++, C#,
Python; the rules are in `syntax/`), chosen in Document > Language.
The informal comments in Markdown are highlighted as well (Document > Markup).

Each tab has a mode (Document > Mode): an HSM diagram, a finite
automaton (FA) diagram, or a text - plain, Markdown, JSON or a C, C++, C# or Python
source, highlighted; any tab can also be made read-only (a read-only Markdown tab shows
the rendered document with its TeX formulas and SVG images). A Markdown text takes images
by Edit > Insert Image, a drop or a paste: copied next to the text, cropped, turned or
scaled down on the way. Edit > Insert Diagram adds a diagram as its SVG image linked to the
.graphml file, and Document > Update Diagram Images exports again the images whose diagrams
changed: each SVG records its source diagram in its metadata. Document > Check (F7) lists the
broken links of a Markdown text: missing files and images, anchors no heading has, diagram
images out of date. Edit > Insert Link (Ctrl+K) links a heading of this or another text, a
file or an address; a click on `file.md#anchor` opens the text at that heading. View > Preview
shows the rendered page beside the source while you write, following the cursor. The
Outline dock lists the headings of a Markdown text as a tree with its images as leaves; a
click goes to the place, the tree follows the cursor, a double click opens a diagram.

The Find and Text File Compare functions are available as well as other
useful IDE features.

![CyberiadaPro. Sample 1](images/gui-sample-1.jpg)

![CyberiadaPro. Sample 2](images/gui-sample-2.jpg)

![CyberiadaPro. Sample 3](images/gui-sample-3.jpg)

## Assistant

A dialog with a language model about the open diagrams and texts (*Assistant* menu): the server is set in
*Preferences > Models*, a local one included, and everything sent is seen in the dialog. See
[docs/ASSISTANT.md](docs/ASSISTANT.md). It draws new diagrams from a description or a picture too;
[HSM Diagram Maker](https://github.com/dralex/cybersphere-hsm-maker) does it from the command line.

Another agent works on the diagrams by the tools of the assistant: `CyberiadaPro --mcp <files or CYBERIADA.md>` is a
server of the Model Context Protocol, `--mcp-edits` allows the changes. See
[docs/MCP.md](docs/MCP.md).

## Plugins

The editor supports plugins (see ![The Plugin Interface](docs/PLUGIN-API.md))
which allow to process HSM diagrams and run controlled by HSM diagrams programs.
A plugin may also work on the text tabs, bring the programming languages of its tool and
give a diff tab the base revision of a diagram or a text.
The most interesting plugins are:

* ![HSM Python](https://github.com/dralex/hsm-to-python): running HSM diagrams with Python code;
* [HSM C](https://github.com/dralex/hsm-to-c): C programs of HSM diagrams for Arduino Uno, the BBC micro:bit and
  the console; [what its platforms need](https://github.com/dralex/hsm-to-c/blob/main/docs/INSTALL.md) on Ubuntu, Windows and macOS;
* ![Finite Automata](https://github.com/kruzhok-team/fa-dispatcher-py/): running FA diagrams;
* ![HSM-ROS2 Node Generator](https://github.com/kruzhok-team/hsm_robot_ros_generator): generating and checking HSM-based ROS2 code; 
* ![HSM-ROS2 Turtle](https://github.com/dralex/turtle_driver): running ROS2 turtle controlled by a HSM diagram;

## Projects

A Cyberiada project is a folder with a `CYBERIADA.md`: the overview, whose links name the
ontology, the architecture, the programs and the data description of a system
([docs/PROJECT.md](docs/PROJECT.md)). Project > New Project... makes one with its files and its
git repository, Open Project... opens one; the Project dock lists the files by their roles and
marks the missing and the wrong ones.

## Git

The editor shows and changes the git repository of the active tab itself
([docs/GIT.md](docs/GIT.md)): the Repository dock lists the files of the work tree with their
status, as a tree of folders or by status; the Git menu stages, unstages, discards, commits,
compares a diagram or a text with HEAD, the index or a revision in a diff tab, shows the
history, switches the local branches, fetches, pulls, pushes and merges — a merge stops
before its commit, so the merged diagrams are reviewed in the diff tabs, and a conflicted
diagram keeps your version so it opens. It runs the git program (Git for Windows on Windows).
The editor asks no passwords: the remotes need a credential helper (Git Credential Manager on
Windows) or ssh-agent, as set up for the terminal. To see the diagrams by their elements in `git diff` on the command line, set the textconv
driver `cybparser listing` of libcyberiadaml:

    echo '*.graphml diff=cyberiada' >> .gitattributes
    git config diff.cyberiada.textconv "cybparser listing"

On Windows `cybparser.exe` is installed beside `CyberiadaPro.exe`; in Git Bash:

    git config diff.cyberiada.textconv '"C:/Program Files/CyberiadaPro/cybparser.exe" listing'

## Installation

One can install ![binary releases](https://github.com/dralex/CyberiadaHSM-Editor/releases)
for Ubuntu Linux or Windows.

## Requirements

* [libcyberidaml++](https://github.com/kruzhok-team/libcyberiadamlpp/) and its required parts: [libcyberiadaml](https://github.com/kruzhok-team/libcyberiadaml), [libhtreegeom](https://github.com/kruzhok-team/libhtreegeom) and libxml2 
* cmake (version 3.12+)
* Qt Framework version 5.12+ with the Linguist tools (`qttools5-dev` and
  `qttools5-dev-tools` on Debian/Ubuntu)
* [QtPropertyBrowser](https://github.com/greenjava/QtPropertyBrowser/)

## Building from Sources

Configure and build with CMake:

```
cmake -B build
cmake --build build
```

The build is optimised and carries the debug symbols (`RelWithDebInfo`) unless
`-DCMAKE_BUILD_TYPE` names another type; `Debug` is several times slower.

If the dependencies are not in the default system location, point
`find_package` at them with `-DCMAKE_PREFIX_PATH=<prefix>`.

The Russian translations of the Qt dialogs are taken from the Qt translations
folder (`qttranslations5-l10n` on Debian/Ubuntu); `-DQT_TRANSLATIONS_DIR=<dir>`
names another one. The interface translations are described in
[docs/TRANSLATION.md](docs/TRANSLATION.md).

The Markdown rendering ([docs/MARKDOWN.md](docs/MARKDOWN.md)) uses md4c and
JKQTMathText, the plots of the records ([docs/DATA.md](docs/DATA.md)) JKQtPlotter, all kept in
`3rdparty`; `-DCYBERIADA_WITH_MATH=OFF` builds the editor without the TeX formulas and the plots.

Build a Debian package with `cpack -G DEB` from the build directory.

To build on Windows, see [docs/BUILDING-WINDOWS.md](docs/BUILDING-WINDOWS.md).

The editor is extended by plugins, external programs shipped by the tools themselves: see
`docs/PLUGINS.md` for the plugin system architecture and `docs/PLUGIN-API.md` for writing
a plugin (in Russian: `docs/PLUGIN-API-ru.md`). The model servers the plugins share are set in
Preferences > Models; the dialog with a language model is in `docs/ASSISTANT.md`. What belongs to the
editor and what to a plugin is in `docs/STRATEGY.md`.

## Testing

The editor has a console test system based on the batch mode and the Qt
offscreen platform. Build the project, then run `./run-tests.sh` from the
repository root. See `docs/TESTING.md` for the testing architecture, the
batch mode contract and the test layers, and `docs/POLYGON.md` for the
agent-driven test polygon (`docs/POLYGON-PLUGINS.md` for its plugin part).

