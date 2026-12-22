// Sliding's stand-in for a control group's cloud (desktop support/control/reveal/modeGhost.cpp): the group's
// picture slides whole along its axis inside the box it stands in, the group itself hidden under it while its
// slot opens or shuts; and a control shown or hidden in its own slot under every mode (revealInPlace; desktop
// app/project/ProjectTitleControllerEdit.cpp setPaintedOut).
import { motionFlow, motionMs, motionReduced, neonMotion } from '../motionPrefs.js';
import { snapshot } from '../genie/shot.js';
import { markIn, markOut } from '../surface/marks.js';
import { neonReveal } from './revealNeon.js';
import { isSeen } from '../../../utils/onScreen.js';

const EASE_IN = 'cubic-bezier(0.16, 1, 0.3, 1)';
const EASE_OUT = 'cubic-bezier(0.55, 0, 0.75, 0.4)';
const runs = new WeakMap();   // group → its latest slide; a picture landing for an older one is dropped
const ends = new WeakMap();   // group → the end of the slide in flight

// `r` (a client rect) is the group at its natural size; `opening` slides it in from its leading edge, else out
// through it; `vertical` picks the axis; `live` keeps it under the pointer, clear instead of hidden. False when nothing can play.
export function slideGhost(el, r, { opening, vertical = false, ms, live = false }) {
  if (typeof document === 'undefined' || !el?.style || !(r?.width > 0 && r?.height > 0)) return false;
  if (typeof document.createElement('div').animate !== 'function') return false;
  const run = (runs.get(el) ?? 0) + 1;
  runs.set(el, run);
  const shot = snapshot(el);   // styles read now, while the group still stands at its natural size
  const veil = live ? 'opacity' : 'visibility';
  el.style[veil] = live ? '0' : 'hidden';
  const clip = document.createElement('div');
  Object.assign(clip.style, { position: 'fixed', left: `${r.left}px`, top: `${r.top}px`, width: `${r.width}px`,
    height: `${r.height}px`, overflow: 'hidden', pointerEvents: 'none', zIndex: '60' });
  document.body.appendChild(clip);
  const span = motionMs(ms);
  const t0 = performance.now();
  const end = () => {
    clip.remove();
    if (runs.get(el) === run) el.style[veil] = '';
    if (ends.get(el) === end) ends.delete(el);   // the clip and its picture go with the closure
  };
  ends.set(el, end);
  shot.then((canvas) => {
    if (!canvas || runs.get(el) !== run) { end(); return; }
    Object.assign(canvas.style, { width: '100%', height: '100%', display: 'block' });
    clip.appendChild(canvas);
    const away = vertical ? 'translateY(-100%)' : 'translateX(-100%)';
    const frames = opening ? [{ transform: away }, { transform: 'none' }] : [{ transform: 'none' }, { transform: away }];
    // The picture arrives a frame or two late: it joins the run where the slot already is.
    const anim = canvas.animate(frames, { duration: span, easing: opening ? EASE_IN : EASE_OUT, fill: 'both' });
    anim.currentTime = Math.min(span, performance.now() - t0);
    anim.finished.then(end, end);
  }, end);
  setTimeout(end, span + 400);   // a picture that never lands still gives the group back
  return true;
}

// Drops the slide in flight, if any: its picture goes and the group shows again.
export function settleSlideGhost(el) {
  if (!el) return;
  ends.get(el)?.();
  ends.delete(el);
  runs.set(el, (runs.get(el) ?? 0) + 1);
}

// ms: a hover reveal's dust, brisker than a mark's own pace; and the slide, grow and light's.
const IN_PLACE_DUST_MS = Object.freeze({ in: 160, out: 120 });
const IN_PLACE_MODE_MS = Object.freeze({ in: 260, out: 220 });
const grows = new WeakMap();   // control → the end of its grow or shrink in flight

const settleGrow = (el) => { grows.get(el)?.(); };
// Transition's grow in place, or shrink out of it (animations/reveal/groups.css revealGrow): `ms` unscaled, `done` as
// it lands or the next one cuts it short.
export const growInPlace = (el, show, ms, done = null) => {
  settleGrow(el);
  const cls = show ? 'reveal-mode-in' : 'reveal-mode-out';
  const span = motionMs(ms);
  el.style.setProperty('--reveal-mode-ms', `${span}ms`);
  // A shrink plays over a control its class already hides: it stands until the shrink lands.
  if (!show) el.style.visibility = 'visible';
  el.classList.add(cls);
  let timer = 0;
  const end = () => {
    clearTimeout(timer);
    if (grows.get(el) !== end) return;
    grows.delete(el);
    el.classList.remove(cls);
    el.style.removeProperty('--reveal-mode-ms');
    if (!show) el.style.visibility = '';
    done?.();
  };
  grows.set(el, end);
  timer = setTimeout(end, span + 40);
  return true;
};

// Call after a show's class flip and before a hide's: the control is read while it stands. `brisk`: a hover's reveal.
export function revealInPlace(el, show, { brisk = false } = {}) {
  if (!el?.style) return false;
  settleSlideGhost(el);
  settleGrow(el);
  if (!isSeen(el)) return false;
  const dust = brisk ? { ms: show ? IN_PLACE_DUST_MS.in : IN_PLACE_DUST_MS.out } : {};
  if (show ? markIn(el, dust) : markOut(el, dust)) return true;
  if (motionReduced()) return false;
  const ms = show ? IN_PLACE_MODE_MS.in : IN_PLACE_MODE_MS.out;
  const r = el.getBoundingClientRect();
  // A hide's light stands where the control stood: followed, it would chase a box the class flip has taken away.
  if (neonMotion()) return neonReveal(el, show, { ms, r: show ? null : r });
  const flow = motionFlow();
  if (flow === 'transition') return growInPlace(el, show, ms);
  return flow === 'slide' && slideGhost(el, r, { opening: show, ms, live: show });
}
