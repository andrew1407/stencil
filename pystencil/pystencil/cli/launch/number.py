"""JavaScript's ``String.prototype.trim`` and ``Number(string)``, so the launch URI reads a
number exactly as browser/js/core/launch/query.js does: hex/octal/binary prefixes, exponents
and ``Infinity`` are numbers, a ``_`` separator or a non-ASCII digit is not.
"""

from __future__ import annotations

import re

# ECMAScript WhiteSpace + LineTerminator: what trim() strips and Number() skips.
_JS_SPACE = "\t\n\v\f\r            " \
  "      　﻿"
_DECIMAL = re.compile(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?", re.ASCII)
_RADIX = {"0x": (16, "0123456789abcdefABCDEF"), "0o": (8, "01234567"), "0b": (2, "01")}


def js_length(text: str) -> int:
  """``String.length``: UTF-16 code units, two for a character past U+FFFF."""
  return len(text.encode("utf-16-le", "surrogatepass")) // 2


def js_trim(text: str) -> str:
  return text.strip(_JS_SPACE)


def js_number(text: str) -> float:
  """``Number(text)``: NaN where JavaScript gives NaN."""
  s = js_trim(text)
  if s == "": return 0.0
  if s.lstrip("+-") == "Infinity" and len(s) - len(s.lstrip("+-")) <= 1:
    return float("-inf") if s[0] == "-" else float("inf")
  radix = _RADIX.get(s[:2].lower())
  if radix is not None:
    digits = s[2:]
    ok = digits != "" and all(c in radix[1] for c in digits)
    if not ok: return float("nan")
    try:
      return float(int(digits, radix[0]))
    except OverflowError:
      return float("inf")
  return float(s) if _DECIMAL.fullmatch(s) else float("nan")
