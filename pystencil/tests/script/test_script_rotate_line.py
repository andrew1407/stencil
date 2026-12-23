"""``@rotate-line`` in a run and in ``--script-plan``: one line turned about its own centre or a
written pivot, one edit an ``@undo`` counts, and a plan's ``layout`` with every shown line."""

from __future__ import annotations

import json

from tests.helpers.nativecase import NativeCase
from tests.script.test_script_cli import _run, _ScriptFixture

from pystencil._script import ScriptError
from pystencil.editor import Editor
from pystencil.layout import Line, Point


def _editor():
  ed = Editor().blank(100, 80)
  return ed.draw([Line(points=[Point(10, 10), Point(30, 10)]), Line(points=[Point(50, 40), Point(60, 40)])])


def _points(ed, i):
  return [(round(p.x, 6) + 0.0, round(p.y, 6) + 0.0) for p in ed.layout().lines[i].points]


class ScriptRotateLineRunTests(NativeCase):
  def test_about_its_own_centre_and_a_written_pivot(self):
    ed = _editor()
    self.assertEqual(ed.script("@rotate-line 1 90\n@rotate-line -1 90 at (50px, 50%)\n").applied, 2)
    self.assertEqual(_points(ed, 0), [(20, 0), (20, 20)])
    self.assertEqual(_points(ed, 1), [(50, 40), (50, 50)])

  def test_undo_counts_a_turn_even_one_the_edge_stops_whole(self):
    ed = _editor()
    ed.script("@rotate-line 2 90\n@undo\n")
    self.assertEqual(_points(ed, 1), [(50, 40), (60, 40)])
    ed.script("@filter bw\n@rotate-line 1 0\n@undo\n")
    self.assertEqual(ed.layout().image_filter, "bw")

  def test_a_missing_line_stops_the_run(self):
    with self.assertRaisesRegex(ScriptError, "line 1: there is no line 5 — the picture has 2"):
      _editor().script("@rotate-line 5 10\n")

  def test_the_editor_call_chains_and_reports_the_degrees(self):
    ed = _editor()
    self.assertIs(ed.rotate_line(1, 30), ed)
    self.assertEqual(ed.rotate_line_by(-1, -45, (50, 40)), -45)
    with self.assertRaises(ValueError):
      ed.rotate_line(0, 10)
    with self.assertRaisesRegex(ValueError, "whole number"):
      ed.rotate_line(1.5, 10)

  def test_the_chained_call_is_a_step_even_when_nothing_turns(self):
    ed = _editor().set_filter("bw")
    self.assertEqual(ed.rotate_line_by(1, 0), 0)
    ed.rotate_line(1, 0).undo()
    self.assertEqual(ed.layout().image_filter, "bw")


class ScriptRotateLinePlanTests(_ScriptFixture):
  def _envelope(self, body):
    _, out, _ = _run(["--script-plan", self._write("s.stc", "@source shots/a.png:\n" + body)])
    return json.loads(out)

  def test_a_turn_is_one_layout_of_every_shown_line(self):
    doc = self._envelope("  @line (1px, 1px) (2px, 2px)\n  @line (20px, 15px) (30px, 15px)\n"
                         "  @rotate-line -1 90 at (20px, 15px)\n  @undo\n")
    acts = [a for p in doc["blocks"][0]["plans"] for a in p["actions"]]
    self.assertEqual([a["op"] for a in acts][-3:], ["layout", "layout", "undo"])
    self.assertEqual(len(acts[-2]["lines"]), 2)
    self.assertEqual(acts[-2]["lines"][1]["points"], [{"x": 20, "y": 15}, {"x": 20, "y": 25}])
    self.assertEqual(acts[-1]["steps"], 1)

  def test_a_line_the_script_never_drew_is_refused(self):
    d = self._envelope("  @line (1px, 1px) (2px, 2px)\n  @rotate-line 2 10\n")["diagnostics"][0]
    self.assertEqual((d["code"], d["line"], d["len"]), ("E_PLAN_NO_LINE", 3, 12))
