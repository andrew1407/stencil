"""``@fit`` in both runners: it sets the editor's page fit (no edit) and never changes a length —
a cm crop or line resolves at 96 dpi under every fit, as ``cli/tests/script/fit_test.zig`` pins."""

from __future__ import annotations

import os
import tempfile
import unittest

from tests import _PKG_ROOT
from tests.helpers.nativecase import NativeCase

from pystencil.editor import Editor
from pystencil.script import parse_script, run_script_text
from pystencil._script import PX_PER_CM

_SAMPLE = str(_PKG_ROOT.parent / "common" / "samples" / "sample.png")  # 16x12
_FITS = ("", "@fit fit-portrait\n", "@fit place-portrait bottom-left\n", "@fit place-landscape\n")


class ScriptFitTests(NativeCase):

  def _editor(self) -> Editor:
    editor = Editor()
    editor.load(_SAMPLE, source=_SAMPLE)
    return editor

  def test_a_fit_lowers_to_its_own_op_kind(self):
    with parse_script("@fit place-portrait BOTTOM-LEFT\n@fit fit-landscape\n") as program:
      self.assertEqual([(op.kind, op.strs) for op in program.ops],
                       [("fit", ("placePortrait", "bottomLeft")), ("fit", ("fitLandscape", ""))])

  def test_editor_script_sets_the_fit_and_crops_at_96_dpi(self):
    editor = self._editor()
    result = editor.script("@fit place-portrait bottom-left\n@crop x1=0.1cm\n")
    self.assertEqual(result.applied, 1)  # the fit is no edit
    self.assertEqual((editor.page_fit, editor.page_anchor), ("placePortrait", "bottomLeft"))
    # 0.1cm at 96 dpi is 3.78px, so 4px go from the 16px width.
    self.assertEqual(editor.image_size[0], 12)
    editor.script("@fit fit-landscape\n")
    self.assertEqual((editor.page_fit, editor.page_anchor), ("fitLandscape", "bottomLeft"))

  def test_page_fit_is_fit_and_page_anchor_moves_the_anchor_alone(self):
    editor = self._editor()
    editor.script("@page-fit place-landscape\n")
    self.assertEqual(editor.page_fit, "placeLandscape")
    editor.script("@page-anchor top-right\n")
    self.assertEqual((editor.page_fit, editor.page_anchor), ("placeLandscape", "topRight"))

  def test_a_cm_line_and_crop_are_identical_under_every_fit_while_the_readout_moves(self):
    corners = set()
    for fit in _FITS:
      editor = self._editor()
      editor.script(fit + "@line (0.2cm, 0) (0, 0)\n")
      self.assertAlmostEqual(editor.layout().lines[-1].points[0].x, 0.2 * PX_PER_CM, msg=fit)
      corners.add(editor.pixel_to_page(16, 12))
      editor.script("@crop x1=0.1cm\n")
      self.assertEqual(editor.image_size, (12, 12), fit)
    self.assertGreater(len(corners), 1)

  def test_the_batch_runner_crops_at_96_dpi_through_its_block(self):
    with tempfile.TemporaryDirectory() as tmp:
      out = os.path.join(tmp, "out.png")
      text = "@source %s:\n  @fit place-portrait bottom-left\n  @crop x1=0.1cm\n  @save %s\n" % (_SAMPLE, out)
      run = run_script_text(text)
      self.assertEqual(run.saved, [out])
      self.assertEqual(Editor().load(out).image_size, (12, 12))


if __name__ == "__main__":
  unittest.main()
