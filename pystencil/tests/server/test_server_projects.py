"""Project field writes: the version-guarded one-field setters, the save-back's conflict, the
record readers, and the request bodies the server corpus does not hold.

The PUT bodies for a name, colour, cleared colour, description, expiry and layout-only write
(None keeping every other field) are walked from common/fixtures/server/exchanges.json by
test_server_corpus.py; these cases cover what no corpus case carries."""

from __future__ import annotations

import json
import unittest

from pystencil.server import ServerConnection, ServerError
from pystencil.server.diff import _FIELD_WRITE_RETRIES

# (setter, argument, the PUT field it writes)
SETTERS = (
  ("rename_project", "Renamed", {"name": "Renamed"}),
  ("set_project_description", "note", {"description": "note"}),
  ("set_project_description", "", {"description": ""}),
  ("set_project_expiration", 9000, {"expiresAt": 9000}),
  ("set_project_expiration", 0, {"expiresAt": 0}),
)


class _Server:
  """A stub `_open`: GET answers the next version, PUT answers `put(attempt, body)`."""

  def __init__(self, versions, put) -> None:
    self.versions, self.put, self.calls, self.bodies = iter(versions), put, [], []

  def __call__(self, req, raw=False):
    self.calls.append((req.get_method(), req.full_url))
    if req.get_method() == "GET":
      return {"project": {"id": "p1", "version": next(self.versions)}}
    self.bodies.append(json.loads(req.data.decode("utf-8")))
    return self.put(len(self.bodies), self.bodies[-1])


def _conflict(*_):
  raise ServerError("conflict", "stale version", status=409)


class VersionGuardedWriteTest(unittest.TestCase):
  """Each one-field setter reads the version, PUTs under it, re-reads and retries on a
  conflict, gives up after the CLI's retry count, and never retries another error."""

  def run_setter(self, server, setter, arg):
    conn = ServerConnection("http://host:8090", token="tok123")
    conn._open = server
    return getattr(conn, setter)("p1", arg)

  def test_reads_the_version_then_puts_the_one_field(self) -> None:
    for setter, arg, field in SETTERS:
      with self.subTest(setter=setter, arg=arg):
        server = _Server([7], lambda n, body: dict(body, id="p1", version=8))
        rec = self.run_setter(server, setter, arg)
        self.assertEqual(server.calls, [("GET", "http://host:8090/projects/p1"),
                                        ("PUT", "http://host:8090/projects/p1")])
        self.assertEqual(server.bodies, [dict(field, version=7)])
        self.assertEqual(rec, dict(field, id="p1", version=8))

  def test_a_conflict_is_re_read_and_retried_once(self) -> None:
    for setter, arg, field in SETTERS:
      with self.subTest(setter=setter, arg=arg):
        server = _Server([5, 6], lambda n, body: _conflict() if n == 1 else {"version": 7})
        self.assertEqual(self.run_setter(server, setter, arg), {"version": 7})
        self.assertEqual(server.bodies, [dict(field, version=5), dict(field, version=6)])

  def test_a_sustained_conflict_surfaces_after_the_retry_count(self) -> None:
    for setter, arg, _ in SETTERS:
      with self.subTest(setter=setter, arg=arg):
        server = _Server([1] * _FIELD_WRITE_RETRIES, _conflict)
        with self.assertRaises(ServerError) as ctx:
          self.run_setter(server, setter, arg)
        self.assertEqual(ctx.exception.code, "conflict")
        self.assertEqual(len(server.bodies), _FIELD_WRITE_RETRIES)

  def test_another_error_is_raised_without_a_retry(self) -> None:
    def gone(*_):
      raise ServerError("notFound", "gone", status=404)

    for setter, arg, _ in SETTERS:
      with self.subTest(setter=setter, arg=arg):
        server = _Server([1], gone)
        with self.assertRaises(ServerError) as ctx:
          self.run_setter(server, setter, arg)
        self.assertEqual(ctx.exception.code, "notFound")
        self.assertEqual(len(server.bodies), 1)


class ProjectFieldsTest(unittest.TestCase):
  def setUp(self) -> None:
    self.conn = ServerConnection("http://host:8090", token="tok123")

  def test_save_back_turns_a_409_into_conflict_and_raises_the_rest(self) -> None:
    for raised, want in ((ServerError("", "stale", status=409), ("conflict", 409)),
                         (ServerError("notFound", "gone", status=404), ("notFound", 404))):
      with self.subTest(want=want):
        def stub_open(req, raw=False):
          raise raised

        self.conn._open = stub_open
        with self.assertRaises(ServerError) as ctx:
          self.conn.save_remote_project("p1", 2, {"lines": []})
        self.assertEqual((ctx.exception.code, ctx.exception.status), want)

  def test_readers_take_the_record_field_or_its_default(self) -> None:
    for reader, field, value, default in (
      ("get_project_color", "color", "#112233", ""),
      ("get_project_description", "description", "hello", ""),
      ("get_project_expiration", "expiresAt", 4242, 0),
    ):
      with self.subTest(reader):
        self.conn._open = lambda req, raw=False: {"project": {"id": "p1", field: value}}
        self.assertEqual(getattr(self.conn, reader)("p1"), value)
        self.conn._open = lambda req, raw=False: {"project": {"id": "p1"}}
        self.assertEqual(getattr(self.conn, reader)("p1"), default)

  def test_update_sends_the_clear_values_no_corpus_case_holds(self) -> None:
    # "" clears a description and 0 keeps a project forever: both are values, never "unchanged".
    bodies = []

    def stub_open(req, raw=False):
      bodies.append(json.loads(req.data.decode("utf-8")))
      return {}

    self.conn._open = stub_open
    self.conn.update_project("p1", description="", version=1)
    self.conn.update_project("p1", expires_at=0, version=2)
    self.assertEqual(bodies, [{"version": 1, "description": ""}, {"version": 2, "expiresAt": 0}])

  def test_create_passes_a_description_and_drops_a_none(self) -> None:
    captured = dict()

    def stub_open(req, raw=False):
      captured["method"] = req.get_method()
      captured["body"] = json.loads(req.data.decode("utf-8"))
      return {"id": "p1", "version": 1}

    self.conn._open = stub_open
    self.conn.create_project(name="Demo", description="a note")
    self.assertEqual(captured["method"], "POST")
    self.assertEqual(captured["body"], {"name": "Demo", "description": "a note"})
    self.conn.create_project(name="Demo", description=None)
    self.assertEqual(captured["body"], {"name": "Demo"})


if __name__ == "__main__":
  unittest.main()
