// Whether a laid-out element really shows: a folded row, a parked fullscreen strip or a shut panel keeps its
// controls' boxes, and an effect mounted on <body> would play over the page there. Desktop twin:
// support/control/reveal/onScreen.hpp.
const isClipping = (s) => [s.overflow, s.overflowX, s.overflowY].some((v) => v && v !== 'visible');

// Cut wholly away by an ancestor's overflow; a fixed box answers to the viewport alone.
export function clippedAway(el, r) {
  if (typeof getComputedStyle !== 'function') return false;   // a stub (tests): nothing to clip
  if (getComputedStyle(el).position === 'fixed') return false;
  for (let p = el.parentElement; p; p = p.parentElement) {
    const s = getComputedStyle(p);
    const b = isClipping(s) ? p.getBoundingClientRect() : null;
    if (b && (r.right <= b.left || r.left >= b.right || r.bottom <= b.top || r.top >= b.bottom)) return true;
    if (s.position === 'fixed') return false;
  }
  return false;
}

// An ancestor's opacity 0 or hidden visibility; the element's own is its effect's veil, never a hidden host.
const isVeiled = (el) => {
  if (typeof getComputedStyle !== 'function') return false;
  for (let p = el.parentElement; p; p = p.parentElement) {
    const s = getComputedStyle(p);
    if (s.opacity === '0' || s.display === 'none' || (p === el.parentElement && s.visibility === 'hidden')) return true;
  }
  return false;
};

// `r`: its client rect where the caller measured one.
export function isSeen(el, r = el?.getBoundingClientRect?.()) {
  if (!r) return false;
  const w = globalThis.innerWidth, h = globalThis.innerHeight;
  if (w > 0 && h > 0 && (r.left >= w || r.top >= h || r.left + r.width <= 0 || r.top + r.height <= 0)) return false;
  return !isVeiled(el) && !clippedAway(el, { left: r.left, top: r.top, right: r.left + r.width, bottom: r.top + r.height });
}
