// The pairing windows' rows coming and going on the motion mode in force, as a Projects row does: a
// row crumbles or forms out of its cloud while its height slides, Sliding pours it through the list's
// left edge, and a removed card leaves the same way. Over motion/dust/row.js and
// projects/list/rowMotion.js. Desktop twin: support/dust/rowDust.hpp.
import { makeDustRow, ITEM_DUST } from '../motion/dust/row.js';
import { GHOST_MS } from '../motion/dust/canvasDustGrid.js';
import { BOX_RESIZE_MS } from '../motion/easeBoxHeight.js';
import { genieAway, genieIn, settleGenie, MENU_GENIE_MS } from '../motion/genie/window.js';
import { leaveThenRemove, MODE_ROW_MS } from '../motion/enterLeave.js';
import { motionMode, motionMs, motionReduced } from '../motion/motionPrefs.js';
import { disintegrate } from '../motion/disintegrate.js';
import { leftHome, rowLeave } from '../projects/list/rowMotion.js';

const rows = new WeakMap();

// Sliding pours a row through its list's left edge, Transition slides along it (rowMotion.js): an arrival opens
// its height, then flies in; a leave flies out, its slot held open the ms returned, then folds. Else null.
const ALONG = [{ transform: 'translateX(-104%)', clipPath: 'inset(0 0 0 104%)' }, { transform: 'none', clipPath: 'inset(0 0 0 0)' }];
const slides = new WeakMap();
const slideAlong = (el, show, ms) => {
  slides.get(el)?.cancel();
  const a = el.animate(show ? ALONG : [...ALONG].reverse(), {
    duration: motionMs(ms), fill: show ? 'backwards' : 'forwards',
    easing: show ? 'cubic-bezier(0.16,1,0.3,1)' : 'cubic-bezier(0.55,0,0.75,0.4)' });
  slides.set(el, a);
  return a;
};
// What a row's picture or cloud may cover: its list, cut to the window's scrolling body as it shows now. The
// whole window let a card arriving at a scrolled or capped body fly over the footer (user report).
const viewOf = (el) => el.closest('.settings-body') ?? el.closest('.app-modal');
const clipOf = (el) => {
  const p = el.parentElement?.getBoundingClientRect?.(), v = viewOf(el)?.getBoundingClientRect?.();
  if (!p || !v) return p ?? v ?? null;
  const left = Math.max(p.left, v.left), top = Math.max(p.top, v.top);
  return new DOMRect(left, top, Math.max(0, Math.min(p.right, v.right) - left), Math.max(0, Math.min(p.bottom, v.bottom) - top));
};
// `pace` > 1 flies quicker (Guests by code's GUESTS_PACE); the height slide keeps the window's clock.
const flightMs = (pace = 1) => Math.round((motionMode() === 'slide' ? MENU_GENIE_MS : MODE_ROW_MS) / pace);
const edgeFly = (el, show, pace = 1) => {
  const mode = motionMode();
  if (mode !== 'slide' && mode !== 'transition') return null;
  const home = () => leftHome(el.getBoundingClientRect(), el.parentElement?.getBoundingClientRect?.());
  const clip = () => clipOf(el);
  const flyMs = flightMs(pace);
  if (!show) {
    if (mode === 'transition') slideAlong(el, false, flyMs);
    else if (!genieAway(el, home(), { ms: flyMs, clip: clip() })) return null;
    else el.style.visibility = 'hidden';   // the picture is the row now; its slot folds once it is home
    setTimeout(() => { el.style.visibility = ''; slides.get(el)?.cancel(); }, motionMs(flyMs + BOX_RESIZE_MS));
    return motionMs(flyMs);
  }
  slides.get(el)?.cancel();
  el.style.visibility = 'hidden';
  setTimeout(() => {
    el.style.visibility = '';
    if (mode === 'transition') slideAlong(el, true, flyMs);
    else genieIn(el, home(), { ms: flyMs, clip: clip(), landed: () => settleGenie(el) });
  }, motionMs(BOX_RESIZE_MS));
  return true;
};
// The box round `els` laid out and painted, or null for none.
const unionOf = (els) => {
  const rs = els.map((e) => e.getBoundingClientRect?.()).filter((b) => b && b.width > 0 && b.height > 0);
  if (!rs.length) return null;
  const left = Math.min(...rs.map((b) => b.left)), top = Math.min(...rs.map((b) => b.top));
  const right = Math.max(...rs.map((b) => b.right)), bottom = Math.max(...rs.map((b) => b.bottom));
  return { left, top, right, bottom, width: right - left, height: bottom - top, x: left, y: top };
};
// A fold's checkbox list dusts its labels' extent, not the window's width.
const labelsBox = (el) => (el.classList.contains('pair-share-list') ? unionOf([...el.children]) : null);
// A shorter throw and 4px motes kept inside the window, both ways on the desktop's 760ms clock (rowDust.cpp
// CANVAS_DUST_MS): a Projects row's cloud gathered from below the window's foot, read coarse and fell for 2.1s (user reports).
const PAIR_ROW = Object.freeze({ ...ITEM_DUST, ms: GHOST_MS, drift: 0.55, px: 4, cols: 80, rows: 30,
  clip: viewOf, fly: (el, show) => edgeFly(el, show), box: labelsBox });
