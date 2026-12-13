// A user-named media URL fetched into a File: the Open-Image dialog's URL field through the fetch
// guard, and an image dragged from another page by a CORS fetch under the same deadline; each body
// is read through the size cap. Which URLs a drag carries is core/pointer/dragImageUrl.js.
import { guardedFetch } from './fetchGuard.js';
import { readBlobCapped } from './cappedBody.js';
import { withHostTwins, hostOf, fileNameForUrl } from '../core/pointer/dragImageUrl.js';

// Same-origin / data: / CORS-enabled; a canvas readback would taint without CORS.
// `init` reaches the fetch, so a caller's AbortSignal can stop the download.
export const fetchUrlToFile = async (url, init = {}) => {
  const resp = await guardedFetch(url, init);
  if (!resp.ok) throw new Error(`HTTP ${resp.status}`);
  const blob = await readBlobCapped(resp);
  // A data:/blob: URL names nothing: its last segment is the payload itself.
  const path = /^\s*(data|blob):/i.test(url) ? '' : url.split(/[?#]/)[0];
  const ext = (blob.type.split('/')[1] || path.split('.').pop() || 'png').slice(0, 5);
  const name = (path.split('/').pop() || 'image').replace(/\.[a-z0-9]+$/i, '') + '.' + ext;
  return new File([blob], name, { type: blob.type || 'image/png' });
};

// CORS-limited; the thrown messages are what the callers surface. `accept` bounds the
// MIME types (the chat also takes video).
export const fetchDraggedMediaFile = async (url, { accept = /^image\// } = {}) => {
  const resp = await guardedFetch(url, { mode: 'cors' }).catch(() => {
    throw new Error(`${hostOf(url)} refused the request (CORS or an unreachable host)`);
  });
  if (!resp.ok) throw new Error(`${hostOf(url)} answered HTTP ${resp.status}`);
  const blob = await readBlobCapped(resp);
  if (!accept.test(blob.type || '')) throw new Error(`that URL is ${blob.type || 'not an image'}`);
  return new File([blob], fileNameForUrl(url, blob.type), { type: blob.type });
};

// Tries the candidates in order and keeps the first that answers with an accepted type. A
// guess here is cheap to get wrong: an extensionless CDN url and a page link look alike.
export const fetchFirstDraggedMediaFile = async (urls, opts = {}) => {
  const list = (Array.isArray(urls) ? urls : [urls]).filter(Boolean);
  if (!list.length) throw new Error('no image URL in that drag');
  const walk = [...new Set(withHostTwins(list))];
  let firstErr = null;
  for (const url of walk) {
    try { return await fetchDraggedMediaFile(url, opts); }
    catch (err) { firstErr = firstErr || err; }
  }
// Every candidate was tried, so the count separates "this host blocks downloads" from
// "the app picked the wrong url".
  const tried = walk.length > 1 ? `all ${walk.length} URLs in that drag` : 'the only URL in that drag';
  throw new Error(`${tried} failed; ${firstErr.message}`);
};
