/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 * 
 * The constants for the State Machine Editor
 *
 * Copyright (C) 2024 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#ifndef CYBERIADA_CONSTANTS_HEADER
#define CYBERIADA_CONSTANTS_HEADER

#define CYBERIADA_MIME_TYPE_STATE          "application/kruzhok.cyberiada.state"

// Geometry constants
#define ROUNDED_RECT_RADIUS 10
// the plus of a collapsed state: clear of the border zone that moves the state (EDIT-COLL-1)
#define COLLAPSED_MARK_MARGIN 9
#define COLLAPSED_MARK_SIZE   12
// how far a point of the drawn (flattened) rounded corner may lie off the true arc
#define ARC_TOLERANCE       0.5
#define VERTEX_POINT_RADIUS 10
#define CHOICE_DEFAULT_SIZE 40
#define COMMENT_ANGLE_CORNER 10
// the inset of the comment text from each side of the box
#define COMMENT_TEXT_MARGIN  8
// the smallest width and height of a resized element
#define ELEMENT_MIN_SIZE     10
// the clearance kept between a placed child and its siblings (paste/reparent)
#define PLACEMENT_GAP        20
// the coordinate difference below which two positions are the same
#define GEOMETRY_TOLERANCE   0.001
// the grid spacing of a fresh profile and of every batch run
#define GRID_SPACING_DEFAULT 25
// a self-loop route (EDIT-EDGE-22): how far it runs past the border, the half span
// of a one-side bump, the step of a nested loop, the gap of its label from the
// outer segment and the distance difference that ties two sides of a press
#define LOOP_DEPTH           40
#define LOOP_LATERAL         30
#define LOOP_NEST_STEP       20
#define LOOP_LABEL_GAP       4
#define LOOP_SIDE_TIE        0.5

// the parameter key of the platform, in the window title (EDIT-DOC-19)
#define METAINFORMATION_KEY_PLATFORM          "platform"
// the parameter key of the code language (EDIT-TEXT-7)
#define METAINFORMATION_KEY_PLATFORM_LANGUAGE "platformLanguage"
// the default markup of the informal comments (EDIT-TEXT-11)
#define METAINFORMATION_KEY_MARKUP_LANGUAGE   "markupLanguage"
// the document description, edited in the multiline dialog (EDIT-TEXT-10)
#define METAINFORMATION_KEY_DESCRIPTION       "description"

// the value removing an optional metainformation parameter
#define METAINFORMATION_VALUE_NONE        "none"

// A separate configuration (docs/EDITOR-SPEC.md): the preferences in an ini file under
// <config home>/<organization>/<application>.ini, the user data (plugins) under
// <data home>/<organization>/<application>, as XDG_CONFIG_HOME and XDG_DATA_HOME lay
// them out, on every system; the tests set both
#define CONFIG_HOME_VARIABLE    "CYBERIADA_PRO_CONFIG_HOME"
#define DATA_HOME_VARIABLE      "CYBERIADA_PRO_DATA_HOME"

// The project file and the element library (docs/PROJECT.md, docs/ELEMENTS.md)
#define PROJECT_FILE            "CYBERIADA.md"
#define ELEMENT_FORMAT          "Cyberiada-Element-0.1"
#define ELEMENT_FOLDER          "elements"
#define ELEMENT_SYSTEM_FOLDER   "share/cyberiada-pro/elements"
#define ELEMENT_PATH_VARIABLE   "CYBERIADA_ELEMENT_PATH"
#define ELEMENT_I18N_FOLDER     "i18n"
#define ELEMENT_KIND_BOARD      "board"
#define ELEMENT_KIND_DEVICE     "device"
#define PORT_KIND_PIN           "pin"
// the port kinds whose nets a signal does not pass
#define PORT_KIND_POWER         "power"
#define PORT_KIND_GROUND        "ground"
#define ELEMENT_KIND_SYSTEM     "system"
// the element type whose id is an outer port of its document
#define ELEMENT_BOUNDARY        "boundary"
// the scheme of an architecture and the block diagram a circuit implements (ARCH-extension 3.4)
#define ARCH_META_SCHEME        "scheme"
#define ARCH_SCHEME_BLOCK       "block"
#define ARCH_SCHEME_CIRCUIT     "circuit"
#define ARCH_META_IMPLEMENTS    "implements"

// The platform descriptions (docs/ARCH.md, PlatformCatalog): <folder>/<id>/platform.json, the
// HAL of a project in hal/<id>.json, the .gitignore line of a platform that names none
#define PLATFORM_FILE           "platform.json"
#define PLATFORM_PATH_VARIABLE  "CYBERIADA_PLATFORM_PATH"
#define PLATFORM_HAL_FOLDER     "hal"
#define PLATFORM_IGNORE_DEFAULT "build/"

