"""The chainable edits: rotation, tilt, flip, crop, filter/tint and the x/y coordinate formulas."""

from __future__ import annotations

from .._ffi.formula import FormulaContext
from .._ffi.types import NoneType
from .._ffi.turn import turn_or_none
from ._lines import mirror_lines, recrop_lines, tilt_lines, turn_lines


class _EditApi:
  def rotate(self, quarters: int) -> "Editor":
    """Rotate by ``quarters`` clockwise quarter-turns; the crop and the drawn lines ride along,
    the lines turning inside the pre-turn view as the browser's rotate turns them."""
    self._require_original()
    core = self._get_core()
    cur = self._current()
    nxt = cur.copy()
    orig = self._original
    if cur.crop is not None:
      crop, q = cur.crop, core.normalize_quarters(cur.rotation)
      for _ in range(core.normalize_quarters(quarters)):
        crop, q = core.rotate_edit_quarter(crop, q, orig.width, orig.height, True)
      nxt.crop = crop
    nxt.lines = turn_lines(cur.lines, quarters, *self._view_dims(cur))
    for _ in range(core.normalize_quarters(quarters) if cur.turn else 0):
      nxt.turn = core.turn_quarter(nxt.turn, True)
    nxt.turn = turn_or_none(nxt.turn)
    nxt.rotation = core.normalize_quarters(cur.rotation + quarters)
    self._push(nxt)
    return self

  def flip(self) -> "Editor":
    """Mirror the shown view left-right; the crop reflects, the turn negates and the drawn lines
    mirror inside the view, as the browser's flip carries them."""
    self._require_original()
    core = self._get_core()
    cur = self._current()
    nxt = cur.copy()
    orig = self._original
    if cur.crop is not None:
      nxt.crop, _ = core.mirror_edit(cur.crop, cur.rotation, orig.width, orig.height)
    nxt.lines = mirror_lines(cur.lines, self._view_dims(cur)[0])
    nxt.turn = turn_or_none(core.turn_mirror(cur.turn)) if cur.turn else None
    nxt.rotation = core.normalize_quarters(-cur.rotation)
    nxt.mirrored = not cur.mirrored
    self._push(nxt)
    return self

  def tilt(self, degrees: float, at: (tuple[float, float] | NoneType) = None) -> "Editor":
    """Tilt the shown picture by ``degrees`` (clockwise > 0) about ``at`` = (x, y) in its pixels,
    the centre when ``None``; see :meth:`tilt_by`. Always one history step, so a script's
    ``@undo`` counts a tilt the edge stopped whole."""
    if self.tilt_by(degrees, at) == 0: self._push(self._current().copy())
    return self

  def tilt_by(self, degrees: float, at: (tuple[float, float] | NoneType) = None) -> float:
    """The tilt as one history step, returning the degrees applied: it keeps the picture's size,
    the uncovered corners go transparent, and the drawn lines turn along — the angle stops where
    an in-bounds line point would leave the picture. Nothing applied pushes nothing."""
    self._require_original()
    cur = self._current()
    w, h = self._view_dims(cur)
    px, py = (float(at[0]), float(at[1])) if at is not None else (w / 2, h / 2)
    applied, lines, turn = tilt_lines(self._get_core(), cur.lines, cur.turn, float(degrees), px, py, w, h)
    if applied == 0: return 0.0
    nxt = cur.copy()
    nxt.lines, nxt.turn = lines, turn
    self._push(nxt)
    return applied

  @property
  def image_turn(self) -> (dict | NoneType):
    """The image turn as the layout's ``imageTurn`` carries it, or ``None`` when untilted."""
    t = self._current().turn if self._original is not None else None
    return {"degrees": t[0], "dx": t[1], "dy": t[2]} if t else None

  def rotate_left(self) -> "Editor":
    return self.rotate(-1)

  def rotate_right(self) -> "Editor":
    return self.rotate(1)

  def crop(
    self,
    spec: (str | NoneType) = None,
    *,
    x1: (float | NoneType) = None,
    y1: (float | NoneType) = None,
    x2: (float | NoneType) = None,
    y2: (float | NoneType) = None,
    landscape: bool = False,
  ) -> "Editor":
    """Crop the current view by a crop spec, or one built from the given edges.

    The spec resolves against the CURRENT view's size and page metrics
    (``pipeline.resolveCropSpec``), then composes into rotated-original space like
    ``session.applyCrop``. An unparseable spec is a no-op, as in the CLI.
    """
    self._require_original()
    if spec is None: spec = self._build_crop_spec(x1, y1, x2, y2)
    rect = self.resolve_crop_rect(spec, landscape=landscape)
    if rect is None:
      return self
    return self.crop_rect(*rect)

  def crop_rect(self, x: int, y: int, w: int, h: int) -> "Editor":
    """Crop to an already-resolved sub-rect of the CURRENT view (``session.applyCrop``).

    The view is rotate(original) cropped to the live crop, so a sub-rect maps back to
    rotated-original space by origin and is clamped there — never against the spec. The
    lines recalc as the browser's crop recalcs them: cleared when the window flips between
    landscape and portrait, else scaled by the width ratio.
    """
    self._require_original()
    cur = self._current()
    orig = self._original
    space_w, space_h = self._get_core().rotated_dims(orig.width, orig.height, cur.rotation)
    base = cur.crop if cur.crop is not None else (0, 0, space_w, space_h)
    nxt = cur.copy()
    nxt.crop = self._clamp_rect((base[0] + x, base[1] + y, w, h), space_w, space_h)
    nxt.lines = recrop_lines(cur.lines, self._clamp_rect(base, space_w, space_h), nxt.crop)
    self._push(nxt)
    return self

  def resolve_crop_rect(
    self, spec: str, *, landscape: bool = False
  ) -> (tuple[int, int, int, int] | NoneType):
    """The ``(x, y, w, h)`` sub-rect of the current view :meth:`crop` would keep for ``spec``, or
    ``None`` for an unparseable one, without applying it; the LLM executor's §1 re-mapping
    subtracts its origin from later plan coordinates."""
    self._require_original()
    core = self._get_core()
    view_w, view_h = self._view_dims(self._current())
    page_w, page_h = self._page_for_image(view_w, view_h)
    return core.resolve_crop(
      spec, view_w, view_h, view_w / page_w, view_h / page_h,
      page_w, page_h, landscape,
    )

  def set_filter(self, mode: str) -> "Editor":
    """Set the filter mode ("none"|"bw"|"sepia"|"custom"|"invert"|"contour"),
    keeping any custom colour."""
    self._require_original()
    cur = self._current()
    nxt = cur.copy()
    nxt.filter_mode = mode
    self._push(nxt)
    return self

  def set_filter_color(self, color: str) -> "Editor":
    """Set the custom duotone tint (hex); switches the mode to "custom"."""
    self._require_original()
    core = self._get_core()
    # Normalize through the core so "red"/"#f00"/"#ff0000" all land as a #rrggbb hex,
    # matching applyFilterArg's custom branch in the Zig handlers.
    parsed = core.parse_color(color)
    hex_color = "#%02x%02x%02x" % (parsed[0], parsed[1], parsed[2]) if parsed else color
    cur = self._current()
    nxt = cur.copy()
    nxt.filter_mode = "custom"
    nxt.filter_color = hex_color
    self._push(nxt)
    return self

  def apply_filter(self, mode: str) -> "Editor":
    """The CLI's ``/filter``: a named mode ("bw"/"sepia"/"invert"/"contour"/"none", checked first),
    else a colour stored as a custom #rrggbb tint; anything else raises ``ValueError``."""
    low = mode.strip().lower()
    if low in ("bw", "sepia", "invert", "contour", "none"): return self.set_filter(low)
    core = self._get_core()
    parsed = core.parse_color(mode.strip())
    if parsed is None:
      raise ValueError(
        "unknown filter %r — use 'bw', 'sepia', 'invert', 'contour', 'none', "
        "or a colour" % mode
      )
    return self.set_filter_color(mode.strip())

  def set_formula(self, axis: str, expr: str) -> "Editor":
    """Set the x or y coordinate-transform formula (validated by the shared parser; raises
    ValueError on a bad expression). A non-empty formula enables formulas. The expression
    rides the saved layout, where the browser applies it; use apply_formula() to evaluate."""
    ax = "y" if axis == "y" else "x"
    expr = (expr or "").strip()
    if expr and not self._get_core().validate_formula(expr, ax, ctx=self.formula_context()):
      raise ValueError(f"invalid {ax} formula: {expr!r}")
    if ax == "y":
      self._formula_y = expr
    else:
      self._formula_x = expr
    if expr: self._allow_formulas = True
    return self

  def set_allow_formulas(self, on: bool) -> "Editor":
    """Toggle whether formulas apply (keeps the expressions, so re-enabling restores them)."""
    self._allow_formulas = bool(on)
    return self

  @property
  def allow_formulas(self) -> bool:
    return self._allow_formulas

  def formula_context(self) -> FormulaContext:
    """What a formula's names resolve to here: the page in cm and, once an image is open, the
    view's pixels. pystencil shows no display unit, so PAGE_WIDTH reads cm."""
    pw, ph = self._page_cm()
    ctx = FormulaContext(page_width_cm=pw, page_height_cm=ph)
    if self._original is not None:
      w, h = self.image_size
      ctx.image_width, ctx.image_height = float(w), float(h)
    return ctx

  def apply_formula(self, axis: str, value: float, other: (float | NoneType) = None) -> float:
    """Apply the current x or y formula to a coordinate (identity when off/empty/invalid).

    ``other`` is the coordinate on the OTHER axis, so f(x) may read ``y`` and f(y) may read
    ``x``; leave it out and an expression naming the other axis falls back to ``value``.
    """
    ax = "y" if axis == "y" else "x"
    expr = self._formula_y if ax == "y" else self._formula_x
    ctx = self.formula_context()
    setattr(ctx, ax, value)
    if other is not None: setattr(ctx, "y" if ax == "x" else "x", other)
    return self._get_core().apply_formula(expr, ax, value, self._allow_formulas, ctx=ctx)
