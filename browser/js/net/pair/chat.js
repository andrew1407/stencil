// The shared chat's events as both ends carry them (contracts/pair/pair-contract.md §6c): `chat` turns
// the host's transcript on or off, `chatEntry` adds or replaces one entry; and its pictures' rules, both ends.
// Desktop twin: desktop/src/net/pair/PairChat.hpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { cleanName, cutChars } from './deviceName.js';

const ROLES = ['user', 'assistant'];
const IMAGE_ID = new RegExp(PAIR.chat.imageIdPattern);
// Each type's leading bytes; null matches any byte (WebP is RIFF, a 4-byte size, then WEBP).
const SIGNATURES = new Map([
  ['image/png', [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]],
  ['image/jpeg', [0xff, 0xd8, 0xff]],
  ['image/webp', [0x52, 0x49, 0x46, 0x46, null, null, null, null, 0x57, 0x45, 0x42, 0x50]],
]);
// Padded standard base64. Whole quads by length, then one flat class: a regex that repeats a 4-character
// group recurses once per group and overflows the stack a few MiB in.
const BASE64_TEXT = /^[A-Za-z0-9+/]*={0,2}$/;
const isBase64 = (s) => s.length % 4 === 0 && BASE64_TEXT.test(s);

export const isChatImageId = (id) => typeof id === 'string' && IMAGE_ID.test(id);
export const isChatImageType = (t) => PAIR.chat.imageTypes.includes(t);
export const signatureOk = (type, bytes) => {
  const sig = SIGNATURES.get(type);
  return !!sig && bytes.length >= sig.length && sig.every((b, i) => b === null || bytes[i] === b);
};

const u16be = (b, i) => (b[i] << 8) | b[i + 1];
const u16le = (b, i) => b[i] | (b[i + 1] << 8);
const u24le = (b, i) => b[i] | (b[i + 1] << 8) | (b[i + 2] << 16);
const u32be = (b, i) => ((b[i] << 24) | (b[i + 1] << 16) | (b[i + 2] << 8) | b[i + 3]) >>> 0;
const u32le = (b, i) => (b[i] | (b[i + 1] << 8) | (b[i + 2] << 16) | (b[i + 3] << 24)) >>> 0;
const sized = (w, h) => (w > 0 && h > 0 ? { w, h } : null);

// A JPEG walked segment by segment to its first frame header (SOF0–SOF15 but DHT, JPG and DAC), as
// common/fixtures/imageHeader/cases.json pins every surface's sniffer.
const jpegSize = (b) => {
  for (let at = 2; at + 9 <= b.length;) {
    const marker = b[at + 1];
    if (b[at] !== 0xff || marker === 0xff) { at += 1; continue; }
    if (marker === 0x01 || (marker >= 0xd0 && marker <= 0xd9)) { at += 2; continue; }
    if (marker >= 0xc0 && marker <= 0xcf && ![0xc4, 0xc8, 0xcc].includes(marker)) return sized(u16be(b, at + 7), u16be(b, at + 5));
    const length = u16be(b, at + 2);
    if (length < 2) return null;
    at += 2 + length;
  }
  return null;
};

const webpSize = (b) => {
  if (b.length < 30) return null;
  const chunk = String.fromCharCode(...b.subarray(12, 16));
  if (chunk === 'VP8 ') return b[23] === 0x9d && b[24] === 0x01 && b[25] === 0x2a ? sized(u16le(b, 26) & 0x3fff, u16le(b, 28) & 0x3fff) : null;
  if (chunk === 'VP8L') return b[20] === 0x2f ? sized((u32le(b, 21) & 0x3fff) + 1, ((u32le(b, 21) >>> 14) & 0x3fff) + 1) : null;
  return chunk === 'VP8X' ? sized(u24le(b, 24) + 1, u24le(b, 27) + 1) : null;
};