// Plugin constants (docs/PLUGINS.md, docs/PLUGIN-API.md)
#define PLUGIN_API_MAJOR        1
#define PLUGIN_DESCRIPTOR_FILE  "plugin.json"
#define PLUGIN_SYSTEM_FOLDER    "share/cyberiada-pro/plugins"
#define PLUGIN_PATH_VARIABLE    "CYBERIADA_PRO_PLUGIN_PATH"
#define PLUGIN_KEEP_VARIABLE    "CYBERIADA_PRO_PLUGIN_KEEP"
// the interface language a run gets in its environment (EDIT-PLUG-33)
#define PLUGIN_LANGUAGE_VARIABLE "CYBERIADA_PRO_LANGUAGE"
// the file a plugin tells its use of a model in (EDIT-PLUG-73)
#define PLUGIN_USAGE_VARIABLE   "CYBERIADA_PRO_USAGE"
// the translations of a plugin: <plugin>/i18n/<language>.json (EDIT-UI-4)
#define PLUGIN_I18N_FOLDER      "i18n"
// seconds
#define PLUGIN_TIMEOUT_DEFAULT  60
#define PLUGIN_KILL_GRACE_MS    3000
// the captured stdout and stderr of one run, in bytes
#define PLUGIN_OUTPUT_CAP       (1024 * 1024)
// the stderr lines reported with a failed run
#define PLUGIN_STDERR_TAIL      10

// Plugin sessions, level 2 (docs/PLUGINS.md, Level 2)
// the session.version the editor runs; the plugins of the earlier ones run too
#define SESSION_PROTOCOL_VERSION 3
// the first one with the context and the edits of the documents (EDIT-PLUG-71)
#define SESSION_PROTOCOL_CONTEXT 3
#define SESSION_INIT_TIMEOUT_MS  30000
// a recorded device tells its build in this time, else the build is unknown (EDIT-DATA-4); a board
// starts again when its port opens
#define RECORD_BUILD_WAIT_MS     5000
// the commits offered as the build of an import
#define RECORD_BUILDS            50
// the rows of a recording come to its tab at most this often
#define RECORD_REFRESH_MS        100
// the records one plot draws, a colour each
#define RECORD_COLORS            8
// the plot of a recording is drawn anew at most this often
#define PLOT_REFRESH_MS          500
// the exported picture of a plot, in pixels of 96 dpi
#define PLOT_PICTURE_WIDTH       900
#define PLOT_PICTURE_HEIGHT      540
// the history rows kept per session tab
#define SESSION_HISTORY_LIMIT    10000
// seconds a batch session verb waits by default
#define SESSION_WAIT_S           30
// the canvas marks are repainted at most this often
#define RUN_MARK_INTERVAL_MS     50
#define RUN_ACTIVE_COLOR         "#2e7d32"
#define RUN_FIRED_COLOR          "#ef6c00"
// the marks of a diff tab (EDIT-MODE-11)
#define DIFF_ADDED_COLOR         "#2e7d32"
#define DIFF_REMOVED_COLOR       "#c62828"
#define DIFF_CHANGED_COLOR       "#1565c0"
// the changed text of a changed pair: a box behind the field
#define DIFF_FIELD_COLOR         "#90caf9"
// the rows of a text diff tab (EDIT-MODE-21): a removed, an added and a changed line,
// the changed characters of a pair, a filler row, the ruler marks
#define TEXT_DIFF_REMOVED_COLOR  "#ffebee"
#define TEXT_DIFF_ADDED_COLOR    "#e8f5e9"
#define TEXT_DIFF_CHANGED_COLOR  "#e3f2fd"
#define TEXT_DIFF_SPAN_COLOR     "#90caf9"
#define TEXT_DIFF_FILLER_COLOR   "#bdbdbd"
#define TEXT_DIFF_RULER_WIDTH    12
// the rows above a change shown when it is made current
#define TEXT_DIFF_CONTEXT_ROWS   3
#define RUN_MARK_WIDTH           4
#define RUN_MARK_FILL_ALPHA      40
// the find bar (EDIT-FIND-2/4, docs/FIND.md): the marks, the field without a match
#define FIND_MATCH_COLOR         "#ffeb3b"
#define FIND_CURRENT_COLOR       "#ff9800"
#define FIND_NO_MATCH_COLOR      "#ffcdd2"
// the matches marked in a tab at most
#define FIND_MATCH_LIMIT         10000

