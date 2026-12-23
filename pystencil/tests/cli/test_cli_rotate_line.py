"""``/rotate-line <n> <degrees> [x y]`` in the console: the reply names the line and the degrees
applied, an edge stop says so, and a missing line or a bad argument changes nothing."""

from __future__ import annotations

import io

from tests.helpers.clicase import _NativeReplCase, _wire_repl

_USAGE = "error: rotate-line takes a line and degrees — e.g. '/rotate-line 1 30', '/rotate-line -1 90 120 80'"
_LINE = '{"imageWidth":100,"imageHeight":60,"lines":[{"points":[{"x":50,"y":40},{"x":90,"y":40}]}]}'


class ConsoleRotateLineTests(_NativeReplCase):
  def _said(self, *lines):
    repl, out = _wire_repl(None)
    repl.run(io.StringIO("/blank 100 60\n/apply " + _LINE + "\n" + "".join(l + "\n" for l in lines)))
    return repl, out.getvalue().splitlines()[2:]

  def test_replies_name_the_line_and_the_degrees(self):
    _, said = self._said("/rotate-line 1 -7.5", "/rotate-line -1 7.5")
    self.assertEqual(said, ["rotated line 1 by -7.5°", "rotated line -1 by 7.5°"])

  def test_an_edge_stop_is_named(self):
    _, said = self._said("/rotate-line 1 45 50 40")
    self.assertEqual(said, ["rotated line 1 by 30° (stopped at the edge)"])

  def test_a_missing_line_and_a_bad_argument_change_nothing(self):
    repl, said = self._said("/rotate-line 2 10", "/rotate-line", "/rotate-line 0 5", "/rotate-line 1.5 5",
                            "/rotate-line 1 400", "/rotate-line 1 5 5", "/rotate-line 1 nan")
    self.assertEqual(said, ["error: there is no line 2 — the picture has 1"] + [_USAGE] * 6)
    self.assertEqual(repl._editor.layout().lines[0].points[1].x, 90)
