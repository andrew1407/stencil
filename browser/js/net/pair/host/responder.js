// The host's answer to a guest's tunnelled request: the server's route subset over the shared
// set (contracts/pair/pair-contract.md §6), shaped as server/internal/protocol answers it.
// Desktop twin: desktop/src/net/pair/host/PairResponder.cpp; corpus common/fixtures/pair/routes.json.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import MEDIA from '../../../../../common/config/mediaTypes.json' with { type: 'json' };
import { isFileKind, isFilestoreOnlyKind, isRecordSide } from './store.js';
import { parseJsonObject } from '../frames.js';
import { charCount } from '../deviceName.js';
import { chatImagesOf, isChatImageId } from '../chat.js';
import { randomHex } from '../../../core/randomId.js';

const utf8 = new TextEncoder();

// A Map: an ext is a peer's word, and `__proto__` must name no type.
const SERVED = new Map([['json', 'application/json'],
  ...MEDIA.surfaces.server.image.map((ext) => [ext, MEDIA.mimeOverrides[ext] || `image/${ext}`])]);
export const contentTypeForExt = (ext) => SERVED.get(String(ext || '').toLowerCase().replace(/^\./, '')) || 'application/octet-stream';

const json = (status, obj, headers = {}) => ({
  status, headers: { 'content-type': 'application/json', ...headers }, body: utf8.encode(JSON.stringify(obj)),
});
const err = (status, code, message) => json(status, { code, message });
const empty = (status, headers = {}) => ({ status, headers, body: new Uint8Array(0) });
const NOT_FOUND = () => err(404, 'notFound', 'not found');
// A guests' cap passed: the server's own answer when its storage quota is spent.
const FULL = () => err(507, 'internal', 'the host\'s pairing storage is full');
const BAD_FIELDS = () => err(400, 'badRequest', 'a field has the wrong type, or the record is over caps.maxRecordBytes');
const BAD_JSON = () => err(400, 'badRequest', 'invalid JSON body');
// The server's own refusals: a create names no picture (service.ErrImageRequired), and a path's `%`
// is no escape, which net/http answers 400 before any route.
const BAD_ESCAPE = () => err(400, 'badRequest', 'a % in the path is not followed by two hex digits');
const MALFORMED_ESCAPE = /%(?![0-9a-fA-F]{2})/;

export const randomToken = () => PAIR.token.prefix + randomHex(PAIR.token.randomBytes);

// Whether `tokens` holds `t`, every one compared in full as the secret is: no early exit on a differing byte.
const holdsToken = (tokens, t) => {
  let hit = false;
  for (const h of tokens) {
    let diff = h.length ^ t.length;
    for (let i = 0; i < h.length; i++) diff |= h.charCodeAt(i) ^ t.charCodeAt(i);
    hit = diff === 0 || hit;
  }
  return hit;
};

