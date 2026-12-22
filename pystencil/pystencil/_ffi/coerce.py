"""Tolerant coercion primitives for :mod:`pystencil.layout`'s parsing.

A wrong or missing type falls back to the documented default instead of raising,
matching the lenient JS/CLI layout parsers.
"""

from __future__ import annotations

import math
from typing import Any

from .._ffi.types import NoneType
from .turn import TURN_EPS


def _as_float(v: Any, default: float) -> float:
  """Coerce to float, falling back to ``default`` on None/bad values."""
  if v is None: return default
  try:
    return float(v)
  except (TypeError, ValueError):
    return default


def _as_int(v: Any, default: int) -> int:
  """Coerce to int, falling back to ``default`` on None/bad values."""
  if v is None: return default
  try:
    return int(v)
  except (TypeError, ValueError):
    return default


def _as_str(v: Any, default: str) -> str:
  """Coerce to str, falling back to ``default`` when missing."""
  if v is None: return default
  return str(v)


def _opt_str(v: Any) -> (str | NoneType):
  """Pass through a string-ish optional, keeping ``None`` as ``None``."""
  if v is None: return None
  return str(v)


def _opt_int(v: Any) -> (int | NoneType):
  """Pass through an int-ish optional, keeping ``None`` as ``None``."""
  if v is None: return None
  try:
    return int(v)
  except (TypeError, ValueError):
    return None


def _opt_float(v: Any) -> (float | NoneType):
  """Pass through a float-ish optional, keeping ``None`` as ``None``."""
  if v is None: return None
  try:
    return float(v)
  except (TypeError, ValueError):
    return None


def _opt_bool(v: Any) -> (bool | NoneType):
  """Pass through a real JSON bool, keeping everything else as ``None``."""
  if isinstance(v, bool): return v
  return None


def normalize_degrees(d: float) -> float:
  """Degrees into (−180, 180], a non-finite one 0 (core::normalizeDegrees)."""
  if not math.isfinite(d): return 0.0
  r = math.fmod(d, 360.0)
  if r <= -180.0: r += 360.0
  elif r > 180.0: r -= 360.0
  return 0.0 if abs(r) < TURN_EPS else r


def _opt_turn(v: Any) -> (dict | NoneType):
  """A layout's ``imageTurn``: three finite numbers, degrees normalized; None for anything else
  or no turn (browser/js/core/image/turn.js ``readTurn``)."""
  if not isinstance(v, dict): return None
  vals = [v.get(k) for k in ("degrees", "dx", "dy")]
  if not all(isinstance(n, (int, float)) and not isinstance(n, bool) and math.isfinite(n) for n in vals):
    return None
  t = {"degrees": normalize_degrees(float(vals[0])), "dx": float(vals[1]), "dy": float(vals[2])}
  return t if any(abs(n) >= TURN_EPS for n in t.values()) else None
