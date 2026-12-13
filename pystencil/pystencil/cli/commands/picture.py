"""The last reply's pictures and clips (``llm-chat.md`` §14.5–§14.6): written as they arrive, then
``/picture`` lists them, ``open [n]`` makes one the working image and ``save [n] [local|server|host]``
saves one as a new project. Twin of ``cli/src/console/llm/picture.zig``; a pystencil console never
pairs, so ``host`` is never live here, and it reads no video, so a clip is listed but not opened.
"""

from __future__ import annotations

import base64
import json
import os

from ...llm.pictures import Picture, base_name, create_free, dropped_line, extension, picture_name, write_picture
from ..registry import command

_USAGE = "picture takes 'open [n]' or 'save [n] [local|server|host]' — e.g. '/picture save 2 server'"
_MAX_SUFFIX = 1000


def parse_picture_args(arg: str):
  """``(verb, n, dest)`` — verb ``list``/``open``/``save``, dest None for the default; None on a
  usage error."""
  words = arg.split()
  if not words: return ("list", 1, None)
  verb = words[0].lower()
  if verb not in ("open", "save"): return None
  n, dest = 1, None
  for w in words[1:]:
    if w.isdigit():
      if int(w) == 0: return None
      n = int(w)
    elif verb == "save" and dest is None and w.lower() in ("local", "server", "host"):
      dest = w.lower()
    else:
      return None
  return (verb, n, dest)


def free_name(name: str, taken) -> str:
  """``freeProjectName``: ``name``, else the first ``name N`` that ``taken`` does not refuse."""
  for n in range(1, _MAX_SUFFIX + 1):
    cand = name if n == 1 else "%s %d" % (name, n)
    if not taken(cand): return cand
  raise OSError("no free name for '%s'" % name)


class _PictureCommands:
  """The reply pictures a /prompt turn kept, and what /picture does with them."""

  def _keep_pictures(self, client, first_round: bool) -> None:
    """Write the reply's kept pictures into the working directory; round 2 adds to round 1."""
    if first_round: self._pictures = list()
    dropped = getattr(client, "last_dropped", 0)
    stem = picture_name(self._picture_from)
    for media_type, b64 in getattr(client, "last_images", None) or []:
      pic = write_picture("", stem, media_type, b64)
      if pic is None:
        dropped += 1
        continue
      self._pictures.append(pic)
      if pic.width: self._report_wrote(pic.path, pic.width, pic.height)
      else: self._say("wrote %s" % pic.path)
    if dropped: self._note(dropped_line(dropped))

  @command(
    "picture", "pictures", "pic",
    usage="/picture [open|save n]",
    help="the last reply's generated pictures and clips: list | open n (becomes the\n"
      "working image) | save n [local|server|host] (a new project; default its home)",
  )
  def _cmd_picture(self, arg: str) -> None:
    parsed = parse_picture_args(arg)
    if parsed is None:
      self._err(_USAGE)
      return
    verb, n, dest = parsed
    if not self._pictures:
      self._note("the last reply carried no picture")
      return
    if verb == "list":
      for i, p in enumerate(self._pictures, 1):
        kind = "clip" if p.clip else "picture"
        size = "%dx%d, " % (p.width, p.height) if p.width else ""
        self._say("  %d. %s (%s%s)" % (i, p.path, size, kind))
      return
    if n > len(self._pictures):
      self._err("there is no picture %d — the last reply carried %d" % (n, len(self._pictures)))
      return
    pic = self._pictures[n - 1]
    if pic.clip:
      self._err("could not take a frame from the clip (pystencil reads no video) — %s is on disk" % pic.path)
      return
    if verb == "open": return self._open_picture(pic)
    dest = dest or ("server" if self._remote is not None else "local")
    if dest == "local": return self._save_picture_local(pic)
    conn = self._picture_server() if dest == "server" else None
    if conn is None:
      self._err("no %s is live — '/picture save %d local' saves it here" % (dest, n))
      return
    self._save_picture_remote(conn, pic)

  def _picture_description(self) -> str:
    return 'Generated from "%s"' % self._picture_from if self._picture_from else ""

  def _open_picture(self, pic: Picture) -> None:
    """*Open & replace*: the open image keeps its name and project; none open, it opens by its file."""
    name = self._editor.name if self._editor.has_image() else base_name(pic.path)
    self._editor.load(pic.data, name=name)
    w, h = self._editor.image_size
    self._say('opened picture as "%s" (%dx%d)' % (name, w, h))

  def _save_picture_local(self, pic: Picture) -> None:
    name = free_name(picture_name(self._picture_from), lambda c: os.path.exists(c + ".stencil"))
    doc = {"format": "stencil-project", "version": 1, "name": name}
    if self._picture_description(): doc["description"] = self._picture_description()
    doc["image"] = {
      "dataUrl": "data:%s;base64,%s" % (pic.media_type, base64.b64encode(pic.data).decode("ascii")),
      "ext": extension(pic.media_type), "w": pic.width, "h": pic.height,
    }
    doc["layout"] = {"imageWidth": pic.width, "imageHeight": pic.height, "lines": []}
    path = create_free("", name, "stencil", json.dumps(doc, indent=2).encode("utf-8"))
    self._say("wrote %s (project)" % path)

  def _picture_server(self):
    """The working project's server, else the first connected one."""
    if self._remote is not None: return self._remote[0]
    urls = self._manager.connections
    return self._manager.get(urls[0]) if urls else None

  def _save_picture_remote(self, conn, pic: Picture) -> None:
    taken = {p.get("name") for p in conn.list_projects() if isinstance(p, dict)}
    name = free_name(picture_name(self._picture_from), taken.__contains__)
    rec = conn.create_project(name=name, source="", hasImage=True, description=self._picture_description() or None)
    try:
      conn.put_first_original(rec["id"], pic.data, extension(pic.media_type), pic.width, pic.height)
    except BaseException:
      # A failed upload takes its project with it, so no empty project keeps the name (best effort).
      try: conn.delete_project(rec["id"])
      except Exception: pass
      raise
    self._say('saved project "%s" to %s' % (name, getattr(conn, "base", "the server")))
