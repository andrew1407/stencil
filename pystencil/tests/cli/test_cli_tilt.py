"""``/tilt <degrees> [x y]`` in the console and ``--tilt`` / ``--tilt-at`` in the one-shot run:
the reply names the degrees applied, an edge stop says so, and a bad argument is the usage error."""

from __future__ import annotations

import io
import json

from tests.helpers.clicase import _NativeReplCase, _PipelineCase, _wire_repl
from tests.script.test_script_cli import _run

from pystencil import codecs

_USAGE = "error: tilt takes degrees — e.g. '/tilt 7.5', '/tilt -30 120 80'"
_LINE = ('{"imageWidth":100,"imageHeight":60,"lines":[{"points":[{"x":50,"y":40},{"x":90,"y":40}]}]}')


class ConsoleTiltTests(_NativeReplCase):
  def _session(self, *lines):
    repl, out = _wire_repl(None)
    repl.run(io.StringIO("/blank 100 60\n" + "".join(l + "\n" for l in lines)))
    return repl, out.getvalue().splitlines()[1:]

  def test_replies_name_the_degrees(self):
    repl, said = self._session("/tilt 7.5", "/tilt -30 20 10")
    self.assertEqual(said, ["tilted 7.5°", "tilted -30°"])
    self.assertAlmostEqual(repl._editor.image_turn["degrees"], -22.5)

  def test_an_edge_stop_is_named(self):
    _, said = self._session("/apply " + _LINE, "/tilt 45 50 40")
    self.assertEqual(said[-1], "tilted 30° (stopped at the edge)")

  def test_a_bad_argument_is_the_usage(self):
    repl, said = self._session("/tilt", "/tilt abc", "/tilt 5 3", "/tilt 400", "/tilt nan")
    self.assertEqual(said, [_USAGE] * 5)
    self.assertIsNone(repl._editor.image_turn)


class OneShotTiltTests(_PipelineCase):
  def test_tilt_and_its_pivot_reach_the_output(self):
    out, lay = self._path("o.png"), self._path("o.json")
    self._run(["--blank", "40", "20", "red", "--tilt", "30", "--tilt-at", "5,5", "--save-layout", lay, out])
    with open(out, "rb") as fh:
      w, h = codecs.decode(fh.read())[:2]
    self.assertEqual((w, h), (40, 20))
    with open(lay, encoding="utf-8") as fh:
      self.assertAlmostEqual(json.load(fh)["imageTurn"]["degrees"], 30)

  def test_a_dash_led_pivot_is_a_value(self):
    lay = self._path("o.json")
    self._run(["--blank", "40", "20", "--tilt", "10", "--tilt-at", "-10,20", "--save-layout", lay,
               self._path("o.png")])
    with open(lay, encoding="utf-8") as fh:
      self.assertAlmostEqual(json.load(fh)["imageTurn"]["degrees"], 10)

  def test_a_dash_led_exponent_angle_is_a_value(self):
    lay = self._path("o.json")
    self._run(["--blank", "40", "20", "--tilt", "-1e-3", "--save-layout", lay, self._path("o.png")])
    with open(lay, encoding="utf-8") as fh:
      self.assertAlmostEqual(json.load(fh)["imageTurn"]["degrees"], -1e-3)

  def test_bad_flags_exit_2(self):
    for argv, said in ((["--tilt", "x"], "--tilt expects degrees in [-360, 360], got 'x'"),
                       (["--tilt", "361"], "--tilt expects degrees in [-360, 360], got '361'"),
                       (["--tilt", "1_0"], "--tilt expects degrees in [-360, 360], got '1_0'"),
                       (["--tilt-at", "1,2"], "--tilt-at needs --tilt"),
                       (["--tilt", "5", "--tilt-at", "1;2"], "--tilt-at expects <x>,<y> in pixels, got '1;2'")):
      with self.subTest(argv=argv):
        code, _, err = _run(["--blank", "10", "10"] + argv + [self._path("o.png")])
        self.assertEqual(code, 2)
        self.assertIn(said, err)
