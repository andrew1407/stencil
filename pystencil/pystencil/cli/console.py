"""The REPL's output channel.

Every line the console prints goes through one object, so the stream and the
``error: ``/``note: `` severity prefixes live in a single place instead of being
threaded through every command method.
"""

from __future__ import annotations

import re
from typing import TextIO

from .._severity import error_line, note_line


# A CSI through its final byte, a string sequence (OSC, DCS, APC, PM, SOS) through BEL or ST,
# else ESC and the one byte it introduces (cli/src/safety/sanitize/controls.zig escapeLen).
_ESCAPE = re.compile(
  r"\x1b(?:\[[^\x40-\x7e]*[\x40-\x7e]?|[\]P_^X](?:(?!\x07|\x1b\\).)*(?:\x07|\x1b\\)?|[\x20-\x7e]?)",
  re.S)
_CONTROL = re.compile(r"[\x00-\x08\x0b-\x1f\x7f-\x9f\ud800-\udfff]")


def inert(text: str) -> str:
  """`text` with nothing a terminal obeys: escape sequences, C0 (TAB and LF kept), DEL, C1 and
  lone surrogates out — a server's or a model's words cannot move the cursor or retitle."""
  return _CONTROL.sub("", _ESCAPE.sub("", text))


def one_line(text: str) -> str:
  """:func:`inert` on one line, for a field that may not start a line of its own."""
  return inert(text).replace("\n", " ").replace("\t", " ")


class Console:
  """Writes the console's human-readable lines (stderr, like the Zig REPL)."""

  def __init__(self, out: TextIO) -> None:
    self.out = out

  def say(self, msg: str) -> None:
    """Emit a human-readable line to the console channel (stderr)."""
    self.out.write(inert(msg) + "\n")

  def err(self, msg: str) -> None:
    """Say `msg` as an ``error: `` line — the command did not do what was asked."""
    self.out.write(error_line(one_line(msg), self.out) + "\n")

  def note(self, msg: str) -> None:
    """Say `msg` as a ``note: `` line — it went ahead, with something worth saying."""
    self.out.write(note_line(one_line(msg), self.out) + "\n")

  def report_wrote(self, path: str, w: int, h: int) -> None:
    """The canonical output-report line shared by /save and /prompt variants
    (the Zig CLI's ``wrote {path} ({w}x{h})`` stderr contract)."""
    self.say("wrote %s (%dx%d)" % (path, w, h))


def mask(secret: str) -> str:
  """Mask a credential for display: ``(none)`` when empty, else stars + last 4."""
  if not secret: return "(none)"
  return ("****" + secret[-4:]) if len(secret) > 4 else "****"
