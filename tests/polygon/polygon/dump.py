# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the dump parser
#
# Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of the GNU Lesser General Public
# License as published by the Free Software Foundation; either
# version 3 of the License, or (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
# Lesser General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see https://www.gnu.org/licenses/
#
# -----------------------------------------------------------------------------

"""The parser of the batch dump: the document tree, the scene items and the
undo stack; the description of a document in words; the structural diff."""

import re
from dataclasses import dataclass, field

KIND_DOCUMENT = "Document"
KIND_SM = "State Machine"
KIND_SIMPLE = "Simple State"
KIND_COMPOSITE = "Composite State"
KIND_COMMENT = "Comment"
KIND_FORMAL = "Formal Comment"
KIND_INITIAL = "Initial"
KIND_FINAL = "Final"
KIND_CHOICE = "Choice"
KIND_TERMINATE = "Terminate"
KIND_SHALLOW_HISTORY = "Shallow History"
KIND_DEEP_HISTORY = "Deep History"
KIND_SUBMACHINE_STATE = "Submachine State"
KIND_ENTRY_POINT = "Entry Point"
KIND_EXIT_POINT = "Exit Point"
KIND_TRANSITION = "Transition"

STATE_KINDS = (KIND_SIMPLE, KIND_COMPOSITE, KIND_SUBMACHINE_STATE)
CONNECTION_POINT_KINDS = (KIND_ENTRY_POINT, KIND_EXIT_POINT)
VERTEX_KINDS = (KIND_INITIAL, KIND_FINAL, KIND_CHOICE, KIND_TERMINATE,
                KIND_SHALLOW_HISTORY, KIND_DEEP_HISTORY) + CONNECTION_POINT_KINDS
COMMENT_KINDS = (KIND_COMMENT, KIND_FORMAL)
NODE_KINDS = STATE_KINDS + VERTEX_KINDS + COMMENT_KINDS
META_COMMENT = "CGML_META"

# the short kind names of the expectation language and the catalog
SHORT_KINDS = {
    "simple": KIND_SIMPLE, "composite": KIND_COMPOSITE,
    "initial": KIND_INITIAL, "final": KIND_FINAL, "choice": KIND_CHOICE,
    "terminate": KIND_TERMINATE, "comment": KIND_COMMENT,
    "shallow-history": KIND_SHALLOW_HISTORY, "deep-history": KIND_DEEP_HISTORY,
    "submachine-state": KIND_SUBMACHINE_STATE,
    "entry-point": KIND_ENTRY_POINT, "exit-point": KIND_EXIT_POINT,
    "formal-comment": KIND_FORMAL, "transition": KIND_TRANSITION,
    "sm": KIND_SM,
}

WORDS = {
    KIND_SIMPLE: "simple state", KIND_COMPOSITE: "composite state",
    KIND_INITIAL: "initial pseudostate", KIND_FINAL: "final state",
    KIND_CHOICE: "choice pseudostate", KIND_TERMINATE: "terminate pseudostate",
    KIND_SHALLOW_HISTORY: "shallow history pseudostate",
    KIND_DEEP_HISTORY: "deep history pseudostate",
    KIND_SUBMACHINE_STATE: "submachine state",
    KIND_ENTRY_POINT: "entry point", KIND_EXIT_POINT: "exit point",
    KIND_COMMENT: "comment", KIND_FORMAL: "formal comment",
}

ACTION_ENTRY = "entry"
ACTION_EXIT = "exit"
ACTION_TRANSITION = "transition"


class DumpError(Exception):
    pass


class _Reader:
    """A recursive descent reader of the libcyberiadamlpp stream:
    Kind: {key: value, key: 'text', key: (1; 2), key: [ (1; 2) ], a {...}, {...}}"""

    DELIMITERS = ",})]"

    def __init__(self, text):
        self.s = text
        self.i = 0

    def peek(self):
        return self.s[self.i] if self.i < len(self.s) else ""

    def skip_ws(self):
        while self.i < len(self.s) and self.s[self.i] in " \t\r\n":
            self.i += 1

    def value(self):
        self.skip_ws()
        c = self.peek()
        if c == "'":
            return self.string()
        if c == "{":
            return self.obj()
        if c == "[":
            return self.list()
        if c == "(":
            return self.tuple()
        return self.bare()

    def string(self):
        self.i += 1
        start = self.i
        while True:
            j = self.s.find("'", self.i)
            if j < 0:
                raise DumpError("unterminated string at %d" % start)
            # the closing quote is the one followed by a delimiter
            k = j + 1
            while k < len(self.s) and self.s[k] in " \t\r\n":
                k += 1
            if k >= len(self.s) or self.s[k] in self.DELIMITERS:
                self.i = j + 1
                return self.s[start:j]
            self.i = j + 1

    def bare(self):
        start = self.i
        while self.i < len(self.s) and self.s[self.i] not in self.DELIMITERS:
            self.i += 1
        return self.s[start:self.i].strip()

    def tuple(self):
        self.i += 1
        j = self.s.find(")", self.i)
        if j < 0:
            raise DumpError("unterminated tuple at %d" % self.i)
        parts = [p.strip() for p in self.s[self.i:j].split(";")]
        self.i = j + 1
        return tuple(float(p) for p in parts if p)

    def list(self):
        self.i += 1
        items = []
        while True:
            self.skip_ws()
            if self.peek() == "]":
                self.i += 1
                return items
            if self.peek() == "":
                raise DumpError("unterminated list")
            items.append(self.value())
            self.skip_ws()
            if self.peek() == ",":
                self.i += 1

    def obj(self):
        self.i += 1
        entries = []
        while True:
            self.skip_ws()
            c = self.peek()
            if c == "}":
                self.i += 1
                return entries
            if c == "":
                raise DumpError("unterminated object")
            if c == "{":
                entries.append((None, self.obj()))
            else:
                start = self.i
                while self.i < len(self.s) and self.s[self.i] not in ":{,}":
                    self.i += 1
                key = self.s[start:self.i].strip()
                c = self.peek()
                if c == ":":
                    self.i += 1
                    entries.append((key, self.value()))
                elif c == "{":
                    entries.append((key, self.obj()))
                else:
                    entries.append((key, True))
            self.skip_ws()
            if self.peek() == ",":
                self.i += 1


def _get(entries, key, default=None):
    for k, v in entries:
        if k == key:
            return v
    return default


@dataclass
class Action:
    type: str
    trigger: str = ""
    guard: str = ""
    behavior: str = ""
    propagation: str = ""     # propagate | block | defer | ""

    def notation(self, escape=False):
        """The CyberiadaML text of the action; escape=True writes an embedded
        newline as the script does (\\n)."""
        if self.type == ACTION_TRANSITION:
            head = self.trigger
            if self.guard:
                head += " [%s]" % self.guard
        else:
            head = self.type
        text = ("%s/ %s" % (head, self.behavior)).rstrip()
        return text.replace("\n", "\\n") if escape else text

    @classmethod
    def from_entries(cls, entries, transition=False):
        if _get(entries, "entry") is True:
            type_ = ACTION_ENTRY
        elif _get(entries, "exit") is True:
            type_ = ACTION_EXIT
        else:
            type_ = ACTION_TRANSITION
        return cls(type_, _get(entries, "trigger", ""), _get(entries, "guard", ""),
                   _get(entries, "behavior", ""), _get(entries, "propagation", ""))


