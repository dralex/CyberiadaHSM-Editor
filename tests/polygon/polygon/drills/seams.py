# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the cross-part seam drill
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

"""The seam drill: escalate the program<->architecture connection on a project
seed (a program whose triggers resolve against the components its architecture
declares on a described platform). Each step edits the program's event aliases
(EDIT-PROJ-16/17) - add, rename, repoint, delete, interleaved with undo/redo -
always pointing at events the platform really raises, so the seam stays whole.

The value is what rides every step: the no-unknown-reference law (a used alias
that resolves to nothing is a broken connection), the save-reopen / undo-all /
strict-reload oracles over the program document, and the drill's own facts - the
resolved aliases it expects, checked against the editor's == context join. So a
round-trip that silently drops a reference, or an edit that breaks resolution, is
caught. The shadow is the alias map the drill maintains in lock-step; the HSM
model is not tracked (the interface is not in the == document tree)."""

import copy

from .base import Drill

# the box seed's platform, and the events it raises that an alias may name (a
# module event is a bare name, an instance event is <instance>.<event>)
PLATFORM = "ArduinoUno"
EVENTS = ["ok.CLICK", "ok.DOWN", "ok.UP", "ok.LONG", "blink.ELAPSED",
          "TIME_TICK", "TIMER_ELAPSED"]


class SeamShadow:
    """The aliases the drill has defined: name -> the event it resolves to."""

    def __init__(self):
        self.aliases = {}

    def copy(self):
        return copy.deepcopy(self)

    def new(self, name, event):
        self.aliases[name] = event

    def rename(self, old, new):
        self.aliases[new] = self.aliases.pop(old)

    def retarget(self, name, event):
        self.aliases[name] = event

    def delete(self, name):
        self.aliases.pop(name, None)

    def facts(self):
        out = ["platform %s" % PLATFORM]
        for name, event in self.aliases.items():
            out.append("alias %s %s" % (name, event))
        return "\n".join(out)


class SeamDrill(Drill):
    """Escalate the program/architecture seam on the box seed, each alias edit
    mirrored in a shadow and the resolved join asserted. Every step the program
    round-trips and the no-unknown law holds."""

    name = "seams"

    # a program in a project: a CYBERIADA.md beside it names the architecture and
    # the platform, so the oracle reruns resolve the == context join
    start_document = "corpus/seams/box.graphml"
    # a program canvas, driven by interface verbs; no table and no snap preamble
    preamble = ()

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.shadow = SeamShadow()
        self.undo = []
        self.redo = []
        self.plan = None

    # each step is (editor lines, a kind, a shadow action); undo/redo move along
    # the snapshot stacks without an action, as in the data drill
    def _plan(self):
        return [
            (["new-alias GOAL ok.CLICK"], "edit", lambda s: s.new("GOAL", "ok.CLICK")),
            (["new-alias TOCK TIME_TICK"], "edit", lambda s: s.new("TOCK", "TIME_TICK")),
            (["rename-alias GOAL START2"], "edit", lambda s: s.rename("GOAL", "START2")),
            (["set-alias TOCK TIMER_ELAPSED"], "edit", lambda s: s.retarget("TOCK", "TIMER_ELAPSED")),
            (["new-alias PULSE blink.ELAPSED"], "edit", lambda s: s.new("PULSE", "blink.ELAPSED")),
            (["delete-alias PULSE"], "edit", lambda s: s.delete("PULSE")),
            (["undo"], "undo", None),
            (["redo"], "redo", None),
            (["set-alias START2 ok.LONG"], "edit", lambda s: s.retarget("START2", "ok.LONG")),
            (["delete-alias TOCK"], "edit", lambda s: s.delete("TOCK")),
        ]

    def emit(self, dump):
        if self.plan is None:
            self.plan = self._plan()
        if self.step >= len(self.plan):
            return None
        lines, kind, action = self.plan[self.step]
        if kind == "edit":
            self.undo.append(self.shadow.copy())
            self.redo.clear()
            action(self.shadow)
        elif kind == "undo" and self.undo:
            self.redo.append(self.shadow.copy())
            self.shadow = self.undo.pop()
        elif kind == "redo" and self.redo:
            self.undo.append(self.shadow.copy())
            self.shadow = self.redo.pop()
        return lines, "seam", self.shadow.facts()
