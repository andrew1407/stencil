// A server project's thumbnail bytes, one fetch per version shared by the list's many re-renders (search
// keystrokes, live events, peer pings). Bounded: LRU at a cap, a failed fetch is not remembered, and a server
// that went away takes its entries with it. Twin: ProjectsDialog::remoteThumbs_.
export const REMOTE_THUMB_CAP = 256;
// What the kept blobs may hold together: an entry is a whole stored file, as large as the body cap lets through.
export const REMOTE_THUMB_BYTES = 256 * 1024 * 1024;
const cache = new Map();   // `serverUrl|id|version` → Promise<Blob|null>, oldest first
const sizes = new Map();   // key → its settled blob's bytes
let held = 0;

const drop = (key) => {
  cache.delete(key);
  held -= sizes.get(key) ?? 0;
  sizes.delete(key);
};
// Oldest first, until the count and the bytes fit; `keep` (the entry just used) stays.
const trim = (keep) => {
  for (const k of cache.keys()) {
    if (cache.size <= REMOTE_THUMB_CAP && held <= REMOTE_THUMB_BYTES) return;
    if (k !== keep) drop(k);
  }
};

const fetchThumb = (conn, meta, forget) => {
  // Only files the record says exist, preferring the edited `result`. With neither, this
  // resolves null and makes NO request — no 404 spam for files the server hasn't got.
  const hasOriginal = !!meta.hasImage;
  const original = () => conn.fetchFile(meta.id, 'original');
  if (meta.hasResult) return conn.fetchFile(meta.id, 'result').catch(() => (hasOriginal ? original() : forget())).catch(forget);
  if (hasOriginal) return original().catch(forget);
  return Promise.resolve(null);
};

export const remoteThumbBlob = (conn, meta) => {
  const id = `${meta.serverUrl}|${meta.id}`;
  const key = `${id}|${meta.version ?? ''}`;
  let p = cache.get(key);
  if (p) {
    cache.delete(key);
    cache.set(key, p);
    return p;
  }
  // One blob per project: a newer version drops the stale one.
  for (const k of cache.keys()) if (k.startsWith(`${id}|`)) drop(k);
  p = fetchThumb(conn, meta, () => { if (cache.get(key) === p) drop(key); return null; });
  cache.set(key, p);
  trim(key);
  p.then((blob) => {
    if (cache.get(key) !== p || !(blob?.size > 0)) return;
    sizes.set(key, blob.size);
    held += blob.size;
    trim(key);
  });
  return p;
};

// Drops every server's entries but those `keep(serverUrl)` answers for (the still-connected ones).
export const forgetRemoteThumbs = (keep = () => false) => {
  for (const k of cache.keys()) if (!keep(k.slice(0, k.indexOf('|')))) drop(k);
};

export const remoteThumbCount = () => cache.size;
export const remoteThumbBytes = () => held;
