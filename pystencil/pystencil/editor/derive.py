"""The derived view, in the CLI ``rebuild()`` order, and the page metrics it rests on; the
geometry helpers are ported one-to-one from ``session.zig`` / ``pipeline.zig``."""

from __future__ import annotations

from .._ffi.pagefit import DEFAULT_PAGE_FIT, PAGE_ANCHORS, PAGE_FIT_MODES, anchor_name, fit_name
from .._ffi.types import NoneType
from ..image import Image
from ._snapshot import _A4_FALLBACK, _Snapshot

CropRect = tuple[int, int, int, int]


class _DeriveApi:
  def result(self, with_lines: bool = True) -> Image:
    """The current view: mirror → rotate → crop → tilt → filter → rasterize lines (``with_lines=False``
    skips the lines). Memoized on :attr:`revision`; every caller gets its own buffer copy."""
    return self._view(with_lines).copy()

  def _view(self, with_lines: bool = True) -> Image:
    """The memoized view itself, borrowed: read it (encode, measure), never write to it."""
    key = (self._revision, bool(with_lines))
    if self._result is not None and self._result[0] == key: return self._result[1]
    orig = self._require_original()
    core = self._get_core()
    snap = self._current()
    img = orig
    if snap.mirrored: img = Image(img.width, img.height, core.mirror_image_rgba(img.data, img.width, img.height))
    if snap.rotation % 4 != 0:
      data = core.rotate_image_rgba(img.data, img.width, img.height, snap.rotation)
      rot_w, rot_h = core.rotated_dims(img.width, img.height, snap.rotation)
      img = Image(rot_w, rot_h, data)
    # 2. crop (rect is in rotated-original space, which equals img's space here)
    if snap.crop is not None:
      cx, cy, cw, ch = self._clamp_rect(snap.crop, img.width, img.height)
      data = core.crop_image_rgba(img.data, img.width, img.height, cx, cy, cw, ch)
      img = Image(cw, ch, data)
    if snap.turn: img = Image(img.width, img.height, core.turn_image_rgba(img.data, img.width, img.height, snap.turn))
    lines = snap.lines if with_lines else []
    filtered = bool(snap.filter_mode) and snap.filter_mode.lower() != "none"
    # Filters and lines draw in place; the steps above hand back fresh buffers.
    if img is orig and (filtered or lines): img = orig.copy()
    if filtered:
      if snap.filter_mode.lower() == "contour":
        core.apply_contour(img.data, img.width, img.height)
      else:
        is_custom = snap.filter_mode.lower() == "custom"
        arg = snap.filter_color if is_custom else snap.filter_mode
        if arg:
          tint = core.parse_color(arg) or (0, 0, 0, 255)
          core.apply_filter(arg, img.data, img.pixel_count, (tint[0], tint[1], tint[2]))
    for line in lines:
      points = [(p.x, p.y) for p in line.points]
      core.rasterize_line(
        img.data, img.width, img.height, points, line.color, line.thickness,
        line.point_size, line.style, line.locked, line.fill_color, line.point_color,
      )
    self._result = (key, img)
    return img


  def set_page_format(
    self,
    name: str,
    width: (float | NoneType) = None,
    height: (float | NoneType) = None,
  ) -> "Editor":
    """Set the page format, as the console's ``/format``: a name matched case-insensitively and
    stored canonical ("b5" → "B5"), ``"custom"`` with ``width``/``height`` in cm within
    0.1–500, or "" to clear it. An unknown name raises ``ValueError``; the format rides the
    layout's ``pageSize``/``customPageWidth``/``customPageHeight``."""
    spec = (name or "").strip()
    if not spec:
      self._page_size = ""
      self._custom_page_width = 0.0
      self._custom_page_height = 0.0
      return self
    if spec.lower() == "custom":
      w = float(width or 0.0)
      h = float(height or 0.0)
      # Pinned custom-page range (port of the console's parseCmDim): 0.1–500 cm. The inclusive
      # comparisons are False for NaN, so json.dumps can never emit non-RFC-8259 `NaN`.
      if not (0.1 <= w <= 500.0 and 0.1 <= h <= 500.0):
        raise ValueError(
          "custom page format needs width + height in cm within 0.1-500"
        )
      self._page_size = "custom"
      self._custom_page_width = w
      self._custom_page_height = h
      return self
    canonical = self._get_core().canonical_page_format(spec)
    if canonical is None:
      raise ValueError(
        "unknown page format %r — valid names: %s"
        % (name, ", ".join(self._get_core().page_formats()))
      )
    self._page_size = canonical
    self._custom_page_width = 0.0
    self._custom_page_height = 0.0
    return self

  @property
  def page_format(self) -> str:
    """The page format name ("A4"/"B5"/.../"custom"), or "" when unset."""
    return self._page_size

  @property
  def custom_page_width(self) -> float:
    """The custom page width in cm (0.0 when unset / a named format is picked)."""
    return self._custom_page_width

  @property
  def custom_page_height(self) -> float:
    """The custom page height in cm (0.0 when unset / a named format is picked)."""
    return self._custom_page_height


  def _view_dims(self, snap: _Snapshot) -> tuple[int, int]:
    """Dimensions of the view a snapshot derives (rotation then crop; filter/lines keep dims)."""
    orig = self._original
    w, h = orig.width, orig.height
    if snap.rotation % 4 != 0: w, h = self._get_core().rotated_dims(w, h, snap.rotation)
    if snap.crop is not None:
      _, _, cw, ch = self._clamp_rect(snap.crop, w, h)
      w, h = cw, ch
    return (w, h)

  @staticmethod
  def _clamp_rect(
    rect: CropRect, w: int, h: int
  ) -> CropRect:
    """Clamp a rect to lie within a ``w``×``h`` image (port of ``clampRect``)."""
    x, y, rw, rh = rect
    rw = max(1, min(rw, w))
    rh = max(1, min(rh, h))
    x = max(0, min(x, w - rw))
    y = max(0, min(y, h - rh))
    return (x, y, rw, rh)

  def _fit_page(self, name: str, w: int, h: int, cw: float = 0.0, ch: float = 0.0) -> tuple[float, float]:
    """A format's page (cm) for a ``w``x``h`` image under the page fit — ``crop`` lays a named
    page on its side for a landscape image (``page.namedPageForImage``), custom passes through."""
    dims = self._get_core().page_fit_dimensions(name, w, h, cw, ch, self._page_fit)
    if dims[0] > 0 and dims[1] > 0: return dims
    return self._fit_page("A4", w, h) if name != "A4" else _A4_FALLBACK

  def _page_for_image(self, w: int, h: int) -> tuple[float, float]:
    """Page size (cm) for crop metrics — port of ``pipeline.pageForImage``: A4 oriented to the
    image under every page fit, which never changes a crop."""
    dims = self._get_core().page_fit_dimensions("A4", w, h, 0.0, 0.0, DEFAULT_PAGE_FIT)
    return dims if dims[0] > 0 and dims[1] > 0 else _A4_FALLBACK

  def _page_cm(self) -> tuple[float, float]:
    """The page in cm this project's names resolve to — port of ``page.pageCmFor``: custom
    dims as picked, a named format oriented by the fit, else the A4 default.
    """
    w, h = self.image_size if self._original is not None else (0, 0)
    name = self._page_size
    if name.lower() == "custom" and self._custom_page_width > 0 and self._custom_page_height > 0:
      return self._fit_page("custom", w, h, self._custom_page_width, self._custom_page_height)
    if not name or name.lower() == "custom": return self._fit_page("A4", w, h)
    return self._fit_page(name, w, h)

  def page_mapping(self) -> tuple[float, float, float, float]:
    """``(sx, sy, ox, oy)`` mapping a view pixel onto :meth:`_page_cm`: page = o + s * pixel."""
    w, h = self.image_size if self._original is not None else (0, 0)
    pw, ph = self._page_cm()
    return self._get_core().page_mapping(pw, ph, w, h, self._page_fit, self._page_anchor)

  def pixel_to_page(self, x: float, y: float) -> tuple[float, float]:
    """A view pixel in page cm before any formula, from the page's top-left."""
    sx, sy, ox, oy = self.page_mapping()
    return (ox + sx * x, oy + sy * y)

  def set_page_fit(self, fit: str, anchor: (str | NoneType) = None) -> "Editor":
    """Set how the image maps onto the page (``PAGE_FIT_MODES``) and, optionally, the place
    anchor (``PAGE_ANCHORS``); an unknown name raises ``ValueError`` and changes nothing."""
    name = fit_name(fit)
    if name is None:
      raise ValueError("unknown page fit %r — valid: %s" % (fit, ", ".join(PAGE_FIT_MODES)))
    if anchor is not None: self.set_page_anchor(anchor)
    self._page_fit = name
    return self

  def set_page_anchor(self, anchor: str) -> "Editor":
    """Set where a ``place*`` fit sits the image on the page; ignored by the other fits."""
    name = anchor_name(anchor)
    if name is None:
      raise ValueError("unknown page anchor %r — valid: %s" % (anchor, ", ".join(PAGE_ANCHORS)))
    self._page_anchor = name
    return self

  @property
  def page_fit(self) -> str:
    return self._page_fit

  @property
  def page_anchor(self) -> str:
    return self._page_anchor

  @staticmethod
  def _build_crop_spec(
    x1: (float | NoneType),
    y1: (float | NoneType),
    x2: (float | NoneType),
    y2: (float | NoneType),
  ) -> str:
    parts: list[str] = list()
    if x1 is not None: parts.append("x1=%s" % x1)
    if y1 is not None: parts.append("y1=%s" % y1)
    if x2 is not None: parts.append("x2=%s" % x2)
    if y2 is not None: parts.append("y2=%s" % y2)
    return " ".join(parts)