@dataclass
class Element:
    kind: str
    id: str
    name: str = ""
    body: str = ""
    actions: list = field(default_factory=list)
    geometry: tuple = None
    region: tuple = None
    subjects: list = field(default_factory=list)
    # aligned with subjects: (has_source_point, has_target_point) per comment link
    subject_geom: list = field(default_factory=list)
    submachine: str = ""      # the referenced state machine of a submachine state
    children: list = field(default_factory=list)
    parent: object = field(default=None, repr=False)
    # transition fields
    ttype: str = ""
    source: str = ""
    target: str = ""
    action: Action = None
    polyline: list = field(default_factory=list)
    sp: tuple = None     # source point, relative to the source centre
    tp: tuple = None     # target point, relative to the target centre

    def walk(self):
        yield self
        for child in self.children:
            yield from child.walk()

    @property
    def is_state(self):
        return self.kind in STATE_KINDS

    @property
    def is_vertex(self):
        return self.kind in VERTEX_KINDS

    @property
    def is_meta(self):
        return self.kind == KIND_FORMAL and self.name == META_COMMENT

    def path(self):
        chain = []
        node = self
        while node is not None:
            chain.append(node)
            node = node.parent
        return list(reversed(chain))


def _build(kind, entries, parent=None):
    e = Element(kind=kind, id=_get(entries, "id", ""), parent=parent)
    e.name = _get(entries, "name", "")
    e.body = _get(entries, "body", "")
    for key, value in entries:
        if key == "actions":
            e.actions = [Action.from_entries(v) for k, v in value if k == "a"]
        elif key == "geometry" and isinstance(value, tuple):
            e.geometry = value
        elif key == "region" and isinstance(value, tuple):
            e.region = value
        elif key == "subjects":
            subs = [v for k, v in value if k is None]
            e.subjects = [(_get(v, "type", ""), _get(v, "to", ""), _get(v, "fragment", "")) for v in subs]
            e.subject_geom = [(_get(v, "source point", None) is not None,
                               _get(v, "target point", None) is not None) for v in subs]
        elif key == "elements":
            e.children = [_build(k, v, e) for k, v in value if k is not None]
        elif key == "type" and isinstance(value, str):
            e.ttype = value
        elif key == "source":
            e.source = value
        elif key == "submachine" and isinstance(value, str):
            e.submachine = value
        elif key == "target":
            e.target = value
        elif key == "action" and isinstance(value, list):
            e.action = Action.from_entries(value, transition=True)
        elif key == "polyline" and isinstance(value, list):
            e.polyline = value
        elif key == "sp" and isinstance(value, tuple):
            e.sp = value
        elif key == "tp" and isinstance(value, tuple):
            e.tp = value
    return e


@dataclass
class Document:
    root: Element
    file: str = ""
    format: str = ""
    dialect: str = ""        # the gFormat string, e.g. Cyberiada-GraphML-Architecture-1.0
    meta: list = field(default_factory=list)

    @property
    def is_arch(self):
        """The document is an architecture diagram (the arch dialect)."""
        return "Architecture" in self.dialect

    def walk(self):
        return self.root.walk()

    def by_id(self):
        return {e.id: e for e in self.walk() if e.kind != KIND_DOCUMENT}

    def find(self, id_):
        return self.by_id().get(id_)

    def machines(self):
        return [e for e in self.root.children if e.kind == KIND_SM]

    def elements(self, *kinds):
        return [e for e in self.walk() if e.kind in kinds]

    def transitions(self):
        return self.elements(KIND_TRANSITION)

    def states(self):
        return self.elements(*STATE_KINDS)


def parse_document(text):
    """The `== document` section: one LocalDocument stream, or None for an
    empty document (a fresh untitled tab dumps the `(empty)` sentinel)."""
    body = text.strip()
    if not body or body == "(empty)":
        return None
    reader = _Reader(body)
    # the stream starts with 'LocalDocument: {'
    head, _, rest = reader.s.partition(": ")
    if head.strip() != "LocalDocument":
        raise DumpError("not a LocalDocument dump")
    reader = _Reader(rest)
    entries = reader.value()
    if not isinstance(entries, list):
        raise DumpError("malformed LocalDocument")
    doc_entries = _get(entries, KIND_DOCUMENT)
    if doc_entries is None:
        raise DumpError("no Document in the dump")
    root = _build(KIND_DOCUMENT, doc_entries)
    meta = _get(doc_entries, "meta", [])
    return Document(root=root, file=_get(entries, "file", ""),
                    format=_get(entries, "format", ""),
                    dialect=_get(entries, "format_str", ""),
                    meta=meta if isinstance(meta, list) else [])


SCENE_LINE = re.compile(
    r"^( *)(.+?): \{id: '(.*?)', pos: \(([^;]+); ([^)]+)\), "
    r"rect: \(([^;]+); ([^;]+); ([^;]+); ([^)]+)\)(?:, color: '[^']*')?(?:, collapsed: yes)?\}$")
# a drawn comment link, under its comment (EDIT-EDGE-6/17): the subject index, the
# target and the scene ends; a fragment link adds its fragment (escaped) and, while
# drawn, its underline segments in the target frame (EDIT-EDGE-21)
SUBJECT_LINE = re.compile(
    r"^( *)Subject Link: \{index: (\d+), target: '(.*?)', "
    r"from: \(([^;]+); ([^)]+)\), to: \(([^;]+); ([^)]+)\)"
    r"(?:, fragment: '((?:[^'\\]|\\.)*)')?"
    r"(?:, underline: \[([^\]]*)\])?\}$")
UNDERLINE_SEGMENT = re.compile(r"\(([^;]+); ([^;]+); ([^)]+)\)")
# the architecture canvas leaf lines, each under its block or wire: a virtual pin
# (a named point, no rect), the program link icon, and a connection's routed
# polyline (the points, then free-text flags the oracle does not read here)
VIRTUAL_PORT_LINE = re.compile(
    r"^( *)Port \(virtual\): \{name: '(.*?)', pos: \(([^;]+); ([^)]+)\)\}$")
# a block's program or sub-architecture link icon
PROGRAM_LINK_LINE = re.compile(
    r"^( *)Link: \{(?:program|architecture): '(.*?)', icon: \(([^;]+); ([^)]+)\)\}$")
# an architecture annotation link to an element, drawn like a comment subject link
LINK_INDEX_LINE = re.compile(
    r"^( *)Link: \{index: (\d+), target: '(.*?)', "
    r"from: \(([^;]+); ([^)]+)\), to: \(([^;]+); ([^)]+)\)\}$")
ROUTE_LINE = re.compile(r"^( *)Route: \{points: \[([^\]]*)\](?:, [^}]*)?\}$")
# what a board gives its programs: the drawn components and timers, the + of one more, the ports by
# their pins (a board of a described platform, EDIT-ARCH-32..34)
BOARD_PART_LINE = re.compile(
    r"^( *)(Component|Timer|New Timer|Port \(board\)): \{(?:id: '(.*?)')?.*\}$")
# a sub-architecture block's reference summary (its name/level/ports, or {none})
REFERENCE_LINE = re.compile(r"^( *)Reference: \{(.*)\}$")
# a circuit element's block-diagram owner: the paired block file it implements, and the
# owning block's title when one is known (EDIT-ARCH-17/39)
OWNER_LINE = re.compile(r"^( *)Owner: \{(.*)\}$")
POINT_RE = re.compile(r"\(([^;]+); ([^)]+)\)")


def _unescape(text):
    """The dump escapes a newline, a backslash and a quote."""
    return re.sub(r"\\(.)", lambda m: "\n" if m.group(1) == "n" else m.group(1), text)


@dataclass
class SubjectLink:
    index: int
    target: str
    start: tuple
    end: tuple
    fragment: str = None
    # (x1, y, x2) per underlined line
    underline: list = field(default_factory=list)


