# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the standing universal laws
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

"""The [U] universal laws of docs/EDITOR-SPEC.md: whole-scene rectangle and graph
predicates that must hold after any operation. Each law reads one parsed dump and
yields the requirement it enforces and the offending detail; oracles.Round runs
them every round in every mode. Reference-free — a property, not a prediction."""

import math

from . import dump as D
from .expectations import RECT_TOLERANCE

TOL = RECT_TOLERANCE
CORNER_RADIUS = 10.0   # the editor's ROUNDED_RECT_RADIUS: the rounded corners of a state


class Violation:
    """A failed law: the EDITOR-SPEC requirement and a human detail with ids."""

    def __init__(self, req, detail):
        self.req = req          # e.g. "NODE-1"
        self.detail = detail    # e.g. "n2 is not inside its parent n0::n0"


def _degenerate(rect):
    return rect is None or rect[2] <= 0 or rect[3] <= 0


def _inside(a, b, tol=TOL):
    ax, ay, aw, ah = a
    bx, by, bw, bh = b
    return (ax >= bx - tol and ay >= by - tol and
            ax + aw <= bx + bw + tol and ay + ah <= by + bh + tol)


def _overlap(a, b, tol=TOL):
    ax, ay, aw, ah = a
    bx, by, bw, bh = b
    return (ax < bx + bw - tol and bx < ax + aw - tol and
            ay < by + bh - tol and by < ay + ah - tol)


def _machine_of(e):
    node = e
    while node is not None and node.kind != D.KIND_SM:
        node = node.parent
    return node


# --- structural laws (the == document tree) -------------------------------

def unique_ids(dump):                                    # EDIT-STRUCT-1
    doc = dump.document
    if doc is None:
        return
    seen = set()
    for e in doc.walk():
        if e.kind == D.KIND_DOCUMENT:
            continue
        if e.id in seen:
            yield Violation("STRUCT-1", "duplicate id %s" % e.id)
        seen.add(e.id)


def no_cycle(dump):                                      # EDIT-STRUCT-3
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        ids = [n.id for n in e.path()]
        if len(ids) != len(set(ids)):
            yield Violation("STRUCT-3", "the ancestor chain of %s repeats an id" % e.id)


def endpoints_same_machine(dump):                        # EDIT-STRUCT-4
    doc = dump.document
    if doc is None:
        return
    for t in doc.transitions():
        s, g = doc.find(t.source), doc.find(t.target)
        if s is None or g is None:
            continue
        ms, mg = _machine_of(s), _machine_of(g)
        if ms is not None and mg is not None and ms.id != mg.id:
            yield Violation("STRUCT-4", "transition %s joins two machines (%s, %s)"
                            % (t.id, ms.id, mg.id))


def composite_by_children(dump):                         # EDIT-STRUCT-6
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        if e.kind == D.KIND_COMPOSITE and not e.children:
            yield Violation("STRUCT-6", "composite state %s has no children" % e.id)
        if e.kind == D.KIND_SIMPLE and e.children:
            yield Violation("STRUCT-6", "simple state %s has children" % e.id)


def no_dangling(dump):                                   # EDIT-STRUCT-5 / 9
    doc = dump.document
    if doc is None:
        return
    ids = set(doc.by_id())
    for t in doc.transitions():
        for end in (t.source, t.target):
            if end and end not in ids:
                yield Violation("STRUCT-5", "transition %s references the missing %s"
                                % (t.id, end))
    for e in doc.walk():
        for _type, to, _frag in e.subjects:
            if to and to not in ids:
                yield Violation("STRUCT-9", "comment %s subject references the missing %s"
                                % (e.id, to))


def _fragment_fields(target, kind):
    """The fields a name or data fragment may lie in (EDIT-STRUCT-12): a transition's
    label either way, else the name, a comment's body or the actions' fields."""
    if target.kind == D.KIND_TRANSITION:
        # a transition has no name (CGML-8.5-4): only a data fragment comments its label
        if kind == "name":
            return []
        a = target.action
        fields = [a.trigger, a.guard, a.behavior] if a else []
    elif kind == "name":
        fields = [target.name]
    elif target.kind in D.COMMENT_KINDS:
        fields = [target.body]
    else:
        fields = []
        for a in target.actions:
            if a.type == D.ACTION_TRANSITION:
                fields += [a.trigger, a.guard]
            fields.append(a.behavior)
    return [f for f in fields if f]


