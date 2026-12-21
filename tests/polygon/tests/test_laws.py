# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the standing universal law tests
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

"""The standing laws must be silent on the good corpus (no false positives) and
fire on an injected violation of each requirement."""

import glob
import math
import os
import unittest

from polygon import dump as D
from polygon import laws as L
from tests.helpers import GOOD


def node(kind, id_, name="", parent=None, children=()):
    e = D.Element(kind=kind, id=id_, name=name, parent=parent)
    e.children = list(children)
    for c in e.children:
        c.parent = e
    return e


def wrap(sm_children):
    """A Dump whose document is one state machine G0 holding sm_children."""
    sm = node(D.KIND_SM, "G0", "SM", children=sm_children)
    root = node(D.KIND_DOCUMENT, "", children=[sm])
    d = D.Dump()
    d.document = D.Document(root=root)
    d.scene = []
    return d


def reqs(dump, gated=False):
    return sorted(v.req for v in L.check(dump, gated=gated))


class CorpusTest(unittest.TestCase):
    """Running every hard law over every good dump yields no violation; the
    gated laws flag exactly the known, recorded conflicts (Phase 2)."""

    # the gated laws have all been promoted to hard; the good corpus is clean
    EXPECTED_GATED = set()

    # the context-display fixtures feed the editor a program that fires an event
    # the platform does not raise, to show how the == context join reports the
    # unknown; the no-unknown-reference law (PROG-3) correctly flags them, so they
    # are its recorded positives on the good corpus, not a regression
    EXPECTED_HARD = {
        ("interface-aliases-output.txt", "PROG-3"),
        ("interface-context-output.txt", "PROG-3"),
    }

    def _corpus(self):
        for path in sorted(glob.glob(str(GOOD / "*-output.txt"))):
            try:
                yield os.path.basename(path), D.parse_dump(open(path).read())
            except D.DumpError:
                continue

    def test_hard_laws_are_silent_on_the_good_corpus(self):
        offenders = {(name, v.req) for name, d in self._corpus()
                     for v in L.check(d, gated=False)}
        self.assertEqual(offenders - self.EXPECTED_HARD, set(),
                         "hard laws must not fire on good files")
        self.assertLessEqual(self.EXPECTED_HARD, offenders,
                             "the recorded context-display positives must still fire")

    def test_gated_laws_flag_only_the_known_conflicts(self):
        got = {(name, v.req) for name, d in self._corpus()
               for v in L.check(d, gated=True)}
        # gated=True runs the hard laws too, so the recorded hard positives appear
        self.assertEqual(got, self.EXPECTED_GATED | self.EXPECTED_HARD)


class ContextLawTest(unittest.TestCase):
    """context_references_resolve (PROG-3): a program reference the == context
    join resolves to nothing, yet a trigger fires, is a broken seam; a resolved
    reference, an unused unknown, no described platform, or no context section are
    all silent."""

    def _dump(self, refs, readable=True, platform="ArduinoUno"):
        d = D.Dump()
        d.context = D.Context(readable=readable, platform=platform, language="C", refs=list(refs))
        return d

    def test_used_unknown_fires(self):
        d = self._dump([D.ContextRef("TIMER_ELAPSE", "unknown", target="TIMER_ELAPSED", uses=1)])
        self.assertIn("PROG-3", reqs(d))

    def test_unused_unknown_is_silent(self):
        d = self._dump([D.ContextRef("SPARE", "unknown", target="", uses=0)])
        self.assertNotIn("PROG-3", reqs(d))

    def test_resolved_alias_is_silent(self):
        d = self._dump([D.ContextRef("GO", "alias", target="ok.CLICK", uses=1),
                        D.ContextRef("CLICK", "event", owner="ok", uses=1)])
        self.assertNotIn("PROG-3", reqs(d))

    def test_no_described_platform_is_silent(self):
        d = self._dump([D.ContextRef("X", "unknown", target="Y", uses=3)], readable=False)
        self.assertNotIn("PROG-3", reqs(d))

    def test_no_context_section_is_silent(self):
        self.assertNotIn("PROG-3", reqs(D.Dump()))


