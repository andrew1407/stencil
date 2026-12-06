"""The reply-pictures corpus (``common/fixtures/llm/replyImages/``, ``llm-providers.md`` §6.6)
through LlmClient's reply extraction: each case's text or error, its kept pictures in reply order
and its dropped count.
"""

from __future__ import annotations

import unittest

from tests.helpers.fixturebase import _LLM_FIXTURES, _load

from pystencil.llm import LlmClient, LlmConfig, LlmError

_PROVIDERS = {
  "ollama": "ollama", "openai": "openai-compat", "server": "stencil-server",
  "anthropic": "anthropic",
}
_CASES = _load(_LLM_FIXTURES / "replyImages" / "cases.json")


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
