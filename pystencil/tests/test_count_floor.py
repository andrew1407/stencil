"""Test-count floor for pystencil's suite.

Discovery still finds at least ``TEST_COUNT_FLOOR`` cases, so a stale pattern, a lost
directory or a filter typo cannot pass as "0 failed" while running a fraction of the suite.
A full run must also *execute* that many: importing this module hooks the stock text runner
so a run that loaded the whole suite but skipped most of it (a native band whose classes all
raised ``SkipTest``) fails with an error naming both numbers.
"""

from __future__ import annotations

import os
import unittest
from pathlib import Path

from tests.helpers.nativecase import SKIP_NATIVE_ENV


def _repo_root():
  """Walk up from this file to the checkout root so paths read the same everywhere."""
  for candidate in Path(__file__).resolve().parents:
    if (candidate / ".git").exists():
      return candidate
  raise RuntimeError("repo root not found above " + str(__file__))


REPO_ROOT = _repo_root()

# A floor, not a pin: raise it when the suite grows a lot; additions must never trip it.
TEST_COUNT_FLOOR = 820


def count_cases(suite):
  """Leaf TestCase instances in a discovered suite."""
  return sum(count_cases(t) if isinstance(t, unittest.TestSuite) else 1 for t in suite)


def executed_floor_error(loaded, tests_run, skipped, environ):
  """Why a finished run fails the executed floor, or ``None``.

  Held only when the run loaded the whole suite (``loaded`` at the floor): a ``-k`` or
  single-module run is a deliberate fraction. ``STENCIL_SKIP_NATIVE`` is the documented way
  to drop the native band, so it opts out; a band lost any other way does not. A class whose
  ``setUpClass`` skips counts as one skip and none of its tests as run, so executed is
  ``tests_run - skipped``.
  """
  if loaded < TEST_COUNT_FLOOR or environ.get(SKIP_NATIVE_ENV, "") not in ("", "0"): return None
  executed = tests_run - skipped
  if executed >= TEST_COUNT_FLOOR: return None
  return "pystencil suite executed %d of %d loaded tests (%d skipped), floor is %d" % (
    executed, loaded, skipped, TEST_COUNT_FLOOR)


class _ExecutedFloor:
  """The pseudo-test a floor error is reported against."""

  def shortDescription(self):
    return None

  def __str__(self):
    return "executed test-count floor (tests/test_count_floor.py)"


def _install_executed_floor():
  """Wrap ``TextTestRunner`` once: ``run`` notes the loaded count, and the result's
  ``stopTestRun`` appends the floor error before the runner prints errors and the summary,
  so ``python3 -m unittest`` exits non-zero."""
  runner = unittest.TextTestRunner
  if getattr(runner, "_stencil_floor", False): return
  base_run, base_make = runner.run, runner._makeResult

  def run(self, test):
    self._stencil_loaded = count_cases(test)
    return base_run(self, test)

  def make_result(self):
    result = base_make(self)
    loaded, stop = getattr(self, "_stencil_loaded", 0), result.stopTestRun

    def stop_with_floor():
      stop()
      error = executed_floor_error(loaded, result.testsRun, len(result.skipped), os.environ)
      if error: result.errors.append((_ExecutedFloor(), error))

    result.stopTestRun = stop_with_floor
    return result

  runner.run, runner._makeResult, runner._stencil_floor = run, make_result, True


_install_executed_floor()


class TestCountFloorTests(unittest.TestCase):
  """A suite can report no failures while running a fraction of its tests — a stale
  pattern, a lost directory, a filter typo. This asserts discovery still finds them."""

  def test_discovery_finds_at_least_the_floor(self):
    # A fresh loader: `-k` sets name patterns on the default one, which would count only the match.
    found = count_cases(
      unittest.TestLoader().discover(
        str(Path(__file__).resolve().parent), top_level_dir=str(REPO_ROOT / "pystencil")
      )
    )
    self.assertGreaterEqual(
      found,
      TEST_COUNT_FLOOR,
      "pystencil suite collapsed to %d tests, floor is %d" % (found, TEST_COUNT_FLOOR),
    )

  def test_a_full_run_that_skipped_its_native_band_fails(self):
    """1,025 loaded, 580 run, 112 of them class skips: the shape of a lost native band."""
    error = executed_floor_error(1025, 580, 112, {})
    self.assertIn("executed 468 of 1025 loaded tests (112 skipped), floor is 820", error)

  def test_the_executed_floor_spares_partial_runs_and_the_opt_out(self):
    self.assertIsNone(executed_floor_error(1025, 1025, 0, {}))
    self.assertIsNone(executed_floor_error(TEST_COUNT_FLOOR - 1, 3, 0, {}))
    self.assertIsNone(executed_floor_error(1025, 580, 112, {SKIP_NATIVE_ENV: "1"}))
    self.assertIsNotNone(executed_floor_error(1025, 580, 112, {SKIP_NATIVE_ENV: "0"}))

  def test_the_stock_runner_carries_the_hook(self):
    """`python3 -m unittest discover` builds a plain TextTestRunner after discovery imported
    this module; losing the wrap would leave only the discovery count."""
    self.assertTrue(getattr(unittest.TextTestRunner, "_stencil_floor", False))


if __name__ == "__main__":
  unittest.main()
