"""Layout in and out: drawing lines onto the current snapshot, serializing the
project to browser-compatible layout JSON, and coercing whatever the caller passed.
"""

from __future__ import annotations

import os

from .._ffi.pagefit import DEFAULT_PAGE_ANCHOR, DEFAULT_PAGE_FIT, anchor_name, fit_name
from .._ffi.types import NoneType
from ..layout import Layout, Line, cap_lines
from ..scriptpaths import is_url
from ._snapshot import _Snapshot, LayoutLike
from .source import _SourceApi

# Past any image side; a NaN fails both comparisons against it.
_FINITE = float(2**53)


def _crop_rect(cr) -> (tuple[int, int, int, int] | NoneType):
  """A stored ``cropRect`` {x,y,w,h} in whole pixels, or the legacy {x,y,width,height} older
  projects carry (canonical keys winning); None (no crop) when a member is no finite number, as
  browser/js/core/layout.js normalizeCropRect reads it."""
  if not isinstance(cr, dict): return None
  rect = (cr.get("x"), cr.get("y"), cr["w"] if "w" in cr else cr.get("width"), cr["h"] if "h" in cr else cr.get("height"))
  for v in rect:
    # A JSON integer too long for a float is as unusable as 1e999.
    if isinstance(v, bool) or not isinstance(v, (int, float)) or not -_FINITE < v < _FINITE: return None
  return tuple(int(v) for v in rect)


def _turn_of(t: (dict | NoneType)) -> (tuple[float, float, float] | NoneType):
  return (t["degrees"], t["dx"], t["dy"]) if t else None


