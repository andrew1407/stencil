// The page scanner (lib/image/scan.js scanPageForImages runs it): every image, background, video
// and icon a frame shows, as ScanEntry rows deduped by src. Loaded after kit.js; classic script.
pageKitScan: {
  const K = globalThis.__stencilPageKit;
  if (!K) break pageKitScan;
  const { absUrl: abs, cssImageUrls, srcsetUrls } = K;
  // One getComputedStyle per (element, pseudo); mask/-webkit-mask are engine-dependent.
  const CSS_IMG_PROPS = ['backgroundImage', 'content', 'borderImageSource', 'listStyleImage', 'maskImage', 'webkitMaskImage', 'cursor', 'shapeOutside'];
  const PSEUDOS = [null, '::before', '::after'];
  // A prefetch <link> has no `as`, so its href must look like an image.
  const IMG_EXT = /\.(png|jpe?g|gif|webp|avif|bmp|ico|cur|svg|tiff?)(?:[?#]|$)/i;
  // A manifest is a few KiB: 1 MiB bounds what the page can make this read.
  const MAX_MANIFEST_BYTES = 1 << 20;

  // Page-supplied href fetched with the page's cookies, so same-origin ONLY — strictly tighter
  // than lib/connection/urlGuard.js, which page code cannot import.
  const manifestIcons = async () => {
    const link = document.querySelector('link[rel~="manifest"]');
    if (!link) return [];
    try {
      const manifestUrl = abs(link.getAttribute('href'));
      if (new URL(manifestUrl).origin !== location.origin) return [];
      const resp = await fetch(manifestUrl, { credentials: 'include' });
      if (Number(resp.headers.get('content-length') || 0) > MAX_MANIFEST_BYTES) return [];
      const reader = resp.body.getReader();
      const parts = [];
      for (let size = 0; ;) {
        const { done, value } = await reader.read();
        if (done) break;
        size += value.byteLength;
        if (size > MAX_MANIFEST_BYTES) { await reader.cancel(); return []; }
        parts.push(value);
      }
      const manifest = JSON.parse(await new Blob(parts).text());
      return (Array.isArray(manifest.icons) ? manifest.icons : [])
        .filter((ic) => ic && ic.src)
        .map((ic) => ({ src: abs(new URL(ic.src, manifestUrl).href), purpose: ic.purpose || 'app icon' }));
    } catch { return []; /* no manifest / blocked / bad JSON */ }
  };

  // Open shadow roots hold images the document's own queries never reach; a closed one stays unseen.
  const deepQuery = () => {
    const roots = [document];
    for (let i = 0; i < roots.length && roots.length < 500; i++)
      for (const el of roots[i].querySelectorAll('*')) if (el.shadowRoot) roots.push(el.shadowRoot);
    return (sel) => roots.flatMap((r) => [...r.querySelectorAll(sel)]);
  };

  const scanElements = (qsa, push) => {
    qsa('img').forEach(img =>
      push(img.currentSrc || img.src, 'img', img.naturalWidth, img.naturalHeight, img.alt));
    // The responsive candidates the browser did not pick — often another format.
    qsa('img[srcset], source[srcset]').forEach(el =>
      srcsetUrls(el.getAttribute('srcset')).forEach(u => push(u, 'img', 0, 0, '')));
    qsa('image, feImage').forEach(im =>
      push(im.getAttribute('href') || im.getAttribute('xlink:href'), 'img', 0, 0, ''));
    qsa('input[type="image"]').forEach(el =>
      push(el.currentSrc || el.getAttribute('src'), 'img', el.naturalWidth || 0, el.naturalHeight || 0, el.alt || ''));
  };

  // meta:true = page furniture, gated by the "Icons & metadata" toggle, not "Images".
  const scanMeta = (push) => {
    document.querySelectorAll('link[rel~="icon"], link[rel="apple-touch-icon"], link[rel="apple-touch-icon-precomposed"], link[rel="mask-icon"], link[rel="preload"][as="image"], link[rel="prefetch"]').forEach(link => {
      const rel = (link.getAttribute('rel') || '').toLowerCase();
      const href = link.getAttribute('href') || '';
      if (href && (!rel.includes('prefetch') || IMG_EXT.test(href))) push(href, 'img', 0, 0, 'icon', { meta: true });
      srcsetUrls(link.getAttribute('imagesrcset')).forEach(u => push(u, 'img', 0, 0, 'icon', { meta: true }));
    });
    document.querySelectorAll('meta[property="og:image"], meta[property="og:image:url"], meta[property="og:image:secure_url"], meta[name="twitter:image"], meta[name="twitter:image:src"], meta[itemprop="image"]').forEach(meta =>
      push(meta.getAttribute('content'), 'img', 0, 0, 'preview', { meta: true }));
  };

  // A video lists with its current frame (the still) and its media URL; a cross-origin
  // video taints the canvas, so the frame may be null and the poster stands in.
  const scanVideos = (qsa, push, out) => {
    let framesTaken = 0;
    qsa('video').forEach(v => {
      const w = v.videoWidth, h = v.videoHeight;
      let frame = null;
      // Paused at time 0 the element shows its poster while drawImage grabs frame 0 (commonly black).
      if (w && h && v.readyState >= 2 && !(v.paused && !v.currentTime) && framesTaken < K.MAX_VIDEO_FRAMES) {
        framesTaken += 1;
        try { frame = K.drawFrame(v); } catch { frame = null; }
      }
      // A page-created blob: URL is unreachable from another context.
      const raw = v.currentSrc || v.src || '';
      const videoUrl = (raw.startsWith('http:') || raw.startsWith('https:')) ? abs(raw) : '';
      // `__stencilPoster` is the probe's snapshot: some players strip the attribute on playback.
      const rawPoster = v.poster || v.__stencilPoster || '';
      const poster = rawPoster ? abs(rawPoster) : '';
      if (poster) {
        // The poster is often also a plain <img> scanned earlier — tag that row, don't duplicate.
        const existing = out.find(it => it.src === poster);
        if (existing) existing.poster = true;
        else push(poster, 'img', 0, 0, v.getAttribute('aria-label') || 'video poster', { poster: true });
      }
      // The poster must not double as the video's src/key: the two would collide and one drop.
      push(frame || '', 'video', w, h, v.getAttribute('aria-label') || 'video', { videoUrl, hasFrame: !!frame, posterUrl: poster });
    });
  };

  const scanStyles = (qsa, push, out, limit) => {
    let visited = 0;
    for (const el of qsa('*')) {
      if (out.length >= limit || visited++ >= K.MAX_SCAN_ELEMENTS) break;
      for (const pseudo of PSEUDOS) {
        let cs;
        try { cs = getComputedStyle(el, pseudo); } catch { continue; }
        for (const prop of CSS_IMG_PROPS) {
          for (const u of cssImageUrls(cs[prop])) push(u, 'bg', 0, 0, '');
        }
      }
    }
  };

  K.scan = async (limit) => {
    const out = [];
    const seen = new Set();
    // A frameless, posterless video still lists, keyed on its media URL.
    const push = (raw, kind, w, h, alt, extra = {}) => {
      if (out.length >= limit) return;
      const src = abs(raw);
      const key = src || extra.videoUrl || '';
      if (!key || seen.has(key)) return;
      seen.add(key);
      out.push({ src, kind, w: w || 0, h: h || 0, alt: alt || '', ...extra });
    };
    const qsa = deepQuery();
    // Started before the DOM walk so the fetch overlaps it; awaited at the end.
    const icons = manifestIcons();
    scanElements(qsa, push);
    scanMeta(push);
    scanVideos(qsa, push, out);
    scanStyles(qsa, push, out, limit);
    for (const ic of await icons) {
      if (out.length >= limit) break;
      push(ic.src, 'img', 0, 0, ic.purpose, { meta: true });
    }
    return out;
  };
}