def subject_targets(dump):                               # EDIT-STRUCT-12
    doc = dump.document
    if doc is None:
        return
    ids = doc.by_id()
    for e in doc.walk():
        for type_, to, frag in e.subjects:
            target = ids.get(to)
            if target is None:
                continue                                     # no_dangling reports it
            if target is e:
                yield Violation("STRUCT-12", "comment %s is its own subject" % e.id)
            elif target.kind == D.KIND_SM:
                yield Violation("STRUCT-12", "comment %s comments the state machine %s" % (e.id, to))
            elif _machine_of(target) is not _machine_of(e):
                yield Violation("STRUCT-12", "comment %s comments %s of another machine" % (e.id, to))
            elif type_ in ("name", "data") and not any(
                    frag and frag in f for f in _fragment_fields(target, type_)):
                yield Violation("STRUCT-12", "comment %s: the %s fragment '%s' lies in no field of %s"
                                % (e.id, type_, frag, to))


def link_starts_on_comment(dump):                        # EDIT-EDGE-17
    for item in dump.scene_items().values():
        if item.kind not in D.COMMENT_KINDS or _degenerate(item.rect):
            continue
        x, y, w, h = item.abs_rect
        for link in item.links:
            px, py = link.start
            inside = x - TOL <= px <= x + w + TOL and y - TOL <= py <= y + h + TOL
            on_edge = (abs(px - x) <= TOL or abs(px - x - w) <= TOL or
                       abs(py - y) <= TOL or abs(py - y - h) <= TOL)
            if not (inside and on_edge):
                yield Violation("EDGE-17", "link %d of comment %s starts off its border at (%g; %g)"
                                % (link.index, item.id, px, py))


def link_ends_on_choice(dump):                           # EDIT-EDGE-17
    """A drawn link to a choice ends on its rhombus, anywhere on an edge: only a
    transition is bound to its vertices (EDIT-EDGE-4)."""
    items = dump.scene_items()
    for item in items.values():
        for link in item.links:
            target = items.get(link.target)
            if target is None or target.kind != D.KIND_CHOICE or _degenerate(target.rect):
                continue
            x, y, w, h = target.abs_rect
            hw, hh = w / 2.0, h / 2.0
            dx, dy = link.end[0] - (x + hw), link.end[1] - (y + hh)
            # the scaled rhombus equation error is the distance to the border, within
            # the aspect of the rhombus
            if abs(abs(dx) / hw + abs(dy) / hh - 1.0) * min(hw, hh) > TOL:
                yield Violation("EDGE-17", "link %d of comment %s ends off the rhombus of %s at (%g; %g)"
                                % (link.index, item.id, link.target, link.end[0], link.end[1]))


def fragment_on_underline(dump):                         # EDIT-EDGE-21
    """A drawn fragment link ends at the middle of its first underline segment,
    and with the == text boxes every segment lies in a text box of its target."""
    items = dump.scene_items()
    for item in items.values():
        for link in item.links:
            if not link.underline:
                continue
            x1, y, x2 = link.underline[0]
            ex, ey = link.end
            if abs(ex - (x1 + x2) / 2.0) > TOL or abs(ey - y) > TOL:
                yield Violation("EDGE-21", "link %d of comment %s ends at (%g; %g), off its underline"
                                % (link.index, item.id, ex, ey))
            target = items.get(link.target)
            boxes = []
            if target is not None:
                ox, oy = target.origin
                boxes = [(ox + t.pos[0], oy + t.pos[1], t.size[0], t.size[1])
                         for t in dump.texts if t.id == link.target]
            if not boxes:
                continue
            for a, sy, b in link.underline:
                if not any(_inside((min(a, b), sy, abs(b - a), 0.0), box, tol=1.5) for box in boxes):
                    yield Violation("EDGE-21", "link %d of comment %s underlines (%g..%g; %g) outside "
                                    "the text of %s" % (link.index, item.id, a, b, sy, link.target))


