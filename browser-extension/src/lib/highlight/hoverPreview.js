// The rows' shared magnifier card: debounced, token-guarded against a slow fetch, and
// memoising thumbnail-sized sources so they never flash an empty card twice. It comes and goes
// as a tip does, in whatever motion mode is on, and Alt held doubles it (browser projectThumbZoom.js).
import {
  surfaceOut, settleSurface, centerOf, motionMode, tipIn, tipFallbackOut,
  TIP_DUST_IN_MS, TIP_DUST_OUT_MS, TIP_SHRINK_MS,
} from '../motion.js';

const GAP = 12;
export const PREVIEW_XL_CLASS = 'preview-xl';
const SHRINK_HOLD_MS = TIP_SHRINK_MS + 20;   // Transition shrinks the card itself, so it stays until the shrink has run
// Sources a panel memoises: each byte entry is a whole image as a data URL, and a side or
// DevTools panel lives as long as its window, so the oldest is dropped past this many.
export const PREVIEW_MEMO_LIMIT = 32;

class BoundedMap extends Map {
  constructor(limit) { super(); this.limit = limit; }
  set(key, value) {
    this.delete(key);
    super.set(key, value);
    for (const oldest of this.keys()) { if (this.size <= this.limit) break; this.delete(oldest); }
    return this;
  }
}

// Right of the row, flipping left / clamping up on overflow.
export const previewPosition = ({ anchor, size, viewport }) => {
  let left = anchor.right + GAP;
  if (left + size.width > viewport.width) left = Math.max(GAP, anchor.left - size.width - GAP);
  let top = anchor.top;
  if (top + size.height > viewport.height) top = Math.max(GAP, viewport.height - size.height - GAP);
  return { left, top };
};

// Unmeasured images (w/h = 0) still get a preview.
export const previewWorthwhile = (image, thumbPx) =>
  !(image.w > 0 && image.h > 0 && image.w <= thumbPx && image.h <= thumbPx);

// The card beside the row `el` (previewPosition), its unmeasured size taken as 270px.
const placeCard = (card, el, win) => {
  const p = previewPosition({
    anchor: el.getBoundingClientRect(),
    size: { width: card.offsetWidth || 270, height: card.offsetHeight || 270 },
    viewport: { width: win.innerWidth, height: win.innerHeight },
  });
  card.style.left = `${p.left}px`;
  card.style.top = `${p.top}px`;
};

// A source as a data URL: as it is when already one, else fetched once and memoised in `cache`.
const srcResolver = (cache, fetchDataUrl) => async (src, pageUrl) => {
  if (src.startsWith('data:')) return src;
  if (cache.has(src)) return cache.get(src);
  const dataUrl = await fetchDataUrl(src, pageUrl);
  cache.set(src, dataUrl);
  return dataUrl;
};

// Alt held on `win`: `onChange(on)` on each press and release, and off when focus leaves (its keyup is lost then).
export const watchAlt = (win, onChange) => {
  let on = false;
  const set = (next) => { if (on !== next) { on = next; onChange(next); } };
  const handlers = {
    keydown: (e) => { if (e.key === 'Alt' && !e.repeat) set(true); },
    keyup: (e) => { if (e.key === 'Alt') set(false); },
    blur: () => set(false),
  };
  for (const [type, fn] of Object.entries(handlers)) win.addEventListener?.(type, fn);
  return {
    get on() { return on; },
    seed: (held) => { on = !!held; },
    dispose: () => { for (const [type, fn] of Object.entries(handlers)) win.removeEventListener?.(type, fn); },
  };
};

// The card's exit from `point` in whatever motion mode is on; true when one played. Transition shrinks the card
// itself, so `hidden` is set only once the shrink has run (`hold` takes the timer).
const leaveCard = (el, point, hold) => {
  const played = !el.hidden && !!point &&
    (surfaceOut(el, point, { ms: TIP_DUST_OUT_MS }) || tipFallbackOut(el, point));
  if (!played) settleSurface(el);
  if (played && motionMode() === 'transition') hold(setTimeout(() => { el.hidden = true; }, SHRINK_HOLD_MS));
  else el.hidden = true;
};

