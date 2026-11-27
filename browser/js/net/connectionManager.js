// The set of servers one editor session is connected to, plus the expired-credential set
// the Servers UI shows as rows offering Reconnect. URL + status rules: ./urlRules.js.
import { normalizeUrl, parseInviteUrl, isPairAddress, allFailed, pairRefusal } from './urlRules.js';
import { ServerConnection } from './serverConnection.js';

export class ConnectionManager {
  #fetch; #WS; #onChange;
  #conns = new Map();   // url -> ServerConnection
  // Refused credentials, kept out of the live set but remembered so the row keeps its URL
  // and offers a new token.
  #expired = new Map();
  // A connection being re-established stays known, or the row (and selection bar) would
  // blink out during the handshake; the stand-in carries just what the list renders.
  #reconnecting = new Map();   // url -> { url, status, connected, credentialKind }
  // A handshake under way, so a second connect() of that URL joins it instead of opening a
  // second socket; a disconnect drops the entry, and the late handshake is then closed.
  #inflight = new Map();   // url -> handshake promise
  #lastSet = [];        // for reconnect()
  // URLs the user disconnected this session: the saved set drops them, and only them.
  #forgotten = new Set();
  constructor({ fetchImpl, WebSocketImpl, onChange } = {}) {
    this.#fetch = fetchImpl;
    this.#WS = WebSocketImpl;
    this.#onChange = onChange ?? (() => {});
  }

