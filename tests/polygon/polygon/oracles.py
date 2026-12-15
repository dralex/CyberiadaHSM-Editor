# -----------------------------------------------------------------------------
# CyberiadaPro, the Cyberiada State Machine Editor
# -----------------------------------------------------------------------------
#
# The test polygon: the oracles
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

"""The reference-free checks of one round: the no-brain reruns (tier 1), the
expectations (tier 2) and the render check (tier 3)."""

import re
from dataclasses import dataclass, field
from pathlib import Path

from . import catalog as CAT
from . import dump as D
from . import expectations
from . import laws as LAWS
from . import runner

NUMBER = re.compile(r"-?\d+(?:\.\d+)?")
PATH = re.compile(r"/\S+")

KIND_CRASH = "crash"
KIND_ORACLE = "oracle"
KIND_SEMANTIC = "semantic"
KIND_RENDER = "render"
KIND_REVIEW = "review"
KIND_INVARIANT = "invariant"   # a drill invariant: a guaranteed property, registered on failure
KIND_LAW = "law"               # a standing EDITOR-SPEC universal law, checked every round


def normalize(line):
    """The signature form of a line: every number becomes '#', every file
    path '<path>'."""
    return NUMBER.sub("#", PATH.sub("<path>", line.strip()))


@dataclass
class Finding:
    kind: str
    signature: str
    note: str = ""
    files: dict = field(default_factory=dict)


@dataclass
class RoundResult:
    run: runner.RunResult = None
    dump: D.Dump = None
    findings: list = field(default_factory=list)
    script_error: tuple = None   # (line, message) of an error in the new commands

    @property
    def accepted(self):
        return self.script_error is None and not any(
            f.kind == KIND_CRASH for f in self.findings)


def crash_finding(result, stage):
    """The crash finding of a run, or None."""
    if result.timed_out:
        return Finding(KIND_CRASH, "timeout", "the %s run exceeded the timeout" % stage)
    if result.signal is not None:
        return Finding(KIND_CRASH, "signal:%s" % result.signal_name,
                       "the %s run died by %s" % (stage, result.signal_name))
    if result.exit == runner.EXIT_INTERNAL:
        lines = [l for l in result.messages() if not l.startswith("export frame ")]
        first = lines[0] if lines else "internal error"
        return Finding(KIND_CRASH, "assert:" + normalize(first),
                       "the %s run: %s" % (stage, first))
    return None


def export_frame(result):
    """(x, y, w, h) of the picture an export run reported, or None."""
    for line in result.messages():
        if line.startswith("export frame "):
            try:
                return tuple(float(v) for v in line.split()[2:6])
            except ValueError:
                return None
    return None


# the file extension that makes a saved text document reopen in its own mode
# (the editor infers the mode from the extension; EDIT-MODE, document_mode.cpp)
TEXT_EXT = {"markdown": "md", "text": "txt", "json": "json", "python": "py",
            "lua": "lua", "cpp": "cpp", "c": "c", "javascript": "js", "xml": "xml"}