class LawTest(unittest.TestCase):
    def test_clean_document_passes(self):
        d = wrap([node(D.KIND_SIMPLE, "n0", "A"), node(D.KIND_SIMPLE, "n1", "B")])
        self.assertEqual(L.check(d, gated=True), [])

    def test_unique_ids(self):
        d = wrap([node(D.KIND_SIMPLE, "n0", "A"), node(D.KIND_SIMPLE, "n0", "B")])
        self.assertIn("STRUCT-1", reqs(d))

    def test_composite_without_children(self):
        d = wrap([node(D.KIND_COMPOSITE, "n0", "A")])
        self.assertIn("STRUCT-6", reqs(d))

    def test_simple_with_children(self):
        d = wrap([node(D.KIND_SIMPLE, "n0", "A", children=[node(D.KIND_SIMPLE, "n0::n0", "B")])])
        self.assertIn("STRUCT-6", reqs(d))

    def test_subject_targets(self):
        # STRUCT-12: neither the comment itself, nor a machine, nor another machine
        note = node(D.KIND_COMMENT, "c0")
        state = node(D.KIND_SIMPLE, "s0", "A")
        d = wrap([state, note])
        note.subjects = [("element", "s0", "")]
        self.assertEqual(reqs(d), [])
        note.subjects = [("element", "c0", "")]
        self.assertEqual(reqs(d), ["STRUCT-12"])
        note.subjects = [("element", "G0", "")]
        self.assertEqual(reqs(d), ["STRUCT-12"])
        other = node(D.KIND_SM, "G1", "Other", children=[node(D.KIND_SIMPLE, "w0", "W")])
        d.document.root.children.append(other)
        other.parent = d.document.root
        note.subjects = [("element", "w0", "")]
        self.assertEqual(reqs(d), ["STRUCT-12"])

    def test_link_fragment_no_target(self):
        # EDIT-EDGE-18 / CGML-9.1-2: a fragment link carries no stored target point
        note = node(D.KIND_COMMENT, "c0")
        state = node(D.KIND_SIMPLE, "s0", "Idle")
        d = wrap([state, note])
        note.subjects = [("name", "s0", "Idle")]
        note.subject_geom = [(True, False)]          # source only: valid
        self.assertNotIn("EDGE-18", reqs(d))
        note.subject_geom = [(True, True)]           # a target point on a fragment link: invalid
        self.assertIn("EDGE-18", reqs(d))
        note.subjects = [("element", "s0", "")]      # a whole-element link may carry both
        note.subject_geom = [(True, True)]
        self.assertNotIn("EDGE-18", reqs(d))

    def test_fragment_in_one_field(self):
        # STRUCT-12: a fragment lies inside one field of its target
        note = node(D.KIND_COMMENT, "c0")
        state = node(D.KIND_SIMPLE, "s0", "Moving")
        state.actions = [D.Action(D.ACTION_ENTRY, behavior="motor.on()"),
                         D.Action(D.ACTION_TRANSITION, "TIMEOUT", "count > 3", "stop()")]
        d = wrap([state, note])
        for kind, frag in (("name", "Mov"), ("data", "count"), ("data", "stop()"), ("data", "motor")):
            note.subjects = [(kind, "s0", frag)]
            self.assertEqual(reqs(d), [], frag)
        for kind, frag in (("name", "motor"), ("data", "TIMEOUT [count"), ("data", "entry/"),
                           ("data", "Moving")):
            note.subjects = [(kind, "s0", frag)]
            self.assertEqual(reqs(d), ["STRUCT-12"], frag)
        # a transition has no name (CGML-8.5-4): a data fragment of its label is valid,
        # a name fragment on it is refused
        t = D.Element(kind=D.KIND_TRANSITION, id="t0", source="s0", target="s0",
                      action=D.Action(D.ACTION_TRANSITION, "EV", "g", "go()"))
        d.document.root.children[0].children.append(t)
        t.parent = d.document.root.children[0]
        note.subjects = [("data", "t0", "EV"), ("data", "t0", "go()")]
        self.assertEqual(reqs(d), [])
        note.subjects = [("name", "t0", "EV")]
        self.assertEqual(reqs(d), ["STRUCT-12"])
        note.subjects = [("data", "t0", "EV [g")]
        self.assertEqual(reqs(d), ["STRUCT-12"])

    def test_fragment_on_underline(self):
        # EDGE-21: a drawn fragment link ends at the middle of its first underline
        # segment, which lies in a text box of its target
        d = D.parse_dump((GOOD / "subject-fragment-output.txt").read_text())
        self.assertEqual(reqs(d), [])
        link = next(l for l in d.scene_items()["n2"].links if l.fragment == "stop()")
        x1, y, x2 = link.underline[0]
        # the dump rounds the ends and the segment to 2 decimals
        self.assertAlmostEqual(link.end[0], (x1 + x2) / 2.0, delta=0.01)
        self.assertEqual(link.end[1], y)
        link.end = (x1, y)
        self.assertEqual(reqs(d), ["EDGE-21"])
        link.end = ((x1 + x2) / 2.0, y)
        # a text box of the target holds the underline, a box elsewhere does not
        for other in d.scene_items()["n2"].links:
            if other is not link:
                other.underline = []
        ox, oy = d.scene_items()["n0"].origin
        box = D.TextItem(kind="Simple State", id="n0", role="action", family="", points=10,
                         bold=False, pos=(x1 - ox - 2, y - oy - 10), abs=(0.0, 0.0),
                         size=(x2 - x1 + 4, 14), text="stop()")
        d.texts = [box]
        self.assertEqual(reqs(d), [])
        box.pos = (box.pos[0] + 300, box.pos[1])
        self.assertEqual(reqs(d), ["EDGE-21"])

    def test_link_ends_on_choice(self):
        # EDGE-17: a link to a choice ends anywhere on its rhombus, not only on a vertex
        d = D.parse_dump((GOOD / "subject-choice-output.txt").read_text())
        self.assertEqual(reqs(d), [])
        ch = d.scene_items()["n3"]
        x, y, w, h = ch.abs_rect
        link = next(l for l in d.scene_items()["n2"].links if l.target == "n3")
        link.end = (x + w * 0.75, y + h * 0.25)        # mid upper-right edge
        self.assertEqual(reqs(d), [])
        link.end = (x + w, y)                          # the rect corner, off the rhombus
        self.assertEqual(reqs(d), ["EDGE-17"])
        link.end = (x + w / 2.0, y + h / 2.0)          # the centre
        self.assertEqual(reqs(d), ["EDGE-17"])

    def test_link_starts_on_comment(self):
        # EDGE-17: a drawn link starts on the border of its comment
        d = D.parse_dump((GOOD / "comment-transition-output.txt").read_text())
        self.assertEqual(reqs(d), [])
        link = d.scene_items()["n2"].links[0]
        link.start = (300.0, 240.0)          # the centre of the comment
        self.assertEqual(reqs(d), ["EDGE-17"])

    def test_dangling_transition(self):
        t = D.Element(kind=D.KIND_TRANSITION, id="t0", source="n0", target="ghost")
        d = wrap([node(D.KIND_SIMPLE, "n0", "A"), t])
        self.assertIn("STRUCT-5", reqs(d))

    def test_two_initials_one_level(self):
        d = wrap([node(D.KIND_INITIAL, "i0"), node(D.KIND_INITIAL, "i1")])
        self.assertIn("SEM-1", reqs(d))

    def test_two_shallow_histories_one_level(self):
        d = wrap([node(D.KIND_SHALLOW_HISTORY, "h0"), node(D.KIND_SHALLOW_HISTORY, "h1")])
        self.assertIn("SEM-6", reqs(d))

    def test_shallow_and_deep_history_coexist(self):
        d = wrap([node(D.KIND_SHALLOW_HISTORY, "h0"), node(D.KIND_DEEP_HISTORY, "h1")])
        self.assertNotIn("SEM-6", reqs(d))

    def test_bad_endpoint_kind(self):
        t = D.Element(kind=D.KIND_TRANSITION, id="t0", source="c0", target="n0")
        d = wrap([node(D.KIND_COMMENT, "c0"), node(D.KIND_SIMPLE, "n0", "A"), t])
        self.assertIn("SEM-2", reqs(d))     # a comment cannot be a source

    def test_submachine_holds_a_plain_state(self):
        sub = node(D.KIND_SUBMACHINE_STATE, "n0",
                   children=[node(D.KIND_SIMPLE, "n0::n0", "X")])
        d = wrap([sub])
        self.assertIn("SEM-4", reqs(d))     # only entry/exit points are allowed

    def test_submachine_entry_exit_pass(self):
        sub = node(D.KIND_SUBMACHINE_STATE, "n0",
                   children=[node(D.KIND_ENTRY_POINT, "n0::n0"),
                             node(D.KIND_EXIT_POINT, "n0::n1")])
        self.assertNotIn("SEM-4", reqs(wrap([sub])))

    def test_connector_entry_used_as_source(self):
        # an entry connector is a target only; using it as a source breaks SEM-5
        sub = node(D.KIND_SUBMACHINE_STATE, "n0",
                   children=[node(D.KIND_ENTRY_POINT, "n0::n0")])
        t = D.Element(kind=D.KIND_TRANSITION, id="t0", source="n0::n0", target="s0")
        d = wrap([sub, node(D.KIND_SIMPLE, "s0", "A"), t])
        self.assertIn("SEM-5", reqs(d))

    def test_standalone_entry_used_as_source_passes(self):
        # a standalone entry point (in the machine) is a source
        entry = node(D.KIND_ENTRY_POINT, "e0")
        t = D.Element(kind=D.KIND_TRANSITION, id="t0", source="e0", target="s0")
        d = wrap([entry, node(D.KIND_SIMPLE, "s0", "A"), t])
        self.assertNotIn("SEM-5", reqs(d))
        self.assertNotIn("SEM-2", reqs(d))

    def test_cross_machine_transition(self):
        sm1 = node(D.KIND_SM, "G1", children=[node(D.KIND_SIMPLE, "m0", "X")])
        d = wrap([node(D.KIND_SIMPLE, "n0", "A")])
        d.document.root.children.append(sm1)
        sm1.parent = d.document.root
        t = D.Element(kind=D.KIND_TRANSITION, id="t0", source="n0", target="m0")
        d.document.root.children[0].children.append(t)
        self.assertIn("STRUCT-4", reqs(d))

    def test_meta_drawn_on_scene(self):
        meta = D.Element(kind=D.KIND_FORMAL, id="nMeta", name=D.META_COMMENT)
        d = wrap([meta])
        d.scene = [D.SceneItem(kind=D.KIND_FORMAL, id="nMeta", pos=(0, 0),
                               rect=(0, 0, 10, 10), depth=0)]
        self.assertIn("META-1", reqs(d))

    def test_containment_fires_on_a_child_outside_its_parent(self):
        d = D.parse_dump((GOOD / "geometry-output.txt").read_text())
        self.assertNotIn("NODE-1", reqs(d))          # clean to start
        items = d.scene_items()
        child = next(i for i in items.values()
                     if i.parent is not None and i.parent.kind in D.STATE_KINDS
                     and i.kind in D.STATE_KINDS)
        child.pos = (child.pos[0] + 5000, child.pos[1] + 5000)   # shove it out
        self.assertIn("NODE-1", reqs(d))

    def test_endpoint_on_border(self):
        # EDGE-1: a stored transition endpoint on a state lies on its border; a
        # stale one left inside or outside the border "hangs in the air"
        d = D.parse_dump((GOOD / "geometry-output.txt").read_text())
        self.assertNotIn("EDGE-1", reqs(d, gated=True))      # clean to start
        t = d.document.find("edge-2")                        # a state->state edge
        held = t.sp
        t.sp = (held[0] + 150.0, held[1])                    # 150px past the right border
        self.assertIn("EDGE-1", reqs(d, gated=True))
        t.sp = None                                          # an auto endpoint is exempt
        self.assertNotIn("EDGE-1", reqs(d, gated=True))
        # a rounded corner is border: node-0-0-1 is 300x150, its arc centred at (140; 65)
        c = L.CORNER_RADIUS * math.sqrt(0.5)
        t.sp = (140.0 + c, 65.0 + c)
        self.assertNotIn("EDGE-1", reqs(d, gated=True))
        t.sp = (145.0, 70.0)                                 # inside the corner, off the arc
        self.assertIn("EDGE-1", reqs(d, gated=True))

    def test_loop_outside(self):
        # EDGE-22: a self-loop is drawn outside its state; one drawn within the
        # state box (the old centre arc) is a violation
        d = D.parse_dump((GOOD / "geometry-output.txt").read_text())
        self.assertNotIn("EDGE-22", reqs(d))                 # clean to start
        items = d.scene_items()
        loop, state = items["edge-0"], items["node-0-0-1"]
        sx, sy, sw, sh = state.abs_rect
        lx, ly = loop.abs_rect[0] - loop.rect[0], loop.abs_rect[1] - loop.rect[1]
        loop.rect = (sx + sw / 2 - 40 - lx, sy + sh / 2 - 40 - ly, 80.0, 80.0)
        self.assertIn("EDGE-22", reqs(d))


