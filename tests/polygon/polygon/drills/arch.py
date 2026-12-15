# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the architecture drill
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

"""The architecture drill: escalate the arch canvas edits (blocks, ports,
wires, moves) on the arch seed and check that each step round-trips and keeps
the arch geometry lawful. The start document is the arch seed, so the oracle
reruns resolve the element library; the arch laws (a port on its block, a wire
on its anchors) and the save-reopen / undo-all oracles carry the invariants, so
the stated facts need only name what each edit should leave in the document."""

from .base import Drill


class ArchDrill(Drill):
    """Add blocks from the library, wire and rewire them, move a block and a
    port, parameterise, delete and undo. Every step: the document round-trips
    through a save-reopen and an undo-all, and the standing arch laws hold (a
    port never leaves its block, a wire always meets its two anchors)."""

    name = "arch"

    # the arch dialect seed (battery B1 - resistor R1 - led D1, wired in a loop)
    start_document = "corpus/seed-arch.graphml"

    # each step: the lines to append, and the facts to hold on the result
    PLAN = [
        (["new-element resistor R2 300 420"], "exists R2"),
        (["new-element led D2 480 420"], "exists D2"),
        (["new-wire R2.2 D2.anode"], "wire R2:2 D2:anode"),
        (["move R2 320 420"], "exists R2\nwire R2:2 D2:anode"),
        (["rewire R2:2-D2:anode target D2.cathode"], "wire R2:2 D2:cathode"),
        (["move-port R1.1 -60 -10"], "exists R1"),
        (["set-param R2 R 1kOhm"], "exists R2"),
        (["delete D2"], "absent D2"),
        (["undo"], "exists D2\nwire R2:2 D2:cathode"),
        (["redo"], "absent D2"),
    ]

    def emit(self, dump):
        if self.step >= len(self.PLAN):
            return None
        lines, facts = self.PLAN[self.step]
        return lines, "arch", facts