def link_fragment_no_target(dump):                       # EDIT-EDGE-18 / CGML-9.1-2
    """A fragment (name/data) comment link carries no stored target point: the
    fragment itself fixes the end (PNST 1044 9.1.1, EDIT-EDGE-18). A whole-element
    link to a node or a transition may carry one."""
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        for (type_, to, _frag), geom in zip(e.subjects, e.subject_geom):
            if type_ in ("name", "data") and geom[1]:
                yield Violation("EDGE-18", "comment %s: the fragment link to %s carries a target point"
                                % (e.id, to))


def one_initial_per_parent(dump):                        # EDIT-SEM-1
    doc = dump.document
    if doc is None:
        return
    from collections import Counter
    counts = Counter()
    for e in doc.walk():
        if e.kind == D.KIND_INITIAL:
            counts[e.parent.id if e.parent else "?"] += 1
    for parent, n in counts.items():
        if n > 1:
            yield Violation("SEM-1", "%d initial pseudostates under %s" % (n, parent))


def one_history_per_kind(dump):                         # EDIT-SEM-6
    doc = dump.document
    if doc is None:
        return
    from collections import Counter
    counts = Counter()
    for e in doc.walk():
        if e.kind in _HISTORY_KINDS:
            counts[(e.parent.id if e.parent else "?", e.kind)] += 1
    for (parent, kind), n in counts.items():
        if n > 1:
            yield Violation("SEM-6", "%d %s history pseudostates under %s"
                            % (n, "shallow" if kind == D.KIND_SHALLOW_HISTORY else "deep", parent))


# a history pseudostate is a valid target, and the source of an optional default
# transition (PNST 984, not required) - so it is legal on either end; a submachine
# state is a state, so it is already a valid source and target through STATE_KINDS
_HISTORY_KINDS = (D.KIND_SHALLOW_HISTORY, D.KIND_DEEP_HISTORY)
_SOURCE_KINDS = D.STATE_KINDS + (D.KIND_INITIAL, D.KIND_CHOICE) + _HISTORY_KINDS
_TARGET_KINDS = D.STATE_KINDS + (D.KIND_FINAL, D.KIND_CHOICE, D.KIND_TERMINATE) + _HISTORY_KINDS


def _connection_role(e):
    """The single legal endpoint role of an entry/exit point (EDIT-SEM-5). A
    connector - a child of a submachine state - mirrors its container: an entry
    is a target, an exit is a source. A standalone point in a state machine is
    reversed. (PNST 984)"""
    connector = e.parent is not None and e.parent.kind == D.KIND_SUBMACHINE_STATE
    is_entry = e.kind == D.KIND_ENTRY_POINT
    return "source" if (is_entry != connector) else "target"


def endpoint_kinds(dump):                                # EDIT-SEM-2 / SEM-5
    doc = dump.document
    if doc is None:
        return
    for t in doc.transitions():
        s, g = doc.find(t.source), doc.find(t.target)
        if s is not None:
            if s.kind in D.CONNECTION_POINT_KINDS:
                if _connection_role(s) != "source":
                    yield Violation("SEM-5", "transition %s starts on %s, a target-only %s"
                                    % (t.id, s.id, D.WORDS.get(s.kind, s.kind.lower())))
            elif s.kind not in _SOURCE_KINDS:
                yield Violation("SEM-2", "transition %s starts on a %s" % (t.id, s.kind.lower()))
        if g is not None:
            if g.kind in D.CONNECTION_POINT_KINDS:
                if _connection_role(g) != "target":
                    yield Violation("SEM-5", "transition %s ends on %s, a source-only %s"
                                    % (t.id, g.id, D.WORDS.get(g.kind, g.kind.lower())))
            elif g.kind not in _TARGET_KINDS:
                yield Violation("SEM-2", "transition %s ends on a %s" % (t.id, g.kind.lower()))


def submachine_children(dump):                           # EDIT-SEM-4
    # a submachine state references another machine; its only own children are
    # the entry/exit connection points
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        if e.kind != D.KIND_SUBMACHINE_STATE:
            continue
        for c in e.children:
            if c.kind not in D.CONNECTION_POINT_KINDS:
                yield Violation("SEM-4", "submachine state %s holds a %s"
                                % (e.id, D.WORDS.get(c.kind, c.kind.lower())))


