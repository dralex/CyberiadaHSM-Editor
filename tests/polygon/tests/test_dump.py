# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the dump parser tests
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

import unittest

from polygon import dump as D
from tests.helpers import GOOD


def load(name):
    return D.parse_dump((GOOD / (name + "-output.txt")).read_text())


class DumpTest(unittest.TestCase):
    def test_every_good_dump_parses(self):
        files = sorted(GOOD.glob("*-output.txt"))
        self.assertTrue(files)
        for path in files:
            if "-text-" in path.name or "-stack-" in path.name:
                continue
            with self.subTest(path.name):
                dump = D.parse_dump(path.read_text())
                if dump.document is None:
                    # a document-less dump (a plugin run, an empty untitled tab)
                    # still parses; it carries no document to check
                    continue
                ids = dump.document.by_id()
                for item_id in dump.scene_items():
                    self.assertIn(item_id, ids)

    def test_lift_structure(self):
        doc = load("lift").document
        self.assertEqual([m.name for m in doc.machines()], ["Lift"])
        states = doc.states()
        self.assertEqual(len(states), 5)
        self.assertEqual(len(doc.transitions()), 8)
        moving = doc.find("moving")
        self.assertEqual(moving.kind, D.KIND_COMPOSITE)
        self.assertEqual([c.name for c in moving.children], ["MovingUp", "MovingDown"])
        self.assertEqual(moving.actions[0].notation(), "entry/ lamp_on()")
        t1 = doc.find("t1")
        self.assertEqual((t1.source, t1.target), ("idle", "up"))
        self.assertEqual(t1.action.notation(), "CALL [call_floor > floor]/ target = call_floor")
        self.assertEqual(doc.find("t0").action.notation(), "/ floor = 1")

    def test_multiline_and_subjects(self):
        doc = load("comments").document
        self.assertEqual(doc.find("n2").body, "Updated note\nwith a second line")
        doc = load("subjects").document
        self.assertEqual(doc.find("n2").subjects[0], ("name", "n0", "Parent"))
        self.assertEqual(doc.find("n2").subjects[1], ("data", "n1::n0", "init"))

    def test_subject_links(self):
        # the drawn links sit under their comment item (EDIT-EDGE-6/17)
        items = load("subject-verbs").scene_items()
        links = items["n2"].links
        self.assertEqual([(l.index, l.target) for l in links], [(0, "t0"), (1, "n0"), (2, "t0")])
        self.assertEqual(links[0].start, (300.0, 200.0))
        self.assertEqual(links[0].end, (200.0, 50.0))
        self.assertEqual(items["n0"].links, [])

    def test_scene_geometry(self):
        dump = load("geometry")
        items = dump.scene_items()
        # a composite's children sit in its region, 13.5 below the centre
        self.assertEqual(items["node-0-1"].abs_rect, (800.0, 163.5, 150.0, 150.0))
        self.assertEqual(items["node-0-0-2"].abs_rect, (500.0, 177.0, 150.0, 150.0))
        self.assertEqual(items["node-0-0-2"].parent.id, "node-0-0")
        # the texts are in the same frame, within their whole-pixel rounding
        title = load("geometry-text").text_of("node-0-1", "title")
        ox, oy = items["node-0-1"].origin
        self.assertLessEqual(abs(title.abs[0] - ox - title.pos[0]), 1.0)
        self.assertLessEqual(abs(title.abs[1] - oy - title.pos[1]), 1.0)

    def test_arch_dialect_and_scene(self):
        arch = load("arch-min")
        self.assertTrue(arch.document.is_arch)
        self.assertEqual(arch.document.dialect, "Cyberiada-GraphML-Architecture-1.0")
        items = arch.scene_items()
        # the arch scene carries blocks, their ports, junctions and routed wires
        kinds = {it.kind for root in arch.scene for it in root.walk()}
        self.assertTrue({"Element", "Port", "Connection"} <= kinds)
        # a connection's source and target survive into the document
        conn = arch.document.find("w1")
        self.assertEqual((conn.source, conn.target), ("socket15:plus", "R1:1"))
        # a plain state machine is not an arch document
        self.assertFalse(load("hierarchy").document.is_arch)

    def test_arch_board_parts(self):
        board = load("arch-ports").scene_items()["uno"]
        self.assertIn(("Component", "serial"), board.parts)
        self.assertIn(("Port (board)", "in15"), board.parts)
        # the pins of the scene stay the items and the virtual ones
        self.assertEqual([c.kind for c in board.children], ["Port"])
        self.assertIn("D9", [name for name, _ in board.ports])
        timers = load("arch-timers").scene_items()["uno"].parts
        self.assertIn(("Timer", "blink"), timers)

    def test_text_tab(self):
        # a text tab dumps its own == text: fields and lines, no canvas text items
        text = (GOOD / "plugin-lang-open-output.txt").read_text()
        self.assertTrue(D.is_text_tab(D.sections(text)["text"]))
        dump = D.parse_dump(text)
        self.assertEqual(dump.texts, [])
        tab = dump.text_tab
        self.assertEqual((tab.mode, tab.file, tab.modified, tab.rendered),
                         ("lua", "script.lua", False, False))
        # the "lines: 7" of the header
        self.assertEqual(len(tab.lines()), 7)
        self.assertEqual(tab.lines()[0], "-- the light toggles every second")

    def test_text_tab_tolerates_unknown_keys(self):
        # a header key the editor adds later must not red the parse: is_text_tab
        # has already confirmed the form, so an unknown 'key: value' is accepted
        text = ("== text\nmode: markdown\nfile: notes.md\nmodified: no\n"
                "rendered: no\noutline: 3\nlines: 1\n| # Title\n")
        tab = D.parse_text_tab(D.sections(text)["text"])
        self.assertEqual((tab.mode, tab.file), ("markdown", "notes.md"))
        self.assertEqual(tab.lines(), ["# Title"])

    def test_tabs(self):
        # a single active lua tab
        dump = D.parse_dump((GOOD / "plugin-lang-open-output.txt").read_text())
        self.assertEqual(dump.tabs.count, 1)
        t = dump.tabs.active()
        self.assertEqual((t.index, t.title, t.mode, t.active), (0, "script.lua", "lua", True))
        self.assertFalse(t.modified)
        # the disk-change + modified + multi-tab form
        dump = D.parse_dump((GOOD / "disk-edited-output.txt").read_text())
        self.assertEqual(dump.tabs.count, 2)
        a, b = dump.tabs.items
        self.assertEqual((a.title, a.mode, a.modified, a.disk, a.active),
                         ("h.graphml", "hsm", True, "changed", True))
        self.assertEqual((b.title, b.modified, b.active), ("h.graphml", False, False))

    def test_outline(self):
        dump = D.parse_dump((GOOD / "md-outline-edited-output.txt").read_text())
        heads = dump.outline.headings()
        self.assertEqual([(h.kind, h.title) for h in heads][:2],
                         [("h1", "Outline"), ("h2", "Images")])
        diagrams = [r for r in dump.outline.rows if r.kind == "diagram"]
        self.assertEqual(diagrams[0].status, "out-of-date")
        self.assertEqual(diagrams[0].target, "../diagrams/geometry.graphml")
        # the (none) form yields an empty outline
        none = D.parse_dump((GOOD / "md-outline-none-output.txt").read_text())
        self.assertEqual(none.outline.rows, [])

    def test_compare_text(self):
        base = ("== document\nx\n== text\nmode: markdown\nfile: a.md\n"
                "modified: no\nrendered: no\nlines: 2\n| # Title\n| body\n")
        # identity and view-only/identity drift (file, modified) do not differ
        self.assertIsNone(D.compare_text(base, base))
        reopened = base.replace("file: a.md", "file: saved.md").replace(
            "modified: no", "modified: yes")
        self.assertIsNone(D.compare_text(base, reopened))
        # a content line change is a difference
        changed = base.replace("| body", "| lost")
        self.assertEqual(D.compare_text(base, changed).tag, "text:line:2")
        # a mode change is a difference
        self.assertEqual(D.compare_text(base, base.replace("mode: markdown", "mode: text")).tag,
                         "text:mode")
        # dropping a dimension via ignore silences it
        self.assertIsNone(D.compare_text(base, changed, ignore={"text:lines"}))
        # a tab appearing or vanishing differs
        self.assertEqual(D.compare_text(base, "== document\nx\n").tag, "text:tab")

    def test_repository(self):
        dump = D.parse_dump((GOOD / "git-status-output.txt").read_text())
        repo = dump.repository
        self.assertEqual(repo.branch, "main")
        self.assertIn("main", repo.branches)
        # the status entries, by their two-char XY code
        self.assertEqual(repo.file("added.txt").status, "AM")
        self.assertEqual(repo.file("untracked.txt").status, ".?")
        self.assertTrue(repo.file("h.graphml").open)
        # the unborn and detached forms
        unborn = D.parse_dump((GOOD / "git-unborn-output.txt").read_text()).repository
        self.assertTrue(unborn.unborn)
        detached = D.parse_dump((GOOD / "git-detached-output.txt").read_text()).repository
        self.assertEqual(detached.detached, "bd626a9")
        self.assertEqual(detached.branch, "")
        # the upstream, the state, the remotes and the remote-tracking branches
        remote = D.parse_repository("root w\nbranch main\nupstream origin/main ahead 1 behind 2\n"
                                    "state merging\n* main\nremote origin\nremote-branch origin/main\n"
                                    ".. h.graphml open\n")
        self.assertEqual((remote.upstream, remote.ahead, remote.behind), ("origin/main", 1, 2))
        self.assertEqual(remote.state, "merging")
        self.assertEqual(remote.branches, ["main"])
        self.assertEqual(remote.remotes, ["origin"])
        self.assertEqual(remote.remote_branches, ["origin/main"])
        self.assertEqual([f.path for f in remote.files], ["h.graphml"])

    def test_history(self):
        dump = D.parse_dump((GOOD / "git-history-output.txt").read_text())
        self.assertEqual([h for h, _ in dump.history.commits],
                         ["aa5a5df", "b5b7220", "44eaa61"])
        self.assertEqual(dump.history.commits[-1][1], "first")

    def test_stack_and_sections(self):
        text = (GOOD / "add-elements-stack-output.txt").read_text()
        self.assertEqual(D.parse_stack(D.sections(text)["stack"]).index, 5)
        text = "== document\nx\n== scene\ny\n== stack\ncount: 1\nindex: 1\nclean: no\n"
        self.assertEqual(D.sections(text), {"document": "x", "scene": "y",
                                            "stack": "count: 1\nindex: 1\nclean: no"})

    def test_compare(self):
        a = load("lift").text
        b = a.replace("file: 'diagrams/lift.graphml'", "file: '/tmp/x.graphml'")
        self.assertIsNone(D.compare(a, b))
        b = a.replace("standard version: '1.0', ", "standard version: '1.0', geometry: 'full', ")
        self.assertIsNone(D.compare(a, b))
        b = a.replace("name: 'MovingUp'", "name: 'MovingDown'", 1)
        diff = D.compare(a, b)
        self.assertEqual(diff.tag, "simple-state:name")
        self.assertIn("name='MovingUp'", diff.expected)
        self.assertIn("name='MovingDown'", diff.got)
        b = a.replace("type: loc, source: 'idle', target: 'up'", "type: ext, source: 'idle', target: 'up'")
        self.assertEqual(D.compare(a, b).tag, "transition:type")
        # the format does not preserve the type: no difference when ignored
        self.assertIsNone(D.compare(a, b, ignore={"transition:type"}))
        c = b.replace("name: 'MovingUp'", "name: 'MovingDown'", 1)
        self.assertEqual(D.compare(a, c, ignore={"transition:type"}).tag, "simple-state:name")
        self.assertIsNotNone(D.compare(a, load("hierarchy").text))
        self.assertIsNone(D.compare(load("geometry").text, load("geometry").text))

    def test_describe(self):
        text = D.describe(load("lift").document)
        self.assertIn('State machine "Lift": 5 states, 1 initial pseudostate, 8 transitions.', text)
        self.assertIn('composite state "Moving"; entry/ lamp_on(); it holds:', text)
        self.assertIn('  - "Idle" -> "MovingUp": CALL [call_floor > floor]/ target = call_floor', text)
        self.assertIn('  - the initial pseudostate -> "Idle": / floor = 1', text)
        self.assertNotIn("moving", text.replace("Moving", ""))

    def test_structural_diff(self):
        lift = load("lift").document
        self.assertEqual(D.structural_diff(lift, lift), [])
        diff = D.structural_diff(lift, load("hierarchy").document)
        self.assertTrue(any("MovingUp" in d or "Moving" in d for d in diff))
        self.assertTrue(any(d.startswith("transition expected") for d in diff))


