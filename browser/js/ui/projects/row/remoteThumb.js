// A server project's thumbnail bytes, one fetch per version shared by the list's many re-renders (search
// keystrokes, live events, peer pings). Bounded: LRU at a cap, a failed fetch is not remembered, and a server
// that went away takes its entries with it. Twin: ProjectsDialog::remoteThumbs_.
export const REMOTE_THUMB_CAP = 256;
const cache = new Map();   // `serverUrl|id|version` → Promise<Blob|null>, oldest first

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
  for (const k of cache.keys()) if (k.startsWith(`${id}|`)) cache.delete(k);
  p = fetchThumb(conn, meta, () => { if (cache.get(key) === p) cache.delete(key); return null; });
  cache.set(key, p);
  while (cache.size > REMOTE_THUMB_CAP) cache.delete(cache.keys().next().value);
  return p;
};

// Drops every server's entries but those `keep(serverUrl)` answers for (the still-connected ones).
export const forgetRemoteThumbs = (keep = () => false) => {
  for (const k of cache.keys()) if (!keep(k.slice(0, k.indexOf('|')))) cache.delete(k);
};

export const remoteThumbCount = () => cache.size;
