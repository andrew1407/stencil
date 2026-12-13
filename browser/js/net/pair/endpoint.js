// One side of a link speaking frames: messages cut into frames and sent a frame of each waiting lane in turn
// (held while the link's buffer is full), messages in (reassembled under the caps), pings, the idle close and
// the bye. Desktop twin: desktop/src/net/pair/PairEndpoint.cpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { Reassembler, PairError, HEADER_BYTES, encodeFrame, frameOf } from './frames.js';

export const TIMING = PAIR.timing;
const RTC = PAIR.rtc;
const utf8 = new TextEncoder();

// `request`, `response` and `cancel` ride their stream's lane; every other type shares lane 0 (§3).
const LANED = new Set(['request', 'response', 'cancel']);
const gone = () => new PairError('linkLost', 'pair link closed');

// One message — its bytes, or pieces of them end to end, never joined — as frames of at most `maxChunk`
// bytes, each full but the last, which carries FIN; made one at a time, so a long body is never held twice.
export const messageFrames = function* (type, stream, bytes, maxChunk) {
  const per = maxChunk - HEADER_BYTES;
  if (per < 1) throw new PairError('badFrame');
  const parts = bytes instanceof Uint8Array ? [bytes] : bytes;
  const total = parts.reduce((n, p) => n + p.byteLength, 0);
  if (!total) { yield frameOf(type, stream, true, 0); return; }
  let i = 0, off = 0;
  for (let at = 0; at < total; at += per) {
    const out = frameOf(type, stream, at + per >= total, Math.min(per, total - at));
    for (let filled = HEADER_BYTES; filled < out.byteLength;) {
      const take = Math.min(out.byteLength - filled, parts[i].byteLength - off);
      out.set(parts[i].subarray(off, off + take), filled);
      filled += take;
      off += take;
      if (off === parts[i].byteLength) { i += 1; off = 0; }
    }
    yield out;
  }
};
export const chunkMessage = (type, stream, bytes, maxChunk) => [...messageFrames(type, stream, bytes, maxChunk)];

// A lone surrogate becomes U+FFFD: a strict JSON reader (the cli's) refuses its escape and closes the link.
const wellFormed = (_key, v) => (typeof v === 'string' ? v.toWellFormed() : v);
export const jsonBytes = (obj) => utf8.encode(JSON.stringify(obj, wellFormed));

// A stream body as its two pieces, the body never copied: the u32 head length with the head's UTF-8 JSON
// (exact text or an object), then the body.
export const streamParts = (head, body = new Uint8Array(0)) => {
  const h = typeof head === 'string' ? utf8.encode(head) : jsonBytes(head);
  const lead = new Uint8Array(4 + h.byteLength);
  new DataView(lead.buffer).setUint32(0, h.byteLength);
  lead.set(h, 4);
  return [lead, body];
};

const sizeOf = (bytes) => (bytes instanceof Uint8Array ? bytes.byteLength : bytes.reduce((n, p) => n + p.byteLength, 0));

export class PairEndpoint {
  #link; #rx; #timing; #onMessage; #onClose; #backlogCap;
  #lanes = new Map();   // lane -> its queued messages, oldest first; the Map's order is whose turn it is
  #backlog = 0;         // bytes of queued messages not yet on the link
  #pumping = false;
  #lastTx = 0;          // when a frame last left, or the lanes last began to wait
  #waits = { ping: false, pong: false };
  #timer = null;
  #lastRx = Date.now();
  #unsubs = [];
  #closed = false;

