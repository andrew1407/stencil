// The retrowave lamps: about once a second a neon tube on screen, picked at random, flickers like a tired lamp: the
// skin's rwFlicker keyframes (its tokens.css) run over that element's own, uninherited --rw-on, so only it restyles.
// At most MAX_LIT at once; none while the interface is still or the page unseen. The page's frames are lampFrames.js.
export const FLICKER_CLASS = 'rw-flicker';
// The tubes a flicker may pick: whatever a rule of the page's sheets lights by --rw-on (the skin's sheets), read once as
// the lamps start, so the lamps follow the stylesheet. A flicker's own rules (.rw-flicker) are its effect, not a tube.
export const litSelector = (sheets) => {
  const out = [];
  const walk = (rules) => {
    for (const r of rules ?? []) {
      if (!r.selectorText) walk(r.cssRules);
      else if (r.style?.cssText?.includes('--rw-on') && !r.selectorText.includes(FLICKER_CLASS)) out.push(r.selectorText);
    }
  };
  for (const sheet of sheets ?? []) {
    try { walk(sheet.cssRules); } catch { /* a cross-origin sheet: none of ours */ }
  }
  return out.join(', ');
};
// A frame (the page's `frames` selector) on screen takes this share of the picks over its many buttons.
export const FRAME_SHARE = 0.4;
export const FLICKER_MS = Object.freeze([350, 900]);     // one flicker's length, ms
export const FLICKER_NAMES = Object.freeze(['rwFlicker', 'rwFlickerFade', 'rwFlickerStutter']);   // the skin's tokens.css keyframes
export const WAIT_MS = Object.freeze([850, 1150]);       // ms between two flickers starting: about one a second
export const MAX_LIT = 3;                                // flickers running at once

const onScreen = (el, win) => {
  const r = el.getBoundingClientRect();
  return r.width > 0 && r.height > 0 && r.bottom > 0 && r.right > 0 && r.top < win.innerHeight && r.left < win.innerWidth;
};
// Seen, not just placed: not hidden, not see-through, and the topmost thing at its centre (a closed menu kept in the
// page, a row scrolled out of its list, a control under a window all fail). Checked on the pick, not the whole pool.
const seen = (el, doc) => {
  if (el.checkVisibility && !el.checkVisibility({ opacityProperty: true, visibilityProperty: true,
    checkOpacity: true, checkVisibilityCSS: true })) return false;
  if (typeof doc.elementFromPoint !== 'function') return true;
  const r = el.getBoundingClientRect();
  const hit = doc.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2);
  return !!hit && (hit === el || !!el.contains?.(hit));
};
const PICK_TRIES = 6;   // picks tried before a beat passes with nothing lit
// An element mid-motion, or one whose sheet declares an animation at all (a menu's pop, a toast's entry), is left to it:
// a flicker's animation would replace its own, and the relight replay it.
const busy = (el, win) => (el.getAnimations?.() ?? []).some((a) => a.playState === 'running')
  || (win.getComputedStyle?.(el)?.animationName ?? 'none') !== 'none';

// Starts the lamps on `doc`; `blocking(doc)` lists the open windows a flicker then keeps to. The returned stop clears
// every timer and relights every tube mid-flicker.
export const startLamps = (doc, { frames = '', blocking = () => [], random = Math.random, setTimer = setTimeout,
  clearTimer = clearTimeout } = {}) => {
  const root = doc.documentElement, win = doc.defaultView ?? globalThis;
  const calm = globalThis.matchMedia?.('(prefers-reduced-motion: reduce)') ?? null;
  const tubes = litSelector(doc.styleSheets);
  const between = ([lo, hi]) => lo + random() * (hi - lo);
  const lit = new Map();   // element -> its relight timer
  let timer = null;
  const relight = (el) => {
    el.classList.remove(FLICKER_CLASS);
    el.style.removeProperty('--rw-flicker-ms');
    el.style.removeProperty('--rw-flicker-name');
    lit.delete(el);
  };
  // The tube this beat lights, or null: none while the interface is still, the tab unseen or MAX_LIT burn, and the page is not read then.
  const pick = () => {
    if (!tubes || doc.hidden || calm?.matches || root.getAttribute('data-motion') === 'none' || lit.size >= MAX_LIT) return null;
    const wins = blocking(doc);
    const found = wins.length ? wins.flatMap((w) => [...w.querySelectorAll(tubes)]) : [...doc.querySelectorAll(tubes)];
    const big = frames ? found.filter((e) => e.matches?.(frames)) : [];
    // Layout is read on the few drawn, never the whole pool: a long list holds thousands of tubes.
    const usable = (el) => !lit.has(el) && !el.disabled && onScreen(el, win) && !busy(el, win) && seen(el, doc);
    const draw = (from) => {
      for (let i = 0; i < PICK_TRIES && from.length; i++) {
        const el = from[Math.floor(random() * from.length)];
        if (usable(el)) return el;
      }
      return null;
    };
    return (big.length && random() < FRAME_SHARE ? draw(big) : null) ?? draw(found);
  };
  const flicker = () => {
    const el = pick();
    if (el) {
      const ms = Math.round(between(FLICKER_MS));
      el.style.setProperty('--rw-flicker-ms', `${ms}ms`);
      el.style.setProperty('--rw-flicker-name', FLICKER_NAMES[Math.floor(random() * FLICKER_NAMES.length)]);
      el.classList.add(FLICKER_CLASS);
      lit.set(el, setTimer(() => relight(el), ms + 50));
    }
    timer = setTimer(flicker, between(WAIT_MS));
  };
  timer = setTimer(flicker, between(WAIT_MS));
  return () => {
    if (timer != null) clearTimer(timer);
    timer = null;
    for (const [el, t] of [...lit]) { clearTimer(t); relight(el); }
  };
};
