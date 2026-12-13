"""A 2xx reply of the wrong JSON type is a ``ServerError("badResponse")``, never an
AttributeError, KeyError or ValueError out of the client; and a create whose first upload
fails takes the project back."""

from __future__ import annotations

import io
import unittest

from pystencil.server import ServerConnection, ServerError
from pystencil.server import connection as connection_mod

from tests.helpers.clicase import _MockLlmClient, _StubConn, _wire_repl

_WRONG = (None, [], [{"token": "t"}], "tok", 7, True, {}, {"token": 7}, {"token": ""}, {"token": None})


def _conn(reply, token="") -> ServerConnection:
  conn = ServerConnection("http://host:8090", token=token)
  conn._open = (lambda req, raw=False: reply(req)) if callable(reply) else (lambda req, raw=False: reply)
  return conn


class WrongTypedReplyTest(unittest.TestCase):
  def _bad(self, call) -> None:
    with self.assertRaises(ServerError) as got: call()
    self.assertEqual(got.exception.code, "badResponse")

  def test_a_mint_without_a_string_token_refuses_the_connection(self) -> None:
    for reply in _WRONG:
      with self.subTest(reply=reply):
        conn = _conn(reply)
        self._bad(conn.connect)
        self.assertEqual((conn.status, conn.token), ("error", ""))

  def test_a_re_mint_without_a_token_keeps_the_refusal_that_caused_it(self) -> None:
    for reply in _WRONG:
      with self.subTest(reply=reply):
        def answer(req, reply=reply):
          if req.full_url.endswith("/auth/token"): return reply
          raise ServerError("unauthorized", "bad token", status=401)

        conn = _conn(answer, token="admintok")
        with self.assertRaises(ServerError) as got: conn.get_project("p1")
        self.assertEqual((got.exception.status, conn.token), (401, "admintok"))

  def test_a_project_list_of_another_shape_is_refused(self) -> None:
    for reply in ([], "x", 7, {"projects": {}}, {"projects": "ab"}, {"projects": 3},
                  {"projects": [{"id": "p1"}, "p2"]}, {"projects": [None]}):
      with self.subTest(reply=reply): self._bad(_conn(reply).list_projects)

  def test_an_empty_list_may_be_null_or_absent(self) -> None:
    for reply in (None, {}, {"projects": None}, {"projects": []}):
      with self.subTest(reply=reply): self.assertEqual(_conn(reply).list_projects(), [])

  def test_a_created_record_without_a_string_id_is_refused(self) -> None:
    for reply in (None, [], "p1", {}, {"id": 7}, {"id": ""}, {"id": None}):
      with self.subTest(reply=reply):
        self._bad(lambda: _conn(reply).create_project(name="n"))
        self._bad(lambda: _conn(reply).create_remote_project("n"))

  def test_a_2xx_body_that_is_not_json_is_a_bad_response(self) -> None:
    conn = ServerConnection("http://host:8090", token="t")
    conn._name_refused = ""
    for body in (b"<html>ok</html>", b"\xff\xfe", b"{"):
      with self.subTest(body=body):
        original = connection_mod._http_open
        connection_mod._http_open = lambda req, error_from, context=None, body=body: (200, body)
        try:
          self._bad(lambda: conn.get_project("p1"))
          self.assertEqual(conn.get_file("p1", "original"), body)
          self.assertEqual(conn.put_file("p1", "original", b"x", "png", 1, 1), {})
        finally:
          connection_mod._http_open = original

  def test_an_upload_answer_that_is_not_an_object_reads_as_no_details(self) -> None:
    for body in (b"", b"[1]", b'"ok"', b"null", b"7"):
      with self.subTest(body=body):
        self.assertEqual(_conn(body).put_file("p1", "result", b"x", "png", 1, 1), {})
    self.assertEqual(_conn(b'{"path":"a","w":1,"h":1}').put_file("p1", "result", b"x", "png", 1, 1),
                     {"path": "a", "w": 1, "h": 1})

  def test_a_save_answer_that_is_not_an_object_keeps_the_version_sent(self) -> None:
    for reply in (None, [], "ok", 7):
      with self.subTest(reply=reply):
        self.assertEqual(_conn(reply).save_remote_project("p1", 4, {"lines": []}), {"version": 4})


class FirstUploadTest(unittest.TestCase):
  def test_a_failed_first_upload_deletes_the_project_it_was_for(self) -> None:
    calls = list()

    def answer(req):
      calls.append((req.get_method(), req.full_url[len("http://host:8090"):]))
      if req.get_method() == "POST" and "/files/" in req.full_url: raise OSError("connection reset")
      return {"id": "p9", "version": 1}

    class _Image:
      width, height = 2, 1
      def encode(self, kind): return b"png-bytes"

    with self.assertRaises(OSError): _conn(answer, token="t").create_remote_project("n", image=_Image())
    self.assertEqual(calls, [
      ("POST", "/projects"), ("POST", "/projects/p9/files/original?ext=png&w=2&h=1"), ("DELETE", "/projects/p9")])

  def test_the_upload_error_survives_a_delete_that_fails_too(self) -> None:
    def answer(req):
      if req.get_method() == "DELETE": raise ServerError("forbidden", "no", status=403)
      if "/files/" in req.full_url: raise OSError("connection reset")
      return {"id": "p9"}

    with self.assertRaisesRegex(OSError, "connection reset"):
      _conn(answer, token="t").put_first_original("p9", b"x", "png", 1, 1)


class ReplWrongTypedRecordsTest(unittest.TestCase):
  def test_a_null_name_reaches_the_prompt_context_and_fetch_as_unknown(self) -> None:
    conn = _StubConn("http://a.example:8090")
    conn._projects = [{"name": None, "id": "p1"}, {"name": 7}, {"name": "cat"}]
    client = _MockLlmClient("just words")
    repl, out = _wire_repl(client, [conn])
    repl.run(io.StringIO("/prompt what is there?\n/fetch cat\n/fetch 7\n"))
    self.assertIn("Projects on http://a.example:8090: ?, ?, cat.", client.systems[0])
    self.assertEqual(
      out.getvalue(), 'just words\nerror: no server project named "cat"\nerror: no server project named "7"\n')


if __name__ == "__main__":
  unittest.main()