class _LayoutApi:
  def draw(self, layout: LayoutLike, combine: bool = True) -> "Editor":
    """Draw a layout's lines (``session.addLines``): appended after the drawn ones and cut at the
    layout caps, or with ``combine=False`` replacing them; the rest of the state stays (see
    :meth:`apply_layout`). ``layout`` is a :class:`Layout`, dict, JSON string, path, URL or Line list.
    """
    self._require_original()
    add = self.__coerce_lines(layout)
    cur = self._current()
    nxt = cur.copy()
    nxt.lines = cap_lines(list(cur.lines) + add) if combine else add
    self._push(nxt)
    return self

  def apply_layout(self, layout: LayoutLike) -> "Editor":
    """ADOPT a layout's rotation, crop, image turn, filter and lines wholesale (``adoptServerLayout``), as
    when reopening a peer's stored project."""
    self._require_original()
    core = self._get_core()
    L = self.__coerce_layout(layout)
    snapshot = _Snapshot(
      rotation=core.normalize_quarters(L.rotation_quarters or 0),
      mirrored=L.mirrored is True,
      crop=_crop_rect(L.crop_rect),
      filter_mode=L.image_filter or "",
      filter_color=L.filter_color or "",
      lines=list(L.lines),
      turn=_turn_of(L.image_turn),
    )
    # The page format is project-level: adopt it raw and unvalidated, exactly like
    # the CLI session's adoptLayoutMeta (an unknown stored name round-trips as-is).
    self._page_size = L.page_size or ""
    self._custom_page_width = L.custom_page_width or 0.0
    self._custom_page_height = L.custom_page_height or 0.0
    self.adopt_page_fit(L, clear=True)
    self._push(snapshot)
    return self


  def adopt_page_fit(self, layout: LayoutLike, clear: bool = False) -> "Editor":
    """Take a layout's ``pageFit`` / ``pageAnchor`` when it names a known one; ``clear=True``
    resets a missing or unknown one to the default instead of keeping the current."""
    L = self.read_layout(layout)
    fit, anchor = fit_name(L.page_fit), anchor_name(L.page_anchor)
    if fit or clear: self._page_fit = fit or DEFAULT_PAGE_FIT
    if anchor or clear: self._page_anchor = anchor or DEFAULT_PAGE_ANCHOR
    return self

  @staticmethod
  def read_layout(layout: LayoutLike) -> Layout:
    """A :class:`Layout` from whatever :meth:`draw` takes (a path or URL is read once)."""
    return _LayoutApi.__coerce_layout(layout)

  def layout(self) -> Layout:
    """The structured layout of the current state (``currentLayoutJson``): the RESULT size, the
    optional fields only when meaningful (as ``server.buildLayout``), ``cropRect`` and the page
    fit and anchor always — at their defaults too, so a reset reaches every peer."""
    orig = self._require_original()
    snap = self._current()
    img_w, img_h = self._view_dims(snap)
    image_filter = None
    if snap.filter_mode and snap.filter_mode.lower() != "none": image_filter = snap.filter_mode
    filter_color = snap.filter_color if snap.filter_color else None
    if snap.crop is not None:
      cx, cy, cw, ch = snap.crop
    else:
      # No explicit crop means the WHOLE rotated original — the GUIs auto-crop a fresh image to
      # the page aspect unless the layout names a cropRect.
      cx, cy = 0, 0
      cw, ch = self._get_core().rotated_dims(orig.width, orig.height, snap.rotation)
    crop_rect = {"x": cx, "y": cy, "w": cw, "h": ch}
    rotation_quarters = snap.rotation if snap.rotation != 0 else None
    return Layout(
      image_width=img_w,
      image_height=img_h,
      lines=list(snap.lines),
      image_filter=image_filter,
      filter_color=filter_color,
      crop_rect=crop_rect,
      rotation_quarters=rotation_quarters,
      mirrored=True if snap.mirrored else None,
      # Page format only when picked; custom dims only when set (mirror pageMeta()).
      page_size=self._page_size or None,
      custom_page_width=self._custom_page_width or None,
      custom_page_height=self._custom_page_height or None,
      page_fit=self._page_fit or DEFAULT_PAGE_FIT,
      page_anchor=self._page_anchor or DEFAULT_PAGE_ANCHOR,
      # allowFormulas only when on; expressions kept whenever non-empty (preserve on off).
      allow_formulas=True if self._allow_formulas else None,
      formula_x=self._formula_x or None,
      formula_y=self._formula_y or None,
      image_turn=self.image_turn,
    )

  def save_layout(self, path: (str | NoneType) = None) -> str:
    """Write the current layout JSON, returning the path written.

    Path semantics (identical to the Zig CLI's ``/layout``):
     * ``*.json`` (case-insensitive) → write to exactly that path.
     * a non-empty path without ``.json`` → treat as a directory/prefix and write
      ``<path>/<project_name>.json`` (without doubling a trailing slash).
     * empty / None → ``<project_name>.json`` in the current directory.
    """
    name = self._name or "layout"
    if path and path.lower().endswith(".json"):
      out_path = path
    elif path:
      sep = "" if path.endswith("/") else "/"
      out_path = "%s%s%s.json" % (path, sep, name)
    else:
      out_path = "%s.json" % name
    text = self.layout().to_json(indent=2)
    with open(out_path, "w", encoding="utf-8") as fh:
      fh.write(text)
    return out_path


  @staticmethod
  def __read_layout_source(src: str) -> str:
    """Layout JSON from inline JSON (as-is), an http(s) URL or an existing file, as the CLI's
    ``/apply``/``-l``; anything else returns unchanged for :meth:`Layout.from_json` to refuse."""
    stripped = src.lstrip()
    if stripped.startswith("{") or stripped.startswith("["): return src
    if is_url(src): return _SourceApi._fetch_url(src).decode("utf-8")
    if os.path.exists(src):
      with open(src, "r", encoding="utf-8") as handle:
        return handle.read()
    return src

  @staticmethod
  def __coerce_layout(layout: LayoutLike) -> Layout:
    """Coerce a Layout|dict|json-str|json-path|url|list[Line] into a :class:`Layout`."""
    if isinstance(layout, Layout): return layout
    if isinstance(layout, str):
      return Layout.from_json(_LayoutApi.__read_layout_source(layout))
    if isinstance(layout, dict): return Layout.from_dict(layout)
    if isinstance(layout, list): return Layout(0, 0, lines=_LayoutApi.__coerce_lines(layout))
    raise TypeError("unsupported layout input: %r" % type(layout))

  @staticmethod
  def __coerce_lines(layout: LayoutLike) -> list[Line]:
    if isinstance(layout, list):
      return [ln if isinstance(ln, Line) else Line.from_dict(ln) for ln in layout]
    return list(_LayoutApi.__coerce_layout(layout).lines)
