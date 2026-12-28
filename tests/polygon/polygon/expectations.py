# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the expectation language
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

"""The facts an agent states about the result, evaluated on the parsed dump."""

from . import dump as D


class Fact:
    def __init__(self, text):
        self.text = text.strip()
        self.tokens = self.text.split()

    @property
    def verb(self):
        return self.tokens[0] if self.tokens else ""


def parse(text):
    """One fact per non-empty, non-comment line."""
    facts = []
    for line in text.splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            facts.append(Fact(line))
    return facts


RECT_TOLERANCE = 1.5   # the pixel rounding the writer applies


def _rect_inside(a, b, tol=RECT_TOLERANCE):
    # the writer rounds the geometry to whole pixels, so a child flush with a
    # borderless region edge may round a hundredth of a pixel past it; tolerate
    # that, as the standing containment law (laws._inside) does
    ax, ay, aw, ah = a
    bx, by, bw, bh = b
    return (ax >= bx - tol and ay >= by - tol and
            ax + aw <= bx + bw + tol and ay + ah <= by + bh + tol)


def _rects_overlap(a, b, tol=RECT_TOLERANCE):
    ax, ay, aw, ah = a
    bx, by, bw, bh = b
    return (ax < bx + bw - tol and bx < ax + aw - tol and
            ay < by + bh - tol and by < ay + ah - tol)


def _kind(word):
    if word == "state":
        return D.STATE_KINDS
    kind = D.SHORT_KINDS.get(word)
    return (kind,) if kind else None


_NOT_TEXT_FACT = object()


def _check_text(verb, t, dump):
    """The text-document facts (EDIT-MODE-13.., EDIT-MD-13..): the == text tab
    and the == outline, for a Markdown/code tab that has no == document.
    Returns _NOT_TEXT_FACT when the verb is not one of them."""
    if verb == "text-mode":
        if len(t) != 2:
            return "usage: text-mode <mode>"
        if dump.text_tab is None:
            return "no text tab in the dump"
        return None if dump.text_tab.mode == t[1] else "the text mode is %r" % dump.text_tab.mode
    if verb == "text-modified":
        if len(t) != 2 or t[1] not in ("yes", "no"):
            return "usage: text-modified yes|no"
        if dump.text_tab is None:
            return "no text tab in the dump"
        want = t[1] == "yes"
        return None if dump.text_tab.modified == want else \
            "the text is %s" % ("modified" if dump.text_tab.modified else "clean")
    if verb == "text-line":
        if len(t) < 2:
            return "usage: text-line <n> <content>"
        if dump.text_tab is None:
            return "no text tab in the dump"
        try:
            i = int(t[1])
        except ValueError:
            return "the line number must be a number"
        lines = dump.text_tab.lines()
        if i < 1 or i > len(lines):
            return "the text has %d lines" % len(lines)
        want = " ".join(t[2:])
        return None if lines[i - 1] == want else "line %d is %r" % (i, lines[i - 1])
    if verb == "outline-headings":
        if len(t) != 2:
            return "usage: outline-headings <n>"
        if dump.outline is None:
            return "no outline in the dump"
        n = len(dump.outline.headings())
        return None if str(n) == t[1] else "%d outline headings, not %s" % (n, t[1])
    if verb == "outline-heading":
        if len(t) < 3:
            return "usage: outline-heading <level> <text>"
        if dump.outline is None:
            return "no outline in the dump"
        level, text = t[1], " ".join(t[2:])
        if any(h.kind == "h" + level and h.title == text for h in dump.outline.headings()):
            return None
        return "no h%s heading %r" % (level, text)
    return _NOT_TEXT_FACT


_NOT_DATA_FACT = object()
_DATA_VERBS = {"quantity", "qvalue", "qtitle", "qfield", "qabsent",
               "code", "codeabsent", "store", "storedefault"}


