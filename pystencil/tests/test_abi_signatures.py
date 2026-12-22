"""Every ctypes signature in ``_ffi/bindings.py`` against its C declaration in core/cliApi.h
(and core/abi/cliScriptApi.h, which it includes).

test_build.py's AbiBindingTests hold the NAMES in step; this holds the arity and each type.
ctypes converts a Python value by the declared argtype, so a missing parameter or an int
where the header has a double does not fail: it hands the core garbage. Read without a
build — ``bind`` runs over a recording stand-in for the library.
"""

from __future__ import annotations

import ctypes
import re
import unittest

from pystencil._ffi.bindings import bind
from tests import _PKG_ROOT

_HEADERS = [_PKG_ROOT.parent / "core" / name for name in ("cliApi.h", "abi/cliScriptApi.h")]

_SCALARS = {"int": ctypes.c_int, "double": ctypes.c_double}
_POINTEES = {
  "char": ctypes.c_char, "uint8_t": ctypes.c_uint8, "int": ctypes.c_int, "double": ctypes.c_double,
  "long long": ctypes.c_longlong, "unsigned int": ctypes.c_uint,
}


class _Fn:
  def __init__(self):
    self.argtypes = None
    self.restype = "unset"


class _Lib:
  def __init__(self):
    self.fns = dict()

  def __getattr__(self, name):
    return self.fns.setdefault(name, _Fn())


def _declarations():
  text = "\n".join(h.read_text(encoding="utf-8") for h in _HEADERS)
  text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
  text = re.sub(r"//[^\n]*|^\s*#[^\n]*", "", text, flags=re.M)
  found = dict()
  for ret, name, params in re.findall(r"([A-Za-z_][\w\s*]*?)\b(stencil_cli_\w+)\s*\(([^)]*)\)\s*;", text):
    kinds = list()
    for param in params.split(","):
      param = " ".join(param.split())
      if param in ("", "void"): continue
      kinds.append(re.sub(r"\s*\b\w+$", "", param))  # drop the parameter name
    found[name] = (" ".join(ret.split()), kinds)
  return found


def _accepts(c_type: str, ct) -> bool:
  """Whether ctypes type ``ct`` passes a C ``c_type`` faithfully: a scalar exactly, a pointer
  as a void pointer or a pointer to the same type (``char*`` also as a char pointer)."""
  c_type = c_type.replace("const ", "").replace(" *", "*").strip()
  if not c_type.endswith("*"): return _SCALARS.get(c_type) is ct
  if ct is ctypes.c_void_p: return True
  inner = c_type[:-1].strip()
  if inner == "char": return ct in (ctypes.c_char_p, ctypes.POINTER(ctypes.c_char))
  if inner == "char*": return ct is ctypes.POINTER(ctypes.c_char_p)
  pointee = _POINTEES.get(inner)
  return pointee is not None and ct is ctypes.POINTER(pointee)


class AbiSignatureTests(unittest.TestCase):
  def setUp(self):
    self.lib = _Lib()
    bind(self.lib)
    self.declared = _declarations()

  def test_the_header_reads_whole(self):
    self.assertGreaterEqual(len(self.declared), 60)
    self.assertGreaterEqual(len(self.lib.fns), 55)

  def test_every_binding_matches_its_declaration(self):
    for name, fn in sorted(self.lib.fns.items()):
      with self.subTest(fn=name):
        self.assertIn(name, self.declared)
        ret, params = self.declared[name]
        self.assertIsNotNone(fn.argtypes, "argtypes unset")
        self.assertEqual(len(fn.argtypes), len(params), "arity differs from cliApi.h")
        for i, (c_type, ct) in enumerate(zip(params, fn.argtypes)):
          self.assertTrue(_accepts(c_type, ct), "parameter %d: %s bound as %r" % (i, c_type, ct))
        if ret == "void":
          self.assertIsNone(fn.restype)
        else:
          self.assertTrue(_accepts(ret, fn.restype), "return %s bound as %r" % (ret, fn.restype))

  def test_the_check_refuses_a_wrong_scalar_or_pointee(self):
    self.assertFalse(_accepts("double", ctypes.c_int))
    self.assertFalse(_accepts("int*", ctypes.POINTER(ctypes.c_double)))
    self.assertTrue(_accepts("const uint8_t*", ctypes.c_void_p))


if __name__ == "__main__":
  unittest.main()