def meta_hidden(dump):                                   # EDIT-META-1
    doc = dump.document
    if doc is None:
        return
    items = dump.scene_items()
    for e in doc.walk():
        if e.is_meta and e.id in items:
            yield Violation("META-1", "the metainformation node %s is drawn on the scene" % e.id)


# --- geometry laws (the == scene tree) ------------------------------------

def containment(dump):                                   # EDIT-NODE-1
    # a drawable child of a STATE stays inside it; the state-machine frame
    # (NODE-4) is a display-time union of content and is not a containment box
    # in the scene dump, so it is out of scope here; a transition's path may
    # legitimately bow outside a node, so transitions are excluded
    for item in dump.scene_items().values():
        parent = item.parent
        if parent is None or parent.kind not in D.STATE_KINDS:
            continue
        # a submachine connector sits on its container's border (NODE-14/EDGE-2),
        # so it is not a containment box violation; a transition path may bow out
        if (item.kind == D.KIND_TRANSITION or item.kind in D.CONNECTION_POINT_KINDS
                or _degenerate(parent.rect) or _degenerate(item.rect)):
            continue
        if not _inside(item.abs_rect, parent.abs_rect):
            yield Violation("NODE-1", "%s is drawn outside its parent %s" % (item.id, parent.id))


def no_overlap(dump):                                    # EDIT-NODE-6
    by_parent = {}
    for item in dump.scene_items().values():
        if item.kind in D.STATE_KINDS and not _degenerate(item.rect):
            by_parent.setdefault(item.parent.id if item.parent else None, []).append(item)
    for siblings in by_parent.values():
        for i, a in enumerate(siblings):
            for b in siblings[i + 1:]:
                if _overlap(a.abs_rect, b.abs_rect):
                    yield Violation("NODE-6", "siblings %s and %s overlap" % (a.id, b.id))


def _on_corner_arc(p, rect, tol=TOL):
    """A point on a rounded corner of a state, a part of its border (EDIT-EDGE-1/15)."""
    x, y, w, h = rect
    hw, hh = w / 2.0, h / 2.0
    rx, ry = min(CORNER_RADIUS, hw), min(CORNER_RADIUS, hh)
    ax = abs(p[0] - x - hw) - (hw - rx)
    ay = abs(p[1] - y - hh) - (hh - ry)
    if ax <= 0 or ay <= 0:
        return False
    return abs(math.hypot(ax / rx, ay / ry) - 1.0) * min(rx, ry) <= tol


def endpoint_on_border(dump):                            # EDIT-EDGE-1
    # a STORED transition endpoint on a rect element (a state) lies on its border.
    # An endpoint with no stored point is recomputed on the border every paint
    # (transition_handles reports it as None), so it is exempt. A point-based
    # element (a vertex, a connection point) keeps its endpoint at the centre by
    # convention and attaches on the drawn circle/rhombus, which the document
    # geometry does not carry - those kinds (EDGE-2/3/4) are out of this law. So a
    # violation here is a stored rect endpoint left inside or outside the border
    # after a move, reparent or action change - a transition "hanging in the air".
    doc = dump.document
    if doc is None:
        return
    items = dump.scene_items()
    for t in doc.transitions():
        h = dump.transition_handles(t.id)
        if h is None:
            continue
        for role, end_id in (("source", t.source), ("target", t.target)):
            p = h[role]
            if p is None:                                # auto endpoint
                continue
            item = items.get(end_id)
            if item is None or item.kind not in D.STATE_KINDS or _degenerate(item.rect):
                continue
            x, y, w, ht = item.abs_rect
            px, py = p
            inside = x - TOL <= px <= x + w + TOL and y - TOL <= py <= y + ht + TOL
            on_edge = (abs(px - x) <= TOL or abs(px - x - w) <= TOL or
                       abs(py - y) <= TOL or abs(py - y - ht) <= TOL)
            if not (inside and on_edge) and not _on_corner_arc(p, item.abs_rect):
                yield Violation("EDGE-1", "the %s endpoint of %s hangs off the border of %s at (%g; %g)"
                                % (role, t.id, end_id, px, py))


