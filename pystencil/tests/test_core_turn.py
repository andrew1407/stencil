"""The image turn through the bindings: ``common/fixtures/geometry/turn.json`` walked over
``stencil_cli_turn*`` (its ``source`` vectors name ``turnSource``, which crosses no ABI), the
turned raster, and the layout's ``imageTurn`` reader.
"""

from __future__ import annotations

import json
import unittest

from tests import _PKG_ROOT
from tests.helpers.nativecase import NativeCase

from pystencil._ffi.coerce import _opt_turn, normalize_degrees
from pystencil._ffi.turn import is_turned, turn_or_none

_CORPUS = json.loads((_PKG_ROOT.parent / "common" / "fixtures" / "geometry" / "turn.json").read_text("utf-8"))


def _t(d):
  return (d["degrees"], d["dx"], d["dy"])


class TurnCorpusTests(NativeCase):
  def assertTurn(self, got, want):
    for g, w in zip(got, _t(want)): self.assertAlmostEqual(g, w, delta=1e-6)

  def test_normalize(self):
    for raw, want in _CORPUS["normalize"]:
      with self.subTest(raw=raw):
        self.assertAlmostEqual(self.core.turn_about((raw, 0, 0), 0, 0, 0, 10, 10)[0], want, delta=1e-6)
        self.assertAlmostEqual(normalize_degrees(raw), want, delta=1e-6)

  def test_about(self):
    for c in _CORPUS["about"]:
      with self.subTest(c=c):
        got = self.core.turn_about(_t(c["turn"]), c["degrees"], c["pivot"]["x"], c["pivot"]["y"], c["w"], c["h"])
        self.assertTurn(got, c["expect"])

  def test_quarter_and_mirror(self):
    for c in _CORPUS["quarter"]:
      self.assertTurn(self.core.turn_quarter(_t(c["turn"]), c["clockwise"]), c["expect"])
    for c in _CORPUS["mirror"]:
      self.assertTurn(self.core.turn_mirror(_t(c["turn"])), c["expect"])

  def test_edit(self):
    for c in _CORPUS["edit"]:
      with self.subTest(c=c):
        pts = [(p["x"], p["y"]) for p in c["points"]]
        applied, moved, turn = self.core.turn_edit(
          pts, _t(c["turn"]), c["degrees"], c["pivot"]["x"], c["pivot"]["y"], c["w"], c["h"])
        self.assertAlmostEqual(applied, c["expectDegrees"], delta=1e-6)
        self.assertTurn(turn, c["expectTurn"])
        for (x, y), p in zip(moved, c["expectPoints"]):
          self.assertAlmostEqual(x, p["x"], delta=1e-6)
          self.assertAlmostEqual(y, p["y"], delta=1e-6)

  def test_one_line_turns_alone(self):
    for c in _CORPUS["line"]:
      with self.subTest(c=c):
        at = (c["pivot"]["x"], c["pivot"]["y"]) if c["pivot"] else None
        applied, moved = self.core.rotate_line([(p["x"], p["y"]) for p in c["points"]], c["degrees"], at, c["w"], c["h"])
        self.assertAlmostEqual(applied, c["expectDegrees"], delta=1e-6)
        for (x, y), p in zip(moved, c["expectPoints"]):
          self.assertAlmostEqual(x, p["x"], delta=1e-6)
          self.assertAlmostEqual(y, p["y"], delta=1e-6)

  def test_an_edit_with_no_points_turns_whole(self):
    applied, moved, turn = self.core.turn_edit([], None, 40, 5, 5, 10, 10)
    self.assertEqual((applied, moved), (40, []))
    self.assertAlmostEqual(turn[0], 40)


class TurnRasterTests(NativeCase):
  def test_identity_copies_and_a_turn_keeps_the_size_with_clear_corners(self):
    src = bytes([200, 10, 10, 255]) * (20 * 20)
    self.assertEqual(self.core.turn_image_rgba(src, 20, 20, (0.0, 0.0, 0.0)), bytearray(src))
    out = self.core.turn_image_rgba(src, 20, 20, (45.0, 0.0, 0.0))
    self.assertEqual(len(out), len(src))
    self.assertEqual(out[3], 0)  # the top-left corner is uncovered
    mid = (10 * 20 + 10) * 4
    self.assertEqual(bytes(out[mid:mid + 4]), bytes([200, 10, 10, 255]))

  def test_a_short_buffer_is_refused(self):
    with self.assertRaises(ValueError):
      self.core.turn_image_rgba(bytes(10), 20, 10, (30.0, 0.0, 0.0))


class TurnReaderTests(unittest.TestCase):
  def test_three_finite_numbers_or_nothing(self):
    self.assertEqual(_opt_turn({"degrees": 190, "dx": 1, "dy": 2}), {"degrees": -170.0, "dx": 1.0, "dy": 2.0})
    for bad in (None, [], {"degrees": 5, "dx": 1}, {"degrees": "5", "dx": 0, "dy": 0},
                {"degrees": float("nan"), "dx": 0, "dy": 0}, {"degrees": True, "dx": 0, "dy": 0},
                {"degrees": 360, "dx": 0, "dy": 0}):
      with self.subTest(bad=bad):
        self.assertIsNone(_opt_turn(bad))

  def test_identity_is_none(self):
    self.assertFalse(is_turned((0.0, 1e-12, 0.0)))
    self.assertIsNone(turn_or_none((0.0, 0.0, 0.0)))
    self.assertEqual(turn_or_none((5, 0, 0)), (5.0, 0.0, 0.0))


if __name__ == "__main__":
  unittest.main()
