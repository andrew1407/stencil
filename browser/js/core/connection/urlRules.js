// The pure half of the connection layer: what a URL, an HTTP status or a batch of failed connects answers on its own.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

// Remote project ids are namespaced so they never collide with local base36 ids; each
// remote meta carries `serverUrl` with `remote: true`.
export const REMOTE_FLAG = 'remote';

// Plaintext http is safe on loopback: the bytes never leave the machine.
export const isLoopbackHost = (host) => {
  if (!host) return false;
  const h = host.toLowerCase().replace(/^\[|\]$/g, '').replace(/\.$/, '');   // brackets; one trailing dot
  if (h === 'localhost' || h.endsWith('.localhost')) return true;
  if (h === '::1') return true;
  return /^127\.\d{1,3}\.\d{1,3}\.\d{1,3}$/.test(h);
};

// 'host:8090' → a clean origin. A bare REMOTE host gets https, loopback keeps http; an
// explicit scheme is preserved — the user opts into cleartext.
export const normalizeUrl = (raw) => {
  let s = String(raw == null ? '' : raw).trim();
  if (!s) throw new Error('Server URL is required');
  if (!/^https?:\/\//i.test(s)) {
    const host = new URL('http://' + s).hostname;
    s = (isLoopbackHost(host) ? 'http://' : 'https://') + s;
  }
  return new URL(s).origin;
};

// `<url>#token=<value>`: the fragment never goes over the wire. Split before normalizeUrl.
export const parseInviteUrl = (raw) => {
  const s = String(raw == null ? '' : raw);
  const at = s.indexOf('#');
  const m = at < 0 ? null : /^token=(.+)$/.exec(s.slice(at + 1));
  if (!m) return { url: s, token: '' };
  let token = m[1];
  try { token = decodeURIComponent(token); } catch { /* keep raw */ }
  return { url: s.slice(0, at), token };
};

export const buildInviteUrl = (url, token) =>
  `${normalizeUrl(url)}#token=${encodeURIComponent(token)}`;

// Cleartext bearer token + image bytes to a remote host — the UI warns on these.
export const isInsecureRemote = (origin) => {
  try {
    const u = new URL(origin);
    return u.protocol === 'http:' && !isLoopbackHost(u.hostname);
  } catch { return false; }
};

export const wsUrl = (origin) => origin.replace(/^http/i, 'ws') + '/ws';

// "Your credential was refused", not "the server is not there".
export const isAuthStatus = (status) => status === 401 || status === 403;
// A 30x under `redirect: 'manual'`: opaque (status 0) in a browser, the bare status under Node.
export const isRedirect = (resp) => resp.type === 'opaqueredirect' || (resp.status >= 300 && resp.status < 400 && resp.status !== 304);
// The same question of a thrown REST error (the chat provider hits it on /llm/chat too).
export const isExpiredSession = (err) => !!err && (err.expired === true || isAuthStatus(err.status));

// A paired host's pseudo-origin, `https://<linkId>.pair.invalid` (contracts/pair §7): it never
// resolves, and it is kept out of everything that outlives a pairing or leaves the machine.
const PAIR_SUFFIX = PAIR.address.suffix;
const LINK_ID = new RegExp(PAIR.address.linkIdPattern);
export const pairAddress = (linkId) => {
  if (!LINK_ID.test(String(linkId))) throw new Error('invalid pairing link id');
  return `https://${linkId}${PAIR_SUFFIX}`;
};
export const isPairAddress = (url) => {
  try {
    const u = new URL(String(url ?? ''));
    return u.protocol === 'https:' && u.hostname.endsWith(PAIR_SUFFIX)
      && LINK_ID.test(u.hostname.slice(0, -PAIR_SUFFIX.length));
  } catch { return false; }
};

// Nothing connected. A lone failure is rethrown as it stands — its `expired`/`status` are
// what the Servers UI reads; several are joined, and `expired` only if every one was.
// A pairing's address is reached only through its pairing (contracts/pair §7): asked to dial or drop one, a caller is told so.
export const pairRefusal = (url) => new Error(`${url} is a pairing's address, reached only through the pairing — it is never connected to as a server`);

export const allFailed = (failures) => {
  if (failures.length === 1) return failures[0];
  const err = new Error(failures.map((e) => (e && e.message) || String(e)).join('; '));
  err.expired = failures.every((e) => e && e.expired);
  err.errors = failures;
  return err;
};

// A connection as the saved set keeps it: a refusal persists so the next boot spends no 401 on
// it, unless the connection carries a `saved` credential that was never itself refused.
export const savedEntry = (c, expired) => {
  const kept = c.persisted ?? { token: c.credential || '', kind: c.credentialKind };
  if (expired && !c.persisted) return { url: c.url, token: kept.token, expired: true };
  return kept.kind === 'admin' ? { url: c.url, token: kept.token, kind: 'admin' } : { url: c.url, token: kept.token };
};
