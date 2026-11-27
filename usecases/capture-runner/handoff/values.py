"""The values a terminal scene's lines are formatted from, and the codes it trades with the browser
peer browserPeer.mjs drives, as files in <root>.handoff/ (beside the root the recorder wipes): each
named group a step's `give` matches is written out, and a `{name}` not given yet is waited for.
"""

from __future__ import annotations

import os
import re
import time


class Handoff(dict):
  """config/shared.json's values, then whatever the pairing peer hands over."""

  def __init__(self, scene_root: str, timeout: float = 90.0, **values):
    super().__init__(values)
    self.dir, self.timeout = scene_root.rstrip(os.sep) + ".handoff", timeout

  # A code wraps over the terminal's rows: its pieces join back into the one word it was printed as.
  def give(self, found: (re.Match | None)) -> None:
    for name, text in (found.groupdict() if found else dict()).items():
      os.makedirs(self.dir, exist_ok=True)
      with open(os.path.join(self.dir, name + ".part"), "w") as dst: dst.write("".join(text.split()))
      os.replace(os.path.join(self.dir, name + ".part"), os.path.join(self.dir, name))

  def __missing__(self, name: str) -> str:
    path, end = os.path.join(self.dir, name), time.time() + self.timeout
    while not os.path.exists(path):
      if time.time() > end: raise TimeoutError("the pairing peer never handed over {%s}" % name)
      time.sleep(0.1)
    with open(path) as src: return src.read().strip()