if __name__ == "__main__":
    unittest.main()


class StandardTextLawTest(unittest.TestCase):
    """The laws added for the final PNST 1044 text (spec 0.7)."""

    def test_points_named(self):
        d = wrap([node(D.KIND_ENTRY_POINT, "p0"), node(D.KIND_EXIT_POINT, "p1", "out")])
        self.assertEqual(reqs(d).count("SEM-7"), 1)

    def test_submachine_reference(self):
        sub = node(D.KIND_SUBMACHINE_STATE, "s0", "Sub",
                   children=[node(D.KIND_ENTRY_POINT, "s0::en", "in")])
        sub.submachine = "G0"
        self.assertIn("SEM-8", reqs(wrap([sub])))
        sub.submachine = "file:other.graphml"
        self.assertNotIn("SEM-8", reqs(wrap([sub])))

    def test_submachine_point_names(self):
        worker = node(D.KIND_SM, "M2", "Worker",
                      children=[node(D.KIND_ENTRY_POINT, "m2en", "start")])
        sub = node(D.KIND_SUBMACHINE_STATE, "s0", "Sub",
                   children=[node(D.KIND_ENTRY_POINT, "s0::en", "in")])
        sub.submachine = "M2"
        d = wrap([sub])
        d.document.root.children.append(worker)
        worker.parent = d.document.root
        self.assertIn("SEM-8", reqs(d))
        sub.children[0].name = "start"
        self.assertNotIn("SEM-8", reqs(d))

    def test_single_behaviour_blocks(self):
        s = node(D.KIND_SIMPLE, "n0", "A")
        s.actions = [D.Action(D.ACTION_ENTRY, behavior="a()"), D.Action(D.ACTION_ENTRY, behavior="b()")]
        self.assertIn("STRUCT-10", reqs(wrap([s])))

    def test_reserved_event_names(self):
        s = node(D.KIND_SIMPLE, "n0", "A")
        s.actions = [D.Action(D.ACTION_TRANSITION, trigger="else", behavior="x()")]
        self.assertIn("TEXT-5", reqs(wrap([s])))
        s.actions = [D.Action(D.ACTION_TRANSITION, trigger="ANY", behavior="x()")]
        self.assertNotIn("TEXT-5", reqs(wrap([s])))

    def test_event_handling(self):
        s = node(D.KIND_SIMPLE, "n0", "A")
        s.actions = [D.Action(D.ACTION_TRANSITION, trigger="TICK", propagation="defer", behavior="x()")]
        self.assertIn("TEXT-6", reqs(wrap([s])))
        s.actions = [D.Action(D.ACTION_TRANSITION, trigger="TICK", propagation="defer")]
        self.assertNotIn("TEXT-6", reqs(wrap([s])))
        t = node(D.KIND_TRANSITION, "t0")
        t.action = D.Action(D.ACTION_TRANSITION, trigger="", propagation="block")
        self.assertIn("TEXT-6", reqs(wrap([t])))

    def test_machine_names(self):
        d = wrap([node(D.KIND_SIMPLE, "n0", "A")])
        second = node(D.KIND_SM, "G1", "SM")
        d.document.root.children.append(second)
        second.parent = d.document.root
        self.assertIn("META-5", reqs(d))


