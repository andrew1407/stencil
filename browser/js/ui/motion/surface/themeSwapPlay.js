import { motionMode, motionMs, prefersReducedMotion } from '../motionPrefs.js';
import { NEON_SWAP_KEYFRAMES, NEON_SWAP_MS, mountNeonSwap, neonSwapKeyframes, neonSwapSide } from '../genie/neonSwap.js';
import { SWAP_GENIE_MS, WIPE_CLIP_FROM, WIPE_CLIP_TO, swapGenieKeyframes } from './themeSwapShape.js';
import { spawnSwapDust, swapDustPaint } from '../dust/swapDust.js';
import { THEME_INSTANT_CLASS, THEME_SWAP_CLASS, THEME_SWAP_MS, swapEdgePolygon, swapPercent } from './themeSwap.js';
import { cliModeOn } from '../../../console/shell/gate.js';
import { nameSwapWindows } from './themeSwapWindows.js';
// Transition wipes in from the left; Sliding pours out of the control or down from the top (themeSwapShape.js) on keyframes
// written per swap into a sheet of its own; Neon lights the page from its left edge as a Neon window opens
// (genie/neonSwap.js); the particle modes keep their ragged ring.
export const SWAP_GENIE_CLASS = 'theme-swap-genie';
export const SWAP_NEON_CLASS = 'theme-swap-neon';
// The ring and the wipe's curve (animations/themeSwap.css themeSwapReveal), for the windows' own reveals.
const SWAP_EASE_CSS = 'cubic-bezier(0.4, 0.25, 0.95, 1)';
const sheets = {};
const writeSheet = (key, text) => {
  if (typeof document.createElement !== 'function' || !document.head) return false;
  if (!sheets[key]?.isConnected) {
    sheets[key] = document.createElement('style');
    document.head.appendChild(sheets[key]);
  }
  sheets[key].textContent = text;
  return true;
};
const writeShape = (root, px, fromTop, mode) => {
  const neon = mode === 'neon' && !!px && writeSheet('neon', neonSwapKeyframes(NEON_SWAP_KEYFRAMES, neonSwapSide(px.w, px.h)));
  root.classList?.toggle?.(SWAP_NEON_CLASS, neon);
  if (neon) root.style.setProperty('--swap-ms', `${motionMs(NEON_SWAP_MS)}ms`);
  if (mode === 'transition') {
    root.style.setProperty('--swap-clip-from', WIPE_CLIP_FROM);
    root.style.setProperty('--swap-clip-to', WIPE_CLIP_TO);
  }
  const pour = mode === 'slide' && !!px && writeSheet('genie', swapGenieKeyframes(px.x, px.y, px.w, px.h, fromTop));
  root.classList?.toggle?.(SWAP_GENIE_CLASS, pour);
  if (pour) root.style.setProperty('--swap-ms', `${motionMs(SWAP_GENIE_MS)}ms`);
};
// Every open window's own reveal (themeSwapWindows.js), named before the old state is captured.
const nameWindows = (page, fromTop, mode) => {
  const ms = mode === 'neon' ? NEON_SWAP_MS : mode === 'slide' ? SWAP_GENIE_MS : THEME_SWAP_MS;
  const wins = nameSwapWindows(page, mode, motionMs(ms), SWAP_EASE_CSS, undefined, undefined, fromTop);
  writeSheet('windows', wins.css);
  return wins;
};

// Inside a swap's update: a swap asked for there (a skin's accent and theme) is part of it, painted in place.
let updating = 0;
const within = (apply) => { updating++; try { apply(); } finally { updating--; } };
// Writes asked for between a swap's start and its capture: they belong to its new look, not the old one it photographs.
let joining = null;
export function joinSwap(write) {
  if (joining) joining.push(write); else write();
}

