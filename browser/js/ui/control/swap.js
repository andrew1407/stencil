import { markIn, markOut } from '../motion/surface/marks.js';
import { neonMotion } from '../motion/motionPrefs.js';
import { checkNeon } from '../motion/control/checkNeon.js';

// A checkbox's checked indicator is a mark: it forms and scatters like every mark
// (motion.js markIn / markOut); the box itself never moves. One delegated listener,
// like the desktop's application-wide filter (support/control/swap/controlSwap.hpp); programmatic
// changes fire no `change`, so the settings mirror calls setChecked() instead.

// The desktop's NO_CONTROL_SWAP_PROPERTY.
const NO_SWAP_ATTR = 'data-no-mark-dust';
// A tick is click feedback: the desktop's CHECK_SWAP_MS (213) and ~2px grains (CHECK_SWAP_CELLS, 7 over a box),
// where a mark's 400ms and 3px read slow and coarse beside it (user report).
const CHECK_MS = 213;
const CHECK_PX = 2;

// An unchecked box paints nothing, so with no cache the look is probed by ticking it for one
// synchronous style read — no event fires in between.
const checkedInk = (el) => {
  const read = () => getComputedStyle(el).backgroundColor;
  const blank = (c) => !c || c === 'transparent' || /,\s*0\s*\)$/.test(c);
  if (el.checked) { el.__markInk = read(); return el.__markInk; }
  if (el.__markInk) return el.__markInk;
  // A radio cannot be poked like that — ticking one unticks its group.
  if (el.type !== 'checkbox') return getComputedStyle(el).borderTopColor;
  el.checked = true;
  const ink = read();
  el.checked = false;
  el.__markInk = blank(ink) ? '' : ink;
  return el.__markInk;
};

// `on` is the state just reached: a tick gathers, an untick scatters. Anything that
// cannot be dusted does nothing — the state itself has already changed.
function playCheckDust(el, on) {
  if (!el?.getBoundingClientRect || el.hasAttribute?.(NO_SWAP_ATTR)) return false;
  // A box drawn invisible (a pill toggle's input) has no tick to show: its host's on-state is the change (user report).
  if (typeof getComputedStyle === 'function' && getComputedStyle(el).opacity === '0') return false;
  if (neonMotion()) return checkNeon(el, on);   // traced and shot in as light (motion/control/checkNeon.js)
  const ink = checkedInk(el);
  if (!ink) return false;
  const paint = { fill: ink, edge: ink };
  return on ? markIn(el, { paint, ms: CHECK_MS, px: CHECK_PX }) : markOut(el, { paint, ms: CHECK_MS, px: CHECK_PX });
}

// Set a checkbox from code and animate the change (core/settings/controller.js writes through here).
export function setChecked(el, value) {
  if (!el) return;
  const on = !!value;
  if (el.checked === on) return;
  el.checked = on;
  playCheckDust(el, on);
}

// A check glyph written in and out of a span (the context menu's rows); the span is empty
// when off, so the arrival needs no extra veil.
export function swapCheckGlyph(el, html) {
  if (!el) return;
  const had = !!el.innerHTML;
  const has = !!html;
  if (had === has) { el.innerHTML = html; return; }
  if (neonMotion()) { if (!has) checkNeon(el, false); el.innerHTML = html; if (has) checkNeon(el, true); return; }   // measured with its glyph
  if (has) { el.innerHTML = html; markIn(el); return; }
  markOut(el);
  el.innerHTML = html;
}

// One delegated listener for every checkbox or radio, including a click on its <label>.
export function installControlSwap(root = typeof document !== 'undefined' ? document : null) {
  if (!root?.addEventListener || root.__markSwapWired) return;
  root.__markSwapWired = true;
  root.addEventListener('change', (e) => {
    const el = e.target;
    if (!el || (el.type !== 'checkbox' && el.type !== 'radio')) return;
    playCheckDust(el, el.checked);
    if (el.type !== 'radio') return;
    // A radio takes the mark from its sibling, which loses its tick with no event of its own.
    if (el.name)
      for (const other of root.querySelectorAll(`input[type=radio][name="${CSS.escape(el.name)}"]`))
        if (other !== el && other.__markWasOn) { playCheckDust(other, false); other.__markWasOn = false; }
    el.__markWasOn = true;
  }, true);
}
