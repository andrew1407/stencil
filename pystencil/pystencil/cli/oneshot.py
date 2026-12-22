"""One-shot mode: the argparse surface and the edit-and-write pipeline; the source-site
scrape's flags and run are ``sitesource/oneshot.py``.
"""

from __future__ import annotations

import argparse
import math
from typing import TextIO

from .. import codecs
from .._severity import emit_error
from .._ffi.types import NoneType
from .._ffi.pagefit import PAGE_ANCHORS, PAGE_FIT_MODES, anchor_name, fit_name
from ..editor import Editor
from ..sitesource.oneshot import add_scrape_args
from .blank import BlankSpec
from .launch.link import expand_args

# Flags whose value may start with a dash yet is no negative number (a pivot "x,y").
DASH_VALUE_FLAGS = frozenset(("--tilt", "--tilt-at"))


def _resolve_output(out: str) -> tuple[str, str]:
  """Return (path, fmt): fill in a ``.png`` extension when one is missing/unknown."""
  fmt = codecs.format_from_ext(out)
  if fmt is None: return (out + ".png", "png")
  return (out, fmt)

def _build_parser() -> argparse.ArgumentParser:
  """Construct the argparse parser for the one-shot + console modes."""
  p = argparse.ArgumentParser(
    prog="stencil-py",
    description="Headless image editing over the shared Stencil core "
    "(Python port of the Zig CLI).",
  )
  p.add_argument("-i", "--input", help="image source: a file path, an http(s):// URL or a launch link")
  # --blank takes 0..3 trailing tokens ([format] [w h] [color]); we disentangle them
  # (and any greedily-swallowed output path) in _consume_blank.
  p.add_argument(
    "--blank",
    nargs="*",
    metavar="TOKEN",
    help="create a blank page: [format] [w h] [color] (default A4 @ 96dpi, white)",
  )
  p.add_argument("-f", "--frame", type=int, default=0, help="video frame index (parity only)")
  p.add_argument("-c", "--crop", help='crop spec, e.g. "x1=10%% x2=90%% y1=10%% y2=90%%"')
  p.add_argument("--landscape", action="store_true", help="derive the missing crop axis from the page")
  p.add_argument("--flip", action="store_true", help="mirror left-right (after the crop, before the rotation)")
  p.add_argument("-r", "--rotate", type=int, default=0, help="rotate by N quarter-turns (N×90°)")
  p.add_argument("--tilt", metavar="DEG", help="tilt by any angle in [-360, 360] (after the rotation)")
  p.add_argument("--tilt-at", dest="tilt_at", metavar="X,Y", help="the tilt's pivot in pixels (default: the centre)")
  p.add_argument("-l", "--layout", help="layout JSON (path or URL) to DRAW onto the image")
  p.add_argument("--page-fit", dest="page_fit", metavar="MODE",
                 help="how pixels map onto the page cm: " + " | ".join(PAGE_FIT_MODES))
  p.add_argument("--page-anchor", dest="page_anchor", metavar="ANCHOR",
                 help="where a place* fit puts the image: " + " | ".join(PAGE_ANCHORS))
  p.add_argument(
    "--filter",
    dest="filter",
    help="bw | sepia | invert | contour | none | a colour name/#hex (duotone)",
  )
  p.add_argument("--save-layout", dest="save_layout", help="export the structured layout JSON here")
  # ── .stc script modes (mutually exclusive with each other) ──
  p.add_argument(
    "--script",
    metavar="FILE",
    help="run a .stc script ('-' reads stdin); with no @source block it edits --input",
  )
  p.add_argument(
    "--script-check", dest="script_check", metavar="FILE",
    help="print the script's diagnostics and exit 1 on an error",
  )
  p.add_argument(
    "--script-plan", dest="script_plan", metavar="FILE",
    help="print the script lowered to an op plan (JSON, stdout)",
  )
  p.add_argument(
    "--confine-output", dest="confine_output", action="store_true",
    help="refuse a @save that lands outside the working directory",
  )
  add_scrape_args(p)
  p.add_argument(
    "--console",
    "--repl",
    dest="console",
    action="store_true",
    help="start the interactive /command REPL instead of a one-shot run",
  )
  p.add_argument("output", nargs="?", help="result image path (extension auto-filled to .png)")
  return p


