"""How the drawn lines follow a rotate, a flip or a crop, as the browser's do: the twin of
``rotateLinePointsQuarter`` / ``mirrorLinePoints`` / ``scaleLinePoints`` in ``browser/js/core/parse/cropGeometry.js``
and ``core::cropChange``, and of the CLI console's ``turnLinesJson`` / ``mirrorLinesJson`` / ``recropLinesJson``.
Lines are view-local, so every result is a fresh list of fresh lines (history never aliases).
"""

from __future__ import annotations

from dataclasses import replace

from .._ffi.types import NoneType
from .._ffi.turn import line_index, turn_or_none
from ..layout import Line, Point

Rect = tuple[int, int, int, int]


def _turn_point(p: Point, q: int, w: float, h: float) -> Point:
  """``q`` (1..3) clockwise quarter-turns of a point inside a ``w`` x ``h`` view, unclamped."""
  if q == 3: return Point(p.y, w - p.x)  # the browser's one left press, exact
  x, y = p.x, p.y
  for _ in range(q):
    x, y = h - y, x
    w, h = h, w
  return Point(x, y)


def turn_lines(lines: list[Line], quarters: int, w: int, h: int) -> list[Line]:
  """Every line turned by ``quarters`` clockwise quarters inside the pre-turn ``w`` x ``h`` view."""
  q = quarters % 4
  if q == 0: return list(lines)
  return [replace(ln, points=[_turn_point(p, q, float(w), float(h)) for p in ln.points]) for ln in lines]


def mirror_lines(lines: list[Line], w: int) -> list[Line]:
  """Every line mirrored left-right inside a ``w``-wide view: ``x -> w - x``."""
  return [replace(ln, points=[Point(float(w) - p.x, p.y) for p in ln.points]) for ln in lines]


def crop_change(old: Rect, new: Rect) -> tuple[bool, float]:
  """``(orientation_changed, scale)`` of a crop window moving from ``old`` to ``new``: an
  landscape/portrait flip (width > height is landscape), else the width ratio."""
  flipped = (old[2] > old[3]) != (new[2] > new[3])
  if flipped or old[2] <= 0: return flipped, 1.0
  return False, new[2] / old[2]


def recrop_lines(lines: list[Line], old: Rect, new: Rect) -> list[Line]:
  """The lines as the browser's crop recalcs them: cleared on a flip, else scaled by the ratio."""
  flipped, scale = crop_change(old, new)
  if flipped: return list()
  if scale == 1: return list(lines)
  return [replace(ln, points=[Point(p.x * scale, p.y * scale) for p in ln.points]) for ln in lines]


def tilt_lines(core, lines: list[Line], turn, degrees: float, px: float, py: float, w: int, h: int):
  """``(applied, lines, turn)`` of a tilt about (px, py) of the shown w x h picture: every line's
  points turn along, the angle stopped where an in-bounds point would leave (core::turnEdit)."""
  flat = [(p.x, p.y) for ln in lines for p in ln.points]
  applied, moved, nxt = core.turn_edit(flat, turn, degrees, px, py, float(w), float(h))
  out, k = list(), 0
  for ln in lines:
    out.append(replace(ln, points=[Point(x, y) for x, y in moved[k:k + len(ln.points)]]))
    k += len(ln.points)
  return applied, out, turn_or_none(nxt)


def rotate_line_at(core, lines: list[Line], n: int, degrees: float, at, w: int, h: int):
  """``(applied, lines)`` with line ``n`` (1 the first, -1 the last) alone turned about ``at``, its
  own centre when ``None``, stopped at the edge (core::rotateLineEdit); ``ValueError`` for no such line."""
  i = line_index(n, len(lines))
  if i is None: raise ValueError("there is no line %d — the picture has %d" % (n, len(lines)))
  applied, moved = core.rotate_line([(p.x, p.y) for p in lines[i].points], degrees, at, float(w), float(h))
  out = list(lines)
  out[i] = replace(lines[i], points=[Point(x, y) for x, y in moved])
  return applied, out


class _LineTurnApi:
  def rotate_line(self, n: int, degrees: float, at: (tuple[float, float] | NoneType) = None) -> "Editor":
    """Turn drawn line ``n`` (1 the first, -1 the last) by ``degrees`` (clockwise > 0) about ``at`` =
    (x, y) in the picture's pixels, its own centre when ``None``; see :meth:`rotate_line_by`.
    Always one history step, so a script's ``@undo`` counts a turn the edge stopped whole."""
    if self.rotate_line_by(n, degrees, at) == 0: self._push(self._current().copy())
    return self

  def rotate_line_by(self, n: int, degrees: float, at: (tuple[float, float] | NoneType) = None) -> float:
    """The turn as one history step, returning the degrees applied: the picture and the other lines
    stay, and the angle stops where a point of the line would leave the picture. Nothing applied
    pushes nothing; a line that is not there raises ``ValueError``."""
    self._require_original()
    if n != int(n): raise ValueError("a line is a whole number: 1 is the first, -1 the last")
    cur = self._current()
    pivot = (float(at[0]), float(at[1])) if at is not None else None
    applied, lines = rotate_line_at(self._get_core(), cur.lines, int(n), float(degrees), pivot, *self._view_dims(cur))
    if applied == 0: return 0.0
    nxt = cur.copy()
    nxt.lines = lines
    self._push(nxt)
    return applied
