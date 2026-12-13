"""ServerConnection walked over common/fixtures/server/exchanges.json (its _schema.md): each call
builds the corpus request exactly and hands back the corpus answer whole, at the one urllib seam."""

from __future__ import annotations

import email.message
import io
import json
import unittest
import urllib.error
import urllib.parse
from pathlib import Path
from unittest import mock

from pystencil.server import ServerConnection
from pystencil.server.http import ServerError

_CORPUS = Path(__file__).resolve().parents[3] / "common" / "fixtures" / "server" / "exchanges.json"
EX = json.loads(_CORPUS.read_text(encoding="utf-8"))
BASE = "http://corpus.test"
P1, P2, MISSING = EX["seed"][0]["record"]["id"], EX["seed"][1]["record"]["id"], "p_gone9_z"
_CASES = {c["name"]: c for c in EX["cases"]}
_LLM = "the /llm client is common/fixtures/llm/providerWire/server.json"
NOT_MADE = {
  "token-mint": "a supplied token mints only after its probe is refused (session-refused)",
  "token-mint-invite": "pystencil mints no invites",
  "list-limit": "a list walks the cursor without ?limit=",
  "get-not-modified": "a project read never revalidates",
  "update-keywords": "update_project writes no keywords",
  "update-blank-color": "update_project writes no blank colour",
  "llm-info": _LLM, "llm-chat": _LLM, "llm-chat-foreign-prompt": _LLM, "llm-off": _LLM,
}


def steps_of(*names: str) -> list:
  return [s for n in names for s in _CASES[n]["steps"]]


def request_of(name: str) -> dict:
  return _CASES[name]["steps"][0]["request"]


def answer_of(name: str) -> dict:
  return _CASES[name]["steps"][0]["response"]


class _CorpusServer:
  """Plays `steps` in order at `_http_open`, holding each request to the step's."""

  def __init__(self, test: unittest.TestCase, steps: list) -> None:
    self.test, self.queue = test, list(steps)

  def __call__(self, req, error_from, **_kw):
    t = self.test
    t.assertTrue(self.queue, "unexpected %s %s" % (req.get_method(), req.full_url))
    step = self.queue.pop(0)
    r, a = step["request"], step["response"]
    url = urllib.parse.urlsplit(req.full_url)
    t.assertEqual(req.get_method(), r["method"])
    t.assertEqual("%s://%s%s" % (url.scheme, url.netloc, url.path), BASE + r["path"])
    t.assertEqual(dict(urllib.parse.parse_qsl(url.query)), r.get("query", {}))
    bearer = {"admin": EX["admin"], "wrong": "tok-wrong"}.get(r.get("auth"), EX["token"])
    if r.get("auth") != "none": t.assertEqual(req.get_header("Authorization"), "Bearer " + bearer)
    if "json" in r: t.assertEqual(json.loads(req.data.decode("utf-8")), r["json"])
    elif "bodyHex" in r: t.assertEqual(bytes(req.data).hex(), r["bodyHex"])
    else: t.assertIsNone(req.data)
    body = json.dumps(a["json"]).encode() if "json" in a else bytes.fromhex(a.get("bodyHex", ""))
    if a["status"] >= 300:
      hdrs = email.message.Message()
      raise error_from(urllib.error.HTTPError(req.full_url, a["status"], "corpus", hdrs, io.BytesIO(body)))
    return a["status"], body