# a minimal architecture dump (battery B1 - resistor R1, one wire), as the editor
# prints it: two blocks with a border port each, a routed connection B1.+ -> R1.1
MINI_ARCH = """== document
LocalDocument: {Document: {id: '', name: 'Architecture', geometry format: qt, meta: {name: 'Architecture'}, elements: {Architecture: {id: 'G', name: '', elements: {Formal Comment: {id: 'nMeta', name: 'CGML_META', body: 'name/ Architecture'}, Element: {id: 'B1', name: 'B1', records: {'type': 'battery'}, geometry: (200; 200; 120; 80), elements: {Port: {id: 'B1:+', name: '+'}}}, Element: {id: 'R1', name: 'R1', records: {'type': 'resistor'}, geometry: (360; 200; 120; 80), elements: {Port: {id: 'R1:1', name: '1'}}}, Connection: {id: 'B1:+-R1:1', source: 'B1:+', target: 'R1:1'}}}}, bounding rect: (280; 200; 280; 80)}, format: cyberiada, format_str: 'Cyberiada-GraphML-Architecture-1.0'}
== scene
    Element: {id: 'B1', pos: (200.00; 200.00), rect: (-64.50; -44.50; 129.00; 89.00)}
      Port: {id: 'B1:+', pos: (0.00; -40.00), rect: (-4.00; -4.00; 17.22; 47.00)}
    Element: {id: 'R1', pos: (360.00; 200.00), rect: (-64.50; -44.50; 129.00; 89.00)}
      Port: {id: 'R1:1', pos: (-60.00; 12.50), rect: (-4.00; -4.00; 17.22; 25.00)}
    Connection: {id: 'B1:+-R1:1', pos: (0.00; 0.00), rect: (192.00; 140.00; 116.00; 80.50)}
      Route: {points: [(200.00; 160.00), (200.00; 148.00), (288.00; 148.00), (288.00; 212.50), (300.00; 212.50)], drawn, net: 'B1.+'}
"""


