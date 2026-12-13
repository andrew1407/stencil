"""§10 console-settings op validation: keys, grammars and the surface's own limits."""

from __future__ import annotations

import unittest

from pystencil.llm import parse_op_plan
from tests.helpers.stubs import _plan_json
from tests.helpers.nativecase import NativeCase


class ConsoleOpValidationTest(NativeCase):
  """The §10 console-profile ops' typed output (shape only — resolution and the /delete
  guards run at execution) and their variant ban. The rejected shapes are cases in
  common/fixtures/llm/opPlan."""

  def test_connect_disconnect_trim_their_server(self):
    plan = parse_op_plan(
      _plan_json(
        actions=[
          {"op": "connect", "server": " http://a.example:8090 "},
          {"op": "disconnect", "server": "a.example"},
        ]
      )
    )
    self.assertEqual(plan.actions[0], {"op": "connect", "server": "http://a.example:8090"})
    self.assertEqual(plan.actions[1], {"op": "disconnect", "server": "a.example"})

  def test_delete_types_its_path(self):
    plan = parse_op_plan(_plan_json(actions=[{"op": "delete", "path": "old.stencil"}]))
    self.assertEqual(plan.actions, [{"op": "delete", "path": "old.stencil"}])

  def test_open_url_trims_and_defaults_incognito(self):
    plan = parse_op_plan(
      _plan_json(
        actions=[
          {"op": "openUrl", "url": " https://a.example/cat.png ", "incognito": True},
          {"op": "openUrl", "url": "HTTP://b.example/x.jpg"},
        ]
      )
    )
    self.assertEqual(
      plan.actions[0],
      {"op": "openUrl", "url": "https://a.example/cat.png", "incognito": True},
    )
    self.assertEqual(
      plan.actions[1],
      {"op": "openUrl", "url": "HTTP://b.example/x.jpg", "incognito": False},
    )

  def test_clear_and_clear_chat_type_as_bare_ops(self):
    for op in ("clear", "clearChat"):
      plan = parse_op_plan(_plan_json(actions=[{"op": op}]))
      self.assertEqual(plan.actions, [{"op": op}])

  def test_accent_reconnect_copy_stay_unknown_ops(self):
    # The three cli-console ops pystencil deliberately does NOT carry (§10:
    # no theme, no reconnect command, no clipboard) — skipped with a warning.
    plan = parse_op_plan(
      _plan_json(
        actions=[
          {"op": "accent", "color": "#7c3aed"},
          {"op": "reconnect", "server": "a.example"},
          {"op": "copy"},
        ]
      )
    )
    self.assertEqual(plan.actions, [])
    self.assertEqual(
      plan.warnings,
      ['Skipped unknown operation "accent"', 'Skipped unknown operation "reconnect"',
      'Skipped unknown operation "copy"'],
    )

  def test_console_ops_cannot_appear_in_variants(self):
    # §1: the variant is dropped with a warning; the plan itself survives.
    for action in (
      {"op": "connect", "server": "a"},
      {"op": "disconnect", "server": "a"},
      {"op": "delete", "path": "x.stencil"},
      {"op": "openUrl", "url": "https://a.example/x"},
      {"op": "clear"},
      {"op": "clearChat"},
    ):
      plan = parse_op_plan(
        _plan_json(variants=[{"label": "v", "actions": [action]}])
      )
      self.assertEqual(plan.variants, [])
      hint = (" — open the URL as a top-level action; picking images off a web page is the "
              "extension assistant's job") if action["op"] == "openUrl" else ""
      self.assertEqual(
        plan.warnings,
        ['Dropped variant 1 ("v") — editor-settings op "%s" is not allowed inside variants%s; '
        "the rest of the plan ran" % (action["op"], hint)],
      )