// the changes of the watched files joined into one disk check (EDIT-DOC-13)
#define DISK_CHECK_DELAY_MS      200
// the status of the work tree read at most once in this time (EDIT-GIT-6)
#define REPOSITORY_READ_INTERVAL_MS 1000
// the commits the History dock lists at a time, More... adds as many (EDIT-GIT-15)
#define HISTORY_PAGE             100
// the commits Compare with a Revision... offers (EDIT-GIT-13)
#define REVISION_CHOICES         30
// a JSON tab (EDIT-MODE-26, docs/MODES.md, JSON): the check after an edit, the underline and
// the margin number of the error, the bar under the text
#define JSON_CHECK_DELAY_MS      300
// the values nested deeper are not read (Qt reads no more)
#define JSON_DEPTH_MAX           1024
// the stored cursor of the text editors (EDIT-MODE-29)
#define EDITOR_CURSOR_LINE       "line"
#define EDITOR_CURSOR_BLOCK      "block"
// the stored long lines of the text editors (EDIT-MODE-30)
#define EDITOR_LINES_SCROLL      "scroll"
#define EDITOR_LINES_WRAP        "wrap"
// the text width of the fill of a Markdown or Plain text source, in characters (EDIT-MD-22)
#define TEXT_WIDTH_DEFAULT       90
#define TEXT_WIDTH_MIN           20
#define TEXT_WIDTH_MAX           200
// the columns of a tab stop in a source editor and its fill
#define EDITOR_TAB_SPACES        4
// the indent of the source editors, columns (EDIT-INDENT-7)
#define INDENT_WIDTH_DEFAULT     4
#define INDENT_WIDTH_MIN         1
#define INDENT_WIDTH_MAX         8
// the stored form of the indents (EDIT-INDENT-4)
#define EDITOR_INDENT_SPACES     "spaces"
#define EDITOR_INDENT_TABS       "tabs"
// the preview of a Markdown text is rendered again a while after its last edit (EDIT-MD-11)
#define MARKDOWN_PREVIEW_DELAY_MS 300
// the outline of a Markdown tab is read from its text at most once a second while it is shown; a
// reading keeps the row of a heading or an image of half of its characters in common (EDIT-MD-14)
#define MARKDOWN_OUTLINE_INTERVAL_MS 1000
#define MARKDOWN_OUTLINE_SIMILARITY  0.5
// the warning mark of an out-of-date diagram leaf: a part of the icon at its corner (EDIT-MD-13)
#define MARKDOWN_OUTLINE_MARK_PART   2
#define TEXT_ERROR_COLOR         "#ff0000"
#define TEXT_ERROR_BAR_COLOR     "#c62828"
// the color schemes of the text editors (EDIT-COLOR-2/6, docs/COLOR-SCHEMES.md)
#define TEXT_SCHEME_DEFAULT      "white"
#define TEXT_SCHEME_USER_PREFIX  "user-"
// the JSON-RPC errors the editor sends
#define JSONRPC_PARSE_ERROR      (-32700)
#define JSONRPC_INVALID_REQUEST  (-32600)
#define JSONRPC_METHOD_NOT_FOUND (-32601)
#define JSONRPC_INVALID_PARAMS   (-32602)
// of the editor: a document that cannot be read or edited so, an edit the user refused
#define JSONRPC_SERVER_ERROR     (-32000)
#define JSONRPC_REFUSED          (-32001)

// the id of the board of File > New > Architecture...: board, board2, ... (EDIT-ARCH-1)
#define ARCH_BOARD_ID            "board"
// the file of the architecture of a project or a program
#define ARCHITECTURE_SUFFIX      "-arch.graphml"
#define ARCH_BOARD_FIRST_NUMBER  2
// an entry of the platform lists of the dialogs: ArduinoUno · Arduino Uno R3 (EDIT-PROJ-4)
#define PLATFORM_BOARD_SEPARATOR " · "
// the size of a new comment of an architecture
#define ARCH_COMMENT_WIDTH       200
#define ARCH_COMMENT_HEIGHT      100
#define ARCH_COMMENT_MIN_WIDTH   40
// the reach of a click on a port of an architecture
#define ARCH_PORT_HIT            6

// Text constants
#define FONT_SIZE     12
#define FONT_SIZE_MIN 6
#define FONT_SIZE_MAX 72

// the family of the bundled font, used when the resource cannot be loaded
#define FONT_FALLBACK_NAME "Courier"

// the text of every element is drawn in the font of its role; the sizes are
// set separately, the boldness and the formal comment family are fixed here
enum FontRole {
    fontRoleStateTitle = 0,
    fontRoleStateAction,
    fontRoleTransition,
    fontRoleComment,
    // not selected by the user: the comment size in the bundled monospace
    fontRoleFormalComment,
    fontRolesCount
};

enum class ToolType {
    Select,
    Pan,
    Zoom,
    Transition,
    // the element creation tools: rect-drawing (SM, state) and click-placement
    // (initial, final, choice, terminate, comment, formal comment)
    NewSM,
    NewState,
    NewInitial,
    NewFinal,
    NewChoice,
    NewTerminate,
    NewShallowHistory,
    NewDeepHistory,
    NewSubmachineState,
    NewEntryPoint,
    NewExitPoint,
    NewComment,
    NewFormalComment,
    // the tools of an architecture (docs/ARCH.md, Editing); Comment is NewComment
    ArchWire,
    ArchJunction,
    ArchLevel,
    // the element of the scene's archToolElementType()
    ArchElement,
};

#endif