// `fetchDataUrl` is the host-permission fetch: a bare <img src> cannot load a
// hotlink-protected source.
export const createHoverPreview = ({
  previewEl, previewImg, thumbPx, fetchDataUrl, getSrc,
  getPageUrl = () => '', win = window, debounceMs = 100, memoLimit = PREVIEW_MEMO_LIMIT,
}) => {
  const cache = new BoundedMap(memoLimit);   // source → data URL; the row thumbnails' recovery path reuses it
  const tiny = new BoundedMap(memoLimit);    // sources whose bytes measured no bigger than the row thumbnail
  let srcKey = '';
  let showTimer = null;
  let anchor = null;
  let token = 0;             // drops a stale async fetch when the pointer moves on
  let dustPoint = null;      // the row's own centre — the card's dust origin/destination
  let hideTimer = null;

  const schedule = (fn) => {
    clearTimeout(showTimer);
    showTimer = setTimeout(fn, debounceMs);
  };

  const position = (el) => placeCard(previewEl, el, win);
  const resolveSrc = srcResolver(cache, fetchDataUrl);

  // The cloud is photographed while the card is still the box on screen, not after.
  const dustHide = () => {
    clearTimeout(hideTimer);
    leaveCard(previewEl, dustPoint, (t) => { hideTimer = t; });
    dustPoint = null;
  };

  // Returns whether this was a fresh show — the only edge that flies.
  const revealAt = (el) => {
    clearTimeout(hideTimer);
    const wasHidden = previewEl.hidden || !dustPoint;
    previewEl.classList?.toggle(PREVIEW_XL_CLASS, alt.on);
    dustPoint = centerOf(el);
    previewEl.hidden = false;
    position(el);
    return wasHidden;
  };
  const dustIn = () => {
    if (!tipIn(previewEl, dustPoint, TIP_DUST_IN_MS)) settleSurface(previewEl);
  };

  // Pressed or released over a shown card: the new size re-placed and arriving the way the first did.
  const alt = watchAlt(win, (on) => {
    if (previewEl.hidden || !anchor || !dustPoint) return;
    previewEl.classList?.toggle(PREVIEW_XL_CLASS, on);
    position(anchor);
    dustIn();
  });
  const dispose = () => { clearTimeout(showTimer); clearTimeout(hideTimer); alt.dispose(); };

  previewImg.addEventListener('load', () => {
    if (previewImg.naturalWidth > 0 && previewImg.naturalWidth <= thumbPx &&
        previewImg.naturalHeight > 0 && previewImg.naturalHeight <= thumbPx) {
      if (srcKey) tiny.set(srcKey, true);
      dustHide();
      return;
    }
    if (anchor) position(anchor);
  });
  previewImg.addEventListener('error', dustHide);

  // A drag started from a thumbnail suppresses its mouseleave, so the owner also wires
  // this to drag start/end/drop.
  const hide = () => {
    clearTimeout(showTimer);
    token++;
    anchor = null;
    dustHide();
  };

  // For a source that is already bytes: show `small` at once, then swap in `bigger()`.
  const bindDataUrl = (el, small, bigger) => {
    el.addEventListener('mouseenter', (e) => { alt.seed(e?.altKey); schedule(async () => {
      const t = ++token;
      anchor = el;
      srcKey = '';   // canvas captures are transient — never memo them as tiny
      previewImg.src = small;
      if (revealAt(el)) dustIn();
      if (typeof bigger !== 'function') return;
      let big = '';
      try { big = await bigger(); } catch { big = ''; }
      if (!big || t !== token) return;
      previewImg.src = big;
      position(el);
      dustIn();
    }); });
    el.addEventListener('mouseleave', hide);
  };

  const bind = (el, image) => {
    el.addEventListener('mouseenter', (e) => { alt.seed(e?.altKey); schedule(async () => {
      const ps = getSrc(image);
      if (!ps || tiny.has(ps) || !previewWorthwhile(image, thumbPx)) return;
      const t = ++token;
      anchor = el;
      srcKey = ps;
      let src = ps;
      try {
        src = await resolveSrc(ps, getPageUrl(image));
      } catch {
        src = ps;   // fall back to a direct load; the error handler hides a void box
      }
      if (t !== token) return;
      previewImg.src = src;
      // Decode before showing: undecodable / thumbnail-sized bytes show no card.
      try { await previewImg.decode(); } catch { tiny.set(ps, true); return; }
      if (t !== token) return;
      const nw = previewImg.naturalWidth;
      const nh = previewImg.naturalHeight;
      if (nw > 0 && nh > 0 && nw <= thumbPx && nh <= thumbPx) { tiny.set(ps, true); return; }
      const wasHidden = revealAt(el);
      // A 0×0-intrinsic SVG renders collapsed — no bare padding pill.
      const box = previewImg.getBoundingClientRect();
      if (box.width < 24 || box.height < 24) {
        previewEl.hidden = true;
        dustPoint = null;
        tiny.set(ps, true);
        return;
      }
      if (wasHidden) dustIn();
    }); });
    el.addEventListener('mouseleave', hide);
  };

  return { bind, bindDataUrl, hide, dispose, cache };
};
