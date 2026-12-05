// One connected server: a token, a live /ws feed and the REST surface
// (server/internal/protocol); fetch + WebSocket are injected for `node --test`.
import { Emitter } from '../core/emitter.js';
import { NET_TIMEOUT_MS, timeoutSignal } from './abortable.js';
import { REMOTE_FLAG, normalizeUrl, buildInviteUrl, wsUrl, isAuthStatus, isRedirect } from '../core/connection/urlRules.js';
import { MAX_ERROR_BYTES, readJsonCapped, readBlobCapped } from './cappedBody.js';
import { nextPageCursor } from './listPaging.js';
import { EventFeed } from './eventFeed.js';
import PAIR from '../../../common/config/pair.json' with { type: 'json' };

export class ServerConnection {
  #fetch;
  #anonymous = false;   // minted with no credential (an AUTH_OPEN server): re-mints the same way
  #bus = new Emitter(); // 'event' channel: live project-event messages
  // An unexpected drop re-runs the handshake on a capped backoff until it holds or the credential is refused.
  #feed;
  // `timeoutMs` bounds each request; null leaves that to the transport (a pairing's silence clock, §4).
  constructor(url, { token = '', kind = '', fetchImpl, WebSocketImpl, clientId, timeoutMs } = {}) {
    this.url = normalizeUrl(url);
    this.timeoutMs = timeoutMs === null ? null : (timeoutMs ?? NET_TIMEOUT_MS);
    this.token = token;
    // What the user supplied: a session token minted FROM it dies with the server.
    this.credential = token;
    // An admin token cannot list projects, so probing it as a session token always 401s;
    // once proven the kind is remembered. '' = not yet known: probe first.
    this.credentialKind = kind === 'admin' ? 'admin' : '';
    this.#fetch = fetchImpl ?? globalThis.fetch?.bind(globalThis);
    this.#feed = new EventFeed(WebSocketImpl ?? globalThis.WebSocket, {
      url: () => wsUrl(this.url),
      hello: () => ({ type: 'hello', token: this.token, clientId: this.clientId }),
      event: (msg) => this.#bus.emit('event', msg, this),
      lost: () => { this.connected = false; this._setStatus('error'); },
      handshake: () => this.handshake(),
    });
    this.clientId = clientId || ('c_' + Math.random().toString(36).slice(2, 10));
    this.connected = false;
    // 'expired' is its own state: the server is up, this SESSION is dead — only a new token helps.
    this.status = 'connecting';
    this._onStatus = null;
  }

  _setStatus(s) {
    if (this.status === s) return;
    this.status = s;
    try { this._onStatus && this._onStatus(this); } catch { /* listener error */ }
  }

  // `token` overrides the bearer for one request; `retried` marks the single re-mint retry.
  async #req(method, path, { body, raw, query, token, retried = false } = {}) {
    if (!this.#fetch) throw new Error('no fetch implementation available');
    let url = this.url + path;
    if (query) url += '?' + new URLSearchParams(query).toString();
    const headers = { Authorization: 'Bearer ' + (token ?? this.token) };
    let payload = body;
    if (body != null && !raw) {
      headers['Content-Type'] = 'application/json';
      payload = JSON.stringify(body);
    }
    const resp = await this.#fetch(url, { method, headers, body: payload, signal: this.timeoutMs === null ? undefined : timeoutSignal(this.timeoutMs), redirect: 'manual' });
    // Refused, never followed, so the bearer never reaches the host a 30x names.
    if (isRedirect(resp)) throw Object.assign(new Error(`${method} ${path}: the server redirected — connect to its final address`), { status: resp.status });
    if (!resp.ok) {
      // A minted session token dies with a server restart: re-mint from the credential once
      // and retry in place (extension parity: connections.js req()).
      if (!retried && isAuthStatus(resp.status) && (this.credential || this.#anonymous) && path !== '/auth/token') {
        let r;
        try {
          r = await this.#req('POST', '/auth/token', { body: {}, token: this.credential, retried: true });
        } catch (err) {
          // The credential no longer mints either: this session is truly over.
          if (isAuthStatus(err.status)) { err.expired = true; this.connected = false; this._setStatus('expired'); }
          throw err;
        }
        this.token = r.token;
        const out = await this.#req(method, path, { body, raw, query, retried: true });
        // It minted AND the session works: the same conclusion handshake() records.
        this.credentialKind = 'admin';
        return out;
      }
      let msg = `HTTP ${resp.status}`;
      try { const e = await readJsonCapped(resp, MAX_ERROR_BYTES); if (e?.message) msg = e.message; } catch { /* non-JSON */ }
      throw Object.assign(new Error(`${method} ${path}: ${msg}`), { status: resp.status });
    }
    if (resp.status === 204) return null;
    if (raw) return resp;
    return readJsonCapped(resp);
  }

  // GET /auth/session proves a session without listing; a server that predates it answers 404,
  // and one project proves it there (the extension's checkSession, cli connect.zig).
  async #probe() {
    try { await this.#req('GET', '/auth/session', { retried: true }); }
    catch (err) {
      if (err.status !== 404) throw err;
      await this.#req('GET', '/projects', { query: { limit: '1' }, retried: true });
    }
  }

  // Acquire/validate a token, then prove the session works.
  async handshake() {
    this._setStatus('connecting');
    let authFailed = false;
    try {
      if (!this.token) {
        const r = await this.#req('POST', '/auth/token', { body: {} });
        this.token = r.token;
        this.#anonymous = !this.credential;
      } else if (this.credentialKind === 'admin') {
        // Known admin credential: mint straight away, no doomed probe.
        const r = await this.#req('POST', '/auth/token', { body: {} });
        authFailed = true;                 // …until the probe proves the session works
        this.token = r.token;
        await this.#probe();
        authFailed = false;
      } else {
        try {
          // Connect-time refusals are handled here, not by #req's mid-session re-mint.
          await this.#probe();
        } catch (err) {
          // Desktop parity: the pasted value may be the ADMIN token — it cannot list projects but
          // can MINT a session token; the same round rescues a forgotten session token.
          if (!isAuthStatus(err.status)) throw err;
          authFailed = true;
          const r = await this.#req('POST', '/auth/token', { body: {} });
          this.token = r.token;
          // The credential is NOT replaced: it may be the admin token, which mints anew each time.
          await this.#probe();
          authFailed = false;
          // Minted AND works: an admin token, recorded so the next connect skips the probe.
          this.credentialKind = 'admin';
        }
      }
    } catch (err) {
      this.connected = false;
      // A rejected credential is NOT an unreachable server: marked distinctly so the UI offers
      // a new token instead of a reconnect that fails identically.
      const expired = authFailed || isAuthStatus(err.status);
      if (expired) err.expired = true;
      this._setStatus(expired ? 'expired' : 'error');
      throw err;
    }
    this.connected = true;
    this._setStatus('connected');
    this.#feed.open();
    return this;
  }

  // Every project: each page's `nextCursor` goes back as `after` until a page names none.
  async listProjects() {
    const out = [];
    const seen = new Set();
    let after = '';
    do {
      const r = await this.#req('GET', '/projects', after ? { query: { after } } : undefined);
      out.push(...(r?.projects || []));
      after = nextPageCursor(r, seen);
    } while (after);
    return out.map((p) => this.tagRemote(p));
  }

  async getProject(id) { return this.#req('GET', `/projects/${encodeURIComponent(id)}`); }

  async createProject(body) { return this.tagRemote(await this.#req('POST', '/projects', { body })); }

  async updateProject(id, body) { return this.tagRemote(await this.#req('PUT', `/projects/${encodeURIComponent(id)}`, { body })); }

  // A project already gone (a peer deleted it first) is deleted: the server answers that 404.
  async deleteProject(id) {
    try { return await this.#req('DELETE', `/projects/${encodeURIComponent(id)}`); }
    catch (err) { if (err?.status === 404) return null; throw err; }
  }

  // Upload raw image bytes; the server is codec-free so dimensions are passed in.
  async putFile(id, kind, bytes, { ext = 'png', w = 0, h = 0 } = {}) {
    return this.#req('POST', `/projects/${encodeURIComponent(id)}/files/${kind}`, {
      body: bytes, raw: true, query: { ext, w: String(w), h: String(h) },
    });
  }

  fileUrl(id, kind) { return `${this.url}/projects/${encodeURIComponent(id)}/files/${kind}`; }

  // video/variantN/chat only (204, idempotent); original/result are refused server-side.
  async deleteFile(id, kind) {
    return this.#req('DELETE', `/projects/${encodeURIComponent(id)}/files/${kind}`);
  }

  async fetchFile(id, kind) {
    const resp = await this.#req('GET', `/projects/${encodeURIComponent(id)}/files/${kind}`, { raw: true });
    return readBlobCapped(resp);
  }

  // A message to a paired host's shared chat (contracts/pair §6c), its pictures `{type, data}`; its entry comes back as an event.
  async postPairChat(text, images = []) { return this.#req('POST', '/pair/chat', { body: images.length ? { text, images } : { text } }); }
  async fetchPairChatImage(id) {
    const resp = await this.#req('GET', `/pair/chat/images/${encodeURIComponent(id)}`, { raw: true });
    return readBlobCapped(resp, PAIR.caps.maxChatImageBytes);
  }

  // A FRESH session token from this connection's credential, as `<url>#token=<token>`.
  async mintInvite() {
    const r = await this.#req('POST', '/auth/token', {
      body: { label: 'invite' }, token: this.credential, retried: true,
    });
    return buildInviteUrl(this.url, r.token);
  }

  tagRemote(p) { return { ...p, [REMOTE_FLAG]: true, serverUrl: this.url }; }

  onEvent(cb) { return this.#bus.on('event', cb); }

  close() {
    this.#feed.close();
    this.connected = false;
    this._setStatus('disconnected');
  }
}
