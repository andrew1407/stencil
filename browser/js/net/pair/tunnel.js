// The guest's end of a pairing: the hello, then `fetchImpl` and `WebSocketImpl` look-alikes that
// carry ServerConnection's requests and live feed over the link, so the connection is unchanged.
// Desktop twin: desktop/src/net/pair/PairTunnel.cpp.
import { chatEventOf } from './chat.js';
import { Emitter } from '../../core/emitter.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { PairEndpoint, TIMING } from './endpoint.js';
import { PairError, jsonOverCaps } from './frames.js';
import { cleanName } from './deviceName.js';
import { focusOf } from './follow.js';
import { pairAddress } from '../../core/connection/urlRules.js';
import { isAccess } from '../../core/settings/pairAccess.js';

const bodyBytes = async (body) => {
  if (body == null) return new Uint8Array(0);
  if (typeof body === 'string') return new TextEncoder().encode(body);
  if (body instanceof Uint8Array) return body;
  if (body instanceof ArrayBuffer) return new Uint8Array(body);
  if (ArrayBuffer.isView(body)) return new Uint8Array(body.buffer, body.byteOffset, body.byteLength);
  if (typeof body.arrayBuffer === 'function') return new Uint8Array(await body.arrayBuffer());
  throw new TypeError('unsupported request body');
};

const lowerHeaders = (h) => {
  const entries = !h ? [] : typeof h.entries === 'function' && !Array.isArray(h) ? h.entries() : Object.entries(h);
  return Object.fromEntries([...entries].map(([k, v]) => [String(k).toLowerCase(), String(v)]));
};

const NULL_BODY = new Set([101, 103, 204, 205, 304]);
const LINK_ID = new RegExp(PAIR.address.linkIdPattern);
const CHAT_EVENTS = ['chat', 'chatEntry', 'chatStatus'];
// §4: what a guest reads as raw bytes — a 2xx to a file's or a chat picture's GET; every other body it parses. A
// chat picture's answer holds at most caps.maxChatImageBytes, refused as it arrives, never buffered past it.
const RAW_READ = /^\/(projects\/[^/]+\/files|pair\/chat\/images)\/[^/]+$/;
const readsJson = (req, status) => !(req.method === 'GET' && status < 300 && RAW_READ.test(req.path));
const bodyCapOf = (req, caps) => (req.method === 'GET' && req.path.startsWith('/pair/') && RAW_READ.test(req.path) ? caps.maxChatImageBytes : Infinity);

export class PairGuest {
  #ep = null;
  #pending = new Map();   // stream -> { answer | resolve, reject, touch, cap }
  #sockets = new Set();
  #waiters = new Set();   // requests held while `maxStreams` are open
  #caps;
  #nextStream = 1;
  #opts;
  #bus = new Emitter();   // close · focus · access · chat
  welcome = null;
  access = 'edit';   // §6b: what the host lets this guest do; a welcome without one is an editor's
  address = '';

