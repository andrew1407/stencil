"""Page fit on the editor: how view pixels map onto the page cm the formulas and the layout
read — never the cm crop — and the op plan's ``pageFit``. Twin of ``browser/tests/core/pageFit.test.js`` over the core's
``pageFitDimensions`` / ``pageMapping``; the image is never resampled.
"""

from __future__ import annotations

import json
import unittest
from pathlib import Path

from tests.helpers.nativecase import require_core

from pystencil.editor import Editor
from pystencil._ffi import pagefit
from pystencil.llm import execute_op_plan, parse_op_plan

_CONSTANTS = Path(__file__).resolve().parents[3] / "common" / "config" / "constants.json"


def _close(case, want, got, places=9):
  for w, g in zip(want, got):
    case.assertAlmostEqual(w, g, places=places)


class PageFitNamesDriftTest(unittest.TestCase):
  def test_names_match_constants_page_fit(self):
    table = json.loads(_CONSTANTS.read_text(encoding="utf-8"))["PAGE_FIT"]
    self.assertEqual(pagefit.PAGE_FIT_MODES, tuple(table["modes"]))
    self.assertEqual(pagefit.PAGE_ANCHORS, tuple(table["anchors"]))
    self.assertEqual(pagefit.DEFAULT_PAGE_FIT, table["default"])
    self.assertEqual(pagefit.DEFAULT_PAGE_ANCHOR, table["defaultAnchor"])

  def test_lookup_takes_any_case(self):
    self.assertEqual(pagefit.fit_name("PLACEPORTRAIT"), "placePortrait")
    self.assertEqual(pagefit.anchor_name("bottomleft"), "bottomLeft")
    self.assertIsNone(pagefit.fit_name("stretch"))
    self.assertIsNone(pagefit.anchor_name(None))


class EditorPageFitTest(unittest.TestCase):
  @classmethod
  def setUpClass(cls) -> None:
    require_core()

  def test_crop_is_todays_mapping(self):
    ed = Editor().blank(800, 600)
    self.assertEqual(ed.page_fit, "crop")
    _close(self, (29.7, 21.0), ed._page_cm())
    _close(self, (29.7 / 800, 21.0 / 600, 0.0, 0.0), ed.page_mapping())
    ctx = ed.formula_context()
    _close(self, (29.7, 21.0), (ctx.page_width_cm, ctx.page_height_cm))
    old = ed._get_core().resolve_crop("x2=50% y1=1cm", 800, 600, 800 / 29.7, 600 / 21.0, 29.7, 21.0, False)
    self.assertEqual(ed.resolve_crop_rect("x2=50% y1=1cm"), old)
    ed.set_page_format("custom", 30, 10)
    _close(self, (30.0, 10.0), ed._page_cm())

  def test_fit_portrait_stretches_onto_the_whole_page(self):
    ed = Editor().blank(120, 141).set_page_format("A3").set_page_fit("fitPortrait")
    _close(self, (29.7, 42.0), ed._page_cm())
    _close(self, (29.7, 42.0), ed.pixel_to_page(120, 141))
    _close(self, (0.0, 0.0), ed.pixel_to_page(0, 0))
    ed.set_page_fit("fitLandscape")
    _close(self, (42.0, 29.7), ed.pixel_to_page(120, 141))

  def test_place_portrait_sits_at_its_anchor(self):
    ed = Editor().blank(100, 100).set_page_format("A3")
    ed.set_page_fit("placePortrait", anchor="bottomLeft")
    sx, sy, ox, oy = ed.page_mapping()
    _close(self, (29.7 / 100, 29.7 / 100, 0.0, 42.0 - 29.7), (sx, sy, ox, oy))
    _close(self, (29.7, 42.0), ed.pixel_to_page(100, 100))
    ed.set_page_anchor("center")
    _close(self, (0.0, (42.0 - 29.7) / 2), ed.pixel_to_page(0, 0))

  def test_anchor_is_ignored_off_place(self):
    ed = Editor().blank(100, 100).set_page_format("A3").set_page_fit("fitPortrait", "topRight")
    _close(self, (0.0, 0.0), ed.pixel_to_page(0, 0))

  def test_unknown_names_raise_and_keep_the_state(self):
    ed = Editor().blank(10, 10).set_page_fit("placeLandscape", "topLeft")
    with self.assertRaises(ValueError): ed.set_page_fit("stretch")
    with self.assertRaises(ValueError): ed.set_page_anchor("middle")
    self.assertEqual((ed.page_fit, ed.page_anchor), ("placeLandscape", "topLeft"))

  def test_layout_carries_the_fit_after_the_custom_page(self):
    ed = Editor().blank(20, 20).set_page_format("custom", 10, 20)
    fresh = ed.layout().to_dict()
    self.assertEqual((fresh["pageFit"], fresh["pageAnchor"]), ("crop", "center"))
    keys = list(ed.set_page_fit("placePortrait", "topCenter").layout().to_dict())
    at = keys.index("customPageHeight")
    self.assertEqual(keys[at + 1:at + 3], ["pageFit", "pageAnchor"])

  def test_apply_layout_adopts_and_clears_the_fit(self):
    ed = Editor().blank(20, 20)
    ed.apply_layout({"imageWidth": 20, "imageHeight": 20, "lines": [],
                     "pageFit": "fitLandscape", "pageAnchor": "rightCenter"})
    self.assertEqual((ed.page_fit, ed.page_anchor), ("fitLandscape", "rightCenter"))
    ed.apply_layout({"imageWidth": 20, "imageHeight": 20, "lines": [], "pageFit": "bogus"})
    self.assertEqual((ed.page_fit, ed.page_anchor), ("crop", "center"))

  def test_clear_resets_the_fit(self):
    ed = Editor().blank(20, 20).set_page_fit("placePortrait", "topLeft")
    ed.clear()
    self.assertEqual((ed.page_fit, ed.page_anchor), ("crop", "center"))

  def test_cm_crop_is_the_same_under_every_fit(self):
    ed = Editor().blank(100, 200)
    plain, corner = ed.resolve_crop_rect("x2=2.1cm y2=2.1cm"), ed.pixel_to_page(100, 200)
    # Portrait A4 at 100/21 px per cm on x and 200/29.7 on y, whatever the fit.
    self.assertEqual(plain, (0, 0, 10, 14))
    for fit in ("fitPortrait", "fitLandscape", "placePortrait", "placeLandscape"):
      ed.set_page_fit(fit, "topLeft")
      self.assertEqual(ed.resolve_crop_rect("x2=2.1cm y2=2.1cm"), plain, fit)
    self.assertNotEqual(ed.pixel_to_page(100, 200), corner)


  def test_plan_page_fit_sets_the_fit_keeping_an_absent_anchor(self):
    ed = Editor().blank(100, 200)
    execute_op_plan(parse_op_plan(
      '{"reply":"ok","actions":[{"op":"pageFit","fit":"placeLandscape","anchor":"topRight"}]}'), ed)
    self.assertEqual((ed.page_fit, ed.page_anchor), ("placeLandscape", "topRight"))
    execute_op_plan(parse_op_plan('{"reply":"ok","actions":[{"op":"pageFit","fit":"fitPortrait"}]}'), ed)
    self.assertEqual((ed.page_fit, ed.page_anchor), ("fitPortrait", "topRight"))
    self.assertEqual(ed.image_size, (100, 200))

if __name__ == "__main__":
  unittest.main()
