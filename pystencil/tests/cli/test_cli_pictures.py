"""A reply's pictures at the REPL (``llm-chat.md`` §14.5): written under their §14.3 name made free,
the dropped warning one line, and ``/picture`` listing, opening and saving them."""

from __future__ import annotations

import base64
import io
import json
import os
import struct
import unittest

from pystencil import cli
from pystencil.cli.commands.picture import parse_picture_args
from pystencil.llm import LlmConfig
from pystencil.llm import pictures as pictures_mod

from pystencil.server import ServerError
from tests.helpers.clicase import _CwdCase, _MockLlmClient, _NativeReplCase, _StubConn

_PNG = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg=="
_GIF = "R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw=="
_MP4 = "AAAAGGZ0eXBpc29tAAACAGlzb21pc28y"  # an ftyp box alone: no track names a size
_WIDE = base64.b64encode(b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR" + struct.pack(">II", 9000, 1)).decode()


class _PicturedClient(_MockLlmClient):
  def __init__(self, images, dropped=0) -> None:
    super().__init__('{"version":1,"reply":"","actions":[]}')
    self.last_images, self.last_dropped = list(), 0
    self._images, self._dropped = images, dropped

  def chat(self, messages, system=None):
    self.last_images, self.last_dropped = list(self._images), self._dropped
    return super().chat(messages, system)


class PictureArgsTest(unittest.TestCase):
  def test_grammar(self) -> None:
    self.assertEqual(parse_picture_args(""), ("list", 1, None))
    self.assertEqual(parse_picture_args("open 2"), ("open", 2, None))
    self.assertEqual(parse_picture_args("SAVE 3 host"), ("save", 3, "host"))
    for bad in ("open server", "save 0", "frob", "save local server"):
      self.assertIsNone(parse_picture_args(bad))


class _SavingConn(_StubConn):
  """A live connection whose upload fails when `fail`; it records what was created and deleted."""

  def __init__(self, fail: bool) -> None:
    super().__init__("http://srv.test")
    self.fail, self.created, self.deleted = fail, [], []

  def create_project(self, **kw):
    self.created.append(kw["name"])
    return {"id": "new%d" % len(self.created)}

  def put_first_original(self, pid, data, ext, w, h):
    if self.fail: raise ServerError("payload_too_large", "too big")

  def delete_project(self, pid):
    self.deleted.append(pid)


class ReplPicturesTest(_NativeReplCase):
  def _run(self, client, script: str) -> tuple:
    out = io.StringIO()
    repl = cli._Repl(out)
    repl._llm = LlmConfig()
    repl._llm_client = lambda: client
    repl.run(io.StringIO(script))
    return repl, out.getvalue()

  def test_pictures_are_written_free_named_and_the_dropped_said_once(self) -> None:
    client = _PicturedClient([("image/png", _PNG), ("image/png", _PNG), ("image/png", _WIDE)], dropped=1)
    _repl, text = self._run(client, "/blank 8 8\n/prompt draw a cat\n/picture\n")
    self.assertIn("wrote blank (generated).png (1x1)", text)
    self.assertIn("wrote blank (generated) 2.png (1x1)", text)
    self.assertIn("2 pictures from the model were dropped (unsupported or too large)", text)
    self.assertIn("  2. blank (generated) 2.png (1x1, picture)", text)
    self.assertTrue(os.path.exists("blank (generated) 2.png"))

  def test_open_and_save_local_and_no_server(self) -> None:
    client = _PicturedClient([("image/png", _PNG)])
    repl, text = self._run(
      client, "/prompt make one\n/picture save 1 server\n/picture save\n/picture open\n/picture open 2\n")
    self.assertIn("wrote Generated image.png (1x1)", text)
    self.assertIn("no server is live", text)
    self.assertIn("wrote Generated image.stencil (project)", text)
    with open("Generated image.stencil", encoding="utf-8") as fh:
      doc = json.load(fh)
    self.assertEqual(doc["name"], "Generated image")
    self.assertNotIn("description", doc)
    self.assertEqual(repl._editor.image_size, (1, 1))
    self.assertIn("there is no picture 2", text)

  def test_clips_are_written_as_they_came_listed_by_kind_and_not_opened(self) -> None:
    client = _PicturedClient([("image/gif", _GIF), ("video/mp4", _MP4)])
    repl, text = self._run(client, "/blank 8 8\n/prompt animate\n/picture\n/picture open 1\n/picture save 2\n")
    self.assertIn("wrote blank (generated).gif (1x1)\n", text)
    self.assertIn("wrote blank (generated).mp4\n", text)
    self.assertIn("  1. blank (generated).gif (1x1, clip)", text)
    self.assertIn("  2. blank (generated).mp4 (clip)", text)
    self.assertEqual(text.count("pystencil reads no video"), 2)
    self.assertEqual(repl._editor.image_size, (8, 8))
    with open("blank (generated).gif", "rb") as fh: self.assertEqual(fh.read(), base64.b64decode(_GIF))
    self.assertFalse(os.path.exists("blank (generated).stencil"))

  def test_a_reply_without_pictures_lets_the_last_ones_go(self) -> None:
    client = _PicturedClient([("image/png", _PNG)])
    repl, _text = self._run(client, "/prompt one\n")
    self.assertEqual(len(repl._pictures), 1)
    client._images = []
    repl.run(io.StringIO("/prompt two\n/picture\n"))
    self.assertEqual(repl._pictures, [])


class CreateFreeTest(_CwdCase):
  def test_a_server_save_whose_upload_fails_deletes_the_project_it_made(self) -> None:
    for fail in (True, False):
      conn = _SavingConn(fail)
      out = io.StringIO()
      repl = cli._Repl(out)
      repl._llm = LlmConfig()
      repl._llm_client = lambda: _PicturedClient([("image/png", _PNG)])
      repl._manager._conns[conn.base] = conn
      repl.run(io.StringIO("/prompt make one\n/picture save 1 server\n"))
      self.assertEqual(conn.created, ["Generated image"])
      self.assertEqual(conn.deleted, ["new1"] if fail else [])
      self.assertEqual("saved project" in out.getvalue(), not fail)

  def test_a_long_base_name_is_cut_at_a_whole_character_like_the_clis(self) -> None:
    self.assertEqual(pictures_mod.base_name("a" + "é" * 64 + ".png"), "a" + "é" * 63)
    self.assertEqual(len(pictures_mod.base_name("é" * 65).encode("utf-8")), 128)
    self.assertEqual(pictures_mod.base_name("https://host.test/dir/cat.v2.png?x=1#y"), "cat.v2")
    stem = pictures_mod.picture_name(pictures_mod.base_name("é" * 400 + ".png"))
    self.assertTrue(pictures_mod.create_free("", stem, "png", b"abc").endswith(" (generated).png"))

  def test_a_write_that_fails_leaves_no_half_file_and_the_name_free(self) -> None:
    class _Full(io.BytesIO):
      def write(self, data):
        raise OSError(28, "No space left on device")

    real = os.fdopen

    def fdopen(fd, mode):
      os.close(fd)
      return _Full()

    pictures_mod.os.fdopen = fdopen
    try:
      with self.assertRaises(OSError): pictures_mod.create_free("", "cat", "png", b"abc")
    finally:
      pictures_mod.os.fdopen = real
    self.assertEqual(os.listdir("."), [])
    self.assertEqual(pictures_mod.create_free("", "cat", "png", b"abc"), "cat.png")

