"""``@tilt`` in a run and in ``--script-plan``: the pivot resolved against the shown picture (the
centre when none is written), one edit an ``@undo`` counts, and a plan's ``tilt`` action with the
lines that show turned along."""

from __future__ import annotations

import json

from tests.helpers.nativecase import NativeCase
from tests.script.test_script_cli import _run, _ScriptFixture

from pystencil.editor import Editor
from pystencil.layout import Line, Point


class ScriptTiltRunTests(NativeCase):
  def test_tilt_about_the_centre_and_a_written_pivot(self):
    ed = Editor().blank(100, 80)
    res = ed.script("@tilt 7.5\n@tilt -30 at (10px, 20px)\n")
    self.assertEqual(res.applied, 2)
    want = self.core.turn_about(self.core.turn_about(None, 7.5, 50, 40, 100, 80), -30, 10, 20, 100, 80)
    for g, w in zip((ed.image_turn[k] for k in ("degrees", "dx", "dy")), want):
      self.assertAlmostEqual(g, w)

  def test_undo_counts_a_tilt(self):
    ed = Editor().blank(100, 80)
    ed.script("@filter bw\n@tilt 10\n@undo\n")
    self.assertIsNone(ed.image_turn)
    self.assertEqual(ed.layout().image_filter, "bw")

  def test_a_tilt_the_edge_stops_still_takes_its_step(self):
    ed = Editor().blank(100, 60)
    ed.draw([Line(points=[Point(0, 0), Point(100, 60)])])
    ed.script("@filter bw\n@tilt 20 at (0px, 0px)\n@undo\n")
    self.assertEqual(ed.layout().image_filter, "bw")

  def test_the_chained_call_is_a_step_even_when_nothing_turns(self):
    ed = Editor().blank(100, 80).set_filter("bw")
    self.assertEqual(ed.tilt_by(0), 0)
    ed.tilt(0).undo()
    self.assertEqual(ed.layout().image_filter, "bw")


class ScriptTiltPlanTests(_ScriptFixture):
  def _plan(self, body):
    code, out, _ = _run(["--script-plan", self._write("s.stc", "@source shots/a.png:\n" + body)])
    self.assertEqual(code, 0)
    return json.loads(out)["blocks"][0]["plans"]

  def test_a_tilt_is_an_action_and_ends_its_plan(self):
    plans = self._plan("  @tilt 7.5\n  @tilt -30 at (10px, 5px)\n")
    actions = [a for p in plans for a in p["actions"] if a["op"] == "tilt"]
    self.assertEqual(actions, [{"op": "tilt", "degrees": 7.5}, {"op": "tilt", "degrees": -30, "x": 10, "y": 5}])
    self.assertEqual(plans[0]["actions"][-1]["op"], "tilt")

  def test_the_lines_that_show_turn_along(self):
    plans = self._plan("  @line (20px, 15px) (30px, 15px)\n  @tilt 90 at (20px, 15px)\n  @line (1px, 1px) (2px, 2px)\n")
    last = [a for p in plans for a in p["actions"] if a["op"] == "layout"][-1]
    self.assertEqual(last["lines"][0]["points"], [{"x": 20, "y": 15}, {"x": 20, "y": 25}])

  def test_a_pivot_after_a_crop_is_in_the_plans_frame_as_its_lines_are(self):
    plan = self._plan("  @crop 20%\n  @line (10px, 5px) (20px, 5px)\n  @tilt 90 at (10px, 5px)\n")[0]["actions"]
    tilt = next(a for a in plan if a["op"] == "tilt")
    first = next(a for a in plan if a["op"] == "layout")["lines"][0]["points"][0]
    self.assertGreater(first["x"], 10)
    self.assertEqual((tilt["x"], tilt["y"]), (first["x"], first["y"]))
