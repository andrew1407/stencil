"""The package-wide name lint, pyflakes' core without the dependency: every loaded name resolves
to a binding or a builtin, every import is read, and no local is assigned only to be dropped.

Scopes are function-level (a comprehension shares its function's), so the lint is lax where
Python is strict and never the other way round: a name it reports is a real defect.
"""

from __future__ import annotations

import ast
import builtins
import tempfile
import unittest
from pathlib import Path

from tests import _PKG_ROOT

PACKAGE = Path(_PKG_ROOT) / "pystencil"
MODULE_DUNDERS = {"__file__", "__name__", "__doc__", "__spec__", "__path__", "__package__",
                  "__loader__", "__builtins__", "__class__"}
BUILTINS = set(dir(builtins)) | MODULE_DUNDERS
FUNCS = (ast.FunctionDef, ast.AsyncFunctionDef, ast.Lambda)
SCOPES = FUNCS + (ast.ClassDef,)


class _Scope:
  def __init__(self, node, parent):
    self.node, self.parent = node, parent
    self.bound: set[str] = set()
    self.loads: list[ast.Name] = []
    self.is_class = isinstance(node, ast.ClassDef)


def _arg_names(args):
  every = args.posonlyargs + args.args + args.kwonlyargs + [args.vararg, args.kwarg]
  return {a.arg for a in every if a is not None}


def _scopes(tree):
  """Every scope of `tree`, each with the names it binds and the names it loads."""
  module = _Scope(tree, None)
  out = [module]

  def visit(node, scope):
    for child in ast.iter_child_nodes(node):
      bind(child, scope)

  def bind(node, scope):
    if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
      scope.bound.add(node.name)
      for part in node.decorator_list + getattr(node, "bases", []) + getattr(node, "keywords", []):
        bind(part, scope)
      if isinstance(node, ast.ClassDef):
        inner = _Scope(node, scope)
      else:
        for default in node.args.defaults + [d for d in node.args.kw_defaults if d]:
          bind(default, scope)
        for ann in [a.annotation for a in node.args.args + node.args.kwonlyargs] + [node.returns]:
          if ann is not None:
            bind(ann, scope)
        inner = _Scope(node, scope)
        inner.bound |= _arg_names(node.args)
      out.append(inner)
      for stmt in node.body:
        bind(stmt, inner)
      return
    if isinstance(node, ast.Lambda):
      inner = _Scope(node, scope)
      inner.bound |= _arg_names(node.args)
      out.append(inner)
      bind(node.body, inner)
      return
    if isinstance(node, ast.Name):
      (scope.loads.append(node) if isinstance(node.ctx, ast.Load) else scope.bound.add(node.id))
    elif isinstance(node, (ast.Import, ast.ImportFrom)):
      scope.bound |= {(a.asname or a.name).split(".")[0] for a in node.names}
    elif isinstance(node, ast.Global):
      module.bound |= set(node.names)
      scope.bound |= set(node.names)
    elif isinstance(node, ast.Nonlocal):
      scope.bound |= set(node.names)
    elif isinstance(node, ast.ExceptHandler) and node.name:
      scope.bound.add(node.name)
    elif type(node).__name__ in ("MatchAs", "MatchStar", "MatchMapping"):
      scope.bound |= {getattr(node, "name", None), getattr(node, "rest", None)} - {None}
    visit(node, scope)

  visit(tree, module)
  return out


def _visible(name, scope):
  if name in scope.bound:
    return True
  scope = scope.parent
  while scope is not None:
    if not scope.is_class and name in scope.bound:
      return True
    scope = scope.parent
  return name in BUILTINS


def _string_names(tree):
  """Names inside string annotations and ``__all__``: they count as reads."""
  names = set()
  for node in ast.walk(tree):
    if isinstance(node, ast.Constant) and isinstance(node.value, str) and node.value.isprintable():
      try:
        expr = ast.parse(node.value, mode="eval")
      except SyntaxError:
        continue
      names |= {n.id for n in ast.walk(expr) if isinstance(n, ast.Name)}
  return names


def _undefined(tree):
  return [f"{n.lineno}: {n.id}" for s in _scopes(tree) for n in s.loads if not _visible(n.id, s)]


def _unused_imports(tree):
  read = {n.id for n in ast.walk(tree) if isinstance(n, ast.Name) and isinstance(n.ctx, ast.Load)}
  read |= {n.value.id for n in ast.walk(tree)
           if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name)}
  read |= _string_names(tree)
  found = []
  for node in ast.walk(tree):
    if isinstance(node, ast.ImportFrom) and node.module == "__future__":
      continue
    if isinstance(node, (ast.Import, ast.ImportFrom)):
      for alias in node.names:
        name = (alias.asname or alias.name).split(".")[0]
        if name not in read and name != "*":
          found.append(f"{node.lineno}: {name}")
  return found


def _dead_locals(tree):
  """A plain ``name = value`` in a function whose name nothing in that function reads."""
  found = []
  for func in ast.walk(tree):
    if not isinstance(func, (ast.FunctionDef, ast.AsyncFunctionDef)):
      continue
    read = {n.id for n in ast.walk(func) if isinstance(n, ast.Name) and not isinstance(n.ctx, ast.Store)}
    declared = {name for n in ast.walk(func) if isinstance(n, (ast.Global, ast.Nonlocal)) for name in n.names}
    for stmt in ast.walk(func):
      targets = stmt.targets if isinstance(stmt, ast.Assign) else (
        [stmt.target] if isinstance(stmt, ast.AnnAssign) and stmt.value is not None else [])
      for t in targets:
        if isinstance(t, ast.Name) and t.id not in read | declared and not t.id.startswith("_"):
          found.append(f"{t.lineno}: {t.id}")
  return found


def lint(source, facade=False):
  """Every finding in one module's source, as ``kind line: name``."""
  tree = ast.parse(source)
  out = [f"undefined {x}" for x in _undefined(tree)] + [f"dead local {x}" for x in _dead_locals(tree)]
  return out if facade else out + [f"unused import {x}" for x in _unused_imports(tree)]


class NamesTest(unittest.TestCase):
  def test_every_module_is_clean(self) -> None:
    files = sorted(PACKAGE.rglob("*.py"))
    self.assertGreater(len(files), 50)
    found = []
    for path in files:
      for finding in lint(path.read_text(encoding="utf-8"), facade=path.name == "__init__.py"):
        found.append(f"{path.relative_to(PACKAGE)}:{finding}")
    self.assertEqual(found, [])

  def test_the_lint_catches_each_kind(self) -> None:
    src = "import os\nimport sys\ndef f(a):\n  b = 1\n  return a + missing + sys.argv\n"
    self.assertEqual(lint(src), ["undefined 5: missing", "dead local 4: b", "unused import 1: os"])

  def test_the_lint_respects_scopes(self) -> None:
    src = ("class C:\n  k = 1\n  def m(self):\n    return k\n"
           "def g():\n  n = 0\n  def h():\n    nonlocal n\n    n += 1\n  return h\n"
           "xs = [y for y in range(3)]\nf = lambda q: q + len(xs)\n")
    self.assertEqual(lint(src), ["undefined 4: k"])

  def test_string_annotations_count_as_reads(self) -> None:
    with tempfile.TemporaryDirectory() as tmp:
      path = Path(tmp) / "m.py"
      path.write_text("from x import Thing\ndef f() -> 'Thing':\n  pass\n", encoding="utf-8")
      self.assertEqual(lint(path.read_text(encoding="utf-8")), [])


if __name__ == "__main__":
  unittest.main()
