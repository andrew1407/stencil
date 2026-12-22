"""The image tilt on the Editor: one history step that keeps the size, clears the corners and
turns the lines along to the edge stop; quarter turns, flips and crops carry it; the layout
writes ``imageTurn`` only when tilted and adopts it back."""

from __future__ import annotations

import json
import os
import tempfile

from tests.helpers.editorcase import EditorCase

from pystencil import codecs
from pystencil.editor import Editor
from pystencil.layout import Line, Point


def _line(*pts):
  return Line(points=[Point(x, y) for x, y in pts], color="#00ff00", thickness=2, point_size=3)


def _points(ed):
  return [[(round(p.x, 6), round(p.y, 6)) for p in ln.points] for ln in ed.layout().lines]


class EditorTiltTests(EditorCase):
  def test_a_tilt_is_one_step_that_undo_and_redo_walk(self):
    ed = Editor().blank(40, 20, color="red")
    self.assertIsNone(ed.image_turn)
    self.assertNotIn("imageTurn", ed.layout().to_dict())
    rev = ed.revision
    self.assertEqual(ed.tilt_by(10), 10)
    self.assertGreater(ed.revision, rev)
    self.assertAlmostEqual(ed.image_turn["degrees"], 10)
    self.assertEqual(ed.image_size, (40, 20))
    ed.undo()
    self.assertIsNone(ed.image_turn)
    ed.redo()
    self.assertAlmostEqual(ed.layout().to_dict()["imageTurn"]["degrees"], 10)

  def test_the_render_keeps_the_size_and_clears_the_corners(self):
    img = Editor().blank(20, 20, color="red").tilt(45).result(with_lines=False)
    self.assertEqual((img.width, img.height), (20, 20))
    self.assertEqual(img.data[3], 0)
    mid = (10 * 20 + 10) * 4
    self.assertEqual(img.data[mid + 3], 255)

  def test_lines_turn_about_the_pivot(self):
    ed = Editor().blank(100, 80).draw([_line((50, 40), (60, 40))])
    ed.tilt(90, at=(50, 40))
    self.assertEqual(_points(ed), [[(50, 40), (50, 50)]])

  def test_the_angle_stops_at_the_edge(self):
    ed = Editor().blank(100, 60).draw([_line((50, 40), (90, 40))])
    applied = ed.tilt_by(45, at=(50, 40))
    self.assertAlmostEqual(applied, 30, places=4)
    self.assertAlmostEqual(ed.image_turn["degrees"], 30, places=4)

  def test_a_point_on_the_edge_stops_the_tilt_at_once(self):
    ed = Editor().blank(100, 60).draw([_line((0, 0), (100, 60))])
    self.assertAlmostEqual(ed.tilt_by(20, at=(0, 0)), 0, places=5)
    self.assertEqual(_points(ed)[0][0], (0, 0))

  def test_quarter_turns_and_flips_carry_the_turn(self):
    ed = Editor().blank(40, 20).tilt(12, at=(10, 5))
    t = ed.image_turn
    ed.rotate_right()
    self.assertAlmostEqual(ed.image_turn["degrees"], 12)
    self.assertAlmostEqual(ed.image_turn["dx"], -t["dy"])
    self.assertAlmostEqual(ed.image_turn["dy"], t["dx"])
    ed.rotate_left().flip()
    self.assertAlmostEqual(ed.image_turn["degrees"], -12)
    self.assertAlmostEqual(ed.image_turn["dx"], -t["dx"])
    self.assertAlmostEqual(ed.image_turn["dy"], t["dy"])

  def test_a_crop_keeps_the_turn(self):
    ed = Editor().blank(40, 20).tilt(7.5)
    ed.crop_rect(0, 0, 30, 15)
    self.assertAlmostEqual(ed.image_turn["degrees"], 7.5)
    self.assertEqual(ed.image_size, (30, 15))

  def test_the_layout_round_trips_the_turn(self):
    ed = Editor().blank(40, 20).tilt(-20, at=(5, 5))
    doc = json.loads(ed.layout().to_json())
    self.assertEqual(list(doc)[-1], "imageTurn")
    other = Editor().blank(40, 20).apply_layout(doc)
    self.assertEqual(other.image_turn, ed.image_turn)
    other.apply_layout({"imageWidth": 40, "imageHeight": 20, "lines": [], "imageTurn": {"degrees": "x"}})
    self.assertIsNone(other.image_turn)

  def test_a_save_and_a_project_carry_it(self):
    with tempfile.TemporaryDirectory() as tmp:
      ed = Editor().blank(20, 20, color="red").tilt(45)
      ed.save(os.path.join(tmp, "out.png"))
      with open(os.path.join(tmp, "out.png"), "rb") as fh:
        w, h, data = codecs.decode(fh.read())[:3]
      self.assertEqual((w, h, data[3]), (20, 20, 0))
      ed.save_project(os.path.join(tmp, "p.stencil"))
      back = Editor().open_project(os.path.join(tmp, "p.stencil"))
      self.assertAlmostEqual(back.image_turn["degrees"], 45)
