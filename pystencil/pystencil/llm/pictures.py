"""The pictures and clips a model reply carries (``llm-providers.md`` §6.6) and where the console puts
them (``llm-chat.md`` §14.5–§14.6): each wire's image and video parts checked against providers.json →
``replyImages``, the rest dropped and counted; a kept one written as it came under its §14.3 name made
free. Twin of ``cli/src/llm/wire/replyImages.zig`` and ``cli/src/console/llm/pictures.zig``.
"""

from __future__ import annotations

import base64
import binascii
import contextlib
import os
import re
from typing import Any, NamedTuple

from ..codecs.clipsize import frame_size
from ..codecs.sniff import image_dimensions
from .config import _PROVIDERS_ASSET

CAPS = _PROVIDERS_ASSET["replyImages"]
GENERATED_IMAGE = "Generated image"
_MAX_SUFFIX = 1000
_BASE_BYTES = 128
_ANY4 = (None, None, None, None)
# Each type's leading bytes; None matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4 is a
# box size, then ftyp and a major brand checked against mp4Brands).
_SIGNATURES = (
  ("image/png", (0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A)),
  ("image/jpeg", (0xFF, 0xD8, 0xFF)),
  ("image/webp", (0x52, 0x49, 0x46, 0x46) + _ANY4 + (0x57, 0x45, 0x42, 0x50)),
  ("image/gif", (0x47, 0x49, 0x46, 0x38, None, 0x61)),
  ("video/mp4", _ANY4 + (0x66, 0x74, 0x79, 0x70)),
  ("video/webm", (0x1A, 0x45, 0xDF, 0xA3)),
)
_B64 = re.compile(r"^[A-Za-z0-9+/]*={0,2}$")
_MEDIA_TYPE = re.compile(r"^[A-Za-z]+/[A-Za-z0-9.+-]+$")


class Picture(NamedTuple):
  """A written picture or clip: its path, bytes, sniffed type and size (0x0: a clip's container
  names none)."""
  path: str
  data: bytes
  media_type: str
  width: int
  height: int

  @property
  def clip(self) -> bool:
    return is_clip_type(self.media_type)


def is_clip_type(media_type: str) -> bool:
  """A clip (GIF, MP4, WebM) rather than a still picture (``llm-chat.md`` §14.6)."""
  return media_type in CAPS["clipTypes"]


def _decode(b64: str) -> bytes:
  """Padded base64, tolerating non-zero trailing bits as ``atob`` does."""
  return binascii.a2b_base64(b64)


def _signed(kind: str, head: bytes) -> bool:
  if kind == "image/gif": return head[4:5] in (b"7", b"9")
  if kind == "video/mp4": return head[8:12].decode("latin-1") in CAPS["mp4Brands"]
  return True


def _matches(sig: tuple, head: bytes) -> bool:
  return len(head) >= len(sig) and all(b is None or head[i] == b for i, b in enumerate(sig))


def _sniff(head: bytes) -> Any:
  return next(
    (kind for kind, sig in _SIGNATURES if kind in CAPS["mediaTypes"] and _matches(sig, head) and _signed(kind, head)),
    None,
  )


def reply_image(declared: Any, data: Any) -> Any:
  """One candidate → ``(media_type, base64)``, or None. A declared type must agree with the bytes."""
  if not isinstance(data, str): return None
  b64 = "".join(data.split())
  if len(b64) < 16 or len(b64) % 4 or not _B64.match(b64): return None
  decoded = len(b64) // 4 * 3 - (len(b64) - len(b64.rstrip("=")))
  if decoded > CAPS["maxClipBytes"]: return None
  head = b64[:16].rstrip("=")
  kind = _sniff(_decode(head + "=" * (-len(head) % 4)))
  if kind is None: return None
  if isinstance(declared, str) and declared and declared.lower() != kind: return None
  if not is_clip_type(kind) and decoded > CAPS["maxBytes"]: return None
  return (kind, b64)


def reply_image_url(url: Any) -> Any:
  """A ``data:<type>;base64,`` URL candidate; any other URL is never fetched."""
  if not isinstance(url, str): return None
  url = url.strip()
  if url[:5].lower() != "data:": return None
  kind, semi, tail = url[5:].partition(";")
  if not semi or not _MEDIA_TYPE.match(kind) or tail[:7].lower() != "base64,": return None
  return reply_image(kind, tail[7:])


def _field(v: Any, key: str) -> Any:
  return v.get(key) if isinstance(v, dict) else None


def _list(v: Any) -> list:
  return v if isinstance(v, list) else []


def first_message(payload: Any) -> Any:
  choices = _field(payload, "choices")
  return _field(choices[0], "message") if isinstance(choices, list) and choices else None


