// The pairing wire as it arrives: a 10-byte big-endian frame header, a peer's JSON read under the
// depth cap, and the receiver that reassembles messages under every cap (contracts/pair §3–§4).
// Desktop twin: desktop/src/net/pair/PairFrames.cpp; corpus common/fixtures/pair/frames.json.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

export const TYPES = PAIR.frame.types;
export const CAPS = PAIR.caps;
export const HEADER_BYTES = PAIR.frame.headerBytes;
const FIN = PAIR.frame.flags.fin;
const NAME_OF = new Map(Object.entries(TYPES).map(([k, v]) => [v, k]));
const JSON_TYPES = new Set(['hello', 'welcome', 'bye', 'event']);
const EMPTY_TYPES = new Set(['cancel', 'ping', 'pong']);
const ZERO_STREAM = new Set(['hello', 'welcome', 'bye', 'ping', 'pong']);
const LANED = new Set(['request', 'response']);
const RECEIVES = {
  host: new Set(['hello', 'bye', 'request', 'cancel', 'ping', 'pong']),
  guest: new Set(['welcome', 'bye', 'response', 'event', 'ping', 'pong']),
};

export class PairError extends Error {
  constructor(code, message = code) { super(message); this.code = code; }
}
const fail = (code) => { throw new PairError(code); };

// A frame of `length` payload bytes, its header filled and its payload zero.
export const frameOf = (type, stream, fin, length) => {
  const out = new Uint8Array(HEADER_BYTES + length);
  const view = new DataView(out.buffer);
  view.setUint8(0, TYPES[type] ?? fail('unknownType'));
  view.setUint8(1, fin ? FIN : 0);
  view.setUint32(2, stream >>> 0);
  view.setUint32(6, length);
  return out;
};
export const encodeFrame = ({ type, stream = 0, fin = true, payload = new Uint8Array(0) }) => {
  const out = frameOf(type, stream, fin, payload.byteLength);
  out.set(payload, HEADER_BYTES);
  return out;
};

export const decodeFrame = (bytes, caps = CAPS) => {
  const u8 = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
  if (u8.byteLength > caps.maxFrameBytes) fail('frameTooLarge');
  if (u8.byteLength < HEADER_BYTES) fail('badFrame');
  const view = new DataView(u8.buffer, u8.byteOffset, u8.byteLength);
  if (view.getUint32(6) !== u8.byteLength - HEADER_BYTES) fail('lengthMismatch');
  const flags = view.getUint8(1);
  if (flags & ~FIN) fail('badFlags');
  const type = NAME_OF.get(view.getUint8(0)) ?? fail('unknownType');
  return { type, stream: view.getUint32(2), fin: (flags & FIN) !== 0, payload: u8.subarray(HEADER_BYTES) };
};

// §4: each `[` or `{` outside a string is one level; past `caps.maxJsonDepth`, a close with none open, or more
// than `caps.maxJsonValues` `[`, `{` and `,` outside strings, the JSON is refused before any parse.
export const jsonOverCaps = (bytes, { maxJsonDepth, maxJsonValues } = CAPS) => {
  let depth = 0, values = 0, inString = false;
  for (let i = 0; i < bytes.length; i++) {
    const b = bytes[i];
    if (inString) { if (b === 0x5c) i += 1; else if (b === 0x22) inString = false; }
    else if (b === 0x22) inString = true;
    else if (b === 0x5b || b === 0x7b) { if (++depth > maxJsonDepth || ++values > maxJsonValues) return true; }
    else if (b === 0x2c) { if (++values > maxJsonValues) return true; }
    else if ((b === 0x5d || b === 0x7d) && --depth < 0) return true;
  }
  return false;
};

// A peer's UTF-8 JSON as an object, or null: not UTF-8, not JSON, not an object, or past `caps`' depth or values.
export const parseJsonObject = (bytes, caps = CAPS) => {
  if (jsonOverCaps(bytes, caps)) return null;
  let v;
  try { v = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes)); } catch { return null; }
  return v && typeof v === 'object' && !Array.isArray(v) ? v : null;
};

