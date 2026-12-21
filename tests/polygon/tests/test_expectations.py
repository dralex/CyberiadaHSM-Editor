# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the expectation tests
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
from polygon import expectations as X
from tests.helpers import GOOD


def load(name):
    return D.parse_dump((GOOD / (name + "-output.txt")).read_text())


class ExpectationTest(unittest.TestCase):
    def test_add_elements(self):
        dump = load("add-elements")
        dump.stack = D.parse_stack((GOOD / "add-elements-stack-output.txt").read_text().split("== stack\n")[1])
        holds = """
        state Working parent G0
        state Nested new state parent n1
        count state 10
        count initial 1
        count final 1
        count comment 1
        kind n0 composite
        kind n0::n0 simple
        absent nope
        undo-depth 5
        """
        self.assertEqual(X.evaluate(holds, dump), [])
        fails = X.evaluate("state Missing parent G0\ncount state 3\nkind n0 simple\nabsent n0\nundo-depth 2\nfoo bar", dump)
        self.assertEqual([f for f, _ in fails],
                         ["state Missing parent G0", "count state 3", "kind n0 simple",
                          "absent n0", "undo-depth 2", "foo bar"])

    def test_geometry_facts(self):
        dump = load("geometry")
        self.assertEqual(X.evaluate("rect-inside node-0-0-1 node-0-0\nno-overlap node-0-0-1 node-0-0-2\n"
                                    "transition node-0-0-1 node-0-0-2\naction edge-2 0 LABEL/", dump), [])
        self.assertEqual(len(X.evaluate("rect-inside node-0-0 node-0-0-1\nno-overlap node-0-0 node-0-0-1\n"
                                        "transition node-0-0-2 node-0-0-1", dump)), 3)

    def test_arch_wire_fact(self):
        dump = load("arch-min")
        # a real connection holds; a bogus pair and a wrong direction fail
        self.assertEqual(X.evaluate("wire socket15:plus R1:1\nexists j1", dump), [])
        fails = X.evaluate("wire socket15:plus ghost\nwire R1:1 socket15:plus", dump)
        self.assertEqual([f for f, _ in fails],
                         ["wire socket15:plus ghost", "wire R1:1 socket15:plus"])

    def test_context_facts(self):
        # the == context seam facts: the platform and a resolved program alias,
        # checked against the editor's own join (EDIT-PROJ)
        dump = load("interface-context")
        self.assertEqual(X.evaluate("platform ArduinoUno\nalias START ok.CLICK\n"
                                    "alias MEASURE blink.ELAPSED", dump), [])
        fails = X.evaluate("platform Nowhere\nalias START ok.LONG\nalias GHOST ok.CLICK", dump)
        self.assertEqual([f for f, _ in fails],
                         ["platform Nowhere", "alias START ok.LONG", "alias GHOST ok.CLICK"])

    def test_text_tab_facts(self):
        # a text-document dump has no == document; the text facts still apply
        dump = load("plugin-lang-open")
        self.assertIsNone(dump.document)
        holds = "text-mode lua\ntext-modified no\ntext-line 2 local on = false"
        self.assertEqual(X.evaluate(holds, dump), [])
        fails = X.evaluate("text-mode markdown\ntext-modified yes\ntext-line 99 x\n"
                           "count state 3", dump)
        self.assertEqual([f for f, _ in fails],
                         ["text-mode markdown", "text-modified yes", "text-line 99 x",
                          "count state 3"])

    def test_outline_facts(self):
        dump = load("md-outline-edited")
        self.assertEqual(X.evaluate("outline-headings 6\noutline-heading 1 Outline\n"
                                    "outline-heading 2 Images\noutline-heading 4 A skipped level",
                                    dump), [])
        fails = X.evaluate("outline-headings 2\noutline-heading 3 Nope", dump)
        self.assertEqual(len(fails), 2)

    def test_lift_actions(self):
        dump = load("lift")
        self.assertEqual(X.evaluate("action idle 0 entry/ lamp_off()\naction t1 0 CALL [call_floor > floor]/ target = call_floor", dump), [])
        self.assertEqual(len(X.evaluate("action idle 1 exit/ x\naction idle 0 entry/ lamp_on()", dump)), 2)


if __name__ == "__main__":
    unittest.main()


class TextFactTest(unittest.TestCase):
    def test_shown_hidden(self):
        dump = load("geometry")
        dump.texts = D.parse_dump((GOOD / "geometry-text-output.txt").read_text()).texts
        self.assertEqual(X.evaluate("shown node-0-1 title node 0-1\nhidden node-0-1 body", dump), [])
        fails = X.evaluate("shown node-0-1 title Wrong\nhidden node-0-1 title\nshown node-0-1 label x", dump)
        self.assertEqual(len(fails), 3)
