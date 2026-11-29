"""How the image sits on its page: the PAGE_FIT names and the two core calls behind them.

Twin of ``browser/js/core/parse/pageFit.js`` over ``stencil_cli_pageFitDimensions`` /
``stencil_cli_pageMapping`` (``core/page/pageMetrics.hpp``); the name tuples mirror
``common/config/constants.json`` ``PAGE_FIT``, pinned by ``tests/editor/test_editor_page_fit.py``.
"""

from __future__ import annotations

import ctypes

from .marshal import _encode
from .types import NoneType

PAGE_FIT_MODES = ("crop", "fitPortrait", "fitLandscape", "placePortrait", "placeLandscape")
PAGE_ANCHORS = ("center", "bottomLeft", "bottomRight", "topLeft", "topRight",
                "bottomCenter", "topCenter", "leftCenter", "rightCenter")
DEFAULT_PAGE_FIT = "crop"
DEFAULT_PAGE_ANCHOR = "center"

_d = ctypes.c_double


def fit_name(name) -> (str | NoneType):
  """``name`` in any case as the table spells it, or None when it names no fit."""
  return __lookup(PAGE_FIT_MODES, name)


def anchor_name(name) -> (str | NoneType):
  return __lookup(PAGE_ANCHORS, name)


def __lookup(table: tuple[str, ...], name) -> (str | NoneType):
  low = name.strip().lower() if isinstance(name, str) else None
  return next((n for n in table if n.lower() == low), None)


PLACE_FITS = frozenset(("placePortrait", "placeLandscape"))


def is_place_fit(fit: str) -> bool:
  return fit in PLACE_FITS


class PageFitOps:
  """The page-fit half of :class:`pystencil.core.Core`. Requires ``self._lib``."""

  def page_fit_dimensions(self, name: str, canvas_w: int, canvas_h: int, custom_w: float,
                          custom_h: float, fit: str) -> tuple[float, float]:
    """The page (cm) a format takes under ``fit`` for a ``canvas_w``x``canvas_h`` image;
    ``"custom"`` reads the custom dims, an unknown name is (0, 0)."""
    out_w, out_h = _d(), _d()
    self._lib.stencil_cli_pageFitDimensions(
      _encode(name), int(canvas_w), int(canvas_h), _d(custom_w), _d(custom_h), _encode(fit),
      ctypes.byref(out_w), ctypes.byref(out_h))
    return (out_w.value, out_h.value)

  def page_mapping(self, page_w: float, page_h: float, canvas_w: int, canvas_h: int,
                   fit: str, anchor: str) -> tuple[float, float, float, float]:
    """``(sx, sy, ox, oy)``: page cm = o + s * pixel, origin at the page's top-left."""
    out = (_d * 4)()
    self._lib.stencil_cli_pageMapping(_d(page_w), _d(page_h), int(canvas_w), int(canvas_h),
                                      _encode(fit), _encode(anchor), out)
    return (out[0], out[1], out[2], out[3])
