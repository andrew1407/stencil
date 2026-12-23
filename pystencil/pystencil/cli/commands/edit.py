"""The picture edits and the lines that report them: crop, rotate, tilt, flip, filter, layout
and save, plus the status line most of them print.
"""

from __future__ import annotations

import math

from ..oneshot import _resolve_output
from ..planactions import decimal_text
from ..registry import command


class _EditCommands:
  """Crop, rotate, flip, filter, draw, export, save, history navigation and status."""

  def __cmd_filter_variants(self) -> None:
    """Bare /filter: list the possible modes (a bare required-arg command never errors)."""
    self._say("filters:")
    self._say("  bw        black & white")
    self._say("  sepia     warm sepia tone")
    self._say("  invert    negative colours")
    self._say("  contour   edge outline (dark lines on white)")
    self._say("  none      remove the filter")
    self._say("  <colour>  a colour name/#hex duotone tint")

  @command("crop", usage="/crop <spec> [landscape]",
      help="crop, e.g. x1=10%% x2=90%% y1=10%% y2=90%%".replace("%%", "%"))
  def _cmd_crop(self, arg: str) -> None:
    # Pull a standalone "landscape"/"--landscape" token out of the spec (port of stripLandscape).
    landscape = False
    kept: list[str] = list()
    for tok in arg.split():
      if tok.lower() in ("landscape", "--landscape"):
        landscape = True
      else:
        kept.append(tok)
    self._editor.crop(" ".join(kept), landscape=landscape)
    self._say_status_brief("cropped")

  @command("rotate", "rot", "turn", usage="/rotate <int>",
      help="rotate int×90° (aliases: rot, turn)")
  def _cmd_rotate(self, arg: str) -> None:
    self._editor.rotate(int(arg))
    self._say_status_brief("rotated")

  @command("tilt", usage="/tilt <degrees> [x y]",
      help="tilt by any angle about the centre, or about pixel x y")
  def _cmd_tilt(self, arg: str) -> None:
    try:
      nums = [float(t) for t in arg.split()]
    except ValueError:
      nums = list()
    if len(nums) not in (1, 3) or not all(math.isfinite(v) for v in nums) or abs(nums[0]) > 360:
      raise ValueError("tilt takes degrees — e.g. '/tilt 7.5', '/tilt -30 120 80'")
    applied = self._editor.tilt_by(nums[0], (nums[1], nums[2]) if len(nums) == 3 else None)
    if abs(applied - nums[0]) < 1e-6:
      self._say("tilted %s°" % decimal_text(nums[0]))
    else:
      self._say("tilted %s° (stopped at the edge)" % decimal_text(math.floor(applied * 100 + 0.5) / 100))

  @command("rotate-line", usage="/rotate-line <n> <deg>",
      help="rotate line n (1 = first, -1 = last) about its centre; add x y for a pixel pivot")
  def _cmd_rotate_line(self, arg: str) -> None:
    try:
      nums = [float(t) for t in arg.split()]
    except ValueError:
      nums = list()
    if len(nums) not in (2, 4) or not all(math.isfinite(v) for v in nums) \
        or nums[0] == 0 or nums[0] != int(nums[0]) or abs(nums[1]) > 360:
      raise ValueError("rotate-line takes a line and degrees — e.g. '/rotate-line 1 30', '/rotate-line -1 90 120 80'")
    n, deg = int(nums[0]), nums[1]
    applied = self._editor.rotate_line_by(n, deg, (nums[2], nums[3]) if len(nums) == 4 else None)
    if abs(applied - deg) < 1e-6:
      self._say("rotated line %d by %s°" % (n, decimal_text(deg)))
    else:
      self._say("rotated line %d by %s° (stopped at the edge)" % (n, decimal_text(math.floor(applied * 100 + 0.5) / 100)))

  @command("flip", "mirror", usage="/flip", help="mirror the image left-right (crop and lines follow)")
  def _cmd_flip(self, arg: str) -> None:
    self._editor.flip()
    self._say_status_brief("flipped")

  @command(
    "filter",
    usage="/filter <mode>",
    help="bw | sepia | invert | contour | none | colour (also: /bw /sepia /none /tint)",
  )
  def _cmd_filter(self, arg: str) -> None:
    if not arg:
      self.__cmd_filter_variants()
      return
    self._editor.apply_filter(arg)
    self._say_status_brief("filtered")

  @command("bw")
  def _cmd_bw(self, arg: str) -> None:
    self.__apply_named_filter("bw")

  @command("sepia")
  def _cmd_sepia(self, arg: str) -> None:
    self.__apply_named_filter("sepia")

  @command("none")
  def _cmd_none(self, arg: str) -> None:
    self.__apply_named_filter("none")

  def __apply_named_filter(self, mode: str) -> None:
    """The /bw, /sepia and /none shortcuts: the verb itself names the mode."""
    self._editor.apply_filter(mode)
    self._say_status_brief("filtered")

  @command("tint", "color", "colour")
  def _cmd_tint(self, arg: str) -> None:
    self._editor.apply_filter(arg)
    self._say_status_brief("filtered")

  @command("apply", "draw", usage="/apply <path|url>",
      help="draw a layout JSON onto the image (alias: draw)")
  def _cmd_apply(self, arg: str) -> None:
    self._editor.draw(arg)
    self._say_status_brief("drew layout")

  @command("layout", "savelayout", "exportlayout", usage="/layout [path]",
      help="EXPORT the structured layout JSON")
  def _cmd_layout(self, arg: str) -> None:
    path = self._editor.save_layout(arg or None)
    self._say("exported layout -> %s" % path)

  @command("save", "write", usage="/save [path]",
      help="write the working image (a .stencil path saves the project)")
  def _cmd_save(self, arg: str) -> None:
    if not arg:
      self._err("/save needs a path here (server push is not supported in the Python REPL)")
      return
    if arg.lower().endswith(".stencil"):
      # A `.stencil` path saves the whole project. The conversation rides under the `chat` key
      # only while /chat is on (contract §12, opt-in).
      ed = self._editor
      ed.save_chats = self._chat_on
      if self._chat_on and self._chat is not None and self._chat.history: ed.attach_chat(self._chat)
      ed.save_project(arg)
      w, h = ed.image_size
      self._say("saved project %s (%dx%d)" % (arg, w, h))
      return
    path, fmt = _resolve_output(arg)
    img = self._editor.save(path, fmt)
    self._report_wrote(path, img.width, img.height)


  @command("undo", "u", usage="/undo /redo /reset", help="walk the edit history")
  def _cmd_undo(self, arg: str) -> None:
    self._say("undid" if self._editor.undo() else "nothing to undo")

  @command("redo", "r")
  def _cmd_redo(self, arg: str) -> None:
    self._say("redid" if self._editor.redo() else "nothing to redo")

  @command("reset", "revert")
  def _cmd_reset(self, arg: str) -> None:
    self._editor.reset()
    self._say("reset to original")

  def _say_status_brief(self, verb: str) -> None:
    if not self._editor.has_image():
      self._err("no image loaded")
      return
    w, h = self._editor.image_size
    self._say("%s -> %dx%d" % (verb, w, h))

  @command("status", "info", "image", usage="/status",
      help="show the working image (alias: info)")
  def _cmd_status(self, arg: str = "") -> None:
    if not self._editor.has_image():
      self._say("no image loaded")
      return
    w, h = self._editor.image_size
    self._say('image "%s" %dx%d' % (self._editor.name, w, h))
