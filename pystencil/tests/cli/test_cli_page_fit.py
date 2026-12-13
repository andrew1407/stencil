"""The one-shot ``--page-fit`` / ``--page-anchor`` flags, the twin of the Zig CLI's: an unknown
value is one ``error:`` line and exit 2, the ``wrote`` line is unchanged, a layout's own keys
apply unless a flag names one, the saved layout always carries the fit, and a cm crop is the
same under every fit.
"""

from __future__ import annotations

import contextlib
import io
import json
import unittest

from pystencil import cli

from tests.helpers.clicase import _ArgvCase, _PipelineCase


class CliPageFitTest(_PipelineCase):
  def _saved(self, args: list) -> dict:
    lay = self._path("out.json")
    self._run(args + ["--save-layout", lay])
    with open(lay, encoding="utf-8") as fh:
      return json.load(fh)

  def test_wrote_line_is_unchanged(self) -> None:
    out = self._path("a.png")
    text = self._run(["--blank", "40", "30", "--page-fit", "placePortrait",
                      "--page-anchor", "bottomLeft", out])
    self.assertEqual(text, "wrote %s (40x30)\n" % out)

  def test_anchor_without_a_place_fit_is_accepted(self) -> None:
    doc = self._saved(["--blank", "20", "20", "--page-anchor", "topLeft"])
    self.assertEqual((doc["pageFit"], doc["pageAnchor"]), ("crop", "topLeft"))

  def test_flags_take_any_case_and_ride_the_layout(self) -> None:
    doc = self._saved(["--blank", "20", "20", "--page-fit", "FITLANDSCAPE"])
    self.assertEqual((doc["pageFit"], doc["pageAnchor"]), ("fitLandscape", "center"))

  def test_default_layout_writes_the_default_fit(self) -> None:
    doc = self._saved(["--blank", "20", "20"])
    self.assertEqual((doc["pageFit"], doc["pageAnchor"]), ("crop", "center"))

  def test_layout_keys_apply_and_a_flag_wins(self) -> None:
    src = self._path("in.json")
    with open(src, "w", encoding="utf-8") as fh:
      json.dump({"imageWidth": 20, "imageHeight": 20, "lines": [],
                 "pageFit": "placeLandscape", "pageAnchor": "topRight"}, fh)
    doc = self._saved(["--blank", "20", "20", "-l", src])
    self.assertEqual((doc["pageFit"], doc["pageAnchor"]), ("placeLandscape", "topRight"))
    doc = self._saved(["--blank", "20", "20", "-l", src, "--page-fit", "fitPortrait"])
    self.assertEqual((doc["pageFit"], doc["pageAnchor"]), ("fitPortrait", "topRight"))

  def test_cm_crop_is_the_same_under_every_fit(self) -> None:
    # 100x200 on portrait A4: 2.1 cm is 10 px across and 14 px down, whatever the fit.
    out = self._path("c.png")
    for fit in ([], ["--page-fit", "placeLandscape"], ["--page-fit", "fitLandscape"]):
      text = self._run(["--blank", "100", "200", *fit, "-c", "x2=2.1cm y2=2.1cm", out])
      self.assertEqual(text, "wrote %s (10x14)\n" % out, fit)


class ReplFitTest(unittest.TestCase):
  """/fit — the twin of the Zig console's doFit and ui.listFits."""

  def _repl(self, text: str) -> tuple:
    out = io.StringIO()
    repl = cli._Repl(out)
    repl.run(io.StringIO(text))
    return repl, out.getvalue()

  def test_bare_lists_fits_and_anchors_with_the_current_marked(self) -> None:
    _, text = self._repl("/fit fitLandscape\n/fit\n")
    self.assertIn("Page fits (current: fitLandscape, anchor center) — '/fit <fit> [anchor]' to switch:", text)
    self.assertIn(" * fitLandscape\n", text)
    self.assertIn("   crop\n", text)
    self.assertIn("Anchors (place fits only): center bottomLeft bottomRight topLeft topRight "
                  "bottomCenter topCenter leftCenter rightCenter", text)

  def test_set_confirms_and_shows_the_anchor_only_for_place(self) -> None:
    repl, text = self._repl("/fit placeportrait bottomleft\n/fits fitPortrait\n/fit placeLandscape\n")
    self.assertIn("page fit set to placePortrait at bottomLeft", text)
    self.assertIn("page fit set to fitPortrait\n", text)
    self.assertIn("page fit set to placeLandscape at bottomLeft", text)
    self.assertEqual((repl._editor.page_fit, repl._editor.page_anchor), ("placeLandscape", "bottomLeft"))

  def test_unknown_names_are_errors_and_keep_the_state(self) -> None:
    repl, text = self._repl("/fit placePortrait topLeft\n/fit stretch\n/fit crop middle\n")
    self.assertIn("unknown page fit 'stretch' — type '/fit' to list the fits and anchors", text)
    self.assertIn("unknown page anchor 'middle' — type '/fit' to list them", text)
    self.assertEqual((repl._editor.page_fit, repl._editor.page_anchor), ("placePortrait", "topLeft"))


class CliPageFitErrorTest(_ArgvCase):
  """An unknown fit or anchor is refused before the blank is made: no core."""

  def _fail(self, args: list) -> tuple:
    err = io.StringIO()
    with contextlib.redirect_stderr(err):
      code = cli.main(args)
    return code, err.getvalue()

  def test_unknown_fit_is_an_error_line(self) -> None:
    code, text = self._fail(["--blank", "20", "20", "--page-fit", "stretch", self._path("a.png")])
    self.assertEqual(code, 2)
    self.assertTrue(text.startswith("error: --page-fit expects crop,"), text)
    self.assertIn("got 'stretch'", text)

  def test_unknown_anchor_is_an_error_line(self) -> None:
    code, text = self._fail(["--blank", "20", "20", "--page-anchor", "middle", self._path("a.png")])
    self.assertEqual(code, 2)
    self.assertIn("error: --page-anchor expects center,", text)

