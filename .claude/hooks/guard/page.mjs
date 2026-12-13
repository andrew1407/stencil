// Page rules for the guard: what an evaluate_script may send off-origin, and which local files
// upload_file may put into a page.

import { isSecretPath, resolveAbs } from './paths.mjs';
import { hostOfAuthority, isLocalHost } from './urls.mjs';
import { allow, ask, deny } from './verdict.mjs';

// A request or a navigation: a call that dials, or a property a page loads from when it is set.
const NET_CALL = /\b(fetch|XMLHttpRequest|sendBeacon|WebSocket|EventSource|importScripts)\b|\bimport\s*\(|\.open\s*\(|\.(src|href|action)\s*=(?!=)|\blocation\s*(=(?!=)|\.\s*(assign|replace)\s*\()/;
const SECRET_SINK = /document\.cookie|localStorage|sessionStorage|indexedDB|["'`]?authorization["'`]?|\.token\b/i;
// `scheme://authority` and the protocol-relative `//authority` a string literal opens with; the slashes may be escaped.
const SLASHES = String.raw`(?:\\*\/){2}`;
const AUTHORITY = new RegExp(`(?:(?:https?|wss?):|["'\`])${SLASHES}([^/\\s"'\`)\\\\]+)`, 'gi');
// A request whose target is spelled where the guard can read it: a literal URL or a literal same-origin path.
const READABLE_TARGET = /["'`]\s*(?:https?:|wss?:|\/(?![/\\])|\.\.?\/)/i;

export function evaluateScriptDecision(input, ctx) {
  const src = JSON.stringify(input || {}).replace(/\\\\/g, '\\');
  const hosts = [...src.matchAll(AUTHORITY)].map((m) => hostOfAuthority(m[1]));
  const external = hosts.some((h) => h === null || !isLocalHost(h, ctx));
  const netCall = NET_CALL.test(src);
  const secretSink = SECRET_SINK.test(src);
  if (external && secretSink) {
    return deny('reads browser storage/cookies and sends them to a non-local origin');
  }
  if (external) return ask('names a non-local origin the page may load from or send to');
  if (netCall && secretSink && !READABLE_TARGET.test(src)) {
    return ask('reads browser storage/cookies and makes a request whose target the guard cannot read');
  }
  return allow();
}

export function uploadFileDecision(input, ctx) {
  for (const v of Object.values(input || {})) {
    if (typeof v === 'string' && isSecretPath(resolveAbs(v, ctx))) {
      return deny('uploads a secret/credential file into a web page');
    }
  }
  return ask('uploads a local file into the page');
}
