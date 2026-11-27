// The copy/paste signaling codes: a u32 length and the zlib-deflated JSON payload, base64url,
// behind a prefix (contracts/pair/pair-contract.md §8 — the layout of Qt's qCompress).
// Desktop twin: desktop/src/net/pair/rtc/PairCodes.cpp; corpus common/fixtures/pair/codes.json.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { cleanName } from '../deviceName.js';
import { concat, parseJsonObject } from '../frames.js';
import { bytesToBase64 } from '../chat.js';
import { fingerprintsRefused } from './verify.js';

const C = PAIR.code;
const PREFIX = { offer: C.offerPrefix, answer: C.answerPrefix };

export class CodeError extends Error {
  constructor(reason, message) { super(message || `invalid pairing code (${reason})`); this.reason = reason; }
}
const fail = (reason) => { throw new CodeError(reason); };

export const toBase64Url = (u8) => bytesToBase64(u8).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');

export const fromBase64Url = (s) => {
  if (!/^[A-Za-z0-9_-]*$/.test(s) || s.length % 4 === 1) return null;
  const bin = atob(s.replace(/-/g, '+').replace(/_/g, '/') + '='.repeat((4 - (s.length % 4)) % 4));
  return Uint8Array.from(bin, (c) => c.charCodeAt(0));
};

const pipe = async (bytes, stream) => {
  const out = new Response(new Blob([bytes]).stream().pipeThrough(stream));
  return new Uint8Array(await out.arrayBuffer());
};

// A random secret of `code.secretBytes` bytes, base64url.
export const newSecret = () => toBase64Url(crypto.getRandomValues(new Uint8Array(C.secretBytes)));

// §8: a candidate's connection address is an IP literal or an mDNS name, never a name a decode would resolve.
const IPV4 = /^(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)(\.(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)){3}$/;
const MDNS = /^[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)*\.local$/i;
const isIpv6 = (a) => {
  if (!/^[0-9A-Fa-f:.]+$/.test(a) || !a.includes(':')) return false;
  try { return !!new URL(`http://[${a}]/`); } catch { return false; }
};
const candidateOk = (line) => {
  const address = line.slice('a=candidate:'.length).split(' ')[4] ?? '';
  return IPV4.test(address) || isIpv6(address) || MDNS.test(address);
};
const withoutNamedCandidates = (sdp) => sdp.split('\n')
  .filter((line) => !line.startsWith('a=candidate:') || candidateOk(line.replace(/\r$/, ''))).join('\n');

// Only the fields the kind names survive, and of the SDP only the candidates a link may dial.
const normalize = (kind, v) => {
  if (!v || typeof v !== 'object' || Array.isArray(v)) fail('json');
  if (typeof v.sdp !== 'string' || !v.sdp.startsWith('v=0') || fingerprintsRefused(v.sdp)) fail('sdp');
  const out = { sdp: withoutNamedCandidates(v.sdp) };
  if (kind === 'offer') {
    const raw = typeof v.secret === 'string' ? fromBase64Url(v.secret) : null;
    if (!raw || raw.length !== C.secretBytes) fail('secret');
    out.secret = v.secret;
  }
  out.name = cleanName(v.name);
  return out;
};

// The text less its ASCII white space (§8), at most `max + 1` characters of it: one past says too long.
const squeezed = (text, max) => {
  const s = String(text ?? '');
  let out = '';
  for (let i = 0; i < s.length && out.length <= max; i++) if (!' \t\r\n'.includes(s[i])) out += s[i];
  return out;
};

export const encodeCode = async (kind, payload) => {
  const json = new TextEncoder().encode(JSON.stringify(normalize(kind, payload)));
  const z = await pipe(json, new CompressionStream('deflate'));
  const out = new Uint8Array(4 + z.length);
  new DataView(out.buffer).setUint32(0, json.length);
  out.set(z, 4);
  return PREFIX[kind] + toBase64Url(out);
};

export const decodeCode = async (kind, text) => {
  const s = squeezed(text, C.maxCodeChars);
  if (s.length > C.maxCodeChars) fail('tooLong');
  if (!s.startsWith(PREFIX[kind])) fail('prefix');
  const raw = fromBase64Url(s.slice(PREFIX[kind].length));
  if (!raw) fail('base64');
  if (raw.length < 5) fail('truncated');
  const declared = new DataView(raw.buffer).getUint32(0);
  if (declared > C.maxJsonBytes) fail('tooLarge');
  let json;
  try { json = await inflateCapped(raw.subarray(4), C.maxJsonBytes); } catch (e) { if (e instanceof CodeError) throw e; fail('inflate'); }
  if (json.length !== declared) fail('length');
  return normalize(kind, parseJsonObject(json, PAIR.caps.maxJsonDepth) ?? fail('json'));
};

// Inflated under a byte cap, read chunk by chunk so a deflate bomb stops at the cap.
const inflateCapped = async (bytes, max) => {
  const reader = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate')).getReader();
  const parts = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.length;
    if (total > max) { try { await reader.cancel(); } catch { /* closed */ } fail('tooLarge'); }
    parts.push(value);
  }
  return concat(parts, total);
};

// Which kind a pasted code is, or '' — so one field can take either; white space read as the decoder reads it.
export const codeKind = (text) => {
  const s = squeezed(text, Math.max(C.offerPrefix.length, C.answerPrefix.length));
  if (s.startsWith(C.offerPrefix)) return 'offer';
  if (s.startsWith(C.answerPrefix)) return 'answer';
  return '';
};