  // Every status change of `conn` reaches the manager's listener.
  #watch(conn) {
    conn._onStatus = () => this.#onChange({ type: 'status', connection: conn });
    return conn;
  }

  get urls() { return Array.from(this.#conns.keys()); }
  get expiredUrls() { return Array.from(this.#expired.keys()); }
  get forgotten() { return Array.from(this.#forgotten); }
  // Everything the user has a row for: live first, then the sessions that need a token.
  get knownUrls() {
    const known = [...this.#conns.keys(), ...this.#expired.keys()];
    if (!this.#reconnecting.size) return known;
    return [...new Set([...known, ...this.#reconnecting.keys()])];
  }
  isExpired(url) { try { return this.#expired.has(normalizeUrl(url)); } catch { return false; } }
  get connections() { return Array.from(this.#conns.values()); }
  get reconnectable() { return this.#conns.size > 0 || this.#expired.size > 0 || this.#lastSet.length > 0; }
  // The ORIGINAL credential persists — a minted session token dies with the server — unless the
  // connection was opened with a `saved` one to keep. Expired sessions are included: the saved URL
  // must survive a dead token. A pairing's connection dies with its link and is never saved.
  snapshot() {
    return [
      ...this.connections.filter((c) => !isPairAddress(c.url)).map((c) => {
        const kept = c.persisted ?? { token: c.credential || '', kind: c.credentialKind };
        return kept.kind === 'admin' ? { url: c.url, token: kept.token, kind: 'admin' } : { url: c.url, token: kept.token };
      }),
      // The refusal persists too: the next boot must not spend a request (and a 401) on it.
      ...[...this.#expired.values()].map((c) => ({ url: c.url, token: c.credential || '', expired: true })),
    ];
  }

  // A saved entry already known to be refused goes straight to the expired set, no request.
  adoptExpired({ url, token = '', kind = '' } = {}) {
    const norm = normalizeUrl(url);
    if (this.#conns.has(norm) || this.#expired.has(norm)) return this;
    const conn = this.#watch(new ServerConnection(norm, { token, kind, fetchImpl: this.#fetch, WebSocketImpl: this.#WS }));
    conn._setStatus('expired');
    this.#expired.set(norm, conn);
    this.#onChange({ type: 'expired', connection: conn });
    return this;
  }
  // A connection already shaken hands over its own transport (a pairing's tunnel), made live as is.
  adopt(conn) {
    if (this.#conns.has(conn.url)) return this;
    this.#watch(conn);
    conn.onEvent((msg, c) => this.#onChange({ type: 'event', message: msg, connection: c }));
    this.#conns.set(conn.url, conn);
    this.#onChange({ type: 'connect' });
    return this;
  }
  // has() answers "is there a USABLE connection here" — an expired one is not.
  has(url) { return this.#conns.has(normalizeUrl(url)); }
  // Expired sessions included, so the UI renders their status without a second lookup.
  get(url) {
    const norm = normalizeUrl(url);
    // The real connection first: the settled row must win over the reconnect stand-in.
    return this.#conns.get(norm) || this.#expired.get(norm)
        || this.#reconnecting.get(norm) || null;
  }
  get last() { return [...this.#conns.values()].at(-1) ?? null; }

  // A URL string, {url, token}, or an array of either; already-connected urls are no-ops.
  // The handshakes run together and each stands alone: only an all-failed batch throws.
  async connect(spec) {
    const items = Array.isArray(spec) ? spec : [spec];
    const pending = [];
    const joined = [];
    const paired = [];
    for (const item of items) {
      const { url, token, kind, saved } = typeof item === 'string' ? { url: item, token: '' } : (item || {});
      // An explicitly supplied token wins over the invite fragment's.
      const inv = parseInviteUrl(url);
      const norm = normalizeUrl(inv.url);
      if (isPairAddress(norm)) { paired.push(norm); continue; }
      this.#forgotten.delete(norm);
      if (this.#conns.has(norm) || pending.some((p) => p.norm === norm)) continue;
      if (this.#inflight.has(norm)) { joined.push(this.#inflight.get(norm)); continue; }
      const conn = this.#watch(new ServerConnection(norm, {
        token: token || inv.token, kind, fetchImpl: this.#fetch, WebSocketImpl: this.#WS,
      }));
      // `saved` is the credential to keep on disk: this one lives for the session only.
      if (saved) conn.persisted = { token: saved.token || '', kind: saved.kind || '' };
      const shake = conn.handshake();
      this.#inflight.set(norm, shake);
      pending.push({ norm, conn, shake });
    }
    if (paired.length && paired.length === items.length) throw pairRefusal(paired[0]);
    const settled = await Promise.allSettled(pending.map((p) => p.shake));
    const failures = [];
    // Adopted in the order asked for, not the order they answered, so the rows keep it.
    pending.forEach(({ norm, conn, shake }, i) => {
      // A disconnect while it shook hands, or a URL already live: this socket is never adopted.
      const current = this.#inflight.get(norm) === shake;
      if (current) this.#inflight.delete(norm);
      if (!current || (settled[i].status === 'fulfilled' && this.#conns.has(norm))) { conn.close(); return; }
      if (settled[i].status === 'fulfilled') {
        this.#expired.delete(norm);
        conn.onEvent((msg, c) => this.#onChange({ type: 'event', message: msg, connection: c }));
        this.#conns.set(norm, conn);
        return;
      }
      const err = settled[i].reason;
      // A refused credential is remembered, not retried; any other failure may recover. A
      // session-only one leaves the saved credential's row as it was.
      if (err && err.expired && !conn.persisted) {
        this.#expired.set(norm, conn);
        this.#onChange({ type: 'expired', connection: conn });
      }
      failures.push(err);
    });
    // Recorded whatever the outcome, so a partly-failed batch is still replayable; an
    // all-unreachable one snapshots nothing and leaves the last known set standing.
    const snap = this.snapshot();
    if (snap.length) this.#lastSet = snap;
    this.#onChange({ type: 'connect' });
    for (const r of await Promise.allSettled(joined)) if (r.status === 'rejected') failures.push(r.reason);
    const asked = pending.length + joined.length;
    if (asked && failures.length === asked) throw allFailed(failures);
    return this;
  }

  disconnect(url) {
    let target;
    if (url == null) { const k = this.knownUrls.filter((u) => !isPairAddress(u)); target = k[k.length - 1]; }
    else target = normalizeUrl(url);
    this.#inflight.delete(target);
    if (target && !isPairAddress(target)) this.#forgotten.add(target);
    const conn = target && (this.#conns.get(target) || this.#expired.get(target));
    if (conn) { conn.close(); this.#conns.delete(target); this.#expired.delete(target); }
    this.#onChange({ type: 'disconnect' });
    return this;
  }

  // A pairing's connection is its session's to close (contracts/pair §7): Reconnect all and a bare disconnect leave it.
  disconnectAll() {
    for (const url of this.knownUrls) if (!isPairAddress(url)) this.#forgotten.add(url);
    for (const held of [this.#conns, this.#expired]) {
      for (const [url, c] of held) if (!isPairAddress(url)) { c.close(); held.delete(url); }
    }
    this.#inflight.clear();
    this.#onChange({ type: 'disconnect' });
    return this;
  }

  // Rebuilt by re-inserting in order (unknown urls skipped, missing ones keep relative order
  // at the end); routes through #onChange so the new order persists like every mutation.
  reorder(orderedUrls) {
    const next = new Map();
    for (const u of orderedUrls || []) {
      let norm; try { norm = normalizeUrl(u); } catch { continue; }
      if (this.#conns.has(norm) && !next.has(norm)) next.set(norm, this.#conns.get(norm));
    }
    for (const [k, v] of this.#conns) if (!next.has(k)) next.set(k, v);
    this.#conns = next;
    this.#lastSet = this.snapshot();
    this.#onChange({ type: 'reorder' });
    return this;
  }

  // `token` overrides the stored credential (empty string = mint a fresh session).
  async reconnectOne(url, token) {
    const norm = normalizeUrl(url);
    const conn = this.#conns.get(norm) || this.#expired.get(norm);
    const reuse = token === undefined;
    const cred = reuse ? (conn ? conn.credential : '') : token;
    // A pasted token is of unknown kind and probes first; a reused one keeps its known kind.
    const kind = reuse ? (conn?.credentialKind || '') : '';
    if (conn) {
      conn.close();
      this.#conns.delete(norm);
      this.#expired.delete(norm);
    }
    // Keep the URL known for the whole handshake (#reconnecting).
    this.#reconnecting.set(norm, {
      url: norm, status: 'connecting', connected: false,
      credentialKind: kind || conn?.credentialKind || '',
    });
    try {
      await this.connect(cred ? { url: norm, token: cred, kind } : norm);
    } finally {
      this.#reconnecting.delete(norm);
    }
    return this;
  }

  async reconnect() {
    const set = this.#lastSet.slice();
    this.disconnectAll();
    if (set.length) await this.connect(set);
    return this;
  }

  async remoteProjects() {
    const out = [];
    await Promise.all(this.connections.map(async (c) => {
      try { out.push(...await c.listProjects()); } catch { /* skip unreachable server */ }
    }));
    return out;
  }
}
