// The pictures and clips a model reply carries (llm-providers.md §6.6): each wire's image and video parts,
// checked against providers.json → replyImages (type, signature, base64, decoded bytes, count) into the canonical
// { mediaType, data }; the rest are dropped and counted. Byte-pinned to browser-extension/src/llm/replyImages.js.
import PROVIDERS from '../../../common/config/llm/providers.json' with { type: 'json' };

export const REPLY_IMAGES = Object.freeze(PROVIDERS.replyImages);

// Each type's leading bytes; null matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4 is a
// box size, then ftyp and a major brand checked against mp4Brands).
const SIGNATURES = Object.freeze({
  'image/png': [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a],
  'image/jpeg': [0xff, 0xd8, 0xff],
  'image/webp': [0x52, 0x49, 0x46, 0x46, null, null, null, null, 0x57, 0x45, 0x42, 0x50],
  'image/gif': [0x47, 0x49, 0x46, 0x38, null, 0x61],
  'video/mp4': [null, null, null, null, 0x66, 0x74, 0x79, 0x70],
  'video/webm': [0x1a, 0x45, 0xdf, 0xa3],
});
const brandOf = (bytes) => String.fromCharCode(...bytes.slice(8, 12));
const signed = (t, bytes) => matches(SIGNATURES[t], bytes)
  && (t !== 'video/mp4' || REPLY_IMAGES.mp4Brands.includes(brandOf(bytes)))
  && (t !== 'image/gif' || bytes[4] === 0x37 || bytes[4] === 0x39);

// A decoded size past the caps: a side over `maxSide`, or over maxPixels in all (llm-providers.md §6.6).
export const pastReplyImageSize = (width, height, maxSide = REPLY_IMAGES.maxSide) =>
  width > maxSide || height > maxSide || width * height > REPLY_IMAGES.maxPixels;

// A clip (GIF, MP4, WebM) rather than a still picture (llm-chat §14.6).
export const isClipType = (mediaType) => REPLY_IMAGES.clipTypes.includes(mediaType);
// Padded standard base64. Whole quads by length, then one flat class: a regex that repeats a 4-character
// group recurses once per group and overflows the stack a few MiB in.
const BASE64_TEXT = /^[A-Za-z0-9+/]*={0,2}$/;
const isBase64 = (s) => s.length % 4 === 0 && BASE64_TEXT.test(s);
const DATA_URL = /^data:([a-z]+\/[a-z0-9.+-]+);base64,(.*)$/is;

const decodedBytes = (b64) => (b64.length / 4) * 3 - (b64.match(/=+$/)?.[0].length ?? 0);
const head = (b64) => Uint8Array.from(atob(b64.slice(0, 16)), (c) => c.charCodeAt(0));
const matches = (sig, bytes) => bytes.length >= sig.length && sig.every((b, i) => b === null || bytes[i] === b);

// The type whose signature the payload starts with, among the allowed ones; '' for none.
export const sniffReplyImage = (b64) => {
  if (typeof b64 !== 'string' || b64.length < 16 || !isBase64(b64.slice(0, 16))) return '';
  const bytes = head(b64);
  return REPLY_IMAGES.mediaTypes.find((t) => SIGNATURES[t] && signed(t, bytes)) || '';
};

// One candidate → the canonical image, or null. A declared type must agree with the bytes.
export const replyImageOf = (declared, data) => {
  const b64 = typeof data === 'string' ? data.replace(/\s+/g, '') : '';
  if (!b64 || decodedBytes(b64) > REPLY_IMAGES.maxClipBytes || !isBase64(b64)) return null;
  const sniffed = sniffReplyImage(b64);
  if (!sniffed || (declared && String(declared).toLowerCase() !== sniffed)) return null;
  if (!isClipType(sniffed) && decodedBytes(b64) > REPLY_IMAGES.maxBytes) return null;
  return { mediaType: sniffed, data: b64 };
};

// A data: URL candidate; any other URL is never fetched (model output is data, §6.6).
export const replyImageOfUrl = (url) => {
  const m = typeof url === 'string' ? DATA_URL.exec(url.trim()) : null;
  return m ? replyImageOf(m[1], m[2]) : null;
};

// Candidates (null = unreadable) → { images, dropped }, at most maxCount kept in reply order.
export const keepReplyImages = (candidates) => {
  const images = [];
  let dropped = 0;
  for (const c of candidates) {
    if (c && images.length < REPLY_IMAGES.maxCount) images.push(c);
    else dropped += 1;
  }
  return { images, dropped };
};

const listOf = (v) => (Array.isArray(v) ? v : []);
const anthropicImage = (b) => (b?.source?.type === 'base64' ? replyImageOf(b.source.media_type, b.source.data) : null);
const openaiUrl = (v) => (typeof v === 'string' ? v : v?.url);
const openaiPart = (p) => replyImageOfUrl(openaiUrl(p?.type === 'video_url' ? p.video_url : p?.image_url));
const OPENAI_MEDIA = new Set(['image_url', 'video_url']);

// Each wire's image candidates in reply order (llm-providers.md §6.6).
export const REPLY_IMAGE_PARTS = Object.freeze({
  ollama: (r) => listOf(r?.message?.images).map((d) => replyImageOf('', d)),
  openai: (r) => {
    const msg = r?.choices?.[0]?.message;
    const parts = listOf(msg?.content).filter((p) => OPENAI_MEDIA.has(p?.type)).map(openaiPart);
    return [...parts, ...listOf(msg?.images).map(openaiPart)];
  },
  server: (r) => listOf(r?.images).map((i) => replyImageOf(i?.mediaType, i?.data)),
  anthropic: (r) => listOf(r?.content).filter((b) => b?.type === 'image').map(anthropicImage),
});

// openai-compat content as text: the string itself, or its text parts joined; null when neither.
export const openaiText = (content) => {
  if (typeof content === 'string') return content;
  if (!Array.isArray(content)) return null;
  return content.map((p) => (p?.type === 'text' && typeof p.text === 'string' ? p.text : '')).join('');
};
