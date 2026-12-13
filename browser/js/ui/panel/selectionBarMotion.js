// The selected-line bar coming and going in the motion mode, always out of and back into the point its cloud
// uses (#image-info's bottom centre): particles gather and scatter there, Sliding pours it out of the point and
// back, Transition grows it from its bottom edge and shrinks it quicker; in every mode the space it takes eases
// open and shut under it. Shown only on the hidden -> visible edge. Desktop twin: app/chrome/DockChromeDust.cpp.
import { motionMode, motionMs, motionReduced } from '../motion/motionPrefs.js';
import { surfaceIn, surfaceOut, settleSurface } from '../motion/surface/surfaces.js';
import { genieIn, genieAway, settleGenie, pointBox } from '../motion/genie/window.js';
import { BOX_RESIZE_MS } from '../motion/easeBoxHeight.js';

// Transition's grow, eased in and out so it is seen unfolding, and its quicker shrink (user reports: the close
// lagged the open, then the open was over before it was seen), ms.
const GROW_MS = 460;
const SHRINK_MS = 180;
const GROW = [{ opacity: 0, transform: 'scale(0.78)' }, { opacity: 1, transform: 'none' }];
const SHRINK = [{ opacity: 1, transform: 'none' }, { opacity: 0, transform: 'scale(0.86)' }];

// Bars on their way out: shown again before their space has shut, they never hide.
const leaving = new WeakMap();   // panel → the slot closing under it
const slots = new WeakMap();     // panel → its slot's run

const transitioning = () => motionMode() === 'transition' && !motionReduced();

// Transition's grow and shrink about the bar's transform-origin; false / null in any other mode.
export const barGrow = (panel) => {
  if (!transitioning() || !panel.animate) return false;
  panel.animate(GROW, { duration: motionMs(GROW_MS), easing: 'cubic-bezier(0.37,0,0.63,1)', fill: 'backwards' });
  return true;
};
export const barShrink = (panel) => (transitioning() && panel.animate
  ? panel.animate(SHRINK, { duration: motionMs(SHRINK_MS), easing: 'cubic-bezier(0.4,0,1,1)', fill: 'forwards' }) : null);

// A stacked page's scroll anchor chases the canvas as the space above it opens or shuts, scrolling the bar out from
// under its own cloud: held off while a slot runs, so the bar plays where it stands and the canvas eases aside.
const anchors = new WeakMap();   // panel → puts the scroller's own overflow-anchor back
const holdAnchor = (panel) => {
  const el = globalThis.document?.scrollingElement;
  if (!el?.style || anchors.has(panel)) return;
  const was = el.style.overflowAnchor;
  el.style.overflowAnchor = 'none';
  anchors.set(panel, () => { el.style.overflowAnchor = was; });
};
const releaseAnchor = (panel) => { anchors.get(panel)?.(); anchors.delete(panel); };

// The scroll the anchor took as the bar's box appeared, given the page's scrollY before it, px.
const anchorShift = (scrolledFrom) => (globalThis.scrollY ?? 0) - (scrolledFrom ?? 0);

// A box wholly above or below the view, where no motion of it can be seen.
const isOutOfView = (top, height) => top + height <= 0 || (globalThis.innerHeight > 0 && top >= globalThis.innerHeight);

const undoAnchorShift = (panel, scrolledFrom) => {
  holdAnchor(panel);
  globalThis.scrollTo?.(globalThis.scrollX ?? 0, scrolledFrom);
};

