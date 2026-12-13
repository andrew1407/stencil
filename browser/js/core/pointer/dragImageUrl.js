// An <img> dragged from another site lands as a URL in text/uri-list, text/html or
// text/plain, never as a File; `read(type)` returns the drag's string for that MIME.
// '//host' is fixable (https); a root-relative '/path' has an unknowable origin and is refused.
const absolutize = (url) => {
  const u = String(url || '').trim();
  if (!u) return '';
  if (/^(https?:|data:|blob:)/i.test(u)) return u;
  if (u.startsWith('//')) return 'https:' + u;
  return '';
};

// A drag's text/html is SERIALISED markup, so its src arrives escaped ('?a=1&amp;b=2').
const HTML_ENTITIES = Object.freeze({ amp: '&', lt: '<', gt: '>', quot: '"', apos: "'", '#39': "'" });
const unescapeHtml = (s) => String(s).replace(/&(amp|lt|gt|quot|apos|#39);/g, (_, e) => HTML_ENTITIES[e]);

// Only breaks the tie below — a false negative just falls back to source order.
const IMAGE_URL = /\.(png|jpe?g|gif|webp|avif|bmp|ico|tiff?|svg)(?:[?#]|$)/i;
export const looksLikeImageUrl = (u) =>
  IMAGE_URL.test(String(u || '')) || /^(data:image\/|blob:)/i.test(String(u || ''));

// github.com answers its own /raw/ and /blob/ paths with a redirect whose
// Access-Control-Allow-Origin is empty, so the CDN target has to be named outright.
const HOST_TWINS = Object.freeze([
  Object.freeze({
    from: /^https:\/\/github\.com\/([^/?#]+\/[^/?#]+)\/(?:raw|blob)\/(.+)$/i,
    to: (m) => `https://raw.githubusercontent.com/${m[1]}/${m[2]}`,
  }),
]);

// Each twin is spliced in right AFTER the url it came from, so the original is still tried
// first and a wrong guess costs nothing.
export const withHostTwins = (urls) => urls.flatMap((u) => {
  const twins = [];
  for (const rule of HOST_TWINS) {
    const m = rule.from.exec(u);
    const twin = m ? rule.to(m) : '';
    if (twin && twin !== u) twins.push(twin);
  }
  return [u, ...twins];
});

export const hostOf = (url) => { try { return new URL(String(url)).host; } catch { return String(url); } };

export const extractDraggedImageUrls = (read) => {
  const get = (t) => { try { return read(t) || ''; } catch { return ''; } };

// '#'-prefixed lines are comments.
  const uriList = get('text/uri-list');
  const fromList = absolutize(
    uriList.split('\n').map((s) => s.trim()).find((s) => s && !s.startsWith('#')));
  const m = get('text/html').match(/<img[^>]+src\s*=\s*["']([^"']+)["']/i);
  const fromHtml = m ? absolutize(unescapeHtml(m[1])) : '';
// Only when it is itself an http(s) URL.
  const text = get('text/plain').trim();
  const fromText = /^https?:\/\//i.test(text) ? text : '';
// Firefox-shaped sources carry "URL\ntitle" and nothing else.
  const fromMoz = absolutize(get('text/x-moz-url').split('\n')[0].trim());

// Whichever NAMES an image wins (a gallery's uri-list holds the full size, its <img> the
// thumbnail); then the <img> src, which is an image even when its url spells no extension.
  const candidates = [fromList, fromHtml, fromText, fromMoz].filter(Boolean);
  const named = candidates.filter(looksLikeImageUrl);
  return [...new Set(withHostTwins([...named, ...(fromHtml ? [fromHtml] : []), ...candidates]))];
};

// The first candidate, for callers that only need to know a drag carries one.
export const extractDraggedImageUrl = (read) => extractDraggedImageUrls(read)[0] || '';

// data:/blob: URLs have no name (their last segment is the whole payload), so those get a
// plain name with the MIME's extension.
export const fileNameForUrl = (url, mime = '') => {
  const u = String(url || '');
  const ext = (mime.split('/')[1] || '').split(';')[0].replace('jpeg', 'jpg');
  const fallback = `image${ext ? `.${ext}` : ''}`;
  if (/^(data|blob):/i.test(u)) return fallback;
  const raw = (u.split('/').pop() || '').split(/[?#]/)[0] || '';
  let last = raw;
  try { last = decodeURIComponent(raw); } catch { /* a stray `%` ('50%off.png'): the name as spelled */ }
  // An encoded separator ('..%2F..%2Fx') decodes into a path: the name is its last component, never dots alone.
  last = last.split(/[\\/]/).pop().replace(/^\.+$/, '');
// An extensionless segment with a known MIME is an endpoint name, not a filename; without
// a MIME the segment is still the only name there is.
  return last && last.length <= 80 && (last.includes('.') || !ext) ? last : fallback;
};

// Reads the items SYNCHRONOUSLY (clipboardData invalidates after an await), falling back
// to `.files`. DOM-free.
export const mediaFilesFromData = (dt) => {
  const isMedia = (type) => /^(image|video)\//.test(type || '');
  const out = [];
  if (!dt) return out;
  if (dt.items) {
    for (const item of dt.items) {
      if (item.kind === 'file' && isMedia(item.type)) {
        const f = item.getAsFile && item.getAsFile();
        if (f) out.push(f);
      }
    }
  }
  if (!out.length && dt.files) {
    for (const f of dt.files) if (isMedia(f.type)) out.push(f);
  }
  return out;
};
