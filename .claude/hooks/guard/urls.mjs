// URL rules for the guard: WebFetch, WebSearch and page navigation — a local origin passes, a
// secret path denies, a raw IP, an unjudgeable scheme or an exfil-shaped URL asks.

import { isOutsideRepo, isSecretPath, isTmp } from './paths.mjs';
import { allow, ask, deny } from './verdict.mjs';

// A whole dotted quad in 127/8: `127.example.com` is a public name, not loopback.
const LOOPBACK_V4 = /^127(?:\.\d{1,3}){3}$/;

// `host`, `host:port` or a bracketed IPv6 with its port; never an empty name.
export function isLocalHost(hostport, ctx) {
  let h = String(hostport).trim().toLowerCase();
  if (h.startsWith('[')) h = h.slice(1).replace(/\].*$/, '');
  else if (/^[^:]*:\d+$/.test(h)) h = h.replace(/:\d+$/, '');   // a bare IPv6 keeps its colons
  h = h.replace(/\.$/, '');
  if (!h) return false;
  if (LOOPBACK_V4.test(h) || h === '::1' || h === '::' || h === '0.0.0.0') return true;
  return ctx.allowedOrigins.map((o) => String(o).toLowerCase()).includes(h);
}

// The host of an authority as a page would dial it: `user@host:port` is `host`. Null when it does not parse.
export function hostOfAuthority(authority) {
  try {
    return new URL(`http://${authority}`).hostname;
  } catch {
    return null;
  }
}

// Secret tokens for URL/query text — deliberately tighter than commandTouchesSecret:
// no bare `credentials`/`gcloud` words, so ordinary doc lookups don't trip it.
const URL_SECRET_TOKEN = /\.env(\.(?!(example|sample|template|dist)\b)[\w-]+)?(?![.\w])|\bid_rsa\b|\bid_ed25519\b|\bid_dsa\b|\bid_ecdsa\b|\.ssh\//i;

const BASE64ISH_BLOB = /[A-Za-z0-9+/=_-]{200,}/; // a long unbroken encodable run
const WEB_SCHEMES = ['http', 'https', 'ws', 'wss'];
const HOSTISH = /^(?:(?:[\w-]+\.)+[a-z]{2,}\.?|localhost|\d{1,3}(?:\.\d{1,3}){3}|\[[0-9a-f:.]+\])(?::\d+)?(?:[/?#]|$)/i;

// The URL a browser would load for `raw`: `//host/x` and a bare `host/x` are https. Null for a relative path.
function parseTarget(raw) {
  const s = String(raw || '').trim();
  const text = s.startsWith('//') ? `https:${s}` : HOSTISH.test(s) ? `https://${s}` : /^[a-z][a-z0-9+.-]*:/i.test(s) ? s : null;
  if (!text) return null;
  try {
    return new URL(text);
  } catch {
    return null;
  }
}

const decoded = (s) => { try { return decodeURIComponent(s); } catch { return s; } };

// A long encodable run in the query, the fragment, one path segment or one host label.
function exfilShaped(u) {
  const tail = (u.search || '') + (u.hash || '');
  if (tail.length > 512 || BASE64ISH_BLOB.test(tail)) return true;
  if (u.pathname.length > 1024 || u.pathname.split('/').some((seg) => seg.length >= 200)) return true;
  return u.hostname.length > 100 || u.hostname.split('.').some((label) => label.length >= 50);
}

// Returns a decision for a URL an outbound request will hit, or null for a normal page load.
// Local/user-allowlisted origins are fine — `#stencil=` fragments are huge on localhost.
function urlExfilDecision(rawUrl, ctx) {
  const s = String(rawUrl || '');
  const u = parseTarget(s);
  if (!u) return null; // a relative path — nothing to judge here
  const scheme = u.protocol.slice(0, -1).toLowerCase();
  if (scheme === 'about') return null;
  if (scheme === 'file') {
    const file = decoded(u.pathname);
    if (isSecretPath(file)) return deny('opens a secret/credential file');
    return isOutsideRepo(file, ctx) && !isTmp(file) ? ask('opens a local file outside the repository') : null;
  }
  if (!WEB_SCHEMES.includes(scheme)) return ask(`opens a ${scheme}: URL, whose content the guard cannot judge`);
  if (URL_SECRET_TOKEN.test(s) || URL_SECRET_TOKEN.test(decoded(s))) return deny('URL mentions a secret/credential path');
  if (isLocalHost(u.hostname, ctx)) return allow();
  if (u.username || u.password) return ask('URL carries a user name or password to a non-local origin');
  if (/^\d{1,3}(\.\d{1,3}){3}$/.test(u.hostname) || u.hostname.startsWith('[')) {
    return ask('request to a raw IP address (not a named host)');
  }
  if (exfilShaped(u)) return ask('exfil-shaped URL: a very long or base64-looking host, path, query or fragment');
  return null;
}

export function webFetchDecision(input, ctx) {
  return urlExfilDecision(input && input.url, ctx) || allow();
}

export function webSearchDecision(input) {
  const q = String((input && input.query) || '');
  if (URL_SECRET_TOKEN.test(q)) return ask('search query mentions a secret/credential path');
  if (BASE64ISH_BLOB.test(q) || q.length > 1000) {
    return ask('exfil-shaped search query: very long or base64-looking blob');
  }
  return allow();
}

export function navigationDecision(input, ctx) {
  return urlExfilDecision(input && input.url, ctx) || allow();
}