class ServerCorpusTest(unittest.TestCase):
  def walk(self, names: tuple, run, token: str = EX["token"]):
    server = _CorpusServer(self, steps_of(*names))
    conn = ServerConnection(BASE, token=token)
    conn._name_refused = ""
    with mock.patch("pystencil.server.connection._http_open", server):
      out = run(conn)
    self.assertEqual(server.queue, [], "steps the client never asked")
    return out

  def refused(self, name: str, run) -> None:
    with self.assertRaises(ServerError) as err:
      self.walk((name,), run)
    self.assertEqual((err.exception.status, err.exception.code, err.exception.message),
                     (answer_of(name)["status"], answer_of(name)["json"]["code"], answer_of(name)["json"]["message"]))

  def test_every_case_is_walked_or_named(self) -> None:
    self.assertEqual(sorted(set(WALKED) | set(NOT_MADE)), sorted(_CASES))

  def test_session(self) -> None:
    conn = self.walk(("session",), lambda c: c.connect())
    self.assertEqual((conn.status, conn.credential_kind), ("connected", "session"))

  def test_refused_token_neither_probes_nor_mints(self) -> None:
    with self.assertRaises(ServerError) as err:
      self.walk(("session-refused", "token-refused"), lambda c: c.connect(), token="tok-wrong")
    self.assertEqual(err.exception.status, answer_of("token-refused")["status"])

  def test_lists(self) -> None:
    for name in ("list", "list-paged"):
      pages = [p for s in steps_of(name) for p in s["response"]["json"]["projects"]]
      self.assertEqual(self.walk((name,), lambda c: c.list_projects()), pages, name)

  def test_reads(self) -> None:
    self.assertEqual(self.walk(("get",), lambda c: c.get_project(P1)), answer_of("get")["json"])
    self.assertEqual(self.walk(("get-blank",), lambda c: c.get_project(P2)), answer_of("get-blank")["json"])
    self.refused("get-missing", lambda c: c.get_project(MISSING))

  def test_creates(self) -> None:
    for name in ("create", "create-from-page", "create-from-file"):
      body = request_of(name)["json"]
      self.assertEqual(self.walk((name,), lambda c: c.create_project(**body)), answer_of(name)["json"], name)

  def test_updates(self) -> None:
    keys = {"name": "name", "layout": "layout", "color": "color", "description": "description", "expiresAt": "expires_at"}
    for name in ("update", "update-layout", "update-name", "update-color", "update-color-clear", "update-description", "update-expiry"):
      r = request_of(name)
      kw = {keys[k]: v for k, v in r["json"].items() if k != "version"}
      pid = r["path"].rsplit("/", 1)[1]
      got = self.walk((name,), lambda c: c.update_project(pid, version=r["json"]["version"], **kw))
      self.assertEqual(got, answer_of(name)["json"], name)
    self.refused("update-conflict", lambda c: c.update_project(P1, name="Late", version=2))
    self.refused("update-missing", lambda c: c.update_project(MISSING, name="Late", version=0))

  def test_deletes(self) -> None:
    self.assertIsNone(self.walk(("delete",), lambda c: c.delete_project(P1)))
    self.assertIsNone(self.walk(("delete-missing",), lambda c: c.delete_project(MISSING)))
    self.assertIsNone(self.walk(("file-delete",), lambda c: c.delete_file(P1, "chat")))
    self.refused("file-delete-refused", lambda c: c.delete_file(P1, "original"))

  def test_files(self) -> None:
    for name in ("file-get", "file-get-result", "file-get-chat"):
      _, _, pid, _, kind = request_of(name)["path"].split("/")
      self.assertEqual(self.walk((name,), lambda c: c.get_file(pid, kind)).hex(), answer_of(name)["bodyHex"], name)
    self.refused("file-get-missing", lambda c: c.get_file(P2, "original"))
    for name in ("file-put-original", "file-put-result", "file-put-chat"):
      r = request_of(name)
      _, _, pid, _, kind = r["path"].split("/")
      q = r["query"]
      put = lambda c: c.put_file(pid, kind, bytes.fromhex(r["bodyHex"]), q["ext"], int(q["w"]), int(q["h"]))
      self.assertEqual(self.walk((name,), put), answer_of(name)["json"], name)


WALKED = (
  "session", "session-refused", "token-refused", "list", "list-paged", "get", "get-blank", "get-missing",
  "create", "create-from-page", "create-from-file", "update", "update-layout", "update-name", "update-color", "update-color-clear",
  "update-description", "update-expiry", "update-conflict", "update-missing", "delete", "delete-missing",
  "file-delete", "file-delete-refused", "file-get", "file-get-result", "file-get-chat", "file-get-missing",
  "file-put-original", "file-put-result", "file-put-chat",
)


if __name__ == "__main__":
  unittest.main()
