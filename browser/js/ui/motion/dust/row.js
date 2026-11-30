// A row arriving/leaving on the KEYWORD-CHIP recipe (tiles.js CHIP_*): the particles carry
// the line while the row's height slides under them. Desktop twin: slideCropDims.
import { motionFlow, motionMs, motionReduced } from '../motionPrefs.js';
import { disintegrate } from '../disintegrate.js';
import { speckPainter } from '../surface/painters.js';
import { BOX_RESIZE_MS } from '../easeBoxHeight.js';
import { CHIP_MOTE_PX, CHIP_DUST_MS, CHIP_DUST_DRIFT, DISINTEGRATE_MS, MOTE_PX, chipGrid, clipDustHost, scatterGridFor } from '../surface/tiles.js';
import { GHOST_MS } from './canvasDustGrid.js';

export const CHIP_DUST = Object.freeze({ ms: CHIP_DUST_MS, drift: CHIP_DUST_DRIFT,
                                         px: CHIP_MOTE_PX, ...chipGrid(1) });
// A window's own items (the pairing windows' rows and cards): a Projects row's crumble, a little slower
// as a window's row is read as it goes (user report), and Open Image's preview gather. Desktop: rowDust.cpp.
export const ITEM_DUST = Object.freeze({ ms: Math.round(DISINTEGRATE_MS * 1.3), gatherMs: GHOST_MS, px: MOTE_PX,
                                        ...scatterGridFor(1, 0) });

// Sliding and Transition fly no cloud, so the element itself slides out of its left edge (clipped
// to its own box) or grows from 0.78, as a list row does (reveal.css rowSlideLeave / rowShrinkLeave).
const FLIGHT_FRAMES = Object.freeze({
  slide: [{ transform: 'translateX(-104%)', clipPath: 'inset(0 0 0 104%)' },
          { transform: 'none', clipPath: 'inset(0 0 0 0)' }],
  transition: [{ opacity: 0, transform: 'scale(0.78)' }, { opacity: 1, transform: 'none' }],
});
const flights = new WeakMap();
// The Animation, or null when the mode flies a cloud (or nothing). A hide holds its last frame.
export const modeFlight = (el, show, ms = BOX_RESIZE_MS) => {
  const frames = FLIGHT_FRAMES[motionFlow()];
  flights.get(el)?.cancel();
  if (!frames || !el?.animate || motionReduced()) return null;
  const f = el.animate(show ? frames : [...frames].reverse(), {
    duration: motionMs(ms), fill: show ? 'backwards' : 'forwards',
    easing: show ? 'cubic-bezier(0.16,1,0.3,1)' : 'cubic-bezier(0.55,0,0.75,0.4)' });
  flights.set(el, f);
  return f;
};
export const cancelModeFlight = (el) => { flights.get(el)?.cancel(); flights.delete(el); };
// A forming cloud is cut at its row's slot as the slot slides open, and at `outer`'s edges (the window): drawn
// whole from the first frame, it lay over what still stood below the slot (user report: a guest's row arriving).
const cutToSlot = (el, outer, ms) => clipDustHost(el, ms, (host) => {
  const h = host.getBoundingClientRect(), slot = el.getBoundingClientRect(), c = outer?.getBoundingClientRect?.();
  const far = 1e4;   // an edge with nothing to cut at: the motes fly free past it
  const inset = [c ? c.top - h.top : -far, c ? h.right - c.right : -far,
    h.bottom - Math.min(slot.bottom, c ? c.bottom : Infinity), c ? c.left - h.left : -far];
  return `inset(${inset.map((v) => `${Math.round(v)}px`).join(' ')})`;
});

/**
 * One flight per row, so two rows fly together without fighting each other's state. `dustEl`
 * scopes the cloud SMALLER than the sliding row — a `<div>` is as wide as its container, so a
 * label-and-control row would scatter its trailing space too. Read at flight time: which
 * control changed depends on the row's state.
 */
