"""url_echoed_by_user over the shared user-echo vectors.

Part of the cross-surface fixture-conformance walk; the corpus roots and the
shared helpers live in :mod:`tests.helpers.fixturebase`. pystencil runs ``openUrl``
only, so the ``path`` cases (a console ``openFile`` / ``save`` destination) are not its own.
"""

from __future__ import annotations

import unittest

from tests.helpers.fixturebase import _LLM_FIXTURES, _load

from pystencil.llm import Chat, url_echoed_by_user

_CASES = [c for c in _load(_LLM_FIXTURES / "userEcho" / "cases.json") if c["kind"] == "url"]


class TestUserEchoFixtures(unittest.TestCase):
  def test_a_url_is_echoed_only_as_a_whole_word_of_the_users_text(self):
    self.assertGreater(len(_CASES), 10)
    for case in _CASES:
      with self.subTest(case["name"]):
        text, url, want = case["text"], case["value"], case["echoed"]
        self.assertEqual(url_echoed_by_user([], text, url), want)
        earlier = [{"role": "user", "text": text, "images": []}]
        self.assertEqual(url_echoed_by_user(earlier, "go on", url), want)

  def test_only_turns_the_user_typed_in_this_session_are_read(self):
    url, said = "https://a.example/cat.png", "load https://a.example/cat.png please"
    self.assertFalse(url_echoed_by_user([{"role": "assistant", "text": said}], "crop it", url))
    self.assertFalse(url_echoed_by_user([{"role": "user", "text": said, "restored": True}], "crop it", url))
    # The labels picked at an ask card are the model's words.
    self.assertFalse(url_echoed_by_user([{"role": "user", "text": said, "card": True}], "crop it", url))
    doc = {"version": 1, "savedAt": 1, "messages": [{"role": "user", "text": said}]}
    restored = Chat.from_doc(doc)
    self.assertEqual(len(restored.history), 1)
    self.assertFalse(url_echoed_by_user(restored.history, "crop it", url))
    self.assertNotIn("restored", restored.to_doc(1)["messages"][0])


if __name__ == "__main__":
  unittest.main()