// §6c: a picture's size as its header declares it (PNG IHDR, a JPEG frame header, WebP VP8/VP8L/VP8X), or null.
export const pictureSize = (type, bytes) => {
  if (!signatureOk(type, bytes)) return null;
  if (type === 'image/jpeg') return jpegSize(bytes);
  if (type === 'image/webp') return webpSize(bytes);
  if (bytes.length < 24 || String.fromCharCode(...bytes.subarray(12, 16)) !== 'IHDR') return null;
  const w = u32be(bytes, 16), h = u32be(bytes, 20);
  return w > 0x7fffffff || h > 0x7fffffff ? null : sized(w, h);
};

// A picture either end takes: its type's signature, and a declared size within the side and pixel caps.
export const pictureOk = (type, bytes, { maxChatImageSide, maxChatImagePixels } = PAIR.caps) => {
  const size = pictureSize(type, bytes);
  return !!size && size.w <= maxChatImageSide && size.h <= maxChatImageSide && size.w * size.h <= maxChatImagePixels;
};

export const bytesToBase64 = (bytes) => {
  let s = '';
  for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  return btoa(s);
};
// Null for anything but padded standard base64, or past `maxBytes` decoded (judged before decoding).
export const base64ToBytes = (data, maxBytes = Infinity) => {
  if (typeof data !== 'string') return null;
  const pad = data.endsWith('==') ? 2 : data.endsWith('=') ? 1 : 0;
  if (data.length / 4 * 3 - pad > maxBytes || !isBase64(data)) return null;
  return Uint8Array.from(atob(data), (c) => c.charCodeAt(0));
};

// A guest's posted `images` (§6c) as `[{type, bytes}]`, or null when any breaks the rules; absent is none.
export const chatImagesOf = (images, caps = PAIR.caps) => {
  if (images === undefined) return [];
  if (!Array.isArray(images) || images.length > caps.maxChatImages) return null;
  const out = [];
  for (const p of images) {
    if (!isChatImageType(p?.type)) return null;
    const bytes = base64ToBytes(p.data, caps.maxChatImageBytes);
    if (!bytes || !pictureOk(p.type, bytes, { ...PAIR.caps, ...caps })) return null;
    out.push({ type: p.type, bytes });
  }
  return out;
};

// An entry's `images` as the wire names them: absent or up to maxChatImages `{id, type}`; null when malformed.
const imageRefsOf = (images) => {
  if (images === undefined) return [];
  if (!Array.isArray(images) || images.length > PAIR.caps.maxChatImages) return null;
  const ok = images.every((p) => isChatImageId(p?.id) && isChatImageType(p?.type));
  return ok ? images.map(({ id, type }) => ({ id, type })) : null;
};

// One shared-chat entry as the host sends it: its words and its pictures' `{id, type}`, capped.
export const chatEntryOf = (e) => ({
  type: 'chatEntry',
  id: Math.trunc(Number(e?.id)) || 0,
  role: ROLES.includes(e?.role) ? e.role : 'assistant',
  text: cutChars(String(e?.text ?? ''), PAIR.caps.maxChatChars),
  by: e?.role === 'user' ? cleanName(e?.by) : '',
  pending: !!e?.pending,
  images: (Array.isArray(e?.images) ? e.images : []).filter((p) => isChatImageId(p?.id) && isChatImageType(p?.type))
    .slice(0, PAIR.caps.maxChatImages).map(({ id, type }) => ({ id, type })),
});

// `{ on }` for a chat event, `{ ready }` for the host's assistant status, `{ entry }` for a valid entry, else null.
export const chatEventOf = (e) => {
  if (e?.type === 'chat') return typeof e.on === 'boolean' ? { on: e.on } : null;
  if (e?.type === 'chatStatus') return typeof e.ready === 'boolean' ? { ready: e.ready } : null;
  if (e?.type !== 'chatEntry') return null;
  const { id, role, text, by, pending } = e;
  const images = imageRefsOf(e.images);
  if (!Number.isInteger(id) || id < 1 || id > PAIR.chat.maxEntryId || !ROLES.includes(role) || typeof text !== 'string'
      || typeof by !== 'string' || typeof pending !== 'boolean' || !images) return null;
  return { entry: { id, role, text: cutChars(text, PAIR.caps.maxChatChars), by: cleanName(by), pending, images } };
};
