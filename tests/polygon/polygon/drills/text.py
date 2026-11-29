# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the text-document drills (Markdown and code tabs)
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

"""The text-document drills (EDIT-MODE-13.., EDIT-MD, EDIT-INDENT): a text
tab is opened on a seed file and the Markdown/code verbs are applied. Each
step is checked by the text-roundtrip oracle - the saved text file reopens
with the same mode and body - plus the drill's own == text / == outline facts.
A text tab has no diagram, so the graphml oracles do not run on these steps
(oracles.Round.tier1 skips them when there is no == document)."""

from pathlib import Path

from .base import Drill

# the seeds live in the polygon corpus, opened by an absolute path so the
# reproduction script is independent of the run's working directory
CORPUS = Path(__file__).resolve().parents[2] / "corpus"
SEED_MARKDOWN = CORPUS / "seed-notes.md"
SEED_CODE = CORPUS / "seed-code.py"


class MarkdownDrill(Drill):
    """Open a Markdown seed and apply the non-destructive and the reflowing
    Markdown verbs (check, fill). The three headings and the Markdown mode
    survive every step, and the text round-trips through a save-reopen."""

    name = "markdown"

    # each step: the lines to append, and the facts to hold on the result
    PLAN = [
        (["open %s" % SEED_MARKDOWN], "text-mode markdown\noutline-headings 3\n"
                                      'outline-heading 1 Notes'),
        (["check"], "text-mode markdown\noutline-headings 3"),
        (["text-width 60", "fill-paragraph all"],
         "text-mode markdown\noutline-headings 3\noutline-heading 2 Summary"),
        (["indent-region"], "text-mode markdown\noutline-headings 3"),
    ]

    def emit(self, dump):
        if self.step >= len(self.PLAN):
            return None
        lines, facts = self.PLAN[self.step]
        return lines, "text", facts


class CodeDrill(Drill):
    """Set the document Language / Markup choices on the start diagram (the
    existing save-reopen oracle guards those), then open a messy code seed and
    tidy it with indent-region / untabify. The code mode holds and the text
    round-trips; a second indent-region is a no-op (idempotent re-indent)."""

    name = "code"

    PLAN = [
        # on the diagram: the Edit > Language / Edit > Markup choices (EDIT-TEXT-12)
        (["set-platform-language Python", "set-markup Markdown"], "behave", ""),
        (["open %s" % SEED_CODE], "text", "text-mode python"),
        (["indent-region"], "text", "text-mode python"),
        (["untabify"], "text", "text-mode python"),
        # re-indenting the already-indented buffer changes nothing (idempotent)
        (["indent-region"], "text", "text-mode python"),
    ]

    def emit(self, dump):
        if self.step >= len(self.PLAN):
            return None
        lines, kind, facts = self.PLAN[self.step]
        return lines, kind, facts
