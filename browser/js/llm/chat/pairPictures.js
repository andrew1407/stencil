// The shared chat's pictures (contracts/pair/pair-contract.md §6c) as the app holds them: the host's rows'
// pictures put in its pairing's store once each, a guest's read back as data: URLs (no object URL to revoke),
// and a guest's staged attachments judged before they go. Desktop twin: desktop/src/app/chat/ChatShare.cpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { base64ToBytes, bytesToBase64, isChatImageType, pictureOk, signatureOk } from '../../net/pair/chat.js';
import { downscaleImageToDataUrl, splitDataUrl, thumbnailDataUrl } from './turn.js';

const MAX_IMAGES = PAIR.caps.maxChatImages;
const MAX_BYTES = PAIR.caps.maxChatImageBytes;
const MAX_SIDE = PAIR.caps.maxChatImageSide;
export const GONE_PICTURE = 'The host no longer holds this picture.';
export const UNREAD_PICTURE = 'The host\'s picture could not be read.';

export const dataUrlOf = (type, bytes) => `data:${type};base64,${bytesToBase64(bytes)}`;

// What a row shows: a user row's attachments, an assistant row's results (data: URLs, oldest first).
const shownOf = (r) => (r.role === 'user' ? r.attachments : r.results) || [];

// As host: each row's pictures registered by `register(type, bytes | null)` once, re-sends reusing their ids.
export const hostPictures = (register) => {
  const held = new Map();   // row id → { urls, refs }
  return {
    of(r) {
      const urls = shownOf(r).map((p) => p?.dataUrl || '').filter(Boolean).slice(0, MAX_IMAGES);
      const was = held.get(r.id);
      if (was && was.urls.length === urls.length && was.urls.every((u, i) => u === urls[i])) return was.refs;
      const refs = [];
      for (const u of urls) {
        const p = splitDataUrl(u);
        if (!p || !isChatImageType(p.mediaType)) continue;
        const bytes = base64ToBytes(p.data, MAX_BYTES);
        // One too large or malformed still takes its place: the guest shows it gone.
        const id = register(p.mediaType, bytes && signatureOk(p.mediaType, bytes) ? bytes : null);
        if (id) refs.push({ id, type: p.mediaType });
      }
      held.set(r.id, { urls, refs });
      return refs;
    },
    prune(rows) {
      const live = new Set(rows.map((r) => r.id));
      for (const id of [...held.keys()]) if (!live.has(id)) held.delete(id);
    },
    clear() { held.clear(); },
  };
};

// A guest's posted pictures as its turn's attachments, one at a time: none decodes before its header passes the side
// and pixel caps; the model gets a downscaled copy, the row a thumbnail, and one that does not decode is dropped.
export const peerAttachments = async (images = [], downscale = downscaleImageToDataUrl, thumb = thumbnailDataUrl) => {
  const out = [];
  for (const [i, { type, bytes }] of images.entries()) {
    if (!pictureOk(type, bytes)) continue;
    try {
      const dataUrl = await downscale(new Blob([bytes], { type }));
      if (splitDataUrl(dataUrl)) out.push({ name: `picture ${i + 1}`, dataUrl, thumb: await thumb(dataUrl) });
    } catch { /* undecodable: dropped, never sent as posted */ }
  }
  return out;
};

// As guest: each picture read once through `fetchPicture(id)` (a Blob), as `{ dataUrl }` or `{ gone }` saying why not.
// What it holds stays within `budget` bytes: past it the oldest go, each `dropped(id)`, and read again as gone.
export const guestPictures = (fetchPicture, { budget = PAIR.caps.maxChatImageStore, dropped = () => {} } = {}) => {
  const got = new Map();    // image id → Promise<{ dataUrl } | { gone }>
  const held = new Map();   // image id → its bytes, oldest first
  let total = 0;
  const hold = (id, n) => {
    held.set(id, n);
    total += n;
    for (const [old, size] of held) {
      if (total <= budget || old === id) break;
      held.delete(old);
      total -= size;
      got.set(old, Promise.resolve({ gone: GONE_PICTURE }));
      dropped(old);
    }
  };
  const load = async ({ id, type }) => {
    try {
      const blob = await fetchPicture(id);
      if (blob.size > MAX_BYTES) return { gone: UNREAD_PICTURE };
      const bytes = new Uint8Array(await blob.arrayBuffer());
      return pictureOk(type, bytes) ? { dataUrl: dataUrlOf(type, bytes), bytes: bytes.length } : { gone: UNREAD_PICTURE };
    } catch (err) { return { gone: err?.status === 404 ? GONE_PICTURE : UNREAD_PICTURE }; }
  };
  const release = (id) => { got.delete(id); total -= held.get(id) || 0; held.delete(id); };
  return {
    read(ref) {
      if (!got.has(ref.id)) {
        const p = load(ref).then(({ bytes, ...r }) => { if (bytes && got.get(ref.id) === p) hold(ref.id, bytes); return r; });
        got.set(ref.id, p);
      }
      return got.get(ref.id);
    },
    forget(ids) { for (const id of ids) release(id); },
    clear() { got.clear(); held.clear(); total = 0; },
    get size() { return got.size; },
    get bytes() { return total; },
  };
};

// The row fields a host's entry's pictures fill, as this chat shows a message's own; a gone one is an empty place.
export const rowPictures = (role, pics) => (role === 'user'
  ? { attachments: pics.map((p, i) => (p.dataUrl ? { name: `picture ${i + 1}`, kind: 'image', dataUrl: p.dataUrl } : { name: p.gone, kind: 'image', dataUrl: '', gone: true })) }
  : { results: pics.map((p, i) => (p.dataUrl ? { label: `picture ${i + 1}`, dataUrl: p.dataUrl } : { label: p.gone, dataUrl: '', gone: true })) });

// A guest's staged attachments as `POST /pair/chat` `images` ({type, data}), or `{ error }` naming why they cannot go.
export const outgoingPictures = (attachments = []) => {
  if (attachments.length > MAX_IMAGES) return { error: `Up to ${MAX_IMAGES} pictures go to the host's shared chat.` };
  const images = [];
  for (const a of attachments) {
    const name = a?.name || 'An attachment';
    const p = a?.kind === 'image' ? splitDataUrl(a.dataUrl) : null;
    if (!p) return { error: `${name} is not a picture, so it cannot go to the host's shared chat.` };
    if (!isChatImageType(p.mediaType)) return { error: `${name} is not a PNG, JPEG or WebP picture, so it cannot go to the host's shared chat.` };
    const bytes = base64ToBytes(p.data, MAX_BYTES);
    if (!bytes || !signatureOk(p.mediaType, bytes)) return { error: `${name} is over ${MAX_BYTES / 1048576} MB or unreadable, so it cannot go to the host's shared chat.` };
    if (!pictureOk(p.mediaType, bytes)) return { error: `${name} is over ${MAX_SIDE} px a side or ${Math.round(PAIR.caps.maxChatImagePixels / 1e6)} megapixels, or its size is unreadable, so it cannot go to the host's shared chat.` };
    images.push({ type: p.mediaType, data: p.data });
  }
  return { images };
};