if __name__ == "__main__":
    unittest.main()


class TextSectionTest(unittest.TestCase):
    def test_parse_text_lines(self):
        d = D.parse_dump((GOOD / "geometry-text-output.txt").read_text())
        self.assertEqual(len(d.texts), 8)
        title = d.text_of("node-0-1", "title")
        self.assertEqual(title.text, "node 0-1")
        self.assertTrue(all(t.family == "Cyberiada Mono" for t in d.texts))
        self.assertTrue(d.text_of("node-0", "title").bold)

    def test_multiline_plain(self):
        d = D.parse_dump((GOOD / "multiline-actions-text-output.txt").read_text())
        action = next(t for t in d.texts if t.fact_role == "action")
        self.assertIn("\\n", action.text)
        self.assertIn("\n", action.plain())
        self.assertNotIn("\\n", action.plain())


class HandleTest(unittest.TestCase):
    def test_transition_handles(self):
        d = D.parse_dump((GOOD / "polyline-output.txt").read_text())
        h = d.transition_handles("t0")
        self.assertEqual(h["source"], (100.0, 200.0))
        self.assertEqual(h["target"], (500.0, 200.0))
        self.assertEqual(h["vertices"], [(100.0, 300.0), (500.0, 300.0)])
        self.assertIn((300.0, 300.0), h["segments"])
        self.assertIsNone(d.transition_handles("nope"))


