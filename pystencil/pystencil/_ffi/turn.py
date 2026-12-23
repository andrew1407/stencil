"""The image turn over the core: a turn is ``(degrees, dx, dy)`` — shown = R(degrees)(source − c)
+ c + (dx, dy), c the picture's centre, degrees clockwise in (−180, 180]. Twin of
``browser/js/core/parse/turnGeometry.js`` over ``core/geometry/turnGeometry.hpp``; ``None``
stands for no turn, as the layout's absent ``imageTurn`` does.
"""

from __future__ import annotations

import ctypes
from array import array
from itertools import chain

from .marshal import _check_dims
from .types import NoneType
from .._raster import bands

Turn = tuple[float, float, float]
NO_TURN: Turn = (0.0, 0.0, 0.0)
# |v| under this is zero (core TURN_EPS).
TURN_EPS = 1e-9

_t3 = ctypes.c_double * 3


def is_turned(t: (Turn | NoneType)) -> bool:
  return t is not None and any(abs(v) >= TURN_EPS for v in t)


def turn_or_none(t: (Turn | NoneType)) -> (Turn | NoneType):
  return (float(t[0]), float(t[1]), float(t[2])) if is_turned(t) else None


def line_index(n: int, count: int) -> (int | NoneType):
  """The 0-based index of a directive's line ``n`` — 1 the first, -1 the last — or None past ``count``."""
  if n == 0 or abs(n) > count: return None
  return n - 1 if n > 0 else count + n


def _out(arr) -> Turn:
  return (arr[0], arr[1], arr[2])


class TurnOps:
  """The turn half of :class:`pystencil.core.Core`. Requires ``self._lib``."""

  def turn_about(self, t: (Turn | NoneType), by: float, px: float, py: float, w: float, h: float) -> Turn:
    """``t`` turned ``by`` more degrees about the shown point (px, py) of a w x h picture."""
    out = _t3()
    self._lib.stencil_cli_turnAbout(_t3(*(t or NO_TURN)), by, px, py, w, h, out)
    return _out(out)

  def turn_quarter(self, t: (Turn | NoneType), clockwise: bool) -> Turn:
    """The same turn after a quarter turn of the whole picture: the shift turns with it."""
    out = _t3()
    self._lib.stencil_cli_turnQuarter(_t3(*(t or NO_TURN)), 1 if clockwise else 0, out)
    return _out(out)

  def turn_mirror(self, t: (Turn | NoneType)) -> Turn:
    """The same turn after a left-right flip of the whole picture: ``(−degrees, −dx, dy)``."""
    out = _t3()
    self._lib.stencil_cli_turnMirror(_t3(*(t or NO_TURN)), out)
    return _out(out)

  def turn_edit(self, points: list[tuple[float, float]], t: (Turn | NoneType), by: float,
                px: float, py: float, w: float, h: float) -> tuple[float, list[tuple[float, float]], Turn]:
    """``(applied, points, turn)``: ``by`` degrees about (px, py), stopped where an in-bounds
    point would leave the w x h picture; the points and the turn turned by what was applied."""
    xy = array("d", chain.from_iterable(points))
    n = len(xy) // 2
    flat = (ctypes.c_double * len(xy)).from_buffer(xy) if n else None
    tt = _t3(*(t or NO_TURN))
    applied = self._lib.stencil_cli_turnEdit(flat, n, tt, by, px, py, w, h)
    return applied, [(xy[2 * i], xy[2 * i + 1]) for i in range(n)], _out(tt)

  def rotate_line(self, points: list[tuple[float, float]], by: float, at: (tuple[float, float] | NoneType),
                  w: float, h: float) -> tuple[float, list[tuple[float, float]]]:
    """``(applied, points)``: one line's points turned alone about ``at``, their bbox centre when
    ``None``, stopped as :meth:`turn_edit` stops."""
    if not points: return by, list()
    n = len(points)
    flat = (ctypes.c_double * (2 * n))(*chain.from_iterable(points))
    pivot = (ctypes.c_double * 2)(*at) if at is not None else None
    applied = self._lib.stencil_cli_rotateLine(flat, n, by, pivot, w, h)
    return applied, [(flat[2 * i], flat[2 * i + 1]) for i in range(n)]

  def turn_image_rgba(self, src: (bytes | bytearray), w: int, h: int, t: Turn) -> bytearray:
    """``src`` (w x h) under the turn, at its own size, what it uncovers transparent."""
    _check_dims(src, w, h, "turn_image_rgba source")
    bands.turn(self._lib, src, w, h, _t3(*t), dst := bytearray(w * h * 4))
    return dst