def _check_data(verb, t, dump):
    """The data-table facts (EDIT-DATA): the == data quantities, their fields and
    code names, and the == properties stores, for a table tab that has no
    == document. Returns _NOT_DATA_FACT when the verb is not one of them."""
    if verb not in _DATA_VERBS:
        return _NOT_DATA_FACT
    data = dump.data
    if data is None:
        return "no data table in the dump"
    if verb == "quantity":
        # quantity <id> [kind]
        if len(t) < 2:
            return "usage: quantity <id> [kind]"
        q = data.quantity(t[1])
        if q is None:
            return "no quantity %s" % t[1]
        if len(t) >= 3 and q.kind != t[2]:
            return "quantity %s is a %s, not %s" % (t[1], q.kind, t[2])
        return None
    if verb == "qabsent":
        if len(t) != 2:
            return "usage: qabsent <id>"
        return None if data.quantity(t[1]) is None else "quantity %s still exists" % t[1]
    if verb in ("qvalue", "qtitle"):
        if len(t) < 3:
            return "usage: %s <id> <text>" % verb
        q = data.quantity(t[1])
        if q is None:
            return "no quantity %s" % t[1]
        got = q.value if verb == "qvalue" else q.title
        want = " ".join(t[2:])
        if " ".join(got.split()) == " ".join(want.split()):
            return None
        return "quantity %s %s is %r" % (t[1], verb[1:], got)
    if verb == "qfield":
        # qfield <id> <field> <text>
        if len(t) < 4:
            return "usage: qfield <id> <field> <text>"
        q = data.quantity(t[1])
        if q is None:
            return "no quantity %s" % t[1]
        got = q.fields.get(t[2])
        if got is None:
            return "quantity %s has no %s field" % (t[1], t[2])
        want = " ".join(t[3:])
        return None if " ".join(got.split()) == " ".join(want.split()) else \
            "quantity %s %s is %r" % (t[1], t[2], got)
    if verb == "code":
        # code <name> <quantity>: the code name binds to the live quantity
        if len(t) != 3:
            return "usage: code <name> <quantity>"
        q = data.quantity(t[2])
        if q is None:
            return "no quantity %s" % t[2]
        return None if any(c.name == t[1] for c in q.codes) else \
            "no code %s on quantity %s" % (t[1], t[2])
    if verb == "codeabsent":
        if len(t) != 2:
            return "usage: codeabsent <name>"
        for q in data.quantities:
            if any(c.name == t[1] for c in q.codes):
                return "code %s still exists on %s" % (t[1], q.id)
        return None
    if verb == "store":
        if len(t) != 2:
            return "usage: store <id>"
        return None if data.store(t[1]) is not None else "no store %s" % t[1]
    if verb == "storedefault":
        if len(t) != 2:
            return "usage: storedefault <id>"
        s = data.store(t[1])
        if s is None:
            return "no store %s" % t[1]
        return None if s.default else "store %s is not the default" % t[1]
    return _NOT_DATA_FACT


_NOT_CONTEXT_FACT = object()
_CONTEXT_VERBS = {"alias", "platform"}


def _check_context(verb, t, dump):
    """The == context seam facts (EDIT-PROJ, --dump-context): the described
    platform and the program's resolved event aliases. These are checked against
    the editor's own join independently of the no-unknown law, so a dropped or
    mis-resolved alias fails here even when the editor lists no unknown. Returns
    _NOT_CONTEXT_FACT when the verb is not one of them."""
    if verb not in _CONTEXT_VERBS:
        return _NOT_CONTEXT_FACT
    ctx = dump.context
    if ctx is None or not ctx.readable:
        return "no resolved context in the dump"
    if verb == "platform":
        if len(t) != 2:
            return "usage: platform <id>"
        return None if ctx.platform == t[1] else "the platform is %s, not %s" % (ctx.platform, t[1])
    # alias <name> <target>: a resolved program event alias pointing at <target>
    if len(t) != 3:
        return "usage: alias <name> <target>"
    for r in ctx.refs:
        if r.kind == "alias" and r.name == t[1]:
            return None if r.target == t[2] else \
                "alias %s resolves to %s, not %s" % (t[1], r.target, t[2])
    if any(r.target == t[2] or r.name == t[2] for r in ctx.unknowns()):
        return "alias %s does not resolve to %s" % (t[1], t[2])
    return "no alias %s" % t[1]