@dataclass
class SceneItem:
    kind: str
    id: str
    pos: tuple
    rect: tuple
    depth: int
    parent: object = field(default=None, repr=False)
    children: list = field(default_factory=list)
    links: list = field(default_factory=list)
    # the centre of the region holding the children, off the item centre: the
    # scene dump omits that StateRegion, the document gives it (EDIT-NODE-3)
    region: tuple = (0.0, 0.0)
    # the architecture canvas draws leaf annotations under a block or a wire: the
    # named virtual pins of an element, the program link icon, and the routed
    # polyline of a connection. They carry no id/rect of their own.
    ports: list = field(default_factory=list)       # (name, (x, y)) per virtual port
    parts: list = field(default_factory=list)       # (kind, id) per part of a board
    program: tuple = None                            # (program, (iconx, icony))
    routes: list = field(default_factory=list)       # list of point lists
    reference: str = None                            # a sub-architecture summary body
    owner_ref: str = None                            # a circuit element's block-diagram owner body

    @property
    def origin(self):
        """The scene position of the item's coordinate origin."""
        x, y = self.pos
        if self.parent is not None:
            px, py = self.parent.origin
            rx, ry = self.parent.region
            x, y = x + px + rx, y + py + ry
        return (x, y)

    @property
    def region_shift(self):
        """The regions of the ancestors: the offset of the dump frame (the pos
        chain alone) from the scene frame."""
        x = y = 0.0
        node = self.parent
        while node is not None:
            x, y = x + node.region[0], y + node.region[1]
            node = node.parent
        return (x, y)

    @property
    def abs_rect(self):
        ox, oy = self.origin
        x, y, w, h = self.rect
        return (ox + x, oy + y, w, h)

    def walk(self):
        yield self
        for child in self.children:
            yield from child.walk()