class ArchLawTest(unittest.TestCase):
    """The architecture laws fire on an arch dump and never on an HSM one."""

    def _arch(self):
        return D.parse_dump(MINI_ARCH)

    def _scene(self, dump, id_):
        return dump.scene_items()[id_]

    def test_the_fixture_is_arch_and_clean(self):
        d = self._arch()
        self.assertTrue(d.document.is_arch)
        self.assertEqual(reqs(d), [])

    def test_port_detached_from_its_block(self):
        d = self._arch()
        # fling the port far from its block (a move/reparent gone wrong)
        self._scene(d, "B1:+").pos = (0.0, -400.0)
        self.assertIn("ARCH-1", reqs(d))

    def test_wire_end_off_its_anchor(self):
        d = self._arch()
        conn = self._scene(d, "B1:+-R1:1")
        conn.routes[0][0] = (900.0, 900.0)       # the source end leaves the port
        self.assertIn("ARCH-2", reqs(d))

    def test_oblique_wire(self):
        d = self._arch()
        self._scene(d, "B1:+-R1:1").routes[0][1] = (230.0, 130.0)
        self.assertIn("ARCH-3", reqs(d))

    def test_wire_names_a_missing_anchor(self):
        d = self._arch()
        d.document.find("B1:+-R1:1").target = "ghost"
        self.assertIn("ARCH-2", reqs(d))

    def test_arch_laws_silent_on_an_hsm_document(self):
        # a plain state machine is not an arch dump: the arch laws never fire
        d = wrap([node(D.KIND_SIMPLE, "n0", "A")])
        self.assertFalse(getattr(d.document, "is_arch", False))
        self.assertEqual([r for r in reqs(d) if r.startswith("ARCH-")], [])


