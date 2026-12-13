from __future__ import annotations

"""Tests for the pure-Python PNG/BMP codecs.

These must run WITHOUT the native core lib: they exercise only zlib/struct-based
encode/decode, so they stay green in a codec-only checkout. Round-trip fidelity
(encode then decode == original pixels) is the contract that lets the editor
trust ``Image.save`` / ``Image.open``.
"""

import unittest

from pystencil import codecs


class TestSniff(unittest.TestCase):
  """Magic-byte format detection."""

  def test_magic_bytes(self):
    for raw, want in (
      (b"\x89PNG\r\n\x1a\n" + b"rest", "png"),
      (b"BM" + b"\x00" * 30, "bmp"),
      (b"\xff\xd8\xff\xe0" + b"junk", "jpeg"),
      (b"not an image", "unknown"),
      (b"", "unknown"),
    ):
      with self.subTest(raw=raw[:8]):
        self.assertEqual(codecs.sniff(raw), want)


class TestFormatFromExt(unittest.TestCase):
  """Extension -> encoder-name mapping (case-insensitive)."""

  def test_extensions(self):
    for name, want in (("x.PNG", "png"), ("path/to/file.png", "png"), ("y.BmP", "bmp"),
                       ("z.tga", None), ("noext", None)):
      with self.subTest(name=name):
        self.assertEqual(codecs.format_from_ext(name), want)


def _gradient(width, height):
  """Distinct opaque pixels: a 16x8 run exercises non-trivial scanlines through zlib."""
  pixels = bytearray(width * height * 4)
  for y in range(height):
    for x in range(width):
      d = (y * width + x) * 4
      pixels[d:d + 4] = bytes(((x * 16) & 0xFF, (y * 32) & 0xFF, (x * y) & 0xFF, 255))
  return pixels


class TestPngRoundTrip(unittest.TestCase):
  """encode_png -> decode_png must reproduce pixels exactly."""

  def test_round_trips(self):
    known = bytearray(
      [
        255, 0, 0, 255,      # red
        0, 255, 0, 255,      # green
        0, 0, 255, 255,      # blue
        255, 255, 0, 128,    # semi-transparent yellow
        0, 255, 255, 64,     # semi-transparent cyan
        255, 0, 255, 0,      # fully-transparent magenta
      ]
    )
    for name, width, height, pixels in (
      ("known 3x2, translucent", 3, 2, known),
      ("gradient 16x8", 16, 8, _gradient(16, 8)),
      ("single pixel", 1, 1, bytearray([12, 34, 56, 200])),
    ):
      with self.subTest(name):
        encoded = codecs.encode_png(width, height, pixels)
        self.assertEqual(codecs.sniff(encoded), "png")
        dw, dh, decoded = codecs.decode_png(encoded)
        self.assertEqual((dw, dh), (width, height))
        self.assertEqual(bytes(decoded), bytes(pixels))

  def test_length_mismatch_raises(self):
    with self.assertRaises(codecs.CodecError):
      codecs.encode_png(2, 2, bytearray(3))


class TestBmpRoundTrip(unittest.TestCase):
  """encode_bmp -> decode_bmp must reproduce pixels exactly (incl. alpha)."""

  def test_round_trip(self):
    width, height = 3, 2
    pixels = bytearray(
      [
        255, 0, 0, 255,
        0, 255, 0, 255,
        0, 0, 255, 255,
        10, 20, 30, 40,
        50, 60, 70, 80,
        90, 100, 110, 120,
      ]
    )
    encoded = codecs.encode_bmp(width, height, pixels)
    self.assertEqual(codecs.sniff(encoded), "bmp")
    dw, dh, decoded = codecs.decode_bmp(encoded)
    self.assertEqual((dw, dh), (width, height))
    self.assertEqual(bytes(decoded), bytes(pixels))

  def test_non_multiple_width(self):
    # Width whose 24-bit row would need padding still survives our 32-bit
    # encode/decode round trip.
    width, height = 5, 4
    pixels = bytearray(width * height * 4)
    for i in range(width * height):
      d = i * 4
      pixels[d] = i & 0xFF
      pixels[d + 1] = (i * 2) & 0xFF
      pixels[d + 2] = (i * 3) & 0xFF
      pixels[d + 3] = 255
    encoded = codecs.encode_bmp(width, height, pixels)
    dw, dh, decoded = codecs.decode_bmp(encoded)
    self.assertEqual((dw, dh), (width, height))
    self.assertEqual(bytes(decoded), bytes(pixels))


class TestDecodeDispatch(unittest.TestCase):
  """Top-level ``decode`` dispatches and reports unsupported inputs clearly."""

  def test_decode_dispatches_by_magic(self):
    pixels = bytearray([1, 2, 3, 4, 5, 6, 7, 8])  # 2x1
    for name, encode in (("png", codecs.encode_png), ("bmp", codecs.encode_bmp)):
      with self.subTest(name):
        dw, dh, decoded = codecs.decode(encode(2, 1, pixels))
        self.assertEqual((dw, dh), (2, 1))
        self.assertEqual(bytes(decoded), bytes(pixels))

  def test_unknown_data_names_what_is_supported(self):
    with self.assertRaises(codecs.CodecError) as ctx:
      codecs.decode(b"GIF89a" + b"\x00" * 20)
    self.assertIn("PNG, BMP and JPEG", str(ctx.exception))

  def test_garbage_raises(self):
    with self.assertRaises(codecs.CodecError):
      codecs.decode(b"definitely not an image file")


if __name__ == "__main__":
  unittest.main()