  // `own`: the host's own guest, whose answers come from its own responder and are held uncapped (§4).
  constructor(link, { name = '', clientId = '', secret = '', timing = {}, caps, own = false } = {}) {
    this.#opts = { name, clientId, secret, timing: { ...TIMING, ...timing } };
    this.#caps = { ...PAIR.caps, ...caps };
    this.#ep = new PairEndpoint(link, {
      role: 'guest', caps, timing,
      hold: own ? () => {} : undefined,
      awaiting: (s) => this.#pending.has(s), bodyCap: (s) => this.#pending.get(s)?.cap ?? Infinity,
      progress: (s) => { this.#pending.get(s)?.touch?.(); this.#wake(); },
      onMessage: (m) => this.#onMessage(m),
      onClose: (code) => this.#ended(code),
    });
    const self = this;
    this.fetchImpl = (url, init) => self.#fetch(url, init);
    this.WebSocketImpl = class extends EventTarget {
      constructor(url) { super(); self.#openSocket(this, url); }
      send() { /* the feed's hello: the link is already authenticated */ }
      close() { self.#closeSocket(this); }
    };
  }

  get closed() { return this.#ep.closed; }
  get pendingCount() { return this.#pending.size; }
  get socketCount() { return this.#sockets.size; }
  onClose(cb) { return this.#bus.on('close', cb); }
  // The host's editor (§6a): `{ projectId, name }`, projectId null while it shows none.
  onFocus(cb) { return this.#bus.on('focus', cb); }
  // The host changed this guest's access (§6b): 'edit' or 'view'.
  onAccess(cb) { return this.#bus.on('access', cb); }
  // The host's shared chat (§6c): `{ on }` or `{ entry }`, validated.
  onChat(cb) { return this.#bus.on('chat', cb); }

  // Resolves with the host's welcome; rejects with the bye's code, or helloTimeout's `idle`.
  open() {
    const { name, clientId, secret, timing } = this.#opts;
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => { this.close('idle'); }, timing.helloTimeoutMs);
      this.#pending.set(0, {
        resolve: (w) => { clearTimeout(timer); resolve(w); },
        reject: (e) => { clearTimeout(timer); reject(e); },
      });
      const hello = { v: PAIR.protocolVersion, name, clientId, ...(secret ? { secret } : {}) };
      this.#ep.sendJson('hello', 0, hello).catch(() => {});
    });
  }

  #onMessage(m) {
    if (m.type === 'welcome') {
      const w = this.#pending.get(0);
      if (!w || this.welcome) return void this.close('badStream');
      if (m.json.v !== PAIR.protocolVersion) return void this.close('versionMismatch');
      if (typeof m.json.linkId !== 'string' || !LINK_ID.test(m.json.linkId)) return void this.close('badJson');
      this.#pending.delete(0);
      this.welcome = { name: cleanName(m.json.name), linkId: m.json.linkId };
      this.address = pairAddress(m.json.linkId);
      if (isAccess(m.json.access)) this.access = m.json.access;
      w.resolve(this.welcome);
      return;
    }
    if (!this.welcome) return void this.close('beforeHello');
    if (m.type === 'response') {
      const p = this.#pending.get(m.stream);
      this.#pending.delete(m.stream);
      this.#wake();
      p?.answer(m);
      return;
    }
    if (m.type === 'event') this.#event(m.json);
  }

  // The host's own events, validated (an invalid one dropped); any other goes to the live feed.
  #event(e) {
    if (e.type === 'focus') return this.#emitValid('focus', focusOf(e));
    if (CHAT_EVENTS.includes(e.type)) return this.#emitValid('chat', chatEventOf(e));
    if (e.type === 'access') return this.#emitValid('access', isAccess(e.access) ? e.access : null);
    // `json` spares the feed a parse; `data`, a WebSocket's, is built on demand.
    const fields = { json: { value: e }, data: { get: () => JSON.stringify(e) } };
    for (const ws of this.#sockets) ws.dispatchEvent(Object.defineProperties(new Event('message'), fields));
  }

  #emitValid(name, value) {
    if (value === null) return;
    if (name === 'access') this.access = value;
    this.#bus.emit(name, value);
  }

  #wake() { for (const w of [...this.#waiters]) w(); }

  // §4: a cancelled request holds its place until the host's FIN ends it.
  #open() { return this.#pending.size - (this.#pending.has(0) ? 1 : 0) + this.#ep.dropping; }

  // A status or header a Response refuses, or JSON past the depth or value cap, fails this one request (§4).
  #response(head, m) {
    const { status, headers } = m.head;
    if (readsJson(head, status) && jsonOverCaps(m.body, this.#caps)) throw new TypeError('the host sent a malformed answer');
    try { return new Response(NULL_BODY.has(status) ? null : m.body, { status, headers: new Headers(headers) }); }
    catch { throw new TypeError('the host sent a malformed answer'); }
  }

  // Settles at the next freed place, the signal's abort or the link's end.
  #freed(signal) {
    return new Promise((resolve) => {
      const wake = () => { this.#waiters.delete(wake); signal?.removeEventListener('abort', wake); resolve(); };
      this.#waiters.add(wake);
      signal?.addEventListener('abort', wake, { once: true });
    });
  }

  async #fetch(url, init = {}) {
    const u = new URL(url);
    if (!this.welcome || u.origin !== this.address) throw new TypeError(`no pairing reaches ${u.origin}`);
    if (this.closed) throw new TypeError('the pairing has ended');
    const signal = init.signal;
    if (signal?.aborted) throw signal.reason;
    const head = { method: init.method || 'GET', path: u.pathname, query: u.search.slice(1), headers: lowerHeaders(init.headers) };
    const body = await bodyBytes(init.body);
    if (body.byteLength > this.#caps.maxBodyBytes) throw new TypeError('request body over the pairing cap');
    // At most `maxStreams` open: seen free and taken in one turn, so two waiters never take one place.
    while (this.#open() >= this.#caps.maxStreams && !signal?.aborted) {
      await this.#freed(signal);
      if (this.closed) throw new TypeError('the pairing has ended');
    }
    if (signal?.aborted) throw signal.reason;   // an abort during the body's read too: its listener comes after
    const stream = this.#nextStream;
    this.#nextStream += 2;
    // The timeout is silence: armed once the request has left, re-armed by each frame of its answer.
    return new Promise((resolve, reject) => {
      let timer = null;
      const arm = () => {
        clearTimeout(timer);
        timer = setTimeout(() => abort(new DOMException('The pairing request timed out', 'TimeoutError')), this.#opts.timing.requestTimeoutMs);
      };
      const onAbort = () => abort(signal.reason);
      const settle = () => { clearTimeout(timer); signal?.removeEventListener('abort', onAbort); };
      const abort = (reason) => {
        if (!this.#pending.delete(stream)) return;
        settle();
        if (!this.closed) this.#ep.cancel(stream).catch(() => {});
        this.#wake();
        reject(reason);
      };
      signal?.addEventListener('abort', onAbort, { once: true });
      this.#pending.set(stream, {
        answer: (m) => {
          settle();
          try { resolve(this.#response(head, m)); } catch (e) { reject(e); }
        },
        reject: (e) => { settle(); reject(e); },
        touch: () => { if (timer !== null) arm(); }, cap: bodyCapOf(head, this.#caps),
      });
      this.#ep.sendBody('request', stream, head, body).then(
        () => { if (this.#pending.has(stream)) arm(); },
        (e) => { if (this.#pending.delete(stream)) { settle(); this.#wake(); reject(new TypeError(e.message)); } });
    });
  }

  #openSocket(ws, url) {
    let ok = false;
    try { ok = new URL(url).host === new URL(this.address).host && !this.closed; } catch { /* not a URL */ }
    if (!ok) { queueMicrotask(() => ws.dispatchEvent(new Event('close'))); return; }
    this.#sockets.add(ws);
    queueMicrotask(() => { if (this.#sockets.has(ws)) ws.dispatchEvent(new Event('open')); });
  }

  #closeSocket(ws) {
    if (this.#sockets.delete(ws)) queueMicrotask(() => ws.dispatchEvent(new Event('close')));
  }

  close(code = 'leaving') { this.#ep.close(code); }

  #ended(code) {
    const err = new PairError(code, `the pairing ended (${code})`);
    for (const p of this.#pending.values()) p.reject(err);
    this.#pending.clear();
    this.#wake();
    for (const ws of [...this.#sockets]) this.#closeSocket(ws);
    this.#bus.emit('close', code);
    this.#bus.clear();
  }
}
