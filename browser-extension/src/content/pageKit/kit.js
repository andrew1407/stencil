// The page kit: the code every injected page script shares, loaded ahead of its entry
// (`files: [kit, entry]`, lib/pageKit/inject.js) into the ISOLATED world, whose globals the page
// cannot see. Each load redefines it, so a reloaded extension never runs a stale copy. The URL
// helpers are pinned to lib/image/pageImages.js and lib/highlight/filters.js. Classic script.
pageKit: {
  // Every url() in a CSS value with a non-empty body, untrimmed.
  const extractCssUrls = (bg) => {
    const out = [];
    if (!bg || bg === 'none') return out;
    const re = /url\((['"]?)(.*?)\1\)/g;
    let m;
    while ((m = re.exec(bg))) if (m[2]) out.push(m[2]);
    return out;
  };
  const cssImageUrls = (cssValue) => {
    const s = String(cssValue || '');
    if (!s.includes('url(')) return [];
    const re = /url\((['"]?)(.*?)\1\)/g;
    const out = [];
    let m;
    while ((m = re.exec(s))) {
      const u = (m[2] || '').trim();
      if (!u || u.startsWith('#')) continue;
      out.push(u);
    }
    return out;
  };
  const srcsetUrls = (srcset) => {
    const s = String(srcset || '').trim();
    if (!s) return [];
    const out = [];
    for (const cand of s.split(',')) {
      const url = cand.trim().split(/\s+/)[0];
      if (url) out.push(url);
    }
    return out;
  };
  const absUrl = (raw) => { if (!raw) return ''; try { return new URL(raw, location.href).href; } catch { return ''; } };

  // A frame's data URL rides in the editor launch URL: past 1920 px a side it overflows Chrome's limit.
  const FRAME_MAX_SIDE = 1920;
  const FRAME_JPEG_QUALITY = 0.92;
  // Throws on a tainted canvas; each caller has its own fallback.
  const drawFrame = (video, maxSide = FRAME_MAX_SIDE) => {
    const s = Math.min(1, maxSide / Math.max(video.videoWidth, video.videoHeight));
    const w = Math.max(1, Math.round(video.videoWidth * s)), h = Math.max(1, Math.round(video.videoHeight * s));
    const c = document.createElement('canvas');
    c.width = w; c.height = h;
    c.getContext('2d').drawImage(video, 0, 0, w, h);
    return c.toDataURL('image/jpeg', FRAME_JPEG_QUALITY);
  };

  // lib/image/scan.js MAX_SCAN_ELEMENTS and MAX_VIDEO_FRAMES: style reads and frames encoded per frame scanned.
  const MAX_SCAN_ELEMENTS = 10000;
  const MAX_VIDEO_FRAMES = 8;

  const kit = {
    extractCssUrls, cssImageUrls, srcsetUrls, absUrl, drawFrame,
    FRAME_MAX_SIDE, FRAME_JPEG_QUALITY, MAX_SCAN_ELEMENTS, MAX_VIDEO_FRAMES,
  };
  Object.defineProperty(globalThis, '__stencilPageKit', { value: kit, configurable: true, enumerable: false, writable: false });
}