export const concat = (parts, total = parts.reduce((n, p) => n + p.byteLength, 0)) => {
  const out = new Uint8Array(total);
  let at = 0;
  for (const p of parts) { out.set(p, at); at += p.byteLength; }
  return out;
};

const isHeaders = (h) => !!h && typeof h === 'object' && !Array.isArray(h)
  && Object.values(h).every((v) => typeof v === 'string');
const validHead = (type, h) => (type === 'request'
  ? typeof h.method === 'string' && typeof h.path === 'string' && h.path.startsWith('/')
    && typeof h.query === 'string' && isHeaders(h.headers)
  : Number.isInteger(h.status) && h.status >= 100 && h.status <= 599 && isHeaders(h.headers));

// One side's inbound half: frames in, whole messages out, a violation thrown as the PairError its link closes
// with. Hooks: awaiting(stream), admitted(), progress(stream), wanted(head), hold(delta, held) and
// bodyCap(stream) — the most a guest's response body on `stream` may hold, under caps.maxBodyBytes (§4).
export class Reassembler {
  #role; #caps; #awaiting; #admitted; #progress; #wanted; #hold; #bodyCap;
  #held = 0;               // bytes buffered for unfinished requests (a host) or responses (a guest)
  #open = new Map();       // stream key -> partial message
  #dropping = new Set();   // cancelled streams whose response frames are dropped up to FIN
  #last = { request: 0, event: 0 };   // the newest stream each opener began

  constructor({ role, caps = CAPS, awaiting = () => false, admitted = () => true, progress = () => {}, wanted = () => true, hold,
    bodyCap = () => Infinity }) {
    this.#role = role;
    this.#caps = { ...CAPS, ...caps };
    this.#awaiting = awaiting;
    this.#admitted = admitted;
    this.#progress = progress;
    this.#wanted = wanted;
    this.#bodyCap = bodyCap;
    this.#hold = hold ?? ((_, held) => { if (held > this.#caps.maxGuestBytes) fail('bodyTooLarge'); });
  }

