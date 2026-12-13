"""A reply clip's frame size from its container header (``llm-chat.md`` §14.6): an MP4 whose audio
track comes first, a version-1 ``tkhd``, a WebM under an unknown-size Segment, headers that say
nothing; and the §6.6 signatures that admit a clip (an MP4 only by a listed brand)."""

from __future__ import annotations

import base64
import struct
import tempfile
import tracemalloc
import unittest

from pystencil.codecs.clipsize import frame_size
from pystencil.llm.pictures import CAPS, is_clip_type, reply_image, write_picture


def _box(kind: bytes, body: bytes) -> bytes:
  return struct.pack(">I", len(body) + 8) + kind + body


def _tkhd(version: int, w: int, h: int) -> bytes:
  at = 88 if version == 1 else 76
  body = bytearray(at + 8)
  body[0] = version
  body[at:at + 8] = struct.pack(">II", w << 16, h << 16)
  return _box(b"tkhd", bytes(body))


def _mp4(*tracks: bytes) -> bytes:
  moov = _box(b"mvhd", bytes(100)) + b"".join(_box(b"trak", t) for t in tracks)
  return _box(b"ftyp", b"isom\0\0\x02\0isomiso2") + _box(b"mdat", bytes([7]) * 32) + _box(b"moov", moov)


def _ebml(ident: bytes, body: bytes) -> bytes:
  return ident + bytes([0x80 | len(body)]) + body


def _webm(w: int, h: int, lead: bytes = b"") -> bytes:
  video = _ebml(b"\xb0", struct.pack(">H", w)) + _ebml(b"\xba", struct.pack(">H", h))
  entry = _ebml(b"\xd7", b"\x01") + _ebml(b"\xe0", video)
  tracks = _ebml(b"\x16\x54\xae\x6b", _ebml(b"\xae", entry))
  head = _ebml(b"\x1a\x45\xdf\xa3", _ebml(b"\x42\x82", b"webm"))
  return head + b"\x18\x53\x80\x67\x01" + b"\xff" * 7 + _ebml(b"\x15\x49\xa9\x66", bytes(6)) + lead + tracks


class ClipSizeTest(unittest.TestCase):
  def test_mp4(self) -> None:
    self.assertEqual(frame_size("video/mp4", _mp4(_tkhd(0, 0, 0), _tkhd(0, 640, 360))), (640, 360))
    self.assertEqual(frame_size("video/mp4", _mp4(_tkhd(1, 1920, 1080))), (1920, 1080))
    self.assertIsNone(frame_size("video/mp4", _mp4(_tkhd(0, 0, 0))))
    whole = _mp4(_tkhd(0, 640, 360))
    self.assertIsNone(frame_size("video/mp4", whole[:-4]))
    self.assertIsNone(frame_size("video/mp4", b"\0\0\0\x08ftyp"))

  def test_webm_and_gif(self) -> None:
    self.assertEqual(frame_size("video/webm", _webm(320, 240)), (320, 240))
    self.assertIsNone(frame_size("video/webm", _webm(0, 240)))
    self.assertIsNone(frame_size("video/webm", b"\x1a\x45\xdf\xa3\x80"))
    stray = _ebml(b"\x1a\x45\xdf\xa3", b"") + _ebml(b"\xb0", b"\x09") + _ebml(b"\xba", b"\x09")
    self.assertIsNone(frame_size("video/webm", stray))
    gif = base64.b64decode("R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw==")
    self.assertEqual(frame_size("image/gif", gif), (1, 1))

  def test_reading_past_the_media_data_copies_none_of_it(self) -> None:
    media = bytes(4 << 20)
    mp4 = _box(b"ftyp", b"isom\0\0\x02\0isomiso2") + _box(b"mdat", media) + _box(b"moov", _box(b"trak", _tkhd(0, 64, 48)))
    cluster = b"\x1f\x43\xb6\x75" + struct.pack(">I", 0x10000000 | len(media)) + media
    for kind, clip in (("video/mp4", mp4), ("video/webm", _webm(64, 48, lead=cluster))):
      with self.subTest(kind=kind):
        tracemalloc.start()
        try:
          self.assertEqual(frame_size(kind, clip), (64, 48))
          peak = tracemalloc.get_traced_memory()[1]
        finally:
          tracemalloc.stop()
        self.assertLess(peak, 64 << 10)


class ClipSignatureTest(unittest.TestCase):
  def test_a_clip_is_admitted_by_its_signature_and_its_own_cap(self) -> None:
    b64 = lambda raw: base64.b64encode(raw).decode()
    self.assertEqual(reply_image(None, b64(_mp4(_tkhd(0, 8, 8))))[0], "video/mp4")
    self.assertIsNone(reply_image(None, b64(b"\0\0\0\x18ftypheic\0\0\0\0mif1heic")))
    self.assertEqual(reply_image("video/webm", b64(_webm(8, 8)))[0], "video/webm")
    self.assertIsNone(reply_image("video/mp4", b64(_webm(8, 8))))
    self.assertIsNone(reply_image(None, b64(b"GIF88a" + bytes(10))))
    self.assertTrue(is_clip_type("image/gif") and not is_clip_type("image/png"))
    self.assertGreater(CAPS["maxClipBytes"], CAPS["maxBytes"])

  def test_a_picture_past_max_pixels_is_dropped_though_each_side_fits(self) -> None:
    def png(w: int, h: int) -> str:
      ihdr = struct.pack(">II", w, h) + b"\x08\x06\0\0\0"
      return base64.b64encode(b"\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR" + ihdr + bytes(4)).decode()
    side = CAPS["maxSide"]
    with tempfile.TemporaryDirectory() as d:
      self.assertIsNone(write_picture(d, "big", "image/png", png(side, CAPS["maxPixels"] // side + 1)))
      kept = write_picture(d, "fits", "image/png", png(side, CAPS["maxPixels"] // side))
      self.assertEqual((kept.width, kept.height), (side, CAPS["maxPixels"] // side))


if __name__ == "__main__":
  unittest.main()