// Guests by code moves 1.5x quicker: its cards, their fields and the empty line (user report; desktop GUESTS_PACE).
const GUESTS_PACE = 1.5;
export const GUEST_ROW = Object.freeze({ ...PAIR_ROW, ms: Math.round(GHOST_MS / GUESTS_PACE), gatherMs: Math.round(GHOST_MS / GUESTS_PACE),
  fly: (el, show) => edgeFly(el, show, GUESTS_PACE) });
// A fold's body forms twice as fast as a row (user report: opening lagged its close); it leaves as a row does.
// Desktop FoldSection::OPEN_PACE.
export const FOLD_OPEN_PACE = 2;
const FOLD_ROW = Object.freeze({ ...PAIR_ROW, gatherMs: Math.round(GHOST_MS / FOLD_OPEN_PACE),
  fly: (el, show) => edgeFly(el, show, show ? FOLD_OPEN_PACE : 1) });
// How long a leaving row of `recipe` holds its slot before it folds: its edge flight, or 0 in a dust mode.
export const leaveHoldMs = (recipe = PAIR_ROW) => (['slide', 'transition'].includes(motionMode())
  ? motionMs(flightMs(recipe === GUEST_ROW ? GUESTS_PACE : 1)) : 0);
// A row of actions dusts the controls on show, not its whole width (user report: Start hosting's cloud
// spanned the window).
const dustOf = (el) => () => (el.classList.contains('pair-actions')
  ? el.querySelector(':scope > :not([hidden])') || el : el);

// `animate` false (a window opening, a first render) puts the row straight into its state.
export const showRow = (el, show, animate = false, display = 'block', recipe = PAIR_ROW) => {
  if (!el) return;
  let sync = rows.get(el);
  if (!sync) {
    const visible = !el.hidden && el.style.display !== 'none';
    el.hidden = false;
    el.style.display = 'none';
    sync = makeDustRow(el, display, dustOf(el), recipe);
    rows.set(el, sync);
    if (visible) sync(true, false);
  }
  sync(show, animate);
};

// Resolves once the row has gone.
export const removeRow = (el, animate = false, recipe = PAIR_ROW) => {
  if (!el) return Promise.resolve();
  // Sliding: poured home first, then the slot folds; any other mode leaves as a Projects row does.
  const hold = animate ? recipe.fly(el, false) : null;
  if (typeof hold === 'number') return new Promise((r) => setTimeout(r, hold)).then(() => leaveThenRemove(el, () => el.remove()));
  if (animate) return rowLeave(el, { cols: recipe.cols, rows: recipe.rows, px: recipe.px, drift: recipe.drift, dustMs: recipe.ms })
    .then(() => el.remove());
  el.remove();
  return Promise.resolve();
};