class DataSectionTest(unittest.TestCase):
    """The == data / == properties table of a data description (EDIT-DATA-9..13)."""

    def table(self):
        return D.parse_dump((GOOD / "data-table-output.txt").read_text()).data

    def test_quantities_fields_and_codes(self):
        t = self.table()
        self.assertEqual(t.format, "Cyberiada-Data-0.1")
        self.assertEqual([q.id for q in t.quantities][:4], ["k", "N", "U_in", "R2"])
        k = t.quantity("k")
        self.assertEqual((k.symbol, k.title, k.unit, k.kind), ("k", "The scale", "mV", "measured"))
        self.assertEqual(k.value, "4.883 ± 0.005")
        self.assertEqual(k.fields["range"], "4 ... 5")
        self.assertEqual([c.name for c in k.codes], ["K_UV", "K_MV", "k_uv"])
        self.assertEqual(k.codes[0].role, "constant")
        self.assertTrue(any("out of sync" in p for p in k.codes[0].programs))

    def test_from_values_and_stores(self):
        t = self.table()
        self.assertEqual(t.quantity("R2").value, "10 ← R2.R")
        self.assertEqual(t.quantity("R_no").value, "? ← R9.R")   # a broken from
        self.assertEqual([(s.id, s.default) for s in t.stores], [("local", True)])
        self.assertEqual(t.store("local").fields["Driver"], "csv")

    def test_compare_ignores_view_state(self):
        text = (GOOD / "data-table-output.txt").read_text()
        self.assertIsNone(D.compare_data(text, text))
        flipped = text.replace("modified: no", "modified: yes").replace("error: none", "error: x")
        self.assertIsNone(D.compare_data(text, flipped))
        changed = text.replace("4.883 ± 0.005", "9.999 ± 0.005")
        self.assertIsNotNone(D.compare_data(text, changed))