def _openai_part(p: Any) -> Any:
  iu = _field(p, "video_url" if _field(p, "type") == "video_url" else "image_url")
  return reply_image_url(iu if isinstance(iu, str) else _field(iu, "url"))


def _anthropic_block(b: Any) -> Any:
  s = _field(b, "source")
  if _field(s, "type") != "base64": return None
  return reply_image(_field(s, "media_type"), _field(s, "data"))


def _candidates(wire: str, payload: Any) -> list:
  if wire == "ollama":
    return [reply_image(None, d) for d in _list(_field(_field(payload, "message"), "images"))]
  if wire == "openai":
    msg = first_message(payload)
    parts = [p for p in _list(_field(msg, "content")) if _field(p, "type") in ("image_url", "video_url")]
    return [_openai_part(p) for p in parts + _list(_field(msg, "images"))]
  if wire == "server":
    return [reply_image(_field(i, "mediaType"), _field(i, "data")) for i in _list(_field(payload, "images"))]
  if wire == "anthropic":
    return [_anthropic_block(b) for b in _list(_field(payload, "content")) if _field(b, "type") == "image"]
  return []


def reply_images(wire: str, payload: Any) -> tuple[list, int]:
  """A parsed reply on ``wire`` → its kept ``(media_type, base64)`` pictures (at most ``maxCount``,
  reply order) and the count dropped."""
  kept: list = list()
  dropped = 0
  for c in _candidates(wire, payload):
    if c is not None and len(kept) < CAPS["maxCount"]:
      kept.append(c)
    else:
      dropped += 1
  return kept, dropped


def dropped_line(n: int) -> str:
  """§14: one line however many were dropped, its count spelled per case; "" for none."""
  if n == 1: return "1 picture from the model was dropped (unsupported or too large)"
  if n > 1: return "%d pictures from the model were dropped (unsupported or too large)" % n
  return ""


def base_name(label: Any) -> str:
  """What a picture is named after: the last path or URL-path segment without its extension."""
  s = str(label or "")
  if "://" in s:
    s = s.split("://", 1)[1]
    s = s[s.index("/"):] if "/" in s else ""
  s = re.split(r"[?#]", s, maxsplit=1)[0].rstrip("/\\")
  s = re.split(r"[/\\]", s)[-1]
  if s.rfind(".") > 0: s = s[:s.rfind(".")]
  s = "".join(c for c in s if c >= " " and c not in "\x7f:")
  # The CLI's 128-byte name buffer, cut at a whole character: both consoles write one file name.
  s = s.encode("utf-8", "ignore")[:_BASE_BYTES].decode("utf-8", "ignore")
  return s.strip(" .")


def picture_name(base: str) -> str:
  """§14.3: ``B (generated)``, else ``Generated image``."""
  return "%s (generated)" % base if base else GENERATED_IMAGE


def extension(media_type: str) -> str:
  exts = {"image/jpeg": "jpg", "image/webp": "webp", "image/gif": "gif", "video/mp4": "mp4", "video/webm": "webm"}
  return exts.get(media_type, "png")


def create_free(directory: str, stem: str, ext: str, data: bytes) -> str:
  """Create ``<stem>.<ext>``, else ``<stem> 2.<ext>``, … in ``directory`` — never replacing a file,
  never through a link that is already there."""
  for n in range(1, _MAX_SUFFIX + 1):
    name = "%s.%s" % (stem, ext) if n == 1 else "%s %d.%s" % (stem, n, ext)
    path = os.path.join(directory, name) if directory else name
    try:
      fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0), 0o644)
    except FileExistsError:
      continue
    try:
      with os.fdopen(fd, "wb") as out: out.write(data)
    except OSError:
      # A write that failed part-way leaves no file holding half a picture under the name.
      with contextlib.suppress(OSError): os.unlink(path)
      raise
    return path
  raise OSError("no free name for '%s'" % stem)


def write_picture(directory: str, stem: str, media_type: str, b64: str) -> Any:
  """Decode, measure and write one kept picture or clip; None when a picture does not measure, or
  either is past ``maxSide`` on a side or ``maxPixels`` in all (dropped at decode, §14.4). A clip with
  no size in its header is 0x0."""
  try:
    data = _decode(b64)
  except (binascii.Error, ValueError):
    return None
  size = (frame_size(media_type, data) or (0, 0)) if is_clip_type(media_type) else image_dimensions(data)
  if size is None or max(size) > CAPS["maxSide"] or size[0] * size[1] > CAPS["maxPixels"]: return None
  path = create_free(directory, stem, extension(media_type), data)
  return Picture(path, data, media_type, size[0], size[1])
