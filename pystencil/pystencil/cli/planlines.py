"""The lines an executor shows after each planned ``layout``, as the planner keeps them: a plan's
``layout`` REPLACES the drawn lines (llm-contract §2), so each one carries the whole set. They
follow a crop by ``core::cropChange`` as the run's marks do, and a layout document's lines are
read by the parser the run reads them with. Twin of ``cli/src/script/plan/lines.zig``.
"""

from __future__ import annotations

from .. import _net
from .._ffi.turn import line_index
from ..editor._lines import crop_change
from ..layout import Layout

# limits.MAX_LAYOUT_LINES of common/config/llm/opRegistry.json: the most one layout holds;
# tests/test_canonical_drift.py pins it.
MAX_LINES = 200


class PlanRefused(Exception):
  """Why a block cannot be planned: the op it stopped at, a diagnostic code and message."""

  def __init__(self, op, code: str, message: str) -> None:
    super().__init__(message)
    self.op, self.code, self.message = op, code, message


def shape_of(line) -> dict:
  """A parsed layout line in the planner's own shape: its points one flat x, y list."""
  points = list()
  for p in line.points: points += [p.x, p.y]
  return {"points": points, "color": line.color, "style": line.style,
          "fill_color": line.fill_color, "point_color": line.point_color,
          "thickness": line.thickness, "point_size": line.point_size, "locked": line.locked}


def recropped(lines: list, old: tuple, new: tuple) -> list:
  """``lines`` after a crop moved the window from ``old`` to ``new``, as the run's marks move."""
  flipped, scale = crop_change(old, new)
  if flipped: return list()
  if scale == 1: return lines
  return [dict(line, points=[v * scale for v in line["points"]]) for line in lines]


def document(src: str, is_url: bool) -> tuple:
  """A layout document's lines, or why they did not load, as ``(lines, reason)``: read, or
  fetched through the guard the run fetches it with, then parsed as the run parses it."""
  try:
    if is_url: text = _net._fetch(src, strict=False).decode("utf-8")
    else:
      with open(src, "r", encoding="utf-8") as handle:
        text = handle.read()
  except (OSError, ValueError):
    return None, "the fetch failed" if is_url else "the file cannot be read"
  try:
    layout = Layout.from_json(text)
  except (ValueError, TypeError, KeyError, AttributeError):
    return None, "it is not layout JSON"
  return [shape_of(line) for line in layout.lines], ""


def tilted(lines: list, core, degrees: float, px: float, py: float, dims: tuple) -> list:
  """``lines`` after a tilt about (px, py) of the ``dims`` picture: turned by the angle the
  executor's edge stop leaves (core::turnEdit), every line's points along."""
  flat = [(ln["points"][k], ln["points"][k + 1]) for ln in lines for k in range(0, len(ln["points"]) - 1, 2)]
  _, moved, _ = core.turn_edit(flat, None, degrees, px, py, float(dims[0]), float(dims[1]))
  out, at = list(), 0
  for ln in lines:
    n = len(ln["points"]) // 2
    out.append(dict(ln, points=[v for xy in moved[at:at + n] for v in xy]))
    at += n
  return out


def spun(op, lines: list, core, r: list, dims: tuple) -> list:
  """``lines`` with the one ``r`` = [n, degrees] or [n, degrees, x, y] names turned alone, as the
  run turns it; a line the script never drew refuses."""
  n = int(r[0])
  i = line_index(n, len(lines))
  if i is None:
    raise PlanRefused(op, "E_PLAN_NO_LINE", "there is no line %d — a plan knows only the lines its "
                      "script draws, and %d show here" % (n, len(lines)))
  xy = lines[i]["points"]
  _, moved = core.rotate_line(list(zip(xy[::2], xy[1::2])), r[1], tuple(r[2:4]) if len(r) >= 4 else None,
                              float(dims[0]), float(dims[1]))
  out = list(lines)
  out[i] = dict(lines[i], points=[v for p in moved for v in p])
  return out
