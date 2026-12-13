"""Validation of the history ops and the newer action forms."""

from __future__ import annotations

import unittest

from pystencil.llm import parse_op_plan
from tests.helpers.stubs import _plan_json
from tests.helpers.nativecase import NativeCase


class HistoryOpValidationTest(NativeCase):
  """§2 undo/redo/reset: typed shapes and the top-level-only rule (the rejected shapes and
  bounds are cases in common/fixtures/llm/opPlan)."""

  def test_undo_redo_shapes(self):
    plan = parse_op_plan(
      _plan_json(actions=[{"op": "undo"}, {"op": "redo", "steps": 20}])
    )
    self.assertEqual(plan.actions[0], {"op": "undo", "steps": 1})  # default 1
    self.assertEqual(plan.actions[1], {"op": "redo", "steps": 20})

  def test_reset_types_as_a_bare_op(self):
    plan = parse_op_plan(_plan_json(actions=[{"op": "reset"}]))
    self.assertEqual(plan.actions, [{"op": "reset"}])

  def test_undo_redo_are_top_level_only(self):
    # §1: the misplaced op costs that VARIANT its place, never the whole plan.
    for op in ("undo", "redo"):
      plan = parse_op_plan(
        _plan_json(variants=[{"label": "v", "actions": [{"op": op}]}])
      )
      self.assertEqual(plan.variants, [])
      self.assertEqual(
        plan.warnings,
        ['Dropped variant 1 ("v") — "%s" steps the live edit history — a top-level action '
        "only, not allowed inside variants or previews; the rest of the plan ran" % op],
      )


class NewActionFormsValidationTest(NativeCase):
  """The §2 forms this change adds: formula enabled/empty, page custom dims,
  blank width/height, and crop's console-only landscape spec key."""

  def test_formula_enabled_alone_types_as_given(self):
    for flag in (True, False):
      plan = parse_op_plan(_plan_json(actions=[{"op": "formula", "enabled": flag}]))
      self.assertEqual(plan.actions, [{"op": "formula", "enabled": flag}])

  def test_formula_empty_expr_clears_that_axis(self):
    plan = parse_op_plan(_plan_json(actions=[{"op": "formula", "axis": "y", "expr": ""}]))
    self.assertEqual(plan.actions, [{"op": "formula", "axis": "y", "expr": ""}])

  def test_page_custom_dims_type_as_floats(self):
    plan = parse_op_plan(_plan_json(actions=[{"op": "page", "width": 20, "height": 30.5}]))
    self.assertEqual(plan.actions, [{"op": "page", "width": 20.0, "height": 30.5}])

  def test_blank_dims_ride_as_width_height(self):
    plan = parse_op_plan(
      _plan_json(actions=[{"op": "blank", "color": "#ffffff", "width": 20, "height": 30}])
    )
    self.assertEqual(
      plan.actions,
      [{"op": "blank", "color": "#ffffff", "width": 20.0, "height": 30.0}],
    )

  def test_crop_landscape_spec_key(self):
    plan = parse_op_plan(
      _plan_json(actions=[{"op": "crop", "spec": {"x1": "10%", "landscape": True}}])
    )
    self.assertEqual(plan.actions[0]["spec"], {"x1": "10%", "landscape": True})
    # landscape: false is dropped from the normalized spec (it means "no derivation").
    plan = parse_op_plan(
      _plan_json(actions=[{"op": "crop", "spec": {"x1": "10%", "landscape": False}}])
    )
    self.assertEqual(plan.actions[0]["spec"], {"x1": "10%"})
