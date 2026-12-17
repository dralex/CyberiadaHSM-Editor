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
wires, moves, the drags of a wire and of a border) on the arch seed and check that each step round-trips and keeps
the arch geometry lawful. The start document is the arch seed, so the oracle
reruns resolve the element library; the arch laws (a port on its block, a wire
on its anchors) and the save-reopen / undo-all oracles carry the invariants, so
the stated facts need only name what each edit should leave in the document."""

from .base import Drill

# the margin of a block's item rect round its border (the pen and the selection)
ITEM_MARGIN = 4.5
SEGMENT_SHIFT = 30      # past the stub of a wire, a segment of its own
RESIZE_STEP = 40
BORDER_INSET = 10       # from the corner of a block, off its ports
FAR = 500               # past the least size of any block


def gesture(start, end):
    """A drag with the select tool: press, half the way, release."""
    half = ((start[0] + end[0]) / 2, (start[1] + end[1]) / 2)
    return ["press %g %g" % start, "drag %g %g" % half, "release %g %g" % end]


def drag_end_segment(source, target):
    """The segment at the source of a wire dragged across itself (EDIT-ARCH-9):
    the wire passes the point it is released at."""
    def step(dump, snap=False):
        item = dump.scene_items().get("%s-%s" % (source, target))
        if item is None or not item.routes or len(item.routes[0]) < 2:
            return None
        (ax, ay), (bx, by) = item.routes[0][:2]
        at = ((ax + bx) / 2, (ay + by) / 2)
        horizontal = abs(ay - by) < abs(ax - bx)
        to = (at[0], at[1] + SEGMENT_SHIFT) if horizontal else (at[0] + SEGMENT_SHIFT, at[1])
        facts = "wire %s %s" % (source, target)
        if not snap:
            facts += "\nwire-through %s %s %g %g" % ((source, target) + to)
        return gesture(at, to), facts
    return step


def drag_border(block, corner, dx, dy):
    """The right border of a block, or its bottom right corner, dragged
    (EDIT-ARCH-28): the top left corner stays. Larger, the rect is stated; down
    to the least size, or on the grid, the laws and the oracles hold alone."""
    def step(dump, snap=False):
        item = dump.scene_items().get(block)
        if item is None:
            return None
        x, y, w, h = item.abs_rect
        right, top, bottom = x + w - ITEM_MARGIN, y + ITEM_MARGIN, y + h - ITEM_MARGIN
        at = (right, bottom if corner else top + BORDER_INSET)
        facts = "exists %s" % block
        if dx > 0 and dy >= 0 and not snap:
            facts += "\nrect %s %g %g %g %g" % (block, x, y, w + dx, h + (dy if corner else 0))
        return gesture(at, (at[0] + dx, at[1] + dy)), facts
    return step


class ArchDrill(Drill):
    """Add blocks from the library, wire and rewire them, drag the end segment
    of a wire and the borders of a block, move a block and a port, parameterise,
    delete and undo. Every step: the document round-trips
    through a save-reopen and an undo-all, and the standing arch laws hold (a
    port never leaves its block, a wire always meets its two anchors)."""

    name = "arch"

    # the arch dialect seed (battery B1 - resistor R1 - led D1, wired in a loop)
    start_document = "corpus/seed-arch.graphml"

    # each step: the lines to append and the facts to hold on the result, or a
    # function of the dump giving them (None: no such item, the step is skipped)
    PLAN = [
        (["new-element resistor R2 300 420"], "exists R2"),
        (["new-element led D2 480 420"], "exists D2"),
        (["new-wire R2.2 D2.anode"], "wire R2:2 D2:anode"),
        drag_end_segment("R2:2", "D2:anode"),
        drag_border("R2", False, RESIZE_STEP, 0),
        drag_border("R2", True, -FAR, -FAR),
        (["undo"], "exists R2"),
        (["move R2 320 420"], "exists R2\nwire R2:2 D2:anode"),
        (["rewire R2:2-D2:anode target D2.cathode"], "wire R2:2 D2:cathode"),
        drag_end_segment("R2:2", "D2:cathode"),
        (["route R2:2-D2:anode"], "wire R2:2 D2:cathode"),
        (["move-port R1.1 -60 -10"], "exists R1"),
        drag_border("D1", True, RESIZE_STEP, RESIZE_STEP),
        (["set-param R2 R 1kOhm"], "exists R2"),
        (["delete D2"], "absent D2"),
        (["undo"], "exists D2\nwire R2:2 D2:cathode"),
        (["redo"], "absent D2"),
    ]

    def emit(self, dump):
        while self.step < len(self.PLAN):
            step = self.PLAN[self.step]
            if callable(step):
                step = step(dump, self.snap)
            if step is not None:
                return step[0], "arch", step[1]
            self.step += 1
        return None
