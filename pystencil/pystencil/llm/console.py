"""The §10 console profile's executor side: the hook names the REPL implements, the
applier that calls them, and the helpers that guard and describe console state.
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Sequence

from .._ffi.types import NoneType
from .plan.frame import _FrameMap
from .types import OpPlan

Messages = Sequence[dict]


_CONSOLE_HOOKS = {
  "connect": "plan_connect",
  "disconnect": "plan_disconnect",
  "delete": "plan_delete",
  "openUrl": "plan_open_url",
  "clear": "plan_clear",
  "clearChat": "plan_clear_chat",
}


def _apply_console_op(action: dict, editor: Any, frame: (_FrameMap | NoneType) = None,
           run: ("_PlanRun" | NoneType) = None) -> None:
  """A §10 console-profile op through the console's hook, whose optional return is a §1
  miss note. Without a console session the op is skipped with a note and nothing is read."""
  op = action["op"]
  console = run.console if run is not None else None
  if console is None:
    if run is not None:
      run.notes.append(
        'Skipped "%s" — this op drives the interactive console, and no '
        "console session is attached" % op
      )
    return
  note = getattr(console, _CONSOLE_HOOKS[op])(action)
  if note and run is not None:
    run.notes.append(note)
  # A load/clear that actually replaced the working picture starts a fresh frame; a miss
  # (note returned) changed nothing, so the running transform still applies.
  if op in ("openUrl", "clear") and not note:
    if frame is not None:
      frame.reset()
    if run is not None:
      run.active_name = ""


_SEPARATES = frozenset(" \t\n\r\x0b\x0c<>\"'`")


def written_as_word(text: str, value: str) -> bool:
  """True when ``value`` stands in ``text`` as a whole word (common/fixtures/llm/userEcho): it
  starts the text or follows a separator, opening brackets between them or not, and after any
  closing brackets and sentence punctuation comes a separator or the end — never more of a
  longer URL, host or path."""
  if not value or not text:
    return False
  at = text.find(value)
  while at >= 0:
    opened = at
    while opened > 0 and text[opened - 1] in "([{":
      opened -= 1
    closed = at + len(value)
    while closed < len(text) and text[closed] in ")]}.,;:!?":
      closed += 1
    if (opened == 0 or text[opened - 1] in _SEPARATES) and (
      closed == len(text) or text[closed] in _SEPARATES
    ):
      return True
    at = text.find(value, at + 1)
  return False


def url_echoed_by_user(history: Messages, current_text: str, url: str) -> bool:
  """§10 openUrl guard: true when ``url`` stands as a whole word in the current text or an
  earlier user turn of this session; assistant text, attached content, a turn restored from a
  saved chat (whoever wrote that document wrote it) and the labels picked at an ``ask`` card (the
  model wrote them) never count."""
  if written_as_word(current_text or "", url):
    return True
  for m in history or []:
    if m.get("role") != "user" or m.get("restored") or m.get("card"):
      continue
    if written_as_word(m.get("text") or "", url):
      return True
  return False


def blocked_open_url(plan: OpPlan, history: Messages, current_text: str) -> (str | NoneType):
  """The first top-level ``openUrl`` whose URL the user never wrote (→ the whole
  plan is blocked, nothing executes), or None when every openUrl is an echo."""
  for a in plan.actions:
    if a.get("op") == "openUrl" and not url_echoed_by_user(
      history, current_text, a["url"]
    ):
      return a["url"]
  return None


def resolve_server(urls: Sequence[str], want: str):
  """§10: the index of the exact URL, else of the unique case-insensitive host (or host:port)
  match, else ``"none"`` or ``"ambiguous"`` — the model never introduces an address."""
  want = (want or "").strip()
  if not want:
    return "none"
  for i, u in enumerate(urls):
    if u == want:
      return i
  found: (int | NoneType) = None
  low = want.lower()
  for i, u in enumerate(urls):
    auth = u.split("://", 1)[-1].split("/", 1)[0]
    if auth.startswith("["):  # a bracketed IPv6 literal keeps its brackets
      host = auth[: auth.index("]") + 1] if "]" in auth else auth
    else:
      host = auth.rsplit(":", 1)[0]
    if auth.lower() == low or host.lower() == low:
      if found is not None:
        return "ambiguous"
      found = i
  return found if found is not None else "none"


@dataclass
class ConsoleServer:
  """One live connection as the console-context suffix sees it: the URL and
  (optionally) its project names — NEVER a token; this class has nowhere to put one."""

  url: str
  active: bool = False  # hosts the active fetched project
  projects: (list[str] | NoneType) = None  # None = not fetched/unreachable (line omitted)


MAX_CONTEXT_PROJECTS = 20


def console_context(servers: Sequence[ConsoleServer], active_project: str = "") -> str:
  """The console's §4 system-prompt suffix — connection URLs, the active project, each
  server's project names; port of the cli's ``consoleContextAlloc``."""
  out = [
    "Console state (the console's own connections and project, for answering "
    "questions about it):\n"
  ]
  if not servers:
    out.append("Connections: none — the user can add one with '/connect <url>'.")
  else:
    out.append("Connections (%d): " % len(servers))
    for i, s in enumerate(servers):
      if i:
        out.append(", ")
      out.append(s.url)
      if s.active:
        out.append(" (active project's server)")
    out.append(".")
  if active_project:
    out.append('\nActive server project: "%s".' % active_project)
  else:
    out.append("\nActive server project: none.")
  for s in servers:
    if s.projects is None:  # unknown (unreachable) ≠ empty
      continue
    out.append("\nProjects on %s: " % s.url)
    if not s.projects:
      out.append("(none)")
      continue
    shown = s.projects[:MAX_CONTEXT_PROJECTS]
    out.append(", ".join(shown))
    if len(s.projects) > len(shown):
      out.append(" (+%d more)" % (len(s.projects) - len(shown)))
    out.append(".")
  return "".join(out)
