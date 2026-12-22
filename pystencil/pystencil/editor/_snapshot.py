"""The editing snapshot and the small value types the whole facade shares."""

from __future__ import annotations

import importlib.resources
import json
from dataclasses import dataclass, field
from typing import Union

from .._ffi.types import NoneType
from ..image import Image
from ..layout import Layout, Line


# Fallback A4 page (cm) if the core has no named page table — matches pipeline.zig's
# `core.namedPageSize("A4") orelse core.Page{ .w = 21.0, .h = 29.7 }`.
_A4_FALLBACK = (21.0, 29.7)

# mediaTypes.json (a build-time copy): `projectImage` names the `.stencil` data URL's media type.
_MEDIA = json.loads(
  importlib.resources.files("pystencil").joinpath("_data/mediaTypes.json").read_text(encoding="utf-8"))


def _project_mime(ext: str) -> str:
  """A listed extension's ``mimeOverrides`` entry, else ``image/<ext>``; any other the fallback."""
  e = ext.lower()
  if e not in _MEDIA["projectImage"]["extensions"]: return _MEDIA["projectImage"]["fallback"]
  return _MEDIA["mimeOverrides"].get(e, _MEDIA["image"]["mimePrefix"] + e)
_BASE64_PREFIX = "base64,"


@dataclass
class _Snapshot:
  """One editing state, the twin of the Zig ``EditState``: ``mirrored`` mirrors the original
  left-right FIRST, then ``rotation`` turns it 0..3 clockwise quarters; ``crop`` is ``(x, y, w, h)``
  in rotated-original pixel space or ``None``; ``filter_mode`` is "none"|"bw"|"sepia"|"custom"|
  "invert"|"contour", ``filter_color`` the custom hex; ``turn`` is the image turn over the
  cropped picture, ``(degrees, dx, dy)`` or ``None`` (``pystencil._ffi.turn``)."""

  rotation: int = 0
  mirrored: bool = False
  crop: (tuple[int, int, int, int] | NoneType) = None
  filter_mode: str = ""
  filter_color: str = ""
  lines: list[Line] = field(default_factory=list)
  turn: (tuple[float, float, float] | NoneType) = None
  #: The points ``lines`` holds, counted as the state is pushed (the history's points cap).
  points: int = field(default=0, compare=False, repr=False)

  def copy(self) -> "_Snapshot":
    """A shallow-but-safe clone: the line list is copied so appends don't alias."""
    return _Snapshot(
      rotation=self.rotation,
      mirrored=self.mirrored,
      crop=self.crop,
      filter_mode=self.filter_mode,
      filter_color=self.filter_color,
      lines=list(self.lines),
      turn=self.turn,
      points=self.points,
    )


def _evictions(states: list[_Snapshot], max_steps: int, max_points: int) -> int:
  """How many edits after the pristine [0] drop off the front, oldest first: while more than
  ``max_steps`` states stand or, the newest aside, their points exceed ``max_points`` — the
  CLI's ``evictions``, core HistoryStack's rule."""
  total = sum(s.points for s in states)
  drop = 0
  while len(states) - drop > max_steps or (len(states) - drop > 2 and total > max_points):
    total -= states[1 + drop].points
    drop += 1
  return drop


def _clean_keywords(kw) -> list[str]:
  """Trimmed keywords, empties and non-strings dropped — port of project/file.js ``cleanKeywords``;
  no dedupe or case-folding, so a ``.stencil`` round-trip keeps the exact tag list."""
  if not isinstance(kw, list): return []
  return [k.strip() for k in kw if isinstance(k, str) and k.strip()]


def _sniff_image_ext(data: bytes) -> (str | NoneType):
  """Best-effort image format from magic bytes (for a lossless save when there's no filename)."""
  if data[:8] == b"\x89PNG\r\n\x1a\n": return "png"
  if data[:2] == b"\xff\xd8": return "jpg"
  if data[:6] in (b"GIF87a", b"GIF89a"): return "gif"
  if data[:4] == b"RIFF" and data[8:12] == b"WEBP": return "webp"
  if data[:2] == b"BM": return "bmp"
  return None


LoadSource = Union[str, bytes, bytearray, Image]
LayoutLike = Union[Layout, dict, str, list[Line]]