def loop_outside(dump):                                  # EDIT-EDGE-22
    # a self-loop is drawn outside its state: its drawn rect reaches past the state
    # box, never lying within it as the old centre arc did. A loop on a point
    # element or a state with no geometry has no box to leave, so it is exempt
    doc = dump.document
    if doc is None:
        return
    items = dump.scene_items()
    for t in doc.transitions():
        if t.source != t.target:
            continue
        loop, state = items.get(t.id), items.get(t.source)
        if (loop is None or state is None or state.kind not in D.STATE_KINDS
                or _degenerate(state.rect) or _degenerate(loop.rect)):
            continue
        if _inside(loop.abs_rect, state.abs_rect):
            yield Violation("EDGE-22", "the self-loop %s is drawn inside %s" % (t.id, t.source))


RESERVED_EVENT_NAMES = ("entry", "exit", "do", "propagate", "block", "defer", "else")


def _machines(dump):
    doc = dump.document
    if doc is None:
        return []
    return doc.machines()


def points_named(dump):                                  # EDIT-SEM-7
    # an entry/exit point carries a non-empty name (PNST 1044 8.3.1)
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        if e.kind in D.CONNECTION_POINT_KINDS and not e.name.strip():
            yield Violation("SEM-7", "%s %s has no name" % (D.WORDS[e.kind], e.id))


def submachine_reference(dump):                          # EDIT-SEM-8
    # a submachine state never references its own machine; an internal reference
    # names a machine of the document, anything else is an external URI
    machines = _machines(dump)
    ids = {m.id for m in machines}
    for m in machines:
        for e in m.walk():
            if e.kind != D.KIND_SUBMACHINE_STATE:
                continue
            if e.submachine == m.id:
                yield Violation("SEM-8", "submachine state %s references its own machine %s"
                                % (e.id, m.id))
            elif e.submachine in ids:
                names = {p.name for p in _machines_by_id(machines, e.submachine).children
                         if p.kind in D.CONNECTION_POINT_KINDS}
                for c in e.children:
                    if c.kind in D.CONNECTION_POINT_KINDS and c.name and c.name not in names:
                        yield Violation("SEM-8", "point %s of %s is named %r, not a point of %s"
                                        % (c.id, e.id, c.name, e.submachine))


def _machines_by_id(machines, id_):
    for m in machines:
        if m.id == id_:
            return m
    return None


def single_behaviour_blocks(dump):                       # EDIT-STRUCT-10
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        if not e.actions:
            continue
        for kind in (D.ACTION_ENTRY, D.ACTION_EXIT):
            if sum(1 for a in e.actions if a.type == kind) > 1:
                yield Violation("STRUCT-10", "state %s carries two %s/ blocks" % (e.id, kind))


def event_names(dump):                                   # EDIT-TEXT-5
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        actions = list(e.actions)
        if e.kind == D.KIND_TRANSITION and e.action is not None:
            actions.append(e.action)
        for a in actions:
            if a.type == D.ACTION_TRANSITION and a.trigger.strip() in RESERVED_EVENT_NAMES:
                yield Violation("TEXT-5", "%s names the event %r, a reserved word"
                                % (e.id, a.trigger.strip()))


def event_handling(dump):                                # EDIT-TEXT-6
    doc = dump.document
    if doc is None:
        return
    for e in doc.walk():
        if e.kind == D.KIND_TRANSITION:
            a = e.action
            if a is not None and a.propagation == "defer":
                yield Violation("TEXT-6", "transition %s defers its event" % e.id)
            if a is not None and a.propagation in ("propagate", "block") and not a.trigger.strip():
                yield Violation("TEXT-6", "transition %s carries %s without an event"
                                % (e.id, a.propagation))
            continue
        for a in e.actions:
            if a.propagation == "defer" and a.behavior.strip():
                yield Violation("TEXT-6", "%s carries behaviour after defer" % e.id)
            if a.propagation in ("propagate", "block") and not a.trigger.strip():
                yield Violation("TEXT-6", "%s carries %s without an event" % (e.id, a.propagation))


def machine_names(dump):                                 # EDIT-META-5
    seen = {}
    for m in _machines(dump):
        name = m.name.strip()
        if not name:
            yield Violation("META-5", "state machine %s has no name" % m.id)
        elif name in seen:
            yield Violation("META-5", "state machines %s and %s share the name %r"
                            % (seen[name], m.id, name))
        else:
            seen[name] = m.id