  // `hold` and `backlogCap` are §4's: what unfinished inbound messages may hold, what waiting outbound ones may.
  constructor(link, { role, caps, timing = {}, awaiting, admitted, progress, wanted, hold, bodyCap, backlogCap = Infinity, onMessage, onClose }) {
    this.#link = link;
    this.role = role;
    this.#timing = { ...TIMING, ...timing };
    this.#rx = new Reassembler({ role, caps, awaiting, admitted, progress, wanted, hold, bodyCap });
    this.#backlogCap = backlogCap;
    this.#onMessage = onMessage;
    this.#onClose = onClose;
    this.#unsubs.push(link.onMessage((bytes) => this.#receive(bytes)));
    this.#unsubs.push(link.onClose((code) => this.#ended(code)));
    this.#timer = setInterval(() => this.#tick(), this.#timing.pingIntervalMs);
    if (link.closed) queueMicrotask(() => this.#ended(link.closeCode || 'linkLost'));
  }

  get closed() { return this.#closed; }
  get link() { return this.#link; }
  get dropping() { return this.#rx.dropping; }
  get backlog() { return this.#backlog; }

  #receive(bytes) {
    if (this.#closed) return;
    this.#lastRx = Date.now();
    let msg;
    try { msg = this.#rx.push(bytes); } catch (e) {
      this.close(e instanceof PairError ? e.code : 'badFrame');
      return;
    }
    if (!msg) return;
    if (msg.type === 'ping') { this.#once('pong'); return; }
    if (msg.type === 'pong') return;
    if (msg.type === 'bye') {
      const code = PAIR.closeCodes.includes(msg.json.code) ? msg.json.code : 'leaving';
      this.#link.close(code);
      this.#ended(code);
      return;
    }
    try { this.#onMessage(msg); } catch { /* a handler's error never closes the link */ }
  }

  // A ping or a pong while one still waits adds none: a peer that stops reading queues nothing here (§4).
  #once(type) {
    if (this.#waits[type]) return;
    this.#waits[type] = true;
    this.#send(type, 0, new Uint8Array(0)).catch(() => {}).finally(() => { this.#waits[type] = false; });
  }

  #tick() {
    const now = Date.now();
    const stalled = this.#lanes.size > 0 && now - this.#lastTx > this.#timing.idleTimeoutMs;
    if (stalled || now - this.#lastRx > this.#timing.idleTimeoutMs) { this.close('idle'); return; }
    this.#once('ping');
  }

  // Queued on its lane; resolves once its last frame (or the FIN that ended a cancelled stream) has left,
  // `sent()` called in that same turn, before the peer can answer it.
  #send(type, stream, bytes, cancelled = null, sent = null) {
    return new Promise((resolve, reject) => {
      if (this.#closed) { reject(gone()); return; }
      const key = LANED.has(type) ? stream : 0;
      const frames = messageFrames(type, stream, bytes, this.#link.maxChunk);
      const left = sizeOf(bytes);
      if (!this.#lanes.size) this.#lastTx = Date.now();
      if (!this.#lanes.has(key)) this.#lanes.set(key, []);
      this.#lanes.get(key).push({ type, stream, frames, next: frames.next(), left, cancelled, sent, resolve, reject });
      this.#backlog += left;
      // §4: a peer that reads too slowly for what waits for it is closed as a stalled one is.
      if (this.#backlog > this.#backlogCap) { this.close('idle'); return; }
      this.#pump();
    });
  }

  // One frame of each waiting lane in turn; a full buffer holds the next frame until it drains. A frame the
  // link refuses ends the link: its peer would hold that stream half open.
  async #pump() {
    if (this.#pumping) return;
    this.#pumping = true;
    await null;   // never inside the caller's own turn
    while (this.#lanes.size && !this.#closed) {
      while (this.#link.bufferedAmount > RTC.bufferedHighBytes && !this.#closed) await this.#link.drained();
      if (this.#closed) break;
      const [key, lane] = this.#lanes.entries().next().value;
      const job = lane[0];
      let whole;
      try { whole = this.#step(job); } catch { this.close('linkLost'); break; }
      this.#lanes.delete(key);
      if (whole) { lane.shift(); job.sent?.(); job.resolve(); }
      if (lane.length) this.#lanes.set(key, lane);
    }
    this.#pumping = false;
  }

  // True once the message is whole: its last frame left, or one empty FIN ended its cancelled stream.
  #step(job) {
    if (job.cancelled?.()) {
      this.#link.send(encodeFrame({ type: job.type, stream: job.stream, fin: true }));
      this.#backlog -= job.left;
      job.left = 0;
      return true;
    }
    this.#link.send(job.next.value);
    const n = job.next.value.byteLength - HEADER_BYTES;
    this.#backlog -= n;
    job.left -= n;
    this.#lastTx = Date.now();
    job.next = job.frames.next();
    return job.next.done;
  }

  sendJson(type, stream, obj) { return this.#send(type, stream, jsonBytes(obj)); }
  sendBody(type, stream, head, body, { cancelled, sent } = {}) { return this.#send(type, stream, streamParts(head, body), cancelled, sent); }
  sendEmpty(type, stream) { return this.#send(type, stream, new Uint8Array(0)); }

  // A guest no longer wants `stream`'s answer: what arrives of it from here is dropped.
  cancel(stream) {
    this.#rx.forget(stream);
    return this.sendEmpty('cancel', stream);
  }

  // A best-effort bye straight onto the link, then the link's own close.
  close(code = 'leaving', message = '') {
    if (this.#closed) return;
    try {
      const bye = chunkMessage('bye', 0, jsonBytes(message ? { code, message } : { code }), this.#link.maxChunk);
      if (bye.length === 1 && !this.#link.closed) this.#link.send(bye[0]);
    } catch { /* the link is already gone */ }
    this.#link.close(code);
    this.#ended(code);
  }

  #ended(code) {
    if (this.#closed) return;
    this.#closed = true;
    clearInterval(this.#timer);
    this.#timer = null;
    for (const u of this.#unsubs.splice(0)) u();
    for (const lane of this.#lanes.values()) for (const job of lane) job.reject(gone());
    this.#lanes.clear();
    this.#backlog = 0;
    try { this.#onClose?.(code); } catch { /* listener error */ }
  }
}