def check(fact, dump):
    """None when the fact holds, else the reason."""
    t = fact.tokens
    verb = fact.verb
    text_reason = _check_text(verb, t, dump)
    if text_reason is not _NOT_TEXT_FACT:
        return text_reason
    data_reason = _check_data(verb, t, dump)
    if data_reason is not _NOT_DATA_FACT:
        return data_reason
    context_reason = _check_context(verb, t, dump)
    if context_reason is not _NOT_CONTEXT_FACT:
        return context_reason
    doc = dump.document
    items = dump.scene_items()
    if doc is None:
        return "no document in the dump"
    if verb == "state":
        # state <name...> parent <id>
        if len(t) < 4 or t[-2] != "parent":
            return "usage: state <name> parent <id>"
        name, parent = " ".join(t[1:-2]), t[-1]
        found = [e for e in doc.states() if e.name == name]
        if not found:
            return "no state named %r" % name
        if not any(e.parent is not None and e.parent.id == parent for e in found):
            return "state %r is under %s, not %s" % (
                name, ", ".join(e.parent.id if e.parent else "?" for e in found), parent)
        return None
    if verb == "kind":
        if len(t) != 3:
            return "usage: kind <id> <kind>"
        e = doc.find(t[1])
        kinds = _kind(t[2])
        if e is None:
            return "no element %s" % t[1]
        if kinds is None:
            return "unknown kind %r" % t[2]
        return None if e.kind in kinds else "%s is a %s" % (t[1], e.kind.lower())
    if verb == "count":
        if len(t) != 3:
            return "usage: count <kind> <n>"
        kinds = _kind(t[1])
        if kinds is None:
            return "unknown kind %r" % t[1]
        n = len(doc.elements(*kinds))
        return None if str(n) == t[2] else "%d %s elements, not %s" % (n, t[1], t[2])
    if verb == "transition":
        if len(t) != 3:
            return "usage: transition <src> <tgt>"
        if any(tr.source == t[1] and tr.target == t[2] for tr in doc.transitions()):
            return None
        return "no transition %s -> %s" % (t[1], t[2])
    if verb == "wire":
        # wire <src> <tgt>: an architecture connection between two anchors
        if len(t) != 3:
            return "usage: wire <src> <tgt>"
        if any(c.source == t[1] and c.target == t[2] for c in doc.elements("Connection")):
            return None
        return "no wire %s -> %s" % (t[1], t[2])
    if verb == "wire-through":
        # wire-through <src> <tgt> <x> <y>: the drawn wire passes the point
        if len(t) != 5:
            return "usage: wire-through <src> <tgt> <x> <y>"
        try:
            x, y = float(t[3]), float(t[4])
        except ValueError:
            return "wire-through wants two numbers"
        for c in doc.elements("Connection"):
            if c.source != t[1] or c.target != t[2] or c.id not in items:
                continue
            for route in items[c.id].routes:
                for (ax, ay), (bx, by) in zip(route, route[1:]):
                    if min(ax, bx) - RECT_TOLERANCE <= x <= max(ax, bx) + RECT_TOLERANCE and \
                       min(ay, by) - RECT_TOLERANCE <= y <= max(ay, by) + RECT_TOLERANCE:
                        return None
            return "the wire %s -> %s does not pass (%g; %g)" % (t[1], t[2], x, y)
        return "no wire %s -> %s" % (t[1], t[2])
    if verb == "action":
        if len(t) < 4:
            return "usage: action <id> <i> <text>"
        e = doc.find(t[1])
        if e is None:
            return "no element %s" % t[1]
        try:
            i = int(t[2])
        except ValueError:
            return "the action index must be a number"
        actions = e.actions if e.kind != D.KIND_TRANSITION else ([e.action] if e.action else [])
        if i < 0 or i >= len(actions):
            return "%s has %d actions" % (t[1], len(actions))
        expected = " ".join(t[3:])
        got = actions[i].notation(escape=True)
        return None if " ".join(got.split()) == " ".join(expected.split()) else "action %d is %r" % (i, got)
    if verb == "absent":
        if len(t) != 2:
            return "usage: absent <id>"
        return None if doc.find(t[1]) is None else "%s exists" % t[1]
    if verb == "exists":
        if len(t) != 2:
            return "usage: exists <id>"
        return None if doc.find(t[1]) is not None else "no element %s" % t[1]
    if verb in ("rect-inside", "no-overlap"):
        if len(t) != 3:
            return "usage: %s <id> <id>" % verb
        a, b = items.get(t[1]), items.get(t[2])
        if a is None or b is None:
            return "no scene item %s" % (t[1] if a is None else t[2])
        if verb == "rect-inside":
            return None if _rect_inside(a.abs_rect, b.abs_rect) else "%s is not inside %s" % (t[1], t[2])
        return None if not _rects_overlap(a.abs_rect, b.abs_rect) else "%s overlaps %s" % (t[1], t[2])
    if verb == "undo-depth":
        if len(t) != 2:
            return "usage: undo-depth <n>"
        if dump.stack is None:
            return "no stack section in the dump"
        return None if str(dump.stack.index) == t[1] else "the undo index is %d" % dump.stack.index
    if verb in ("shown", "hidden"):
        # shown <id> <role> <text> | hidden <id> <role>
        if len(t) < 3 or (verb == "shown" and len(t) < 4):
            return "usage: %s <id> <role>%s" % (verb, " <text>" if verb == "shown" else "")
        role = t[2]
        if role not in ("title", "action", "label", "body"):
            return "unknown text role %r" % role
        item = dump.text_of(t[1], role)
        if verb == "hidden":
            return None if item is None else "%s shows %r" % (t[1], item.plain())
        if item is None:
            return "%s shows no %s text" % (t[1], role)
        want = " ".join(t[3:])
        got = item.text
        return None if " ".join(got.split()) == " ".join(want.split()) else "the %s text is %r" % (role, got)
    if verb == "rect":
        # rect <id> <x> <y> <w> <h>: the scene rect within a small tolerance
        if len(t) != 6:
            return "usage: rect <id> <x> <y> <w> <h>"
        item = items.get(t[1])
        if item is None:
            return "no scene item %s" % t[1]
        try:
            want = tuple(float(v) for v in t[2:6])
        except ValueError:
            return "rect wants four numbers"
        got = item.abs_rect
        if all(abs(g - w) <= RECT_TOLERANCE for g, w in zip(got, want)):
            return None
        return "%s rect is %s, not %s" % (t[1], tuple(round(g, 1) for g in got), want)
    return "unknown fact %r" % verb


def evaluate(text, dump):
    """[(fact text, reason)] of the facts that do not hold. A text-document
    dump has no == document; the text facts still apply, and a diagram fact
    then reports 'no document in the dump' from check()."""
    failures = []
    for fact in parse(text):
        reason = check(fact, dump)
        if reason is not None:
            failures.append((fact.text, reason))
    return failures