export const makeDustRow = (el, display = 'block', dustEl = () => el, recipe = CHIP_DUST) => {
  let shown = false, flight = null, hold = null;   // hold: a leave's slot held open before it folds
  // The row SLIDES rather than appearing: display:none snaps everything under it, and the
  // row's own padding must collapse with it or its box still shows once "hidden".
  const padTop = parseFloat(getComputedStyle(el).paddingTop) || 0;
  const padBottom = parseFloat(getComputedStyle(el).paddingBottom) || 0;
  const marginBottom = parseFloat(getComputedStyle(el).marginBottom) || 0;   // folds too, or it snaps at either end
  const slide = (show) => {
    // Only a COLUMN's row gap folds away with it — on a line, it would lift the group.
    const ps = getComputedStyle(el.parentElement);
    const gap = ps.flexDirection === 'column' ? (parseFloat(ps.rowGap) || 0) : 0;
    const done = () => {
      for (const k of ['height', 'marginTop', 'marginBottom', 'overflow', 'paddingTop', 'paddingBottom'])
        el.style.removeProperty(k);
      if (!show) el.style.display = 'none';
    };
    if (!el.animate || motionReduced()) { el.style.display = show ? display : 'none'; return; }
    flight?.cancel();
    el.style.display = display;
    el.style.overflow = 'hidden';
    const full = el.scrollHeight;
    const box = (h, t) => ({ height: `${h}px`, marginTop: `${h ? 0 : -gap}px`, marginBottom: `${t ? marginBottom : 0}px`,
                             paddingTop: `${t ? padTop : 0}px`, paddingBottom: `${t ? padBottom : 0}px` });
    const f = el.animate([box(show ? 0 : full, show ? 0 : 1), box(show ? full : 0, show ? 1 : 0)],
                         { duration: motionMs(BOX_RESIZE_MS), easing: 'cubic-bezier(0.22,0.61,0.36,1)', fill: 'both' });
    flight = f;
    f.finished.then(() => { if (flight === f) { flight = null; f.cancel(); done(); } }, () => {});
  };
  return (show, animate = false) => {
    if (show === shown) return;
    shown = show;
    clearTimeout(hold);
    hold = null;
    if (!animate) { el.style.display = show ? display : 'none'; return; }
    // ONE motion: the particles carry the line, the BOX eases into its space once
    // (easeBoxHeight) — as two steps it left a plateau between them.
    const { gatherMs, fly = () => null, clip = null, box = () => null, ...grid } = recipe;
    const flyRow = (on) => fly(el, on) ?? modeFlight(el, on);
    const formMs = gatherMs || recipe.ms;
    const cloud = (gather) => disintegrate(el, {
      ...grid, ...(gather ? { ms: formMs } : {}), ...(clip ? { clip: clip(el) } : {}), gather, toBody: true,
      hostClass: gather ? 'dust-forming' : 'dust-falling',
      paintTile: speckPainter(dustEl()),
      box: box(el) ?? (dustEl() === el ? null : dustEl().getBoundingClientRect()),
      anchor: gather ? el : null,   // a fall stays where the row stood
    });
    if (show) {
      el.style.display = display;
      el.style.opacity = '0';   // while they fly, the motes ARE the line
      if (cloud(true)) {
        cutToSlot(el, clip ? clip(el) : null, formMs);
        setTimeout(() => { el.style.opacity = ''; }, motionMs(formMs));
      }
      else { el.style.opacity = ''; flyRow(true); }
    } else if (!cloud(false)) {
      const f = flyRow(false);
      if (typeof f === 'number') { hold = setTimeout(() => { hold = null; slide(false); }, f); return; }
      f?.finished?.then(() => { if (!shown) cancelModeFlight(el); }, () => {});
    }
    slide(show);
  };
};

/**
 * The same cloud for an INLINE control, whose row stays open either way — so no slide.
 * `display` stays on permanently (disintegrate needs the laid-out rect to scatter from) and
 * `visibility` carries the show/hide, or the row's wrap gains the control's SPACE a frame
 * before any mote appears. On hide it fades WITH the cloud, not under it.
 */
export const makeDustToggle = (el, display = 'inline-flex') => {
  let shown = false;
  el.style.display = display;
  el.style.visibility = 'hidden';
  return (show, animate = false) => {
    if (show === shown) return;
    shown = show;
    if (!animate) {
      el.style.visibility = show ? 'visible' : 'hidden';
      el.style.opacity = show ? '' : '0';
      return;
    }
    const cloud = (gather) => disintegrate(el, {
      ...CHIP_DUST, gather, toBody: true, anchor: el,
      hostClass: gather ? 'dust-forming' : 'dust-falling',
      paintTile: speckPainter(el),
    });
    if (show) {
      el.style.visibility = 'visible';
      el.style.opacity = '0';
      if (cloud(true)) setTimeout(() => { el.style.opacity = ''; }, motionMs(CHIP_DUST_MS));
      else { el.style.opacity = ''; modeFlight(el, true, CHIP_DUST_MS); }
      return;
    }
    const hide = () => { if (shown) return; el.style.visibility = 'hidden'; el.style.opacity = ''; cancelModeFlight(el); };
    if (cloud(false)) {
      el.style.opacity = '0';
      setTimeout(hide, motionMs(CHIP_DUST_MS));
      return;
    }
    const f = modeFlight(el, false, CHIP_DUST_MS);
    if (f) f.finished.then(hide, () => {});
    else { el.style.opacity = '0'; setTimeout(hide, motionMs(CHIP_DUST_MS)); }
  };
};