def _run_pipeline(args: argparse.Namespace, err: TextIO) -> int:
  """Execute the one-shot pipeline; returns a process exit code."""
  # A launch URI given as the input stands for the flags it carries (contracts/launch/).
  expand_args(args)
  editor = Editor()
  for flag, value, table, known in (("--page-fit", args.page_fit, PAGE_FIT_MODES, fit_name),
                                    ("--page-anchor", args.page_anchor, PAGE_ANCHORS, anchor_name)):
    if value is not None and known(value) is None:
      emit_error(err, "%s expects %s, got '%s'" % (flag, ", ".join(table), value))
      return 2

  # 1) Source — --blank and --input are mutually exclusive (mirror the Zig parser).
  blank_leftover: list[str] = list()
  if args.blank is not None and args.input is not None:
    emit_error(err, "--input and --blank are mutually exclusive")
    return 2
  if args.blank is not None:
    spec = BlankSpec.parse(args.blank)
    blank_leftover = spec.leftover
    editor.blank(spec.width, spec.height, spec.color, page=spec.page or "A4")
  elif args.input is not None:
    editor.load(args.input, frame=args.frame)
  else:
    emit_error(
      err, "no source — pass --input <path|url> or --blank [format] [w h] [color]"
    )
    return 2

  # An output path argparse swallowed into --blank's token list takes precedence
  # over a separately-parsed positional (there can only be one in practice).
  output = blank_leftover[-1] if blank_leftover else args.output

  # The page fit the saved layout carries (a crop never reads it): a flag wins over the layout's keys.
  layout = editor.read_layout(args.layout) if args.layout else None
  if layout is not None: editor.adopt_page_fit(layout)
  if args.page_fit: editor.set_page_fit(args.page_fit)
  if args.page_anchor: editor.set_page_anchor(args.page_anchor)

  # 2) crop → flip → 3) rotate → tilt.
  if args.crop: editor.crop(args.crop, landscape=args.landscape)
  if args.flip: editor.flip()
  if args.rotate: editor.rotate(args.rotate)
  if args.tilt is not None or args.tilt_at is not None:
    tilt = _tilt_args(args.tilt, args.tilt_at, err)
    if tilt is None: return 2
    editor.tilt(*tilt)

  # 4) filter (explicit --filter; raises on an unrecognized value). It belongs to the
  #    picture — Editor.result() always renders the lines over it, whatever the order.
  if args.filter: editor.apply_filter(args.filter)

  # 5) draw the layout (append its lines; the editor reads a path/URL/inline JSON).
  if layout is not None: editor.draw(layout)

  # 6) write the image and/or the layout. At least one output is required.
  if not output and not args.save_layout:
    emit_error(err, "no output — give a result image path and/or --save-layout")
    return 2

  if output:
    path, fmt = _resolve_output(output)
    img = editor.save(path, fmt)
    err.write("wrote %s (%dx%d)\n" % (path, img.width, img.height))
  if args.save_layout is not None:
    lay_path = editor.save_layout(args.save_layout)
    w, h = editor.image_size
    err.write("wrote %s (%dx%d)\n" % (lay_path, w, h))
  return 0


def _tilt_args(deg: (str | NoneType), at: (str | NoneType), err: TextIO) -> (tuple | NoneType):
  """``(degrees, pivot)`` from ``--tilt`` / ``--tilt-at``, or None once an error is printed."""
  nums = _numbers(deg) if deg is not None else None
  if not nums or len(nums) != 1 or abs(nums[0]) > 360:
    emit_error(err, "--tilt-at needs --tilt" if deg is None else "--tilt expects degrees in [-360, 360], got '%s'" % deg)
    return None
  pivot = _numbers(at, ",") if at is not None else None
  if at is not None and (not pivot or len(pivot) != 2):
    emit_error(err, "--tilt-at expects <x>,<y> in pixels, got '%s'" % at)
    return None
  return nums[0], (tuple(pivot) if pivot else None)


def join_dash_values(argv: list[str]) -> list[str]:
  """``--tilt-at -10,20`` as ``--tilt-at=-10,20``: argparse reads a dash-led value as a flag
  unless it is a plain negative number, while the Zig CLI takes the next token whatever it is."""
  out, i = list(), 0
  while i < len(argv):
    if argv[i] in DASH_VALUE_FLAGS and i + 1 < len(argv):
      out.append("%s=%s" % (argv[i], argv[i + 1]))
      i += 2
      continue
    out.append(argv[i])
    i += 1
  return out


def _numbers(text: str, sep: (str | NoneType) = None) -> (list | NoneType):
  if "_" in text: return None   # float() reads 1_0 as 10; the Zig CLI's number() refuses it
  try:
    vals = [float(t) for t in text.split(sep)]
  except ValueError:
    return None
  return vals if all(math.isfinite(v) for v in vals) else None