  // The guest cancelled `stream`: what arrived of its response, and every later frame of it up to
  // the one with FIN, is dropped unbuffered. The oldest is forgotten past `maxStreams`.
  forget(stream) {
    this.#drop(`response:${stream}`);
    this.#dropping.delete(stream);
    this.#dropping.add(stream);
    if (this.#dropping.size > this.#caps.maxStreams) this.#dropping.delete(this.#dropping.values().next().value);
  }

  // Cancelled streams whose FIN has not come: each still holds one of the host's `maxStreams`.
  get dropping() { return this.#dropping.size; }

  // The message the frame completed, or null.
  push(bytes) {
    const f = decodeFrame(bytes, this.#caps);
    if (!RECEIVES[this.#role].has(f.type)) fail('unexpectedType');
    if ((f.type === 'request' || f.type === 'cancel') && !this.#admitted()) fail('beforeHello');
    if (f.type === 'response' && this.#dropping.has(f.stream)) {
      if (f.fin && this.#dropping.delete(f.stream)) this.#progress(f.stream);
      return null;
    }
    this.#checkStream(f);
    if (f.type === 'response') this.#progress(f.stream);
    if (EMPTY_TYPES.has(f.type)) {
      if (f.payload.byteLength || !f.fin) fail('badFrame');
      if (f.type === 'cancel') this.#drop(`request:${f.stream}`);
      return { type: f.type, stream: f.stream };
    }
    const key = `${f.type}:${f.stream}`;
    let m = this.#open.get(key);
    if (!m) {
      this.#admitStream(f);
      const cap = Math.min(this.#caps.maxBodyBytes, f.type === 'response' ? this.#bodyCap(f.stream) : Infinity);
      m = { parts: [], size: 0, kept: 0, headLen: -1, head: null, wanted: true, cap };
      this.#open.set(key, m);
    }
    this.#append(f.type, m, f.payload);
    if (!f.fin) return null;
    this.#drop(key);
    return this.#finish(f, m);
  }

  // §4: requests and responses hold at most `maxStreams` open; the other messages share one lane, so a
  // second one begun in more than one frame while one is unfinished is refused.
  #admitStream(f) {
    const laned = LANED.has(f.type);
    const open = [...this.#open.keys()].filter((k) => LANED.has(k.slice(0, k.indexOf(':'))) === laned).length;
    if (laned ? open >= this.#caps.maxStreams : open && !f.fin) fail('tooManyStreams');
  }

  #take(n) {
    this.#held += n;
    this.#hold(n, this.#held);
  }

  #drop(key) {
    const m = this.#open.get(key);
    this.#open.delete(key);
    if (m && m.kept && LANED.has(key.slice(0, key.indexOf(':')))) this.#take(-m.kept);
  }

  #checkStream({ type, stream }) {
    if (ZERO_STREAM.has(type)) { if (stream !== 0) fail('badStream'); return; }
    if (stream === 0 || stream % 2 !== (type === 'event' ? 0 : 1)) fail('badStream');
    if (type === 'response') { if (!this.#awaiting(stream)) fail('badStream'); return; }
    if (type === 'cancel') { if (stream > this.#last.request) fail('badStream'); return; }
    if (!this.#open.has(`${type}:${stream}`)) {
      if (stream <= this.#last[type]) fail('badStream');
      this.#last[type] = stream;
    }
  }

  // What a laned message keeps counts once its head is judged, so a dropped body never counts (§4).
  #append(type, m, payload) {
    const kept = m.kept;
    m.size += payload.byteLength;
    if (JSON_TYPES.has(type) && m.size > this.#caps.maxJsonBytes) fail('jsonTooLarge');
    if (m.wanted && payload.byteLength) { // an empty frame adds no part: a run of them holds nothing
      m.parts.push(payload);
      m.kept += payload.byteLength;
    }
    if (JSON_TYPES.has(type)) return;
    if (m.headLen < 0 && m.size >= 4) {
      const all = concat(m.parts, m.kept);
      m.headLen = new DataView(all.buffer).getUint32(0);
      if (m.headLen > this.#caps.maxHeadBytes) fail('headTooLarge');
      m.parts = [all];
    }
    if (m.headLen >= 0 && m.size - 4 - m.headLen > m.cap) fail('bodyTooLarge');
    if (type === 'request' && !m.head && m.headLen >= 0 && m.size >= 4 + m.headLen) this.#headIn(m);
    if (m.kept !== kept) this.#take(m.kept - kept);
  }

  // A request's head is whole: a body the host does not want is dropped from here on, unbuffered.
  #headIn(m) {
    const all = concat(m.parts, m.kept);
    const end = 4 + m.headLen;
    m.head = this.#parse(all.subarray(4, end), 'badHead');
    if (!validHead('request', m.head)) fail('badHead');
    m.wanted = !!this.#wanted(m.head);
    m.parts = [m.wanted ? all : all.slice(0, end)];
    if (!m.wanted) m.kept = end;
  }

  #parse(bytes, code) { return parseJsonObject(bytes, this.#caps) ?? fail(code); }

  #finish(f, m) {
    const all = concat(m.parts, m.kept);
    if (JSON_TYPES.has(f.type)) return { type: f.type, stream: f.stream, json: this.#parse(all, 'badJson') };
    if (m.headLen < 0 || m.size < 4 + m.headLen) fail('badHead');
    const head = m.head ?? this.#parse(all.subarray(4, 4 + m.headLen), 'badHead');
    if (!validHead(f.type, head)) fail('badHead');
    const body = all.subarray(4 + m.headLen);
    return { type: f.type, stream: f.stream, head, body, ...(m.wanted ? {} : { dropped: true }) };
  }
}
