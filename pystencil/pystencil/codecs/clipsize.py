"""A reply clip's frame size (``llm-chat.md`` §14.6) straight from its container header: a GIF's
logical screen, an MP4's first visual track (``moov/trak/tkhd``), a WebM's first video track
(``Segment/Tracks/TrackEntry/Video`` PixelWidth/PixelHeight). Twin of ``cli/src/imageHeader/clipSize.zig``.
"""

from __future__ import annotations

from typing import Any

from .sniff import image_dimensions

_MP4_PATH = (b"moov", b"trak")
# EBML ids: Segment, Tracks, TrackEntry, Video (descended in that order); PixelWidth, PixelHeight.
_WEBM_PATH = (0x18538067, 0x1654AE6B, 0xAE, 0xE0)
_PIXEL_WIDTH, _PIXEL_HEIGHT = 0xB0, 0xBA


def frame_size(media_type: str, data: bytes) -> Any:
  """``(width, height)`` of ``data`` as ``media_type`` when its header names one, else None."""
  # A view, so stepping over a box or an element (an `mdat`, a Cluster) copies none of it.
  if media_type == "video/mp4":
    size = _mp4_boxes(memoryview(data), 0)
  elif media_type == "video/webm":
    w, h = _webm_elements(memoryview(data), 0)
    size = (w, h) if w is not None and h is not None else None
  else:
    size = image_dimensions(data)
  return size if size and size[0] > 0 and size[1] > 0 else None


def _be(b: bytes, at: int, n: int) -> Any:
  return int.from_bytes(b[at:at + n], "big") if at + n <= len(b) else None


def _mp4_boxes(b: bytes, depth: int) -> Any:
  at = 0
  while at + 8 <= len(b):
    size, kind, header = _be(b, at, 4), b[at + 4:at + 8], 8
    if size == 1:
      size, header = _be(b, at + 8, 8), 16
      if size is None: return None
    elif size == 0:
      size = len(b) - at
    if size < header or at + size > len(b): return None
    body = b[at + header:at + size]
    found = None
    if depth < len(_MP4_PATH):
      if kind == _MP4_PATH[depth]: found = _mp4_boxes(body, depth + 1)
    elif kind == b"tkhd":
      found = _tkhd_size(body)
    if found: return found
    at += size
  return None


def _tkhd_size(body: bytes) -> Any:
  """16.16 fixed point after the version's times and the matrix; an audio track is 0x0."""
  if not body: return None
  at = 88 if body[0] == 1 else 76
  w, h = _be(body, at, 4), _be(body, at + 4, 4)
  if w is None or h is None: return None
  w, h = w >> 16, h >> 16
  return (w, h) if w > 0 and h > 0 else None


def _vint(b: bytes, at: int, mask: bool) -> Any:
  if at >= len(b): return None
  length = 9 - b[at].bit_length()
  if length > 8: return None
  raw = _be(b, at, length)
  if raw is None: return None
  return (raw & ((1 << (7 * length)) - 1) if mask else raw, length)


def _webm_elements(b: bytes, depth: int) -> tuple:
  """The first PixelWidth and PixelHeight down the path from ``depth``; an unknown-size element on
  the path reads to the end of ``b``."""
  width = height = None
  at = 0
  while at < len(b) and (width is None or height is None):
    ident, size = _vint(b, at, False), None
    if ident is not None: size = _vint(b, at + ident[1], True)
    if size is None: break
    start = at + ident[1] + size[1]
    unknown = size[0] == (1 << (7 * size[1])) - 1
    end = len(b) if unknown else min(start + size[0], len(b))
    if start > end: break
    body = b[start:end]
    if depth < len(_WEBM_PATH) and _WEBM_PATH[depth] == ident[0]:
      w, h = _webm_elements(body, depth + 1)
      width, height = width if width is not None else w, height if height is not None else h
    elif depth == len(_WEBM_PATH) and ident[0] in (_PIXEL_WIDTH, _PIXEL_HEIGHT):
      value = int.from_bytes(body[:4], "big")
      if ident[0] == _PIXEL_WIDTH and width is None: width = value
      if ident[0] == _PIXEL_HEIGHT and height is None: height = value
    elif unknown:
      break
    at = end
  return width, height