# --- architecture laws (the arch dialect: blocks, ports, wires) ----------
# the arch canvas draws blocks (Element), their border ports (Port), junctions
# (Junction) and routed wires (Connection); these laws run only on an arch
# document (dump.document.is_arch) and leave an HSM dump untouched.
ARCH_ELEMENT = "Element"
ARCH_PORT = "Port"
ARCH_CONNECTION = "Connection"


def _is_arch(dump):
    return dump.document is not None and dump.document.is_arch


def arch_port_attached(dump):                            # EDIT-ARCH-1 (port stays on its block)
    # a port is a dot on its element's border (docs/ARCH.md, the layout): its
    # drawn dot stays on its block - its scene position lies within the block's
    # drawn rect (padded so the dots stand clear). The plain logical rect is not
    # the test: a board puts pins on a header, a device below a title band, and a
    # block grows to a minimum size, so the dot legitimately sits off the stored
    # w/h. What never holds is a dot flung away from its block - a port left
    # floating in empty canvas after a move or a reparent (the arch analogue of
    # the off-border EDGE-1). A virtual (unstored) port carries no scene item of
    # its own; the editor places it on the border by construction, so it is exempt.
    if not _is_arch(dump):
        return
    items = dump.scene_items()
    for e in dump.document.walk():
        if e.kind != ARCH_ELEMENT:
            continue
        block = items.get(e.id)
        if block is None or _degenerate(block.rect):
            continue
        bx, by, bw, bh = block.abs_rect
        for port in e.children:
            if port.kind != ARCH_PORT:
                continue
            item = items.get(port.id)
            if item is None:
                continue
            ox, oy = item.origin
            if not (bx - TOL <= ox <= bx + bw + TOL and by - TOL <= oy <= by + bh + TOL):
                yield Violation("ARCH-1", "port %s is detached from %s, at (%g; %g)"
                                % (port.id, e.id, ox, oy))


def arch_wire_ends_on_anchors(dump):                     # EDIT-ARCH-2 (wire meets its anchors)
    # a connection's routed polyline begins and ends on the two anchors it names
    # - a port's border dot or a junction (the EDGE-1 analogue for wires). A route
    # endpoint left off its anchor is a wire "hanging in the air"; a source or
    # target that names no existing anchor is a dangling wire.
    if not _is_arch(dump):
        return
    items = dump.scene_items()
    for e in dump.document.walk():
        if e.kind != ARCH_CONNECTION:
            continue
        conn = items.get(e.id)
        if conn is None or not conn.routes:
            continue
        ends = [p for route in conn.routes if route for p in (route[0], route[-1])]
        for role, aid in (("source", e.source), ("target", e.target)):
            anchor = items.get(aid)
            if anchor is None:
                yield Violation("ARCH-2", "wire %s names a missing %s anchor %r" % (e.id, role, aid))
                continue
            ax, ay = anchor.origin
            if not any(abs(px - ax) <= TOL and abs(py - ay) <= TOL for px, py in ends):
                yield Violation("ARCH-2", "wire %s does not meet its %s %s at (%g; %g)"
                                % (e.id, role, aid, ax, ay))


def arch_wire_orthogonal(dump):                          # EDIT-ARCH-7, EDIT-ARCH-9
    # a wire is drawn in rows and columns, routed or of stored bends, after any
    # drag of its segments or of a block it ends on
    if not _is_arch(dump):
        return
    items = dump.scene_items()
    for e in dump.document.walk():
        if e.kind != ARCH_CONNECTION or e.id not in items:
            continue
        for route in items[e.id].routes:
            for (ax, ay), (bx, by) in zip(route, route[1:]):
                if abs(ax - bx) > TOL and abs(ay - by) > TOL:
                    yield Violation("ARCH-3", "wire %s has an oblique segment (%g; %g) - (%g; %g)"
                                    % (e.id, ax, ay, bx, by))


# --- data description laws (the == data table) ----------------------------
# A data law no-ops unless the dump carries a == data table (a data tab), so a
# diagram or an architecture dump is untouched.