// An accordion's body opens and shuts on the motion mode in force, as a row does (showRow): dust, an edge
// slide or a pour (user decision, over a particle-free slide); motion None, or no `animate`, snaps.
export const slideFold = (el, open, animate = false) => {
  if (!el) return;
  if (!rows.has(el)) {
    const shut = el.hidden;
    el.hidden = false;
    const display = getComputedStyle(el).display;
    el.hidden = shut;
    showRow(el, !shut, false, display === 'none' ? 'block' : display, FOLD_ROW);
  }
  showRow(el, open, animate, 'block', FOLD_ROW);
};

// A section folded under its header button, `aria-expanded` saying so: every opening starts shut (user report),
// the user's own fold until it closes. `redraw(animate)` after a click; `sync(animate, shown)` puts it in place.
export const wireFold = (btn, body, redraw) => {
  let folded = true;
  btn.addEventListener('click', () => { folded = !folded; redraw(true); });
  return {
    sync: (animate, shown = true) => { btn.setAttribute('aria-expanded', String(!folded)); slideFold(body, shown && !folded, animate); },
    collapse: () => { folded = true; },
  };
};

// A band control comes and goes on the motion mode, Sliding through the window's right edge, the side it stands on
// (user report). Desktop twin: desktop/src/support/control/reveal/controlMotion.cpp.
const RIGHT = [{ transform: 'translateX(104%)', clipPath: 'inset(0 104% 0 0)' }, { transform: 'none', clipPath: 'inset(0 0 0 0)' }];
const rightHome = (el) => {
  const r = el.getBoundingClientRect(), v = viewOf(el)?.getBoundingClientRect?.();
  return r.height > 0 && v ? { left: v.right - 3, top: r.top + r.height / 2 - 8, width: 2, height: 16 } : null;
};
const controlFly = (el, show) => {
  const mode = motionMode(), ms = flightMs();
  if (mode === 'transition') {
    slides.get(el)?.cancel();
    slides.set(el, el.animate(show ? RIGHT : [...RIGHT].reverse(), { duration: motionMs(ms), fill: show ? 'backwards' : 'forwards',
      easing: show ? 'cubic-bezier(0.16,1,0.3,1)' : 'cubic-bezier(0.55,0,0.75,0.4)' }));
    return motionMs(ms);
  }
  const home = rightHome(el);
  if (!home) return null;
  if (show) return genieIn(el, home, { ms, clip: clipOf(el), landed: () => settleGenie(el) }) ? 0 : null;
  return genieAway(el, home, { ms, clip: clipOf(el) }) ? 0 : null;
};
const DUST = { ms: GHOST_MS, drift: 0.55, px: 4, toBody: true };
export const showControl = (el, show, animate = false) => {
  if (!el) return;
  const shown = !el.hidden && el.style.visibility !== 'hidden' && !el.inert;   // inert: on its way out
  if (shown === show) return;
  slides.get(el)?.cancel();
  // Hidden it takes no room: kept, it wrapped onto a line of its own in a phone-wide window (user report).
  const settle = () => { el.hidden = !show; el.style.visibility = ''; el.inert = false; };
  if (!animate || motionReduced() || motionMode() === 'none') { settle(); return; }
  const mode = motionMode();
  if (mode === 'slide' || mode === 'transition') {
    if (show) settle();
    const hold = controlFly(el, show);
    if (hold === null || !show) { el.inert = !show; setTimeout(() => { if (el.inert) settle(); }, !show && hold ? hold : 0); }
    return;
  }
  // Particles: shown, it is veiled until its motes land; hidden, its picture crumbles as it goes.
  if (show) {
    settle();
    el.style.visibility = 'hidden';
    if (!disintegrate(el, { ...DUST, gather: true })) { el.style.visibility = ''; return; }
    setTimeout(() => { if (!el.hidden) el.style.visibility = ''; }, motionMs(DUST.ms));
    return;
  }
  disintegrate(el, DUST);
  settle();
};