class Round:
    """The runs of one round on a start document and an accumulated script."""

    def __init__(self, env, config, start, workdir):
        self.env = env
        self.config = config
        self.start = Path(start)
        self.workdir = Path(workdir)
        self.workdir.mkdir(parents=True, exist_ok=True)
        self._start_dump = None
        self.export_frame = None   # (x, y, w, h) the last png export reported
        self.text = getattr(config, "text", True)   # show and check the canvas texts
        # the fields the format does not preserve are no difference
        self.ignore = set(CAT.format_profile()) | set(getattr(config, "ignore", ()))
        # an architecture document resolves its block types through the element
        # library; detect it from the start file and point every run (the main
        # run and the reopen/strict/undo reruns) at the shipped library, so the
        # types stay known on a reopen and new-element works
        self.element_path = self._element_path()

    def _element_path(self):
        explicit = getattr(self.config, "element_path", None)
        if explicit is not None:
            return explicit
        try:
            head = self.start.read_text(errors="replace")
        except OSError:
            return None
        return self.env.elements if "Cyberiada-GraphML-Architecture" in head else None

    def run(self, script_text, name, **options):
        script = runner.write_script(self.workdir / (name + ".script"), script_text)
        options.setdefault("text", self.text)
        options.setdefault("element_path", self.element_path)
        return runner.run(self.env, self.start, script=script, timeout=self.config.timeout,
                          workdir=self.workdir, **options)

    def start_dump(self):
        if self._start_dump is None:
            result = runner.run(self.env, self.start, dump=True, timeout=self.config.timeout,
                                workdir=self.workdir, text=self.text, element_path=self.element_path)
            self._start_dump = result
        return self._start_dump

    def evaluate(self, script_text, prefix_lines=0, expectation_text="", render=None, family=None,
                 invariant=False):
        """Run the script with every oracle. prefix_lines: the lines of the
        script the previous round accepted; an error inside them is a replay
        oracle failure, later ones are the round's own script error. family
        limits the tier 1 reruns to one oracle family (the signature head)."""
        out = RoundResult()
        # the main run also carries == tabs and == outline (the open documents and
        # the active Markdown tab's outline); both are (none)/absent for a diagram
        # and feed the text-document drills' facts (EDIT-DOC, EDIT-MD-13..17)
        main = self.run(script_text, "main", dump=True, stack=True, dump_text=self.text,
                        tabs=True, outline=True)
        out.run = main
        crash = crash_finding(main, "main")
        if crash:
            out.findings.append(crash)
            return out
        if main.exit != runner.EXIT_OK:
            error = main.script_error()
            if main.exit == runner.EXIT_SCRIPT and error is not None:
                line, message = error
                if line <= prefix_lines:
                    out.findings.append(Finding(KIND_ORACLE, "replay:" + normalize(message),
                                                "line %d failed on replay: %s" % (line, message)))
                else:
                    out.script_error = error
            else:
                out.findings.append(Finding(KIND_ORACLE, "exit:%d" % main.exit,
                                            "exit code %d: %s" % (main.exit, " ".join(main.messages()))))
            return out
        try:
            out.dump = D.parse_dump(main.stdout)
        except D.DumpError as e:
            out.findings.append(Finding(KIND_ORACLE, "dump:" + normalize(str(e)), str(e)))
            return out
        out.findings += self.tier1(script_text, main, out.dump, family)
        out.findings += self.standing_laws(out.dump, family)
        fact_kind = KIND_INVARIANT if invariant else KIND_SEMANTIC
        for fact, reason in expectations.evaluate(expectation_text, out.dump):
            out.findings.append(Finding(fact_kind, "invariant:" + normalize(fact) if invariant
                                        else "expect:" + normalize(fact), reason))
        if render is not None and family in (None, "render"):
            out.findings += render(self, script_text, out.dump)
        return out

    def standing_laws(self, dump, family=None):
        """The EDITOR-SPEC universal laws over the whole dump, always-on and
        reference-free. Runs in every mode; its signature keeps the requirement
        id, so a violation traces to the specification and reproduces minimally."""
        if dump is None or dump.document is None or family not in (None, "law"):
            return []
        findings = []
        for v in LAWS.check(dump):
            findings.append(Finding(KIND_LAW, "law:%s:%s" % (v.req, normalize(v.detail)),
                                    "%s: %s" % (v.req, v.detail)))
        return findings

    def _compare(self, name, first, second, stage):
        crash = crash_finding(second, stage)
        if crash:
            return [crash]
        if second.exit != runner.EXIT_OK:
            return [Finding(KIND_ORACLE, "%s:exit:%d" % (name, second.exit),
                            "the %s run exited %d: %s" % (stage, second.exit, " ".join(second.messages())))]
        try:
            diff = D.compare(first, second.stdout, self.ignore)
        except D.DumpError as e:
            return [Finding(KIND_ORACLE, "%s:dump:%s" % (name, normalize(str(e))), str(e))]
        if diff is None:
            return []
        return [Finding(KIND_ORACLE, "%s:%s" % (name, diff.tag),
                        "%s: expected %r, got %r" % (stage, diff.expected, diff.got))]

    def _compare_text(self, name, first, second, stage):
        """Like _compare, but over the standalone text document (== text tab)
        via D.compare_text, which ignores the view-only fields a reopen resets."""
        crash = crash_finding(second, stage)
        if crash:
            return [crash]
        if second.exit != runner.EXIT_OK:
            return [Finding(KIND_ORACLE, "%s:exit:%d" % (name, second.exit),
                            "the %s run exited %d: %s" % (stage, second.exit,
                                                          " ".join(second.messages())))]
        try:
            diff = D.compare_text(first, second.stdout, self.ignore)
        except D.DumpError as e:
            return [Finding(KIND_ORACLE, "%s:dump:%s" % (name, normalize(str(e))), str(e))]
        if diff is None:
            return []
        return [Finding(KIND_ORACLE, "%s:%s" % (name, diff.tag),
                        "%s: expected %r, got %r" % (stage, diff.expected, diff.got))]

    def tier1(self, script_text, main, dump, family=None):
        findings = []
        # a text document is the active tab (a Markdown/code tab, EDIT-MODE-13):
        # it dumps no == document/scene, so the diagram oracles (graphml save,
        # undo-all over == document, the raster/vector export) do not apply -
        # only the text-tab round-trip does
        text_only = dump is not None and dump.document is None
        if not text_only:
            if family in (None, "save-reopen"):
                findings += self.save_reopen(script_text, main)
            if family in (None, "undo-all", "redo-all"):
                findings += self.undo_redo(script_text, main, dump)
            if family in (None, "export"):
                findings += self.exports(script_text)
        if family in (None, "text-roundtrip"):
            findings += self.text_roundtrip(script_text, main, dump)
        return findings

    def save_reopen(self, script_text, main):
        findings = []
        saved = self.workdir / "saved.graphml"
        save = self.run(script_text, "save", save=saved)
        crash = crash_finding(save, "save")
        if crash:
            findings.append(crash)
        elif save.exit != runner.EXIT_OK or not saved.exists():
            findings.append(Finding(KIND_ORACLE, "save:exit:%d" % save.exit,
                                    "the save run exited %d: %s" % (save.exit, " ".join(save.messages()))))
        else:
            reopen = runner.run(self.env, saved, dump=True, timeout=self.config.timeout,
                                workdir=self.workdir, text=self.text, element_path=self.element_path)
            findings += self._compare("save-reopen", main.stdout, reopen, "reopen")
            if getattr(self.config, "strict", True):
                findings += self.strict_reload(saved)
        return findings

    def strict_reload(self, saved):
        """The saved document reloads under the library's strict mode: the
        standard's requirements the format cannot express structurally
        (PNST 1044 6.8, 8.1, 8.3) are checked by libcyberiadaml itself."""
        strict = runner.run(self.env, saved, dump=True, timeout=self.config.timeout,
                            workdir=self.workdir, text=self.text, strict=True,
                            element_path=self.element_path)
        crash = crash_finding(strict, "strict")
        if crash:
            return [crash]
        if strict.exit != runner.EXIT_OK:
            reason = " ".join(strict.messages()) or "exit %d" % strict.exit
            return [Finding(KIND_ORACLE, "strict:" + reason.split("\n")[0][:80],
                            "the saved document fails the strict load: " + reason)]
        return []

    def undo_redo(self, script_text, main, dump):
        findings = []
        steps = dump.stack.index if dump.stack else 0
        undo_text = script_text.rstrip("\n") + "\n" + "undo\n" * steps
        undo = self.run(undo_text, "undo", dump=True, stack=True)
        # a session longer than the editor's undo depth (QUndoStack undoLimit)
        # drops its oldest snapshots, so undoing every retained step cannot reach
        # the loaded state: the fully-undone stack reports clean=no, its clean
        # base purged. That is the undo depth limit, not an undo defect - a real
        # within-limit bug leaves the stack at its clean index (clean=yes) with
        # the content wrong, which the compare below still catches. So only
        # require the return-to-start when the clean base was still reachable.
        undo_dump = D.parse_dump(undo.stdout) if undo.exit == runner.EXIT_OK else None
        truncated = (undo_dump is not None and undo_dump.stack is not None
                     and not undo_dump.stack.clean)
        if not truncated:
            findings += self._compare("undo-all", self.start_dump().stdout, undo, "undo-all")
        redo_text = undo_text + "redo\n" * steps
        redo = self.run(redo_text, "redo", dump=True)
        findings += self._compare("redo-all", main.stdout, redo, "redo-all")
        return findings

    def text_roundtrip(self, script_text, main, dump):
        """When the session built a standalone text document (a Markdown/code
        tab, not a diagram comment), saving it to its own file and reopening it
        fresh must preserve the mode and the body. The graphml save-reopen does
        not reach the == text tab (dump.compare ignores it), so this is its own
        family. Only runs in the text (full-functional) mode, where == text is
        dumped; no text tab means nothing to check."""
        tab = dump.text_tab if dump is not None else None
        if tab is None or not self.text:
            return []
        saved = self.workdir / ("saved-text." + TEXT_EXT.get(tab.mode, "txt"))
        if saved.exists():
            saved.unlink()
        save = self.run(script_text.rstrip("\n") + "\nsave %s\n" % saved,
                        "save-text", dump=True, dump_text=True)
        crash = crash_finding(save, "save-text")
        if crash:
            return [crash]
        if save.exit != runner.EXIT_OK or not saved.exists():
            return [Finding(KIND_ORACLE, "text-roundtrip:save:%d" % save.exit,
                            "saving the text document failed: " + " ".join(save.messages()))]
        reopen = runner.run(self.env, saved, dump=True, dump_text=True, text=self.text,
                            workdir=self.workdir, timeout=self.config.timeout)
        return self._compare_text("text-roundtrip", main.stdout, reopen, "reopen")

    def exports(self, script_text):
        findings = []
        for suffix in ("png", "svg"):
            target = self.workdir / ("export." + suffix)
            result = self.run(script_text, "export-" + suffix, export=target)
            # text export failures are the same class; keep the text on
            if suffix == "png":
                self.export_frame = export_frame(result)
            crash = crash_finding(result, "export " + suffix)
            if crash:
                findings.append(crash)
            elif result.exit != runner.EXIT_OK or not target.exists():
                findings.append(Finding(KIND_ORACLE, "export:" + suffix,
                                        "the %s export failed: %s" % (suffix, " ".join(result.messages()))))
        return findings