def data_dump(rows, props="Format | Cyberiada-Data-0.1\nStores\n  local | (default)\n"):
    return D.parse_dump("== data\n" + rows + "\n== properties\n" + props + "\n")


class DataLawTest(unittest.TestCase):
    """The data laws fire on a == data dump and never on an HSM or arch one."""

    GOOD_ROWS = ("k | k | The scale | 4.883 \u00b1 0.005 | mV | measured\n"
                 "  K_UV | constant | long | 4883L | uV\n"
                 "N | N | The count |  | 1 | observed\n"
                 "  n | variable | int |  | \n"
                 "R2 | R_2 | The divider | 10 \u2190 R2.R | kOhm | given")

    def test_good_table_is_clean(self):
        d = data_dump(self.GOOD_ROWS)
        self.assertIsNotNone(d.data)
        self.assertEqual([r for r in reqs(d) if r.startswith("DATA-")], [])

    def test_golden_dump_is_clean(self):
        d = D.parse_dump((GOOD / "data-table-output.txt").read_text())
        self.assertEqual([r for r in reqs(d) if r.startswith("DATA-")], [])

    def test_duplicate_quantity_id(self):
        d = data_dump(self.GOOD_ROWS + "\nk | k | Again |  | mV | measured")
        self.assertIn("DATA-10", reqs(d))

    def test_duplicate_code_name(self):
        rows = self.GOOD_ROWS + "\nM | M | m |  | 1 | measured\n  K_UV | constant | int |  | "
        self.assertIn("DATA-10", reqs(data_dump(rows)))

    def test_two_default_stores(self):
        d = data_dump(self.GOOD_ROWS,
                      "Format | X\nStores\n  a | (default)\n  b | (default)\n")
        self.assertIn("DATA-10", reqs(d))

    def test_value_on_observed_or_derived(self):
        d = data_dump("N | N | n | 7 | 1 | observed")
        self.assertIn("DATA-11", reqs(d))
        d = data_dump("U | U | u | 3 | V | derived")
        self.assertIn("DATA-11", reqs(d))

    def test_data_laws_silent_on_an_hsm_document(self):
        d = wrap([node(D.KIND_SIMPLE, "n0", "A")])
        self.assertIsNone(d.data)
        self.assertEqual([r for r in reqs(d) if r.startswith("DATA-")], [])

