"""The ``tilt`` op: about the centre or the given pixel of the current picture, lines along to the
edge stop, and a plan's later coordinates turned by the degrees it applied (contract §1)."""

from __future__ import annotations

from tests.helpers.nativecase import NativeCase
from tests.helpers.stubs import _plan_json

from pystencil.editor import Editor
from pystencil.llm import execute_op_plan, parse_op_plan
from pystencil.llm.plan.frame import _FrameMap


def _run(editor, *actions):
  execute_op_plan(parse_op_plan(_plan_json(actions=list(actions))), editor)
  return editor


class TiltOpTests(NativeCase):
  def test_the_parsed_action(self):
    plan = parse_op_plan(_plan_json(actions=[{"op": "tilt", "degrees": -30, "x": 120, "y": 80}]))
    self.assertEqual(plan.actions, [{"op": "tilt", "degrees": -30, "x": 120, "y": 80}])

  def test_about_the_centre_and_about_a_pixel(self):
    ed = _run(Editor().blank(100, 80), {"op": "tilt", "degrees": 7.5})
    self.assertAlmostEqual(ed.image_turn["degrees"], 7.5)
    self.assertEqual((ed.image_turn["dx"], ed.image_turn["dy"]), (0.0, 0.0))
    ed = _run(Editor().blank(100, 80), {"op": "tilt", "degrees": 90, "x": 0, "y": 0})
    self.assertAlmostEqual(ed.image_turn["dx"], -90)
    self.assertAlmostEqual(ed.image_turn["dy"], 10)

  def test_later_coordinates_turn_with_the_picture(self):
    ed = _run(Editor().blank(100, 80), {"op": "tilt", "degrees": 90, "x": 50, "y": 40},
              {"op": "layout", "lines": [{"points": [{"x": 60, "y": 40}, {"x": 50, "y": 40}]}]})
    pts = [(round(p.x, 6), round(p.y, 6)) for p in ed.layout().lines[0].points]
    self.assertEqual(pts, [(50, 50), (50, 40)])

  def test_a_pivot_maps_through_an_earlier_crop(self):
    ed = _run(Editor().blank(100, 80), {"op": "crop", "spec": {"x1": "20px"}},
              {"op": "tilt", "degrees": 90, "x": 70, "y": 40},
              {"op": "layout", "lines": [{"points": [{"x": 80, "y": 40}]}]})
    pts = [(round(p.x, 6), round(p.y, 6)) for p in ed.layout().lines[0].points]
    self.assertEqual(pts, [(50, 50)])  # (80,40) −crop→ (60,40), turned about the mapped (50,40)

  def test_the_frame_turns_about_its_pivot(self):
    frame = _FrameMap()
    frame.push_crop(10, 0)
    frame.push_turn(90, 0, 0)
    x, y = frame.map_point(20, 5)
    self.assertAlmostEqual(x, -5)
    self.assertAlmostEqual(y, 10)
