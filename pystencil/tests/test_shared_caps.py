"""The caps pystencil shares with every surface, read from common/config itself: the fetch body,
the list walk, the decode side, a provider reply, the §7 attachment types and the media type a
`.stencil` file's image is labelled with.
"""

import json
import unittest
from pathlib import Path

from pystencil import _net
from pystencil.codecs.sniff import MAX_SIDE
from pystencil.editor._snapshot import _project_mime
from pystencil.llm.config import ACCEPTED_MEDIA_TYPES
from pystencil.server import _LLM_REPLY_BYTES
from pystencil.server import projects as projects_mod

_CONFIG = Path(__file__).resolve().parent.parent.parent / "common" / "config"


def _table(rel: str) -> dict:
  with open(_CONFIG / rel, encoding="utf-8") as fh:
    return json.load(fh)


class SharedCapsTests(unittest.TestCase):
  def test_network_and_decode_caps_are_constants_json(self):
    canon = _table("constants.json")
    self.assertEqual(_net.MAX_FETCH_BYTES, canon["NETWORK"]["fetchBodyMaxBytes"])
    self.assertEqual(projects_mod._MAX_LIST_PAGES, canon["NETWORK"]["listPagesMax"])
    self.assertEqual(MAX_SIDE, canon["LIMITS"]["imageMaxSide"])

  def test_llm_reply_cap_and_attachment_types_are_providers_json(self):
    canon = _table("llm/providers.json")
    clip = canon["replyImages"]["maxClipBytes"]
    self.assertEqual(_LLM_REPLY_BYTES, canon["reply"]["maxBytes"] + 4 * ((clip + 2) // 3))
    self.assertEqual(set(ACCEPTED_MEDIA_TYPES), set(canon["attachments"]["mediaTypes"].values()))

  def test_project_image_mime_is_media_types_project_image(self):
    canon = _table("mediaTypes.json")
    for ext in canon["projectImage"]["extensions"]:
      want = canon["mimeOverrides"].get(ext, "image/" + ext)
      with self.subTest(ext=ext):
        self.assertEqual(_project_mime(ext), want)
        self.assertEqual(_project_mime(ext.upper()), want)
    self.assertEqual(_project_mime("tiff"), canon["projectImage"]["fallback"])


if __name__ == "__main__":
  unittest.main()
