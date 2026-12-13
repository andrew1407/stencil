"""Shared urllib plumbing for the REST and LLM clients — the seam every network test stubs.

The one call site that opens a request (redirects refused, body capped), the structured-error
parser and :class:`ServerError`.
"""

from __future__ import annotations

import importlib.resources
import json
import urllib.error
import urllib.request
from typing import Any

from .._ffi.types import NoneType
from .._net import MAX_FETCH_BYTES, _no_redirect_opener


# Seconds a REST call may take.
_REQUEST_TIMEOUT = 30.0

_PROVIDERS = json.loads(
  importlib.resources.files("pystencil").joinpath("_data/providers.json").read_text(encoding="utf-8"))
# A vision op-plan routinely runs a minute or two: providers.json timeouts.chatSeconds.
_LLM_TIMEOUT = float(_PROVIDERS["timeouts"]["chatSeconds"])


def _json_request(
  method: str, url: str, body: Any = None, bearer: (str | NoneType) = None
) -> urllib.request.Request:
  """A Request whose non-None ``body`` is JSON; ``bearer`` None omits the Authorization
  header, "" sends it empty."""
  headers: dict[str, str] = dict()
  data: (bytes | NoneType) = None
  if body is not None:
    headers["Content-Type"] = "application/json"
    data = json.dumps(body).encode("utf-8")
  req = urllib.request.Request(url, data=data, headers=headers, method=method)
  if bearer is not None: _set_bearer(req, bearer)
  return req


def _set_bearer(req: urllib.request.Request, bearer: str) -> None:
  """``Authorization: Bearer <bearer>`` as an unredirected header, which urllib never
  copies onto a redirect's follow-up request."""
  req.add_unredirected_header("Authorization", "Bearer " + bearer)


# A REST reply reads up to the shared fetch cap; a provider's up to reply.maxBytes plus one
# maxClipBytes clip as base64 (llm-providers.md §6.6). An error body is a small {code, message};
# past its cap it is read as a non-JSON body.
_MAX_RESPONSE_BYTES = MAX_FETCH_BYTES
_LLM_REPLY_BYTES = _PROVIDERS["reply"]["maxBytes"] + 4 * -(-_PROVIDERS["replyImages"]["maxClipBytes"] // 3)
_MAX_ERROR_BYTES = 64 * 1024


def _http_open(
  req: urllib.request.Request,
  error_from,
  *,
  context=None,
  timeout: float = _REQUEST_TIMEOUT,
  max_bytes: (int | NoneType) = None,
) -> tuple:
  """``(status, payload bytes)`` under ``timeout``; a non-2xx becomes ``error_from(e)``, a
  network failure ``URLError``, a body past ``max_bytes`` (None: ``_MAX_RESPONSE_BYTES``) ``OSError``.

  A 30x is refused, never followed, so the bearer never reaches the host it names.
  """
  cap = _MAX_RESPONSE_BYTES if max_bytes is None else max_bytes
  try:
    resp = _no_redirect_opener(context).open(req, timeout=timeout)
  except urllib.error.HTTPError as e:
    raise error_from(e) from None
  with resp:
    payload = resp.read(cap + 1)
    status = getattr(resp, "status", resp.getcode())
  if len(payload) > cap:
    raise OSError("response from %s exceeds the %d-byte cap" % (req.full_url, cap))
  return status, payload


def _parse_http_error(e: urllib.error.HTTPError) -> tuple[str, str]:
  """``(code, message)`` from an error body's ``{code, message}``; a missing or non-JSON body
  gives ``""`` and ``"HTTP <status>"``."""
  code = ""
  message = f"HTTP {e.code}"
  if 300 <= e.code < 400 and e.msg: message = "%s (HTTP %d)" % (e.msg, e.code)
  try:
    body = e.read(_MAX_ERROR_BYTES)
    if body:
      parsed = json.loads(body.decode("utf-8"))
      if isinstance(parsed, dict):
        code = parsed.get("code", "") or ""
        message = parsed.get("message", message) or message
  except Exception:
    pass
  return code, message


def _minted_token(reply: Any) -> str:
  """The ``token`` of a ``POST /auth/token`` reply; anything but a non-empty string there is a
  ``badResponse``, as the CLI's parseToken reads it."""
  token = reply.get("token") if isinstance(reply, dict) else None
  if not isinstance(token, str) or not token:
    raise ServerError("badResponse", "the server sent no session token")
  return token


class ServerError(Exception):
  """A non-2xx REST response: protocol.ErrorResponse's `code` ("conflict", "notFound", …) or
  "", its message, and the HTTP status."""

  def __init__(self, code: str, message: str, status: (int | NoneType) = None) -> None:
    super().__init__(f"{code}: {message}" if code else message)
    self.code = code
    self.message = message
    self.status = status