// The space under the bar eases open or shut from where a cut run stands, the bar riding above what follows (user
// report: the page jumped by its height); its own box stays whole, so an entrance measures it as it will stand.
const slot = (panel, open) => {
  const inFlight = slots.get(panel);
  const now = inFlight && typeof getComputedStyle === 'function' ? parseFloat(getComputedStyle(panel).marginBottom) : NaN;
  inFlight?.cancel();
  slots.delete(panel);
  if (motionReduced() || !panel.animate || typeof getComputedStyle !== 'function') { releaseAnchor(panel); return null; }
  holdAnchor(panel);
  const cs = getComputedStyle(panel);
  const rest = parseFloat(cs.marginBottom) || 0;
  // A column's row gap goes with the bar too, or the page still steps by it once the bar hides (row.js slide).
  const ps = panel.parentElement ? getComputedStyle(panel.parentElement) : null;
  const gap = ps?.display?.includes('flex') && ps.flexDirection === 'column' ? (parseFloat(ps.rowGap) || 0) : 0;
  // Shut, the margin cancels the whole box (its top margin and height) and the gap, so it takes no space at all.
  const shut = -(panel.offsetHeight || panel.getBoundingClientRect().height) - (parseFloat(cs.marginTop) || 0) - gap;
  const from = Number.isFinite(now) ? now : (open ? shut : rest);
  Object.assign(panel.style, { position: 'relative', zIndex: '1' });
  const run = panel.animate([{ marginBottom: `${from}px` }, { marginBottom: `${open ? rest : shut}px` }],
    { duration: motionMs(BOX_RESIZE_MS), easing: 'cubic-bezier(0.22,0.61,0.36,1)', fill: open ? 'backwards' : 'forwards' });
  slots.set(panel, run);
  run.finished.then(() => {
    if (slots.get(panel) !== run) return;
    slots.delete(panel);
    releaseAnchor(panel);
    if (open) { panel.style.removeProperty('position'); panel.style.removeProperty('z-index'); }
  }, () => { if (!slots.has(panel)) releaseAnchor(panel); });
  return run;
};

// `point(closing)` is where its cloud gathers to or scatters from (selectionPanel.js barDustPoint).
// Re-populating an open bar (another line selected) replays nothing; one still leaving comes back in.
export const barIn = (panel, point) => {
  const back = leaving.has(panel);
  const wasHidden = back || panel.style.display !== 'block';
  leaving.delete(panel);
  if (back) {
    for (const a of panel.getAnimations?.() ?? []) if (a !== slots.get(panel)) a.cancel();
    panel.style.visibility = '';
  }
  const scrolledFrom = globalThis.scrollY;
  panel.style.display = 'block';
  panel.style.transformOrigin = 'center bottom';
  if (!wasHidden) return;
  const r = back ? null : panel.getBoundingClientRect?.();   // laid out first: the anchor scrolls on layout
  const shift = back ? 0 : anchorShift(scrolledFrom);
  if (r && isOutOfView(r.top + shift, r.height)) { settleSurface(panel); return; }
  if (shift) undoAnchorShift(panel, scrolledFrom);
  slot(panel, true);
  if (surfaceIn(panel, point(false), { belowChat: true })) return;
  if (genieIn(panel, pointBox(point(false)))) return;
  if (!barGrow(panel)) settleSurface(panel);
};

// A copy flies away (particles, Sliding) or the bar shrinks (Transition), laid out while its space shuts, then hidden
// unless a selection came back. Returns that closing run (`finished`: the page is still again), else null.
export const barOut = (panel, point) => {
  if (leaving.has(panel)) return leaving.get(panel);
  const shown = panel.style.display === 'block';
  const hide = () => {
    settleGenie(panel);
    for (const k of ['display', 'visibility', 'position', 'z-index']) panel.style.removeProperty(k);
    panel.style.display = 'none';
  };
  const r = shown && panel.getBoundingClientRect?.();
  if (!shown || (r && isOutOfView(r.top, r.height))) { settleSurface(panel); hide(); return null; }
  const copyFlies = surfaceOut(panel, point(true), { belowChat: true }) || genieAway(panel, pointBox(point(true)));
  if (copyFlies) panel.style.visibility = 'hidden';
  else barShrink(panel);
  const run = slot(panel, false);
  if (!run) { hide(); return null; }
  leaving.set(panel, run);
  run.finished.then(() => {
    if (leaving.get(panel) !== run) return;
    leaving.delete(panel);
    panel.getAnimations?.().forEach((a) => a.cancel());
    hide();
  }, () => {});
  return run;
};
