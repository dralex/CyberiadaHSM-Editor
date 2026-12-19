# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the data description drill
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

"""The data drill: escalate the data-table edits (new/rename/set/delete a
quantity, its code names and the stores, interleaved undo/redo) on the data seed
and check each step against a Python shadow of the table. The data model is
deterministic - no geometry, no float drift - so the shadow asserts the exact
rows: every quantity is present with its kind and the value/title the drill set,
every code name binds to its live quantity (renamed with it, EDIT-DATA-11), and
every store the drill added is there with its default. The data-roundtrip and the
undo-all/redo-all oracles carry the save/reopen and the reversibility; the shadow
facts name what each edit leaves in the table."""

import copy

from .base import Drill


class DataShadow:
    """A mirror of the editable table state: the quantities (id, kind, and the
    title/value the drill set), the code bindings (name -> quantity) and the
    stores the drill added. A quantity whose value is resolved from the
    architecture (`from`) is read-only, so its value is not tracked."""

    def __init__(self):
        self.quantities = {}    # id -> {"kind", "title", "value", "controls"}
        self.codes = {}         # code name -> quantity id
        self.stores = {}        # store id -> is-default (the drill's own stores)

    def copy(self):
        return copy.deepcopy(self)

    def seed(self, table):
        for q in table.quantities:
            controls = "\u2190" not in q.value   # a `from` value carries the arrow
            self.quantities[q.id] = {"kind": q.kind, "title": q.title,
                                     "value": q.value if controls else "", "controls": controls}
            for c in q.codes:
                self.codes[c.name] = q.id

    # --- the mutations (each mirrors one editor verb) ----------------------

    def set_value(self, qid, value):
        self.quantities[qid]["value"] = value
        self.quantities[qid]["controls"] = True

    def set_title(self, qid, title):
        self.quantities[qid]["title"] = title

    def new_quantity(self, qid):
        # a new quantity defaults to the `given` kind, no title, no value
        self.quantities[qid] = {"kind": "given", "title": "", "value": "", "controls": True}

    def set_kind(self, qid, kind):
        self.quantities[qid]["kind"] = kind

    def rename_quantity(self, old, new):
        self.quantities[new] = self.quantities.pop(old)
        for name, qid in list(self.codes.items()):
            if qid == old:
                self.codes[name] = new

    def delete_quantity(self, qid):
        self.quantities.pop(qid, None)
        for name, owner in list(self.codes.items()):
            if owner == qid:
                del self.codes[name]

    def new_code(self, name, qid):
        self.codes[name] = qid

    def rename_code(self, old, new):
        self.codes[new] = self.codes.pop(old)

    def delete_code(self, name):
        self.codes.pop(name, None)

    def new_store(self, sid):
        self.stores[sid] = False

    def default_store(self, sid):
        for other in self.stores:
            self.stores[other] = False
        self.stores[sid] = True

    def facts(self):
        out = []
        for qid, q in self.quantities.items():
            out.append("quantity %s %s" % (qid, q["kind"]))
            if q["controls"] and q["value"]:
                out.append("qvalue %s %s" % (qid, q["value"]))
            if q["title"]:
                out.append("qtitle %s %s" % (qid, q["title"]))
        for name, qid in self.codes.items():
            out.append("code %s %s" % (name, qid))
        for sid, default in self.stores.items():
            out.append("store %s" % sid)
            if default:
                out.append("storedefault %s" % sid)
        return "\n".join(out)


class DataDrill(Drill):
    """Escalate the data-table verbs on the data seed, each step mirrored in a
    shadow and asserted exactly. Every step the table round-trips through a
    save-reopen and an undo-all/redo-all, and the shadow facts hold."""

    name = "data"

    # the data seed project (trimmed values.json with its architecture + program)
    start_document = "corpus/data/values.json"
    # a data tab is driven as a table, not a canvas - open it, do not snap
    preamble = ("open-table",)

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.shadow = None
        self.undo = []          # snapshots to return to on undo
        self.redo = []          # snapshots to return to on redo
        self.plan = None

    # each plan step is (editor lines, a kind, a shadow action):
    #   "edit": apply the action, pushing an undo snapshot
    #   "undo"/"redo": move along the snapshot stacks, no action
    def _plan(self):
        return [
            (["set-quantity W value 3"], "edit", lambda s: s.set_value("W", "3")),
            (["set-quantity N title The counter"], "edit", lambda s: s.set_title("N", "The counter")),
            (["new-quantity Z"], "edit", lambda s: s.new_quantity("Z")),
            (["set-quantity Z kind measured"], "edit", lambda s: s.set_kind("Z", "measured")),
            (["set-quantity Z value 7 \u00b1 0.3"], "edit", lambda s: s.set_value("Z", "7 \u00b1 0.3")),
            (["new-code CZ Z constant int"], "edit", lambda s: s.new_code("CZ", "Z")),
            (["rename-quantity W Wx"], "edit", lambda s: s.rename_quantity("W", "Wx")),
            (["set-quantity k value 5 \u00b1 0.1"], "edit", lambda s: s.set_value("k", "5 \u00b1 0.1")),
            (["rename-code K_UV K_MICRO"], "edit", lambda s: s.rename_code("K_UV", "K_MICRO")),
            (["delete-code k_uv"], "edit", lambda s: s.delete_code("k_uv")),
            (["new-store bench csv logs"], "edit", lambda s: s.new_store("bench")),
            (["default-store bench"], "edit", lambda s: s.default_store("bench")),
            (["delete-quantity U_in"], "edit", lambda s: s.delete_quantity("U_in")),
            (["undo"], "undo", None),
            (["redo"], "redo", None),
            (["delete-quantity N"], "edit", lambda s: s.delete_quantity("N")),
        ]

    def emit(self, dump):
        if self.shadow is None:
            if dump is None or dump.data is None:
                return None
            self.shadow = DataShadow()
            self.shadow.seed(dump.data)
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
        return lines, "data", self.shadow.facts()
