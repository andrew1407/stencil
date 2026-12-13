"""Pure unit tests (no network, no core): format derivation, header sniffing, HTML scan."""

from __future__ import annotations

import unittest

from pystencil import codecs
from pystencil.sitesource import format_of, scan_html
from tests.helpers.servedsite import _solid_png

class FormatOfTests(unittest.TestCase):
  def test_format_of(self):
    for url, want in (
      ("http://h/a.PNG", "png"),                          # extension lowercased
      ("http://h/pic.jpg?v=2#frag", "jpg"),               # query and fragment stripped
      ("http://h/photo.jpeg", "jpg"),                     # jpeg normalized to jpg
      ("http://h/clip.MOV", "mov"),
      ("data:video/quicktime;base64,AA", "mov"),
      ("data:image/jpeg;base64,AAAA", "jpg"),             # data URI by its media type
      ("data:image/svg+xml,<svg/>", "svg"),               # svg+xml normalized
      ("http://h/archive.tar.gz", "gz"),                  # double extension takes the last
      ("http://h/noext", ""),
      ("", ""),
    ):
      with self.subTest(url=url):
        self.assertEqual(format_of(url), want)


class ImageDimensionsTests(unittest.TestCase):
  """The header rules (each format, truncation, an unknown signature) are walked from
  common/fixtures/imageHeader by tests/fixtures/test_fixture_imageheader.py; this holds the
  sniffer to what pystencil's own encoders write."""

  def test_own_encoders_measure(self):
    for name, raw, want in (
      ("png", _solid_png(13, 7), (13, 7)),
      ("bmp", codecs.encode_bmp(9, 4, bytearray(9 * 4 * 4)), (9, 4)),
    ):
      with self.subTest(name):
        self.assertEqual(codecs.image_dimensions(raw), want)


class ScanHtmlTests(unittest.TestCase):
  def test_ordering_kinds_and_base_resolution(self):
    html = (
      '<base href="http://example.com/media/">'
      '<img src="a.png" alt="A">'
      '<img src="data:image/gif;base64,ZZ" data-src="lazy.png">'
      '<img src="data:image/png;base64,ONLY">'
      '<video src="v.mp4" poster="p.png"></video>'
      "<div style=\"background-image:url(bg.png)\"></div>"
    )
    items = scan_html(html, "http://example.com/page/")
    urls = [(it.url, it.kind) for it in items]
    self.assertEqual(
      urls,
      [
        ("http://example.com/media/a.png", "img"),
        ("http://example.com/media/lazy.png", "img"),
        ("http://example.com/media/v.mp4", "video"),
        ("http://example.com/media/p.png", "poster"),
        ("http://example.com/media/bg.png", "bg"),
      ],
    )
    # The data:-only <img> (no lazy fallback) is dropped as a non-http URL.
    self.assertTrue(all(not it.url.startswith("data:") for it in items))
    self.assertEqual(items[0].alt, "A")
    self.assertEqual(items[2].ext, "mp4")

  def test_poster_matching_img_is_retagged_not_duplicated(self):
    html = (
      '<img src="shared.png">'
      '<video src="v.mp4" poster="shared.png"></video>'
    )
    items = scan_html(html, "http://h/")
    self.assertEqual(
      [(it.url, it.kind) for it in items],
      [("http://h/shared.png", "poster"), ("http://h/v.mp4", "video")],
    )

  def test_picture_source_and_style_block(self):
    html = (
      "<style>.hero{background-image:url('bg.png')}</style>"
      "<picture><source src=\"big.png\"><img src=\"small.png\"></picture>"
    )
    items = scan_html(html, "http://h/")
    kinds = {it.url: it.kind for it in items}
    # imgs first, then the picture <source>, then the <style> background.
    self.assertEqual([it.url for it in items], [
      "http://h/small.png", "http://h/big.png", "http://h/bg.png",
    ])
    self.assertEqual(kinds["http://h/big.png"], "img")
    self.assertEqual(kinds["http://h/bg.png"], "bg")

  def test_dedupe_first_wins(self):
    html = '<img src="dup.png"><img src="dup.png" alt="second">'
    items = scan_html(html, "http://h/")
    self.assertEqual(len(items), 1)
    self.assertEqual(items[0].alt, "")
