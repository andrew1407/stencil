"""The reply-pictures corpus (``common/fixtures/llm/replyImages/``, ``llm-providers.md`` §6.6)
through LlmClient's reply extraction: each case's text or error, its kept pictures in reply order
and its dropped count.
"""

from __future__ import annotations

import base64
import unittest

from tests.helpers.fixturebase import _LLM_FIXTURES, _load

from pystencil.llm import LlmClient, LlmConfig, LlmError

_PROVIDERS = {
  "ollama": "ollama", "openai": "openai-compat", "server": "stencil-server",
  "anthropic": "anthropic",
}


def _with_payloads(case: dict) -> dict:
  """``payloads``: each placeholder string in ``response`` and ``expectImages`` becomes the
  base64 of ``bytes`` bytes, the head's decoded bytes first and zeros after."""
  texts = {
    k: base64.b64encode(base64.b64decode(p["head"]).ljust(p["bytes"], b"\0")).decode("ascii")
    for k, p in case.get("payloads", {}).items()
  }

  def put(v):
    if isinstance(v, str): return texts.get(v, v)
    if isinstance(v, list): return [put(i) for i in v]
    if isinstance(v, dict): return {k: put(i) for k, i in v.items()}
    return v

  return {**case, "response": put(case["response"]), "expectImages": put(case.get("expectImages", []))}


_CASES = [_with_payloads(c) for c in _load(_LLM_FIXTURES / "replyImages" / "cases.json")]


class TestReplyImagesFixtures(unittest.TestCase):
  def test_the_corpus_is_real(self):
    self.assertGreaterEqual(len(_CASES), 10)

  def test_reply_pictures(self):
    for case in _CASES:
      with self.subTest(case=case["name"]):
        client = LlmClient(LlmConfig(provider=_PROVIDERS[case["provider"]]))
        if "expectError" in case:
          self.assertEqual(case["expectError"]["kind"], "badReply")
          with self.assertRaises(LlmError):
            client._extract_reply(case["response"])
          self.assertEqual(client.last_images, [])
          continue
        self.assertEqual(client._extract_reply(case["response"]), case["expectReply"])
        want = [(i["mediaType"], i["data"]) for i in case.get("expectImages", [])]
        self.assertEqual(client.last_images, want)
        self.assertEqual(client.last_dropped, case.get("expectDropped", 0))


if __name__ == "__main__":
  unittest.main()