const etagMatches = (header, etag) => header.split(',')
  .some((t) => { const s = t.trim().replace(/^W\//, ''); return s === etag || s === '*'; });

// The server's filestore word (server/internal/filestore/path.go), folded as it folds one.
const EXT = /^[0-9a-z]{1,8}$/;

const side = (q, name, max) => {
  const raw = q.get(name);
  if (raw == null || raw === '') return 0;
  if (!/^-?\d+$/.test(raw)) throw new Error(`${name} must be an integer`);
  if (!isRecordSide(Number(raw), max)) throw new Error(`${name} must be within 0..${max}`);
  return Number(raw);
};

// §4: a body that is not a JSON object, or is past `caps.maxJsonDepth` or `caps.maxJsonValues`, is null — answered BAD_JSON.
const parseBody = (req, caps) => parseJsonObject(req.body, caps);

// Segments of the path, each percent-decoded once; a decoded '/' or '..' never names a route.
const segments = (path) => {
  try {
    const parts = path.split('/').slice(1).map(decodeURIComponent);
    return parts.some((p) => p.includes('/') || p === '..' || p === '.') ? null : parts;
  } catch { return null; }
};

// A message to the host's shared chat (§6c): `chat.post(guest, text, images)` while `chat.shared()`, else 409;
// 429 while `caps.maxChatPending` messages wait, or `caps.maxChatPendingPerGuest` of this guest's. `images` arrive decoded.
const chatRoute = (guest, req, chat, caps) => {
  if (!chat?.shared?.()) return err(409, 'chatOff', 'the host is not sharing its chat');
  // Busy goes first: a message the host cannot take is never parsed, nor its pictures decoded.
  const busy = (chat.waiting?.() ?? 0) >= caps.maxChatPending || (chat.waitingOf?.(guest) ?? 0) >= caps.maxChatPendingPerGuest;
  if (busy) return err(429, 'rateLimited', 'the host is still answering earlier messages');
  const body = parseBody(req, caps);
  if (!body) return BAD_JSON();
  const text = typeof body.text === 'string' ? body.text.replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, '') : null;
  const images = chatImagesOf(body.images, caps);
  if (text === null || charCount(text) > caps.maxChatChars || (!text && !images?.length)) return err(400, 'badRequest', 'a message is up to caps.maxChatChars characters, empty only with a picture');
  if (!images) return err(400, 'badRequest', 'a picture is a PNG, JPEG or WebP in base64, within caps.maxChatImages, caps.maxChatImageBytes and its side and pixel caps');
  chat.post(guest, text, images);
  return json(202, {});
};

// One of the shared chat's pictures (§6c), by the id the host named; 404 for any other, or while it does not share.
const chatImageRoute = (id, chat) => {
  const pic = isChatImageId(id) && chat?.shared?.() ? chat.image?.(id) : null;
  return pic ? { status: 200, headers: { 'content-type': pic.type, 'x-content-type-options': 'nosniff' }, body: pic.bytes } : NOT_FOUND();
};

// What a `view` guest may ask (§6b): a read, its token, a message to the shared chat, the path's segments
// decoded as the route reads them. The host keeps no body of anything else it sends (§4).
export const viewerMay = ({ method, path }) => {
  if (method === 'GET') return true;
  const parts = method === 'POST' ? segments(path) : null;
  return !!parts && parts.length === 2 && ((parts[0] === 'auth' && parts[1] === 'token') || (parts[0] === 'pair' && parts[1] === 'chat'));
};

// `guest.tokens` holds the tokens this link minted; a write by any guest but the host's `own` is
// charged to the guests' caps. `removed(id, kind)` hears a guest delete a file the host held, which no
// event tells (§6). Answers { status, headers, body: Uint8Array }.
export const respond = async (store, guest, req, chat = null, { removed } = {}) => {
  const { method } = req;
  if (MALFORMED_ESCAPE.test(req.path)) return BAD_ESCAPE();
  const parts = segments(req.path);
  if (!parts) return NOT_FOUND();
  if (method === 'POST' && parts.length === 2 && parts[0] === 'auth' && parts[1] === 'token') {
    const token = randomToken();
    guest.tokens.add(token);
    // A newer mint retires the oldest past `token.maxPerLink`.
    while (guest.tokens.size > PAIR.token.maxPerLink) guest.tokens.delete(guest.tokens.values().next().value);
    return json(200, { token, expiresAt: 0 });
  }
  const bearer = /^Bearer (.+)$/.exec(req.headers.authorization || '');
  if (!bearer || !holdsToken(guest.tokens, bearer[1])) return err(401, 'unauthorized', 'missing or invalid token');
  // §6c: the shared chat takes a viewer's question too (§6b's one write).
  if (method === 'POST' && parts.length === 2 && parts[0] === 'pair' && parts[1] === 'chat') return chatRoute(guest, req, chat, store.caps);
  if (method === 'GET' && parts.length === 4 && parts[0] === 'pair' && parts[1] === 'chat' && parts[2] === 'images') return chatImageRoute(parts[3], chat);
  // §6b: a viewer reads; any other request is refused before its route and before any charge.
  if (guest.access === 'view' && !guest.own && method !== 'GET') return err(403, 'forbidden', 'this guest may view, not edit');
  if (parts[0] === 'llm' && parts.length === 2) {
    if (method === 'GET' && parts[1] === 'info') return json(200, { enabled: false });
    if (method === 'POST' && parts[1] === 'chat') return err(503, 'llmDisabled', 'a paired host proxies no assistant');
    return NOT_FOUND();
  }
  if (parts[0] !== 'projects') return NOT_FOUND();
  const by = { guest: !guest.own, removed };
  if (parts.length === 1) return projectsRoute(store, method, req, by);
  const id = parts[1];
  if (parts.length === 2) return projectRoute(store, method, id, req, by);
  if (parts.length === 4 && parts[2] === 'files') return fileRoute(store, method, id, parts[3], req, by);
  return NOT_FOUND();
};

const projectsRoute = (store, method, req, by) => {
  if (method === 'GET') return json(200, { projects: store.list() });
  if (method !== 'POST') return NOT_FOUND();
  const body = parseBody(req, store.caps);
  if (!body) return BAD_JSON();
  const r = store.create(body, by);
  if (r.error === 'bad') return BAD_FIELDS();
  return r.error ? FULL() : json(201, r.record);
};

const projectRoute = (store, method, id, req, by) => {
  if (method === 'GET') {
    const record = store.project(id);
    if (!record) return NOT_FOUND();
    const etag = `"v${record.version}"`;
    if (req.headers['if-none-match'] && etagMatches(req.headers['if-none-match'], etag)) return empty(304, { etag });
    const full = store.get(id);
    const out = { project: full.project };
    if (full.layout != null) out.layout = full.layout;
    return json(200, out, { etag });
  }
  if (method === 'DELETE') return store.has(id) ? err(403, 'forbidden', 'a paired guest cannot delete the host\'s project') : NOT_FOUND();
  if (method !== 'PUT') return NOT_FOUND();
  const body = parseBody(req, store.caps);
  if (!body) return BAD_JSON();
  const r = store.update(id, body, by);
  if (r.error === 'notFound') return NOT_FOUND();
  if (r.error === 'conflict') return err(409, 'conflict', 'stale version');
  if (r.error === 'full') return FULL();
  if (r.error === 'bad') return BAD_FIELDS();
  return json(200, r.record);
};

const fileRoute = async (store, method, id, kind, req, by) => {
  if (!['GET', 'POST', 'DELETE'].includes(method)) return NOT_FOUND();
  if (!isFileKind(kind)) return err(400, 'badRequest', 'unknown file kind');
  if (method === 'GET') {
    const r = store.getFile(id, kind);
    if (r.error) return NOT_FOUND();
    return { status: 200, headers: { 'content-type': contentTypeForExt(r.file.ext), 'x-content-type-options': 'nosniff' }, body: r.file.bytes };
  }
  if (method === 'DELETE') {
    if (!isFilestoreOnlyKind(kind)) return err(400, 'badRequest', `${kind} goes with the project`);
    if (by.guest && kind === 'video' && store.has(id)) return err(403, 'forbidden', 'only the host removes a project\'s video');
    const held = !store.getFile(id, kind).error;
    if (store.deleteFile(id, kind).error) return NOT_FOUND();
    if (held && by.guest) by.removed?.(id, kind);
    return empty(204);
  }
  // A guest gives a project its first stored picture (a create may claim hasImage before its upload)
  // and its first video; replacing a stored one is the host's alone.
  if (by.guest && (kind === 'original' || kind === 'video') && !store.getFile(id, kind).error) {
    return err(403, 'forbidden', `only the host replaces a project's ${kind === 'video' ? 'video' : 'image'}`);
  }
  const q = new URLSearchParams(req.query);
  let w, h;
  try {
    w = side(q, 'w', store.caps.maxRecordSide);
    h = side(q, 'h', store.caps.maxRecordSide);
  } catch (e) { return err(400, 'badRequest', e.message); }
  const ext = (q.get('ext') || 'png').trim().toLowerCase().replace(/^\./, '');
  if (!EXT.test(ext)) return err(400, 'badRequest', 'an ext is 1–8 of 0-9 a-z');
  const r = await store.putFile(id, kind, req.body, { ext, w, h, ...by });
  if (r.error === 'full') return FULL();
  if (r.error === 'forbidden') return err(403, 'forbidden', 'only the host replaces a project\'s image');
  return r.error ? NOT_FOUND() : json(201, r.written);
};
