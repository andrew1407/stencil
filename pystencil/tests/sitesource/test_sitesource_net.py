"""The scraper's SSRF guard (parity with the Zig CLI's net.zig)."""

from __future__ import annotations

import os
import socket
import unittest
import urllib.error
import urllib.request
from unittest import mock

from pystencil import _net
from pystencil._net import MAX_FETCH_BYTES, _assert_fetchable, _fetch
from pystencil.sitesource import _sub_strict
from tests.helpers.servedsite import OVERSIZED_PATH, REDIRECT_PATH, ServedSiteCase

class SsrfGuardTests(unittest.TestCase):
  def test_assert_fetchable_judges_localhost_by_mode(self):
    with self.assertRaises(ValueError):
      _assert_fetchable("http://localhost/x", strict=True)
    _assert_fetchable("http://127.0.0.1:8080/x", strict=False)
    _assert_fetchable("http://localhost/x", strict=False)

  def test_a_name_that_does_not_resolve_is_refused(self):
    with mock.patch("socket.getaddrinfo", side_effect=socket.gaierror("no such host")):
      with self.assertRaises(ValueError):
        _assert_fetchable("http://cdn.example.com/a.png", strict=False)
    with mock.patch("socket.getaddrinfo", return_value=[]):
      with self.assertRaises(ValueError):
        _assert_fetchable("http://cdn.example.com/a.png", strict=True)

  def test_a_name_that_resolves_to_an_internal_address_is_refused_before_the_dial(self):
    def infos(*addresses):
      return [(socket.AF_INET6 if ":" in a else socket.AF_INET, socket.SOCK_STREAM, 6, "", (a, 0))
              for a in addresses]
    public = "93.184.216.34"
    for internal in ("169.254.169.254", "10.0.0.7", "192.168.1.1", "::ffff:10.0.0.7", "fe80::1"):
      for strict in (True, False):
        with self.subTest(internal=internal, strict=strict), \
             mock.patch("socket.getaddrinfo", return_value=infos(public, internal)), \
             mock.patch.object(_net._OPENER, "open", side_effect=AssertionError("dialled")):
          with self.assertRaises(ValueError) as caught:
            _fetch("http://cdn.example.com/a.png", strict=strict)
          self.assertIn("resolves to internal address", str(caught.exception))
    with mock.patch("socket.getaddrinfo", return_value=infos("127.0.0.1")):
      with self.assertRaises(ValueError):
        _assert_fetchable("http://cdn.example.com/a.png", strict=True)
    with mock.patch("socket.getaddrinfo", return_value=infos(public)):
      _assert_fetchable("http://cdn.example.com/a.png", strict=True)

  def test_the_openers_dial_no_environment_proxy(self):
    with mock.patch.dict(os.environ, {"http_proxy": "http://10.0.0.1:3128", "https_proxy": "http://10.0.0.1:3128"}):
      for opener in (_net._OPENER, _net._no_redirect_opener(_net._unverified_ssl_context())):
        proxies = [h.proxies for h in opener.handlers if isinstance(h, urllib.request.ProxyHandler)]
        self.assertFalse(any(proxies), proxies)

  def test_sub_strict_same_host_exception(self):
    # Same host as the page → loopback tolerated (own localhost gallery).
    self.assertFalse(_sub_strict("http://127.0.0.1:8080/a.png", "127.0.0.1"))
    self.assertFalse(_sub_strict("http://cdn.example.com/x.png", "cdn.example.com"))
    # Different host → strict (the SSRF pivot).
    self.assertTrue(_sub_strict("http://127.0.0.1/admin", "evil.example"))
    self.assertTrue(_sub_strict("http://169.254.169.254/meta", "site.example"))


class ServedRefusalTests(ServedSiteCase):
  """The two refusals a real server has to produce: the 30x hop and the body cap.

  A redirect is refused because the pre-fetch host check only saw the first hop, so a
  public URL could otherwise bounce into the private ranges the SSRF guard blocks.
  """

  def test_a_plain_fetch_over_the_served_site_works(self):
    # The control: same opener, same strictness, so a refusal below is the guard.
    self.assertTrue(_fetch(self.base + "logo.png", strict=False).startswith(b"\x89PNG"))

  def test_a_redirect_is_refused_rather_than_followed(self):
    with self.assertRaises(urllib.error.HTTPError) as caught:
      _fetch(self.base.rstrip("/") + REDIRECT_PATH, strict=False)
    self.assertEqual(caught.exception.code, 302)
    self.assertIn("refusing to follow redirect", str(caught.exception))

  def test_a_body_over_the_cap_is_refused(self):
    with self.assertRaises(ValueError) as caught:
      _fetch(self.base.rstrip("/") + OVERSIZED_PATH, strict=False)
    self.assertIn("exceeds the %d-byte fetch cap" % MAX_FETCH_BYTES, str(caught.exception))