class ContextSectionTest(unittest.TestCase):
    """The == context join (--dump-context): the described platform, the declared
    members with their usage, the resolved aliases and the unknown references."""

    def context(self):
        return D.parse_dump((GOOD / "interface-context-output.txt").read_text()).context

    def test_platform_and_members(self):
        ctx = self.context()
        self.assertTrue(ctx.readable)
        self.assertEqual((ctx.platform, ctx.language), ("ArduinoUno", "C"))
        # a declared member carries its owner and (when fired) a uses count
        members = [(r.owner, r.name, r.uses) for r in ctx.refs if r.kind in ("event", "method")]
        self.assertTrue(any(owner and name for owner, name, _ in members))

    def test_resolved_aliases(self):
        ctx = self.context()
        aliases = {r.name: r.target for r in ctx.refs if r.kind == "alias"}
        self.assertEqual(aliases.get("START"), "ok.CLICK")
        self.assertEqual(aliases.get("MEASURE"), "blink.ELAPSED")

    def test_used_unknown_reference(self):
        ctx = self.context()
        used = [(r.name, r.target, r.uses) for r in ctx.used_unknowns()]
        self.assertIn(("TIMER_ELAPSE", "TIMER_ELAPSED", 1), used)

    def test_none_context_is_not_readable(self):
        ctx = D.parse_context("(none)")
        self.assertFalse(ctx.readable)
        self.assertEqual(ctx.refs, [])


class CheckSectionTest(unittest.TestCase):
    """The == check findings (the `check` verb / F7): node, severity, rule,
    message, and an optional file locus; `none` is a clean project."""

    def test_node_prefixed_findings(self):
        d = D.parse_dump((GOOD / "check-aliases-output.txt").read_text())
        self.assertTrue(all(f.severity in ("error", "warning", "info") for f in d.check))
        self.assertTrue(any(f.rule == "PROG-5" and f.node == "c3" for f in d.check))
        self.assertTrue(any(f.severity == "warning" for f in d.check))

    def test_file_prefixed_findings(self):
        d = D.parse_dump((GOOD / "check-data-ontology-output.txt").read_text())
        located = [f for f in d.check if f.file]
        self.assertTrue(located)
        self.assertTrue(any(f.file.startswith("values.json:") and f.rule.startswith("DATA-")
                            for f in located))

    def test_clean_project(self):
        self.assertEqual(D.parse_check("none"), [])
        d = D.parse_dump((GOOD / "check-circuit-output.txt").read_text())
        self.assertEqual(d.check, [])
