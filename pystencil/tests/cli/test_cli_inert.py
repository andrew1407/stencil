"""What a server or a model says reaches the terminal inert: no escape sequence, no control
byte, and no line of its own inside an ``error: `` line or a listed row (twin of the Zig
console's ``cli/src/safety/sanitize/controls.zig``)."""

from __future__ import annotations

import io
import unittest

from pystencil import cli
from pystencil.cli.console import Console, inert, one_line
from pystencil.server import ServerError

from tests.helpers.clicase import _CwdCase, _MockLlmClient, _StubConn, _wire_repl

_CASES = (
  ("plain text, tabs\tand\nlines", "plain text, tabs\tand\nlines"),
  ("a\x1b[2Jb\x1b[31mc\x1b[0m", "abc"),
  ("title\x1b]0;owned\x07 clip\x1b]52;c;QQ==\x1b\\ done", "title clip done"),
  ("dcs\x1bPq\x1b\\ apc\x1b_x\x07 unterminated\x1b]0;rest", "dcs apc unterminated"),
  ("esc\x1bcx lone\x1b", "escx lone"),
  ("c0\x00\x07\x08\r\x0b\x1f del\x7f c1\x80\x9b\x9f", "c0 del c1"),
  ("lone \ud800surrogate", "lone surrogate"),
  ("é 日本 \U0001f600", "é 日本 \U0001f600"),
)


class InertTextTest(unittest.TestCase):
  def test_the_escape_and_control_vocabulary_goes(self) -> None:
    for raw, want in _CASES:
      with self.subTest(raw=raw): self.assertEqual(inert(raw), want)

  def test_one_line_also_folds_the_line_breaks(self) -> None:
    self.assertEqual(one_line("a\nerror: forged\tb\x1b[1m"), "a error: forged b")

  def test_every_channel_method_cleans_and_an_error_or_note_stays_one_line(self) -> None:
    out = io.StringIO()
    console = Console(out)
    console.say("reply\x1b[2J\nsecond\x07 line")
    console.err("refused\nnote: forged\x1b]0;t\x07")
    console.note("went\r\nahead")
    self.assertEqual(
      out.getvalue(), "reply\nsecond line\nerror: refused note: forged\nnote: went ahead\n")


class ReplUntrustedTextTest(unittest.TestCase):
  def test_a_models_reply_prints_without_its_escapes(self) -> None:
    client = _MockLlmClient('{"version":1,"reply":"done\\u001b]0;pwned\\u0007\\u001b[2J\\r!","actions":[]}')
    repl, out = _wire_repl(client)
    repl.run(io.StringIO("/prompt hi\n"))
    self.assertEqual(out.getvalue(), "done!\n")

  def test_a_servers_project_row_is_one_clean_line(self) -> None:
    conn = _StubConn("http://a.example:8090")
    conn._projects = [
      {"name": "cat\nconnected http://evil.example\x1b[1A", "id": "p\x1b]52;c;QQ==\x07 1"},
      {"name": None, "id": 7},
    ]
    repl, out = _wire_repl(_MockLlmClient(""), [conn])
    repl.run(io.StringIO("/projects\n"))
    self.assertEqual(
      out.getvalue(),
      "%-24s %s\n%-24s %s\n" % ("cat connected http://evil.example", "p 1", "?", "?"))

  def test_a_servers_error_message_cannot_forge_a_line(self) -> None:
    conn = _StubConn("http://a.example:8090")

    def refuse():
      raise ServerError("forbidden", "no\nfetched \"x\" (1x1)\x1b[2K")

    conn.list_projects = refuse
    repl, out = _wire_repl(_MockLlmClient(""), [conn])
    repl.run(io.StringIO("/fetch x http://a.example:8090\n"))
    self.assertEqual(out.getvalue(), 'error: forbidden: no fetched "x" (1x1)\n')

  def test_a_failed_connect_never_echoes_the_invite_links_token(self) -> None:
    out = io.StringIO()
    repl = cli._Repl(out)

    def refuse(spec):
      raise OSError("unreachable")

    repl._manager.connect = refuse
    repl.run(io.StringIO("/connect https://srv.example#token=sekrit-invite\n"))
    self.assertEqual(out.getvalue(), "error: could not connect to https://srv.example (unreachable)\n")


class ReplSurvivesUndecodableInputTest(_CwdCase):
  def test_a_file_that_is_no_image_is_one_error_line_and_the_console_goes_on(self) -> None:
    with open("notes.txt", "w", encoding="utf-8") as fh: fh.write("not an image")
    out = io.StringIO()
    cli._Repl(out).run(io.StringIO("/upload notes.txt\n/chat\n"))
    self.assertEqual(
      out.getvalue(),
      "error: unrecognized image data; PNG, BMP and JPEG are supported\nchat off (0 message(s))\n")


if __name__ == "__main__":
  unittest.main()
