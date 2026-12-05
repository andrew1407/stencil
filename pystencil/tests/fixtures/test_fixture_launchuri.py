"""The launch-URI parser over the shared corpus (fixtures/deepLink/launchQuery.json).

Every vector's URL parts parse to its expectation, the fields it leaves out being the empty
query's; the whole-URL entry splits a link into the same parts.
"""

from __future__ import annotations

import unittest

from tests.helpers.fixturebase import _FIXTURES, _load

from pystencil.cli.launch import uri as _launchuri

_VECTORS = _load(_FIXTURES / "deepLink" / "launchQuery.json")


def _part(v):
  """A ``{"$repeat": {prefix, char, length}}`` recipe stands for a part too long to store."""
  if not isinstance(v, dict): return v
  r = v["$repeat"]
  return r["prefix"] + r["char"] * (r["length"] - len(r["prefix"]))


class LaunchUriCorpusTests(unittest.TestCase):
  def test_every_vector_parses_to_its_expectation(self):
    self.assertGreaterEqual(len(_VECTORS), 20)
    for case in _VECTORS:
      with self.subTest(case=case["name"]):
        got = _launchuri.parse_parts(_part(case.get("search", "")), _part(case.get("hash", "")))
        expect = case["expect"]
        if expect is not None and "script" in expect: expect = {**expect, "script": _part(expect["script"])}
        want = None if expect is None else {**_launchuri.empty_query(), **expect}
        self.assertEqual(got, want)

  def test_a_whole_url_splits_into_the_same_parts(self):
    q = _launchuri.parse("https://app.example/?theme=dark#connect=https://srv.example&token=t")
    self.assertEqual(q["theme"], "dark")
    self.assertEqual(q["connect"], [{"url": "https://srv.example", "token": "t"}])
    scheme = _launchuri.parse("stencil://open?src=https%3A%2F%2Fx%2Fa.png&frame=3")
    self.assertEqual(scheme["picture"], {"kind": "source", "url": "https://x/a.png", "frame": 3})
    self.assertIsNone(_launchuri.parse("file:///tmp/x?source=y"))
    self.assertIsNone(_launchuri.parse("https://cdn.example/a.png?width=800"), "a picture URL is not a link")
    self.assertIsNone(_launchuri.parse("photo.png"))

  def test_numbers_read_as_javascript_reads_them(self):
    def frame(raw):
      return _launchuri.parse_parts("?source=https://x/a.mp4&frame=" + raw)["picture"]["frame"]
    self.assertEqual(frame("0x10"), 16)
    self.assertEqual(frame("1e2"), 100)
    self.assertEqual(frame(".5"), 0.5)
    self.assertIsNone(frame("1_000"))
    self.assertIsNone(frame("%D9%A3"))
    self.assertIsNone(frame("Infinity"))
    self.assertEqual(frame("%20"), 0)
    self.assertEqual(_launchuri.coerce("٣"), "٣")

  def test_the_script_cap_counts_utf16_units(self):
    over = "\U0001F600" * (_launchuri.SCRIPT_MAX_CHARS // 2 + 1)
    q = _launchuri.parse_parts("?script=" + over)
    self.assertIn({"code": "bad-value", "key": "script"}, q["warnings"])