// `fromTop`: an accent change, which Sliding pours down from the top; a theme change pours out of its control.
// `mode`: the motion the flood plays, when `apply` changes it (a skin's look): the one it lands on, not the one it leaves.
export function themeSwap(apply, origin = null, { fromTop = false, mode: landing = null } = {}) {
  if (typeof document === 'undefined' || updating) { apply(); return; }
  if (cliModeOn()) { apply(); return; }   // the CLI stage runs the Zig wipe itself; no flood, no dust
  const root = document.documentElement;
  const mode = landing ?? motionMode();
  const reduced = mode === 'none' || prefersReducedMotion();

  if (reduced || typeof document.startViewTransition !== 'function') {
// No snapshot to wipe: one beat of colour transition. A document without a classList is
// a test stub — the palette write still happens.
    if (!root?.classList) { apply(); return; }
    root.classList.add(THEME_SWAP_CLASS);
    clearTimeout(root._themeSwapTimer);
    within(apply);
    root._themeSwapTimer = setTimeout(() => root.classList.remove(THEME_SWAP_CLASS), motionMs(THEME_SWAP_MS));
    return;
  }

// A function `origin` is re-asked after the palette is written (the control can move);
// `last` keeps the answer in PIXELS so the dust is seeded off where the circle was painted.
  let last = null;
  const at = () => {
    const w = window.innerWidth, h = window.innerHeight;
    const p = (typeof origin === 'function' ? origin() : origin) || { x: w / 2, y: h / 2 };
    last = { x: p.x, y: p.y, w, h };
    return swapPercent(p.x, p.y, w, h);
  };
  const paint = swapDustPaint();
// Handed to the declarative keyframes in animations/themeSwap.css: scripting from ready.then()
// races the transition's teardown. --swap-x/y/r stay the geometry record and circle fallback.
  const write = ({ x, y, r }) => {
    root.style.setProperty('--swap-x', `${x}%`);
    root.style.setProperty('--swap-y', `${y}%`);
    root.style.setProperty('--swap-r', `${r}%`);
    root.style.setProperty('--swap-ms', `${motionMs(THEME_SWAP_MS)}ms`);
    const from = last && swapEdgePolygon(last.x, last.y, last.w, last.h, 0);
    if (from) {
      root.style.setProperty('--swap-clip-from', from);
      root.style.setProperty('--swap-clip-to', swapEdgePolygon(last.x, last.y, last.w, last.h, 1));
    }
    writeShape(root, last, fromTop, mode);
  };
  write(at());
// Raised BEFORE startViewTransition: the browser drops :hover as the transition starts,
// and hover-latches (ui/toolbar/toolbar.js logo) tell that synthetic leave from a real one by this.
  root.classList.add(THEME_INSTANT_CLASS);
  const wins = nameWindows(last, fromTop, mode);
  let t, light = null;
  // A skipped or failed transition never runs `ready`: the light goes with the transition either way.
  const settle = () => { root.classList.remove(THEME_INSTANT_CLASS); wins.release(); light?.stop(); };
  try {
// The re-ask rides inside the update callback: after the palette is written, before capture; Neon's light
// joins the new state only, as a layer of its own.
    const joins = joining = [];
    t = document.startViewTransition(() => {
      if (joining === joins) joining = null;
      within(() => { apply(); for (const w of joins) w(); });
      write(at()); if (mode === 'neon') light = mountNeonSwap(wins.boxes, last); });
  } catch {
    joining = null;
    settle(); within(apply); return;   // a sync throw never ran the callback — the write still must happen
  }
  t.finished.then(settle, settle);   // also on a skipped/failed transition
// Dust only once the wipe's animation is running (ready), so both clocks start on one frame.
  t.ready?.then?.(() => (light ? light.play(motionMs(NEON_SWAP_MS)) : spawnSwapDust(last, paint)), () => {});
}

// The control's origin while it is on screen; null otherwise.
export function originOfId(id) {
  return originOf(globalThis.document?.querySelector?.(`#${id}`) ?? null);
}

// Clipped by an ancestor's `overflow: hidden`? checkVisibility cannot see that.
function clippedAway(el, r) {
  if (typeof getComputedStyle !== 'function') return false;   // a stub (tests): nothing to clip
  for (let p = el.parentElement; p; p = p.parentElement) {
    const s = getComputedStyle(p);
    if (s.overflow === 'visible' && s.overflowX === 'visible' && s.overflowY === 'visible') continue;
    const b = p.getBoundingClientRect();
    if (r.right <= b.left || r.left >= b.right || r.bottom <= b.top || r.top >= b.bottom) return true;
  }
  return false;
}

export function originOf(el) {
  const r = el?.getBoundingClientRect?.();
  if (!r || (!r.width && !r.height)) return null;
  if (el.parentElement && clippedAway(el, r)) return null;
// `visibility: hidden` and `opacity: 0` leave a good rect behind; checkVisibility is
// Chromium/WebKit-only, so it stays a bonus check.
  if (typeof el.checkVisibility === 'function' &&
      !el.checkVisibility({ visibilityProperty: true, opacityProperty: true, contentVisibilityAuto: true }))
    return null;
  const c = { x: r.left + r.width / 2, y: r.top + r.height / 2 };
  const w = typeof window !== 'undefined' ? window.innerWidth : 0;
  const h = typeof window !== 'undefined' ? window.innerHeight : 0;
  if (w && h && (c.x < 0 || c.y < 0 || c.x > w || c.y > h)) return null;   // scrolled/parked off-screen
  return c;
}
