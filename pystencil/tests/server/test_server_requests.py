"""Request assembly: the content types, the token override and the empty bearer. Method, URL,
query, bearer and body of every route are walked from common/fixtures/server/exchanges.json by
test_server_corpus.py, which carries no content-type header."""

from __future__ import annotations

import json
import unittest

from pystencil.server import ServerConnection

class BuildRequestTest(unittest.TestCase):
  def setUp(self) -> None:
    self.conn = ServerConnection("http://host:8090", token="tok123")

  def test_json_body_is_encoded(self) -> None:
    req = self.conn._build_request("POST", "/projects", {"name": "Demo"})
    self.assertEqual(req.get_method(), "POST")
    self.assertEqual(req.get_header("Content-type"), "application/json")
    self.assertEqual(json.loads(req.data.decode("utf-8")), {"name": "Demo"})

  def test_token_override(self) -> None:
    req = self.conn._build_request("GET", "/projects", token="other")
    self.assertEqual(req.get_header("Authorization"), "Bearer other")

  def test_empty_token_still_sends_bearer(self) -> None:
    conn = ServerConnection("host:8090")  # no token yet
    req = conn._build_request("POST", "/auth/token", {})
    self.assertEqual(req.get_header("Authorization"), "Bearer ")
    self.assertEqual(json.loads(req.data.decode("utf-8")), {})

  def test_raw_body_is_octet_stream_with_query(self) -> None:
    payload = b"\x89PNGstubbytes"
    req = self.conn._build_request(
      "POST",
      "/projects/p1/files/original",
      payload,
      raw=True,
      query={"ext": "png", "w": "320", "h": "240"},
    )
    self.assertEqual(req.get_header("Content-type"), "application/octet-stream")
    self.assertEqual(req.data, payload)
    self.assertEqual(
      req.full_url,
      "http://host:8090/projects/p1/files/original?ext=png&w=320&h=240",
    )
