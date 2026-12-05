// The page scan's caps and frame merge; the scanner itself is content/pageKit/scan.js, whose
// kit holds the same MAX_SCAN_ELEMENTS and MAX_VIDEO_FRAMES.
// MAX_IMAGES caps what one page yields; BLOCKED_SCHEMES can never be injected into.
import { kitFiles } from '../pageKit/inject.js';
export const MAX_IMAGES = 1000;
// Elements whose computed styles are read (3 getComputedStyle each), and video frames encoded
// (each a canvas JPEG of up to 1920 px), per frame scanned.
export const MAX_SCAN_ELEMENTS = 10000;
export const MAX_VIDEO_FRAMES = 8;
export const BLOCKED_SCHEMES = Object.freeze(['chrome:', 'edge:', 'about:', 'chrome-extension:', 'view-source:']);

// All-frames results → one list, deduped by src (first frame wins), capped at `limit`.
export const mergeScanFrames = (results, limit = MAX_IMAGES) => {
  const out = [];
  const seen = new Set();
  for (const r of results || []) {
    for (const it of (r?.result || [])) {
      if (out.length >= limit) break;
      if (!seen.has(it.src)) { seen.add(it.src); out.push(it); }
    }
  }
  return out;
};

// The injected call: content/pageKit/scan.js, loaded with the kit (SCAN_FILES), does the work.
export const SCAN_FILES = kitFiles('scan');
export const scanPageForImages = async (limit) => {
  const kit = globalThis.__stencilPageKit;
  return kit && kit.scan ? kit.scan(limit) : [];
};
