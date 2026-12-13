// The set of servers one editor session is connected to, plus the expired-credential set
// the Servers UI shows as rows offering Reconnect. URL + status rules: ../core/connection/urlRules.js.
import { normalizeUrl, parseInviteUrl, isPairAddress, allFailed, pairRefusal, savedEntry } from '../core/connection/urlRules.js';
import { ServerConnection } from './serverConnection.js';

export class ConnectionManager {
  #fetch; #WS; #onChange;
  #conns = new Map();   // url -> ServerConnection
  #expired = new Map();   // refused credentials: the row keeps its URL and offers a new token
  // A reconnect's stand-in, so the row does not blink out during the handshake.
  #reconnecting = new Map();   // url -> { url, status, connected, credentialKind }
  // A second connect() of that URL joins the handshake; a disconnect drops it and the late one closes.
  #inflight = new Map();   // url -> handshake promise
  #lastSet = [];        // for reconnect()
  // URLs the user disconnected this session: the saved set drops them, and only them.
  #forgotten = new Set();
  constructor({ fetchImpl, WebSocketImpl, onChange } = {}) {
    this.#fetch = fetchImpl;
    this.#WS = WebSocketImpl;
    this.#onChange = onChange ?? (() => {});
  }

  // A live session refused mid-use moves to the expired set, as a refused connect would.
  #watch(conn) {
    conn._onStatus = () => {
      if (conn.status === 'expired' && this.#conns.get(conn.url) === conn && !isPairAddress(conn.url)) {
        this.#conns.delete(conn.url);
        this.#expired.set(conn.url, conn);
        this.#onChange({ type: 'expired', connection: conn });
      }
      this.#onChange({ type: 'status', connection: conn });
    };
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
    const keep = (list, expired) => list.filter((c) => !isPairAddress(c.url)).map((c) => savedEntry(c, expired));
    return [...keep(this.connections, false), ...keep([...this.#expired.values()], true)];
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
  // Expired sessions included, so the UI renders their status without a second lookup;
  // the real connection first: the settled row must win over the reconnect stand-in.
  get(url) { const n = normalizeUrl(url); return this.#conns.get(n) || this.#expired.get(n) || this.#reconnecting.get(n) || null; }
  // Never an expired session or a reconnect's stand-in.
  live(url) { try { return this.#conns.get(normalizeUrl(url)) ?? null; } catch { return null; } }
  // 'connected' | 'error' | … for a live one, 'expired', 'connecting' mid-reconnect, null if unknown.
  state(url) {
    let norm; try { norm = normalizeUrl(url); } catch { return null; }
    if (this.#expired.has(norm)) return 'expired';
    return this.#conns.get(norm)?.status ?? (this.#reconnecting.has(norm) ? 'connecting' : null);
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
    if (isPairAddress(norm)) throw pairRefusal(norm);   // closing it would end the pairing, and no dial brings it back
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