def data_unique(dump):                                   # EDIT-DATA-10 (a well-formed table)
    # the ids of the quantities, the code names and the store ids are unique in a
    # data description (docs/DATA.md), and one store at most is the default
    if dump.data is None:
        return
    seen = set()
    for q in dump.data.quantities:
        if q.id in seen:
            yield Violation("DATA-10", "duplicate quantity id %s" % q.id)
        seen.add(q.id)
    owner = {}
    for q in dump.data.quantities:
        for c in q.codes:
            if c.name in owner:
                yield Violation("DATA-10", "code name %s is on both %s and %s"
                                % (c.name, owner[c.name], q.id))
            owner[c.name] = q.id
    stores = set()
    defaults = []
    for s in dump.data.stores:
        if s.id in stores:
            yield Violation("DATA-10", "duplicate store id %s" % s.id)
        stores.add(s.id)
        if s.default:
            defaults.append(s.id)
    if len(defaults) > 1:
        yield Violation("DATA-10", "more than one default store: %s" % ", ".join(defaults))


def data_kind_value(dump):                               # EDIT-DATA-11 (the kind/value rules)
    # an observed or a derived quantity is a run-time variable: it stores no value
    # (docs/DATA.md, the kinds), and the editor removes a value a kind does not
    # allow (EDIT-DATA-11). So a value on such a quantity is a kind/value defect.
    # (A constant code of an observed/derived quantity is an error too, but the
    # editor keeps and flags it rather than removing it, so it is not a law here.)
    if dump.data is None:
        return
    for q in dump.data.quantities:
        if q.kind in ("observed", "derived") and q.value.strip():
            yield Violation("DATA-11", "the %s quantity %s carries the value %r"
                            % (q.kind, q.id, q.value))


# --- cross-part seam laws (the == context join) ---------------------------
# The editor resolves a program's event aliases (and so its triggers) against the
# components its architecture declares on a described platform (--dump-context,
# docs/CONTEXT). A reference the join resolves to nothing is listed as an `unknown`
# row carrying the count of triggers that fire it; an actively-used unknown is a
# broken program<->architecture connection - the seam analogue of no_dangling. The
# law no-ops unless the dump carries a readable context (no described platform is
# nothing to resolve), so an HSM/arch/data dump without one is untouched.

def context_references_resolve(dump):                    # EDIT-PROG-3
    ctx = dump.context
    if ctx is None or not ctx.readable:
        return
    for ref in ctx.used_unknowns():
        near = "; nearest %s" % ref.target if ref.target else ""
        yield Violation("PROG-3", "the program fires %r (%d), which nothing of the platform %s raises%s"
                        % (ref.name, ref.uses, ctx.platform, near))


def scene_no_orphans(dump):                              # EDIT-UI-8
    # the editor's scene-graph self-audit (the == audit section): a graphics item
    # no live owner tracks - a handle a rebuild left in the scene, which an async
    # repaint would paint after it is freed. Each audit line is a defect.
    for line in dump.audit:
        yield Violation("UI-8", line)


# --- the registry ---------------------------------------------------------

# hard laws run always-on and register as defects; gated laws are implemented
# and tested but not yet registered (pending an EDITOR-SPEC decision)
HARD = [unique_ids, no_cycle, endpoints_same_machine, composite_by_children,
        no_dangling, subject_targets, link_starts_on_comment, link_ends_on_choice, fragment_on_underline, link_fragment_no_target, one_initial_per_parent, one_history_per_kind, endpoint_kinds, submachine_children,
        meta_hidden, containment, no_overlap, points_named, submachine_reference,
        single_behaviour_blocks, event_names, event_handling, machine_names,
        endpoint_on_border, loop_outside,
        arch_port_attached, arch_wire_ends_on_anchors, arch_wire_orthogonal,
        data_unique, data_kind_value, context_references_resolve, scene_no_orphans]
GATED = []


def check(dump, gated=False):
    """The violations of the standing laws on one dump. A law must never crash
    the oracle, so each is guarded."""
    out = []
    for law in HARD + (GATED if gated else []):
        try:
            out.extend(law(dump))
        except Exception as e:               # a broken law degrades, never aborts
            out.append(Violation("LAW", "%s raised %s" % (law.__name__, e)))
    return out
