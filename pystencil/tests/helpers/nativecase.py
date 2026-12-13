"""The single gate on the compiled core, and the base case that sits behind it.

Every suite that needs the shared library goes through :func:`require_core` rather than
re-deriving the try/SkipTest dance, so ``STENCIL_SKIP_NATIVE=1`` turns the whole native
leg off in one place — the suite then runs on a machine with no C++ compiler.
"""

from __future__ import annotations

import functools
import os
import shutil
import sys
import unittest

from tests import _PKG_ROOT

SKIP_NATIVE_ENV = "STENCIL_SKIP_NATIVE"
CLI_BINARY = _PKG_ROOT.parent / "cli" / "zig-out" / "bin" / ("stencil.exe" if sys.platform == "win32" else "stencil")


def require_core():
  """The loaded core binding, or ``SkipTest`` — the env opt-out, or a machine with no C++
  compiler. Any other failure to build or load is raised: a core that stopped compiling must
  fail the native band, never turn it into skips.

  Builds the library on demand (``build.py`` via ``get_core``).
  """
  if os.environ.get(SKIP_NATIVE_ENV, "") not in ("", "0"):
    raise unittest.SkipTest("%s is set: skipping the native core" % SKIP_NATIVE_ENV)
  try:
    from pystencil.core import get_core

    return get_core()
  except Exception as exc:
    cxx = os.environ.get("CXX", "c++")  # build_compile.compiler()
    if os.environ.get("STENCIL_CORE_LIB") or shutil.which(cxx): raise
    raise unittest.SkipTest("native core unavailable, no C++ compiler '%s': %s" % (cxx, exc))


class NativeCase(unittest.TestCase):
  """A case whose every test needs the compiled core; ``cls.core`` is the binding."""

  @classmethod
  def setUpClass(cls) -> None:
    cls.core = require_core()


def needs_core(test):
  """One test of an otherwise core-free case that needs core: an op-plan walk, or a layout
  parse held to core's caps."""

  @functools.wraps(test)
  def run(self, *args, **kwargs):
    require_core()
    return test(self, *args, **kwargs)

  return run


def require_stb():
  """:func:`require_core` plus the stb codec: a build that could not obtain the pinned stb
  headers leaves JPEG and PNG's native decode out, and their cases skip with that reason."""
  require_core()
  from pystencil import codecs

  try:
    codecs.stblib.library("stb")
  except codecs.CodecError as exc:
    raise unittest.SkipTest("stb unavailable: %s" % exc)


def require_cli():
  """The built Zig CLI's path, or ``SkipTest``: the parity cases run it, and nothing here builds it.
  With ``PYSTENCIL_REQUIRE_CLI=1`` (CI) a missing CLI fails instead of skipping."""
  if not CLI_BINARY.is_file():
    if os.environ.get("PYSTENCIL_REQUIRE_CLI") == "1": raise AssertionError("the CLI is not built at %s" % CLI_BINARY)
    raise unittest.SkipTest("the CLI is not built at %s" % CLI_BINARY)
  return CLI_BINARY