def parse_scene(text):
    """The `== scene` section: the item tree with absolute geometry."""
    roots = []
    stack = []
    for line in text.splitlines():
        if not line.strip():
            continue
        link = SUBJECT_LINE.match(line)
        if link:
            indent, index, target, fx, fy, tx, ty, frag, under = link.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if not owner:
                raise DumpError("a subject link outside a comment: %s" % line)
            segments = [(float(a), float(b), float(c))
                        for a, b, c in UNDERLINE_SEGMENT.findall(under or "")]
            owner[-1].links.append(SubjectLink(index=int(index), target=target,
                                               start=(float(fx), float(fy)),
                                               end=(float(tx), float(ty)),
                                               fragment=None if frag is None else _unescape(frag),
                                               underline=segments))
            continue
        part = BOARD_PART_LINE.match(line)
        if part:
            indent, kind, id_ = part.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner and id_:
                owner[-1].parts.append((kind, id_))
            continue
        port = VIRTUAL_PORT_LINE.match(line)
        if port:
            indent, name, x, y = port.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner:
                owner[-1].ports.append((name, (float(x), float(y))))
            continue
        plink = PROGRAM_LINK_LINE.match(line)
        if plink:
            indent, program, x, y = plink.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner:
                owner[-1].program = (program, (float(x), float(y)))
            continue
        alink = LINK_INDEX_LINE.match(line)
        if alink:
            indent, index, target, fx, fy, tx, ty = alink.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner:
                owner[-1].links.append(SubjectLink(index=int(index), target=target,
                                                   start=(float(fx), float(fy)),
                                                   end=(float(tx), float(ty))))
            continue
        route = ROUTE_LINE.match(line)
        if route:
            indent, points = route.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner:
                owner[-1].routes.append([(float(a), float(b))
                                         for a, b in POINT_RE.findall(points)])
            continue
        ref = REFERENCE_LINE.match(line)
        if ref:
            indent, body = ref.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner:
                owner[-1].reference = body
            continue
        own = OWNER_LINE.match(line)
        if own:
            indent, body = own.groups()
            owner = [i for i in stack if i.depth == len(indent) // 2 - 1]
            if owner:
                owner[-1].owner_ref = body
            continue
        match = SCENE_LINE.match(line)
        if not match:
            raise DumpError("malformed scene line: %s" % line)
        indent, kind, id_, px, py, x, y, w, h = match.groups()
        depth = len(indent) // 2
        item = SceneItem(kind=kind, id=id_, pos=(float(px), float(py)),
                         rect=(float(x), float(y), float(w), float(h)), depth=depth)
        while stack and stack[-1].depth >= depth:
            stack.pop()
        if stack:
            item.parent = stack[-1]
            stack[-1].children.append(item)
        else:
            roots.append(item)
        stack.append(item)
    return roots


@dataclass
class Stack:
    count: int = 0
    index: int = 0
    clean: bool = True


# the roles the == text section uses, mapped to the fact role words
TEXT_ROLE = {"title": "title", "action": "action", "transition": "label",
             "comment": "body", "formal comment": "body"}

TEXT_LINE = re.compile(
    r"^ *(.+?): \{id: '(.*?)', role: (.+?), font: '(.*?)' (\d+)( bold)?, "
    r"pos: \(([^;]+); ([^)]+)\), abs: \(([^;]+); ([^)]+)\), "
    r"size: \(([^;]+); ([^)]+)\), text: '(.*)'\}$")


@dataclass
class TextItem:
    kind: str
    id: str
    role: str          # the raw dump role
    family: str
    points: int
    bold: bool
    pos: tuple         # local to the element origin, as the scene item
    abs: tuple         # the text item's absolute scene position
    size: tuple
    text: str          # the escaped one-line form (\n for a newline)

    @property
    def fact_role(self):
        return TEXT_ROLE.get(self.role, self.role)

    def plain(self):
        return self.text.replace("\\n", "\n").replace("\\\\", "\\")


def parse_text(text):
    items = []
    for line in text.splitlines():
        if not line.strip():
            continue
        m = TEXT_LINE.match(line)
        if not m:
            raise DumpError("malformed text line: %s" % line)
        kind, id_, role, family, points, bold, px, py, ax, ay, w, h, body = m.groups()
        items.append(TextItem(kind=kind.strip(), id=id_, role=role, family=family,
                              points=int(points), bold=bool(bold),
                              pos=(float(px), float(py)), abs=(float(ax), float(ay)),
                              size=(float(w), float(h)), text=body))
    return items


# the header keys of the document text-tab form of the == text section
# (EDIT-MODE-13..16): the active text document, not the per-element glyphs
TEXT_TAB_KEYS = ("mode", "file", "modified", "rendered", "preview", "error", "lines")


@dataclass
class TextTab:
    mode: str              # text | markdown | <language> (the text document mode)
    file: str              # the backing file name, or '' for an untitled tab
    modified: bool
    rendered: bool         # a Markdown tab shown read-only rendered
    content: str           # the tab body, the leading "| " stripped, newlines kept
    error: str = ""        # a parse diagnostic of the text (e.g. json), '' or 'none' if clean
    preview: bool = False  # a Markdown tab showing the rendered preview beside the source

    def lines(self):
        return self.content.split("\n") if self.content else []


def is_text_tab(text):
    """The == text section is the document text-tab form when its first
    non-blank line is a tab header key, not a per-element glyph line."""
    for line in text.splitlines():
        if not line.strip():
            continue
        key = line.split(":", 1)[0].strip()
        return key in TEXT_TAB_KEYS
    return False


def parse_text_tab(text):
    header = {}
    body = []
    in_body = False
    for line in text.splitlines():
        if not in_body and line.startswith(("| ", "|")) and (
                line == "|" or line[:2] == "| "):
            in_body = True
        if in_body:
            if line == "|":
                body.append("")
            elif line.startswith("| "):
                body.append(line[2:])
            elif not line.strip():
                continue
            else:
                raise DumpError("malformed text-tab line: %s" % line)
            continue
        if not line.strip():
            continue
        key, sep, value = line.partition(":")
        if not sep:
            raise DumpError("malformed text-tab line: %s" % line)
        # tolerate header keys the editor adds as text-mode features land
        # (error, preview, ...): is_text_tab already confirmed the text-tab
        # form, so an unknown 'key: value' line is forward-compatible, not
        # malformed - a new editor key no longer reds the nightly before
        # TEXT_TAB_KEYS grows to name it
        header[key.strip()] = value.strip()
    return TextTab(mode=header.get("mode", ""), file=header.get("file", ""),
                   modified=header.get("modified") == "yes",
                   rendered=header.get("rendered") == "yes",
                   content="\n".join(body), error=header.get("error", ""),
                   preview=header.get("preview") == "yes")


@dataclass
class Tab:
    index: int
    title: str         # the document name or file basename, no trailing '*'
    mode: str          # hsm | fa | markdown | text | <language>
    modified: bool     # the title carried a trailing '*' (unsaved changes)
    readonly: bool
    disk: str = ""     # the disk-change state word (e.g. 'changed'), '' if none
    active: bool = False


@dataclass
class Tabs:
    count: int
    items: list

    def active(self):
        for t in self.items:
            if t.active:
                return t
        return None


def parse_tabs(text):
    """The == tabs section (EDIT-DOC): a 'count:' line then one line per tab,
    'index title[*] mode [ro] [disk <state>] [active]'. The title may hold
    spaces (an untitled '[name]'), so the trailing markers are stripped from
    the right first and the mode is the last token before the title."""
    count = None
    items = []
    for line in text.splitlines():
        if not line.strip():
            continue
        if line.startswith("count:"):
            count = int(line.split(":", 1)[1].strip())
            continue
        toks = line.split()
        index = int(toks[0])
        rest = toks[1:]
        active = readonly = False
        disk = ""
        while rest:
            if rest[-1] == "active":
                active = True; rest.pop()
            elif rest[-1] == "ro":
                readonly = True; rest.pop()
            elif len(rest) >= 2 and rest[-2] == "disk":
                disk = rest[-1]; rest.pop(); rest.pop()
            else:
                break
        if len(rest) < 2:
            raise DumpError("malformed tabs line: %s" % line)
        mode = rest[-1]
        title = " ".join(rest[:-1])
        modified = title.endswith("*")
        if modified:
            title = title[:-1]
        items.append(Tab(index=index, title=title, mode=mode, modified=modified,
                         readonly=readonly, disk=disk, active=active))
    return Tabs(count=count if count is not None else len(items), items=items)


OUTLINE_H = re.compile(r'^h([1-6]) (\d+) "(.*)" (#\S*)$')
OUTLINE_IMAGE = re.compile(r'^image (\d+:\d+) "(.*)" (.+)$')
OUTLINE_DIAGRAM = re.compile(
    r'^diagram (\d+:\d+) "(.*)" (\S+) (\S+) (up-to-date|out-of-date)$')


@dataclass
class OutlineRow:
    depth: int         # the indent level (two spaces per level)
    kind: str          # document | h1..h6 | image | diagram
    pos: str           # a heading's line, or 'line:col' for a leaf
    title: str         # the heading text, or the image/diagram alt
    ref: str           # a heading anchor (#..), an image path, a diagram svg
    target: str = ""   # a diagram's graphml target
    status: str = ""   # a diagram's up-to-date | out-of-date
    raw: str = ""      # the row verbatim, the indentation stripped


@dataclass
class Outline:
    rows: list

    def headings(self):
        return [r for r in self.rows if len(r.kind) == 2 and r.kind[0] == "h"]


def parse_outline(text):
    """The == outline section (EDIT-MD-13..17): '(none)' for a non-markdown or
    empty tab, else a 'document <file>' row and an indented tree of headings
    with image and diagram leaves."""
    rows = []
    for line in text.splitlines():
        if not line.strip() or line.strip() == "(none)":
            continue
        stripped = line.lstrip(" ")
        depth = (len(line) - len(stripped)) // 2
        if stripped.startswith("document "):
            rows.append(OutlineRow(depth=depth, kind="document", pos="",
                                   title=stripped[len("document "):], ref="",
                                   raw=stripped))
            continue
        m = OUTLINE_H.match(stripped)
        if m:
            rows.append(OutlineRow(depth=depth, kind="h" + m.group(1), pos=m.group(2),
                                   title=m.group(3), ref=m.group(4), raw=stripped))
            continue
        m = OUTLINE_DIAGRAM.match(stripped)
        if m:
            rows.append(OutlineRow(depth=depth, kind="diagram", pos=m.group(1),
                                   title=m.group(2), ref=m.group(3),
                                   target=m.group(4), status=m.group(5), raw=stripped))
            continue
        m = OUTLINE_IMAGE.match(stripped)
        if m:
            rows.append(OutlineRow(depth=depth, kind="image", pos=m.group(1),
                                   title=m.group(2), ref=m.group(3), raw=stripped))
            continue
        raise DumpError("malformed outline row: %s" % line)
    return Outline(rows=rows)


@dataclass
class RepoFile:
    status: str          # the two-character XY git status (index, work tree)
    path: str
    open: bool = False   # the file is open in a tab


@dataclass
class Repository:
    root: str = ""
    branch: str = ""     # the current branch, '' when HEAD is detached
    detached: str = ""   # the short hash when HEAD is detached
    unborn: bool = False  # the branch has no commits yet
    branches: list = field(default_factory=list)  # the local branch names
    upstream: str = ""   # the upstream of the branch, '' without one
    ahead: int = 0
    behind: int = 0
    state: str = ""      # 'merging', 'rebasing' or ''
    remotes: list = field(default_factory=list)         # the remote names
    remote_branches: list = field(default_factory=list)  # '<remote>/<branch>'
    files: list = field(default_factory=list)     # RepoFile status entries

    def file(self, path):
        for f in self.files:
            if f.path == path:
                return f
        return None


@dataclass
class History:
    commits: list        # [(short hash, subject)], newest first


def parse_repository(text):
    """The == repository section (EDIT-GIT, docs/GIT.md): root, the current
    branch (or a detached hash), the upstream with ahead/behind, the state, the
    local branches (* marks the current one), the remotes and the
    remote-tracking branches, and one status line per file, '<XY> <path>
    [open]'. Unrecognised lines are skipped, not an error."""
    repo = Repository()
    for line in text.splitlines():
        if not line.strip():
            continue
        if line.startswith("root "):
            repo.root = line[5:].strip()
        elif line.startswith("branch "):
            b = line[7:]
            if b.endswith(" (no commits)"):
                repo.unborn = True
                b = b[:-len(" (no commits)")]
            repo.branch = b.strip()
        elif line.startswith("detached "):
            repo.detached = line[9:].strip()
        elif line.startswith("upstream "):
            words = line.split()
            repo.upstream = words[1] if len(words) > 1 else ""
            if len(words) >= 6 and words[2] == "ahead" and words[4] == "behind":
                repo.ahead, repo.behind = int(words[3]), int(words[5])
        elif line.startswith("state "):
            repo.state = line[6:].strip()
        elif line.startswith("remote-branch "):
            repo.remote_branches.append(line[len("remote-branch "):].strip())
        elif line.startswith("remote "):
            repo.remotes.append(line[len("remote "):].strip())
        elif line.startswith("* "):
            name = line[2:].strip()
            repo.branch = repo.branch or name
            if name and name not in repo.branches:
                repo.branches.append(name)
        elif line[:2] == "  " and len(line) > 2 and line[2] != " ":
            name = line.strip()
            if name not in repo.branches:
                repo.branches.append(name)
        elif len(line) > 3 and line[2] == " ":
            code, rest = line[:2], line[3:]
            is_open = rest.endswith(" open")
            if is_open:
                rest = rest[:-len(" open")]
            repo.files.append(RepoFile(status=code, path=rest, open=is_open))
    return repo


def parse_history(text):
    """The == history section: one '<short hash> <subject>' per commit, newest
    first."""
    commits = []
    for line in text.splitlines():
        if not line.strip():
            continue
        parts = line.split(" ", 1)
        commits.append((parts[0], parts[1] if len(parts) > 1 else ""))
    return History(commits=commits)


def compare_text(a_text, b_text, ignore=()):
    """The first difference of the standalone text document (the == text tab)
    of two dumps, or None. The mode, the body lines and a parse error must
    survive a text-file save-reopen; view-only and identity fields (modified,
    rendered, preview, file) are not compared - a reopened file resets them.
    Pass a 'text:<field>' tag in ignore to drop mode, lines or error too."""
    pa, pb = sections(a_text), sections(b_text)
    ta = parse_text_tab(pa["text"]) if "text" in pa and is_text_tab(pa["text"]) else None
    tb = parse_text_tab(pb["text"]) if "text" in pb and is_text_tab(pb["text"]) else None
    if (ta is None) != (tb is None):
        return Difference("text", "tab", "a text tab" if ta else "none",
                          "a text tab" if tb else "none")
    if ta is None:
        return None
    if "text:mode" not in ignore and ta.mode != tb.mode:
        return Difference("text", "mode", ta.mode, tb.mode)
    if "text:lines" not in ignore:
        la, lb = ta.lines(), tb.lines()
        for i, (x, y) in enumerate(zip(la, lb)):
            if x != y:
                return Difference("text", "line:%d" % (i + 1), x, y)
        if len(la) != len(lb):
            return Difference("text", "lines", "%d lines" % len(la),
                              "%d lines" % len(lb))
    if "text:error" not in ignore:
        ea = "" if ta.error in ("", "none") else ta.error
        eb = "" if tb.error in ("", "none") else tb.error
        if ea != eb:
            return Difference("text", "error", ea or "none", eb or "none")
    return None


def parse_stack(text):
    stack = Stack()
    for line in text.splitlines():
        key, _, value = line.partition(":")
        value = value.strip()
        if key == "count":
            stack.count = int(value)
        elif key == "index":
            stack.index = int(value)
        elif key == "clean":
            stack.clean = value == "yes"
    return stack


def sections(text):
    """The dump sections by name: {'document': ..., 'scene': ..., 'stack': ...}."""
    result = {}
    name = None
    lines = []
    for line in text.splitlines():
        if line.startswith("== "):
            if name is not None:
                result[name] = "\n".join(lines)
            name = line[3:].strip()
            lines = []
        elif name is not None:
            lines.append(line)
    if name is not None:
        result[name] = "\n".join(lines)
    return result


def fields(document):
    """One comparable record per element, in document order: [(field, value)]
    with the identity first; the meta first of all, without the geometry
    declaration the save writes. The file identity plays no part."""
    out = [("meta", "meta", [(k, v) for k, v in document.meta if k != "geometry"])]
    for e in document.walk():
        if e.kind == KIND_DOCUMENT:
            continue
        record = [("kind", e.kind), ("id", e.id), ("name", e.name)]
        if e.kind in COMMENT_KINDS and not e.is_meta:
            record.append(("body", e.body))
        record.append(("actions", [a.notation() for a in e.actions]))
        record.append(("geometry", e.geometry))
        record.append(("region", e.region))
        record.append(("subjects", list(e.subjects)))
        if e.kind == KIND_TRANSITION:
            record.append(("type", e.ttype))
            record.append(("source", e.source))
            record.append(("target", e.target))
            record.append(("action", e.action.notation() if e.action else None))
            record.append(("polyline", list(e.polyline)))
        out.append((e.kind, e.id, record))
    return out


def record_text(record):
    kind, id_, pairs = record
    return "%s %s " % (kind, id_) + " ".join("%s=%r" % (k, v) for k, v in pairs
                                             if v not in (None, [], "") or k in ("kind", "id"))


@dataclass
class Difference:
    where: str      # the element kind (or 'meta', 'scene', 'count')
    field: str      # the differing field
    expected: str
    got: str

    @property
    def tag(self):
        """The signature part: kind and field, no instance data."""
        return "%s:%s" % (self.where.lower().replace(" ", "-"), self.field)


_NUMBER = re.compile(r"-?\d+\.?\d*(?:[eE][-+]?\d+)?")


# the dump prints coordinates to two decimals, so the comparison cannot resolve
# finer than 0.01: two values straddling a .xx5 rounding cusp print 0.01 apart
# though their true values are the same (e.g. 64.424996 -> 64.42, 64.425059 ->
# 64.43). The absolute tolerance therefore absorbs one display step on top of the
# round-trip relative noise, so a cusp does not read as a difference.
_DUMP_STEP = 1e-2

def _numbers_close(a, b):
    return abs(a - b) <= _DUMP_STEP + 1e-4 * max(abs(a), abs(b))


def values_equal(a, b):
    """Two dump field values are equal when they match, or differ only in the
    floating-point noise of a coordinate round-trip (within one printed step):
    the same non-numeric shape and every number within the tolerance."""
    if a == b:
        return True
    # a field value may be a number or a nested tuple/list (a structured sub-record),
    # not a string: compare numbers within the same tolerance and recurse into a
    # tuple/list so the round-trip noise is absorbed at the leaves, not byte for byte
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return _numbers_close(a, b)
    if isinstance(a, (tuple, list)) and isinstance(b, (tuple, list)):
        return len(a) == len(b) and all(values_equal(x, y) for x, y in zip(a, b))
    if not isinstance(a, str) or not isinstance(b, str):
        return False
    if _NUMBER.sub("#", a) != _NUMBER.sub("#", b):
        return False
    na = [float(x) for x in _NUMBER.findall(a)]
    nb = [float(x) for x in _NUMBER.findall(b)]
    if len(na) != len(nb):
        return False
    return all(_numbers_close(x, y) for x, y in zip(na, nb))


def compare(a_text, b_text, ignore=()):
    """The first difference of two dumps by the document structure and
    geometry, then by the scene section; None when they agree. ignore holds
    the tags (kind:field) of the fields the format does not preserve.
    Coordinates are compared within the floating-point tolerance of a round
    trip, not byte for byte."""
    da, db = parse_dump(a_text), parse_dump(b_text)
    if da.document is None or db.document is None:
        return Difference("document", "missing", "a document", "no document")
    fa, fb = fields(da.document), fields(db.document)
    for ra, rb in zip(fa, fb):
        if ra == rb:
            continue
        if ra[0] == "meta":
            return Difference("meta", "meta", str(ra[2]), str(rb[2]))
        if ra[0] != rb[0] or ra[1] != rb[1]:
            return Difference(ra[0], "identity", record_text(ra), record_text(rb))
        skipped = False
        for (ka, va), (kb, vb) in zip(ra[2], rb[2]):
            if not values_equal(va, vb):
                d = Difference(ra[0], ka, record_text(ra), record_text(rb))
                if d.tag in ignore:
                    skipped = True
                    continue
                return d
        if skipped:
            continue
        # the records differ byte for byte (ra != rb) but every paired field matched
        # within the coordinate tolerance; only a real structural change (a different
        # field count) is a difference, not round-trip float noise
        if len(ra[2]) != len(rb[2]):
            return Difference(ra[0], "record", record_text(ra), record_text(rb))
    if len(fa) != len(fb):
        extra = fa[len(fb)] if len(fa) > len(fb) else fb[len(fa)]
        return Difference("count", "elements", "%d elements" % len(fa),
                          "%d elements (%s)" % (len(fb), record_text(extra)))
    sa = sections(a_text).get("scene", "").splitlines()
    sb = sections(b_text).get("scene", "").splitlines()
    for x, y in zip(sa, sb):
        if not values_equal(x, y):
            kind = x.strip().split(":")[0] if x.strip() else "item"
            return Difference("scene " + kind, "item", x.strip(), y.strip())
    if len(sa) != len(sb):
        return Difference("scene", "count", "%d items" % len(sa), "%d items" % len(sb))
    return None


@dataclass
class Dump:
    document: Document = None
    scene: list = field(default_factory=list)
    stack: Stack = None
    texts: list = field(default_factory=list)
    # the document text-tab (EDIT-MODE-13..16) when the == text section carries
    # the active text document instead of the per-element glyphs; else None
    text_tab: "TextTab" = None
    # the == tabs section (EDIT-DOC): the open documents, or None when not dumped
    tabs: "Tabs" = None
    # the == outline section (EDIT-MD-13..17): the active Markdown tab's outline,
    # or None when not dumped
    outline: "Outline" = None
    # the == repository / == history sections (EDIT-GIT): the active tab's work
    # tree status and its commits, or None when not dumped
    repository: "Repository" = None
    history: "History" = None
    text: str = ""
    # the == audit section: one line per graphics item no live owner tracks
    # (a handle a rebuild left in the scene), empty when the scene graph is clean
    audit: list = field(default_factory=list)
    # the == data / == properties sections (EDIT-DATA-9..13): the active data
    # description's table and its format + stores, or None when not a data tab
    data: "DataTable" = None
    # the == context section (--dump-context): what the active program or the
    # programs of the active architecture see of their platform - the modules and
    # instances a trigger/action resolves against, and the program's aliases and
    # the references that resolve to nothing. None when the section was not dumped.
    context: "Context" = None
    # the == check section (the `check` batch verb, F7): the editor's own project
    # findings. None when not driven; [] when driven and the project is clean.
    check: list = None

    def scene_items(self):
        return {item.id: item for root in self.scene for item in root.walk()}

    def text_of(self, id_, role):
        """The visible text of an element by fact role (title|action|label|body),
        or None. For actions the first one; add an index to text_items."""
        for t in self.texts:
            if t.id == id_ and t.fact_role == role:
                return t
        return None

    def transition_handles(self, id_):
        """Scene coordinates of a transition's editable handles, or None when
        the transition or its endpoints are not resolvable:
        {source, target: (x,y) or None; vertices: [(x,y)...] one per polyline
        point; segments: [(mx,my)...] the segment midpoints of the whole path}.
        Endpoints and vertices are relative to node centres (see the editor)."""
        if self.document is None:
            return None
        t = self.document.find(id_)
        if t is None or t.kind != KIND_TRANSITION:
            return None
        items = self.scene_items()
        src, tgt = items.get(t.source), items.get(t.target)
        if src is None or tgt is None:
            return None
        def centre(item):
            x, y, w, h = item.abs_rect
            return (x + w / 2.0, y + h / 2.0)
        scx, scy = centre(src)
        tcx, tcy = centre(tgt)
        source = (scx + t.sp[0], scy + t.sp[1]) if t.sp else None
        target = (tcx + t.tp[0], tcy + t.tp[1]) if t.tp else None
        vertices = [(scx + px, scy + py) for px, py in t.polyline]
        # the path: source endpoint, the vertices, target endpoint
        path = ([source] if source else []) + vertices + ([target] if target else [])
        segments = [((a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0) for a, b in zip(path, path[1:])]
        return {"source": source, "target": target, "vertices": vertices, "segments": segments}

    def abs_box(self, text_item):
        """The absolute rect of a text item: the scene position it reports (the
        dump already accounts for the intermediate region offsets) plus its size."""
        return (text_item.abs[0], text_item.abs[1], text_item.size[0], text_item.size[1])


# --- the data description table (EDIT-DATA-9..13) ----------------------------

@dataclass
class DataCode:
    """One code name of a quantity: the row `name | role | type | value | unit`
    and the per-program lines `[file: name state]` under it (the sync state)."""
    name: str = ""
    role: str = ""
    type: str = ""
    value: str = ""
    unit: str = ""
    programs: list = field(default_factory=list)   # the raw bracketed lines


@dataclass
class DataQuantity:
    """One quantity row `id | symbol | title | value | unit | kind`, its indented
    field rows (range/source/ontology) and its code names."""
    id: str = ""
    symbol: str = ""
    title: str = ""
    value: str = ""
    unit: str = ""
    kind: str = ""
    fields: dict = field(default_factory=dict)
    codes: list = field(default_factory=list)


@dataclass
class DataStore:
    """One store of the Properties: its id, whether it is the default, and its
    Driver/Path/Records fields."""
    id: str = ""
    default: bool = False
    fields: dict = field(default_factory=dict)


@dataclass
class DataTable:
    """The `== data` table and the `== properties` of a data description tab. The
    `file`, `modified` and `error` header lines are view state (a reopen resets
    them), so compare_data leaves them out."""
    file: str = ""
    modified: str = ""
    error: str = ""
    quantities: list = field(default_factory=list)
    format: str = ""
    stores: list = field(default_factory=list)

    def quantity(self, qid):
        for q in self.quantities:
            if q.id == qid:
                return q
        return None

    def store(self, sid):
        for s in self.stores:
            if s.id == sid:
                return s
        return None


# the roles a code-name row carries in its second column; a field row (range,
# source, ontology ...) has that column empty, which tells the two apart
_CODE_ROLES = ("constant", "variable", "column")
# the marker rows the table ends each group with - a UI affordance, not content
_DATA_MARKERS = ("(+ new quantity)", "(+ new code name)", "(+ new store)")


def _indent(line):
    return len(line) - len(line.lstrip(" "))


def parse_data(text):
    """The `== data` section: the quantity rows with their fields and code names."""
    table = DataTable()
    quantity = None
    code = None
    for line in text.splitlines():
        if not line.strip() or line.strip() in _DATA_MARKERS:
            continue
        indent = _indent(line)
        stripped = line.strip()
        if indent == 0 and " | " not in line and ": " in stripped:
            key, _, value = stripped.partition(": ")
            if key == "file":
                table.file = value
            elif key == "modified":
                table.modified = value
            elif key == "error":
                table.error = value
            continue
        if indent == 0 and " | " in line:
            cols = [c.strip() for c in stripped.split(" | ")]
            cols += [""] * (6 - len(cols))
            quantity = DataQuantity(id=cols[0], symbol=cols[1], title=cols[2],
                                    value=cols[3], unit=cols[4], kind=cols[5])
            table.quantities.append(quantity)
            code = None
            continue
        if indent == 2 and quantity is not None and " | " in line:
            cols = [c.strip() for c in stripped.split(" | ")]
            if len(cols) >= 2 and cols[1] in _CODE_ROLES:
                cols += [""] * (5 - len(cols))
                code = DataCode(name=cols[0], role=cols[1], type=cols[2],
                                value=cols[3], unit=cols[4])
                quantity.codes.append(code)
            else:                       # a field row: `name |  | value`
                quantity.fields[cols[0]] = cols[-1]
                code = None
            continue
        if indent >= 4 and code is not None and stripped.startswith("["):
            code.programs.append(stripped)
            continue
    return table


def parse_properties(text, table):
    """The `== properties` section: the Format line and the Stores, attached to
    the given table (the two sections describe one data description tab)."""
    store = None
    for line in text.splitlines():
        if not line.strip() or line.strip() in _DATA_MARKERS:
            continue
        indent = _indent(line)
        stripped = line.strip()
        if indent == 0 and stripped.startswith("Format | "):
            table.format = stripped[len("Format | "):].strip()
            continue
        if indent == 0:                 # the "Stores" header
            continue
        if indent == 2:                 # a store row: `id` or `id | (default)`
            cols = [c.strip() for c in stripped.split(" | ")]
            store = DataStore(id=cols[0], default=any("(default)" in c for c in cols[1:]))
            table.stores.append(store)
            continue
        if indent >= 4 and store is not None and " | " in line:
            key, _, value = stripped.partition(" | ")
            store.fields[key.strip()] = value.strip()
    return table


def _data_tuple(table):
    """The comparable shape of a table: the content, without the view-state
    header (file/modified/error) a reopen resets."""
    return (table.format,
            [(s.id, s.default, tuple(sorted(s.fields.items()))) for s in table.stores],
            [(q.id, q.symbol, q.title, q.value, q.unit, q.kind,
              tuple(sorted(q.fields.items())),
              tuple((c.name, c.role, c.type, c.value, c.unit, tuple(c.programs))
                    for c in q.codes))
             for q in table.quantities])


def compare_data(first_text, second_text):
    """None when two `== data`/`== properties` dumps carry the same table, else a
    short description of the first difference (the view-state header is ignored)."""
    a, b = parse_dump(first_text).data, parse_dump(second_text).data
    if a is None or b is None:
        if a is None and b is None:
            return None
        return "one dump has no data table, the other does"
    ta, tb = _data_tuple(a), _data_tuple(b)
    if ta == tb:
        return None
    if ta[0] != tb[0]:
        return "format %r vs %r" % (ta[0], tb[0])
    if ta[1] != tb[1]:
        return "stores %r vs %r" % (ta[1], tb[1])
    ida, idb = [q[0] for q in ta[2]], [q[0] for q in tb[2]]
    if ida != idb:
        return "quantities %r vs %r" % (ida, idb)
    for qa, qb in zip(ta[2], tb[2]):
        if qa != qb:
            return "quantity %r: %r vs %r" % (qa[0], qa, qb)
    return "the data tables differ"


# --- the cross-part seam sections (== context, == check) ---------------------
# The editor joins a project's parts: a program's triggers and actions resolve
# against the components its architecture declares on a described platform, a
# data description against its ontology and programs. --dump-context prints the
# resolved join (the modules/instances and their members, the program aliases and
# the references that resolve to nothing); the `check` verb prints the editor's
# own findings over the whole project. These are what a seam law and a seam
# oracle read.


@dataclass
class ContextRef:
    """One row of the == context join: a declared interface member
    (event/method/typed) of an owning module/instance/builtin, a program event
    `alias` and what it resolves to, or an `unknown` reference the editor could
    resolve to nothing (its `nearest=` suggestion kept in target). uses is how
    many of the program's triggers/actions fire it (0 when the row carries no
    uses= count)."""
    name: str                 # the symbol the row names
    kind: str                 # event | method | typed | alias | unknown
    owner: str = ""           # the module/instance/builtin of a member ("" for a program row)
    target: str = ""          # an alias's resolved target, or an unknown's nearest= suggestion
    uses: int = 0


@dataclass
class Context:
    """The == context section. readable is False (the body is just `(none)`) when
    the active document has no described platform - then there is no join to make
    and a seam law no-ops."""
    readable: bool = False
    platform: str = ""
    language: str = ""
    refs: list = field(default_factory=list)   # ContextRef rows, in dump order

    def unknowns(self):
        return [r for r in self.refs if r.kind == "unknown"]

    def used_unknowns(self):
        """The references that resolve to nothing yet a trigger/action fires: a
        broken program<->architecture connection (a declared-but-unused member or
        an unused alias is not one)."""
        return [r for r in self.refs if r.kind == "unknown" and r.uses > 0]


@dataclass
class CheckFinding:
    """One line of the == check section (F7 / the `check` verb): the editor's own
    project finding, `[<node>] <severity> <rule> <message>`, optionally prefixed
    by a `<file>[:line[:col]]: ` locus."""
    severity: str             # error | warning | info
    rule: str
    message: str
    node: str = ""
    file: str = ""


_CONTEXT_USES = re.compile(r"\s+uses=(\d+)\s*$")
_CONTEXT_NEAREST = re.compile(r"\bnearest=(\S+)")
_CHECK_LINE = re.compile(
    r"^(?:(?P<file>[^\[]+?): )?\[(?P<node>[^\]]*)\]\s+"
    r"(?P<sev>error|warning|info)\s+(?P<rule>\S+)\s+(?P<msg>.*)$")


def _split_uses(body):
    """(the row body without its trailing uses=N, the count) - 0 when absent."""
    m = _CONTEXT_USES.search(body)
    if m:
        return body[:m.start()].rstrip(), int(m.group(1))
    return body, 0


def parse_context(text):
    """The == context join. `platform <id> <language>`, then the declared modules
    and instances with their indented `event`/`method`/`typed` members, then the
    program's `alias <event> <target>` and `unknown <name> nearest=<suggestion>`
    rows; each member/alias/unknown may carry a trailing `uses=N`. `(none)` means
    no described platform."""
    ctx = Context()
    owner = ""
    for raw in text.splitlines():
        if not raw.strip():
            continue
        stripped = raw.strip()
        if stripped == "(none)":
            ctx.readable = False
            continue
        indent = _indent(raw)
        if indent == 0:
            head = stripped.split(None, 1)
            key = head[0]
            rest = head[1] if len(head) > 1 else ""
            if key == "platform":
                ctx.readable = True
                words = rest.split()
                ctx.platform = words[0] if words else ""
                ctx.language = words[1] if len(words) > 1 else ""
                owner = ""
            elif key in ("module", "builtin", "instance"):
                owner = rest.split()[0] if rest.split() else ""
            elif key == "machine":
                owner = ""
            elif key == "alias":
                body, uses = _split_uses(rest)
                parts = body.split(None, 1)
                ctx.refs.append(ContextRef(name=parts[0] if parts else "", kind="alias",
                                           target=parts[1] if len(parts) > 1 else "", uses=uses))
            elif key == "unknown":
                body, uses = _split_uses(rest)
                near = _CONTEXT_NEAREST.search(body)
                nearest = near.group(1) if near else ""
                if near:
                    body = (body[:near.start()] + body[near.end():]).strip()
                parts = body.split()
                ctx.refs.append(ContextRef(name=parts[0] if parts else "", kind="unknown",
                                           target=nearest, uses=uses))
        else:
            body, uses = _split_uses(stripped)
            parts = body.split(None, 1)
            kind = parts[0] if parts else ""
            if kind in ("event", "method", "typed"):
                ctx.refs.append(ContextRef(name=parts[1] if len(parts) > 1 else "",
                                           kind=kind, owner=owner, uses=uses))
    return ctx


def parse_check(text):
    """The == check findings. `none` is a clean project (an empty list). A line
    the grammar does not match is kept as a bare finding, never dropped."""
    findings = []
    for line in text.splitlines():
        s = line.strip()
        if not s or s == "none":
            continue
        m = _CHECK_LINE.match(s)
        if m:
            findings.append(CheckFinding(severity=m.group("sev"), rule=m.group("rule"),
                                         message=m.group("msg"), node=m.group("node"),
                                         file=(m.group("file") or "").strip()))
        else:
            findings.append(CheckFinding(severity="", rule="", message=s))
    return findings


def parse_dump(text):
    parts = sections(text)
    dump = Dump(text=text)
    if "document" in parts:
        dump.document = parse_document(parts["document"])
    if "scene" in parts:
        dump.scene = parse_scene(parts["scene"])
    if "stack" in parts:
        dump.stack = parse_stack(parts["stack"])
    if "text" in parts:
        if is_text_tab(parts["text"]):
            dump.text_tab = parse_text_tab(parts["text"])
        else:
            dump.texts = parse_text(parts["text"])
    if "tabs" in parts:
        dump.tabs = parse_tabs(parts["tabs"])
    if "outline" in parts:
        dump.outline = parse_outline(parts["outline"])
    if "repository" in parts:
        dump.repository = parse_repository(parts["repository"])
    if "history" in parts:
        dump.history = parse_history(parts["history"])
    if "audit" in parts:
        dump.audit = [l.strip() for l in parts["audit"].splitlines() if l.strip()]
    if "data" in parts:
        dump.data = parse_data(parts["data"])
    if "properties" in parts:
        if dump.data is None:
            dump.data = DataTable()
        parse_properties(parts["properties"], dump.data)
    if "context" in parts:
        dump.context = parse_context(parts["context"])
    if "check" in parts:
        dump.check = parse_check(parts["check"])
    if dump.document is not None:
        _to_scene_frame(dump)
    return dump


def _to_scene_frame(dump):
    """The scene items and the link ends in the frame of the scene, the texts
    and the render: the regions from the document, the link ends (dumped in the
    region-less frame of their owner) shifted by the owner's ancestor regions."""
    regions = {e.id: e.region for e in dump.document.walk() if e.region}
    items = dump.scene_items()
    for item in items.values():
        region = regions.get(item.id)
        if region and item.kind == KIND_COMPOSITE:
            item.region = (region[0], region[1])
    for item in items.values():
        for link in item.links:
            sx, sy = item.region_shift
            link.start = (link.start[0] + sx, link.start[1] + sy)
            target = items.get(link.target)
            if target is None:
                continue
            tx, ty = target.region_shift
            link.end = (link.end[0] + tx, link.end[1] + ty)
            link.underline = [(a + tx, y + ty, b + tx) for a, y, b in link.underline]


# --- the description in words ------------------------------------------------

def _label(element, machine):
    """How the brief names an endpoint: a state by its name, a vertex by its
    kind with an ordinal among the vertices of that kind in the machine."""
    if element is None:
        return "?"
    if element.is_state or element.kind == KIND_SM:
        return '"%s"' % element.name
    if element.kind in COMMENT_KINDS:
        return "the comment"
    same = [e for e in machine.walk() if e.kind == element.kind]
    word = WORDS.get(element.kind, element.kind.lower())
    if len(same) <= 1:
        return "the " + word
    return "%s %d" % (word, same.index(element) + 1)


def _describe_element(e, machine, depth, lines):
    indent = "  " * depth + "- "
    if e.is_meta:
        return
    if e.kind in COMMENT_KINDS:
        head = 'a %s "%s"' % (WORDS[e.kind], e.body.replace("\n", " / "))
        if e.subjects:
            targets = [_label(machine_find(machine, to), machine) for _, to, _ in e.subjects]
            head += ", pointing at " + ", ".join(targets)
        lines.append(indent + head)
        return
    if e.is_vertex:
        lines.append(indent + "an " + WORDS[e.kind] if WORDS[e.kind][0] in "aeiou"
                     else indent + "a " + WORDS[e.kind])
        return
    head = '%s "%s"' % (WORDS.get(e.kind, e.kind.lower()), e.name)
    if e.actions:
        head += "; " + "; ".join(a.notation(escape=True) for a in e.actions)
    if e.children:
        head += "; it holds:"
    lines.append(indent + head)
    for child in e.children:
        if child.kind != KIND_TRANSITION:
            _describe_element(child, machine, depth + 2, lines)


def machine_find(machine, id_):
    for e in machine.walk():
        if e.id == id_:
            return e
    return None


def _plural(n, word, plural=None):
    return "%d %s" % (n, word if n == 1 else (plural or word + "s"))


def describe(document):
    """The structure of the document in words, without ids and geometry: the
    brief of a reproduction mission and the structure part of the feedback."""
    lines = []
    for machine in document.machines():
        states = [e for e in machine.walk() if e.is_state]
        transitions = [e for e in machine.walk() if e.kind == KIND_TRANSITION]
        counts = [_plural(len(states), "state")]
        for kind in VERTEX_KINDS:
            n = len([e for e in machine.walk() if e.kind == kind])
            if n:
                counts.append(_plural(n, WORDS[kind]))
        comments = [e for e in machine.walk() if e.kind in COMMENT_KINDS and not e.is_meta]
        if comments:
            counts.append(_plural(len(comments), "comment"))
        counts.append(_plural(len(transitions), "transition"))
        lines.append('State machine "%s": %s.' % (machine.name, ", ".join(counts)))
        lines.append("Elements, in order:")
        for e in machine.children:
            if e.kind != KIND_TRANSITION:
                _describe_element(e, machine, 1, lines)
        if transitions:
            lines.append("Transitions:")
            for t in transitions:
                src = _label(machine_find(machine, t.source), machine)
                tgt = _label(machine_find(machine, t.target), machine)
                text = "  - %s -> %s" % (src, tgt)
                if t.action is not None:
                    text += ": " + t.action.notation(escape=True)
                lines.append(text)
        lines.append("")
    return "\n".join(lines).rstrip() + "\n"


# --- the structural diff -----------------------------------------------------

def _shape(e, machine):
    """The structural identity of an element: kind, name, actions, subjects."""
    actions = tuple(a.notation() for a in e.actions)
    if e.kind in COMMENT_KINDS:
        return (e.kind, e.body, tuple((t, _label(machine_find(machine, to), machine), f)
                                       for t, to, f in e.subjects))
    if e.is_vertex:
        return (e.kind, "", ())
    return (e.kind, e.name, actions)


def _diff_children(a, b, machine_a, machine_b, where, out):
    ka = [c for c in a.children if c.kind != KIND_TRANSITION and not c.is_meta]
    kb = [c for c in b.children if c.kind != KIND_TRANSITION and not c.is_meta]
    sa = [_shape(c, machine_a) for c in ka]
    sb = [_shape(c, machine_b) for c in kb]
    for shape in sa:
        if shape not in sb:
            out.append("%s: expected %s %r" % (where, shape[0].lower(), shape[1]))
    for shape in sb:
        if shape not in sa:
            out.append("%s: unexpected %s %r" % (where, shape[0].lower(), shape[1]))
    for ca in ka:
        for cb in kb:
            if _shape(ca, machine_a) == _shape(cb, machine_b):
                _diff_children(ca, cb, machine_a, machine_b, where + "/" + (ca.name or ca.kind), out)
                break


def _transition_shape(t, machine):
    src = _label(machine_find(machine, t.source), machine)
    tgt = _label(machine_find(machine, t.target), machine)
    return (src, tgt, t.action.notation() if t.action else "")


def structural_diff(expected, actual):
    """The differences of two documents by structure: the state machines, the
    element tree by kind, name and actions, the transitions by endpoints and
    action. Ids and geometry play no part. Empty when they agree."""
    out = []
    ma, mb = expected.machines(), actual.machines()
    if len(ma) != len(mb):
        out.append("expected %d state machines, got %d" % (len(ma), len(mb)))
    for a, b in zip(ma, mb):
        if a.name != b.name:
            out.append("state machine: expected name %r, got %r" % (a.name, b.name))
        _diff_children(a, b, a, b, a.name or "sm", out)
        ta = [_transition_shape(t, a) for t in a.walk() if t.kind == KIND_TRANSITION]
        tb = [_transition_shape(t, b) for t in b.walk() if t.kind == KIND_TRANSITION]
        for shape in ta:
            if shape not in tb:
                out.append("transition expected: %s -> %s %s" % shape)
            else:
                tb.remove(shape)
        for shape in tb:
            out.append("transition unexpected: %s -> %s %s" % shape)
    return out
