// The points panel's fold. Under particles the panel IS its dust, as the desktop's is
// (DockChrome::panelSurfaceFlight): its card is not painted, its header and table hold their open
// boxes as the picture the grains leave or form over, and the layout slides beneath on the one slide
// both apps read from config/motion.json (animations/collapse.css; desktop setPanelShown).
import { dustEnabled, motionFlow, motionMs, motionReduced } from '../motion/motionPrefs.js';
import { sweepDust } from '../motion/surface/tiles.js';
import { FOLD_INSTANT_CLASS, FOLD_POURED, foldBox, foldDust, rectCenter } from '../motion/control/tips.js';
import { TUNE } from '../motion/tune.js';
import { genieEnabled, genieIn, genieOut } from '../motion/genie/window.js';
import { surfaceIn, surfaceOut } from '../motion/surface/surfaces.js';
import { isStacked } from '../../utils.js';

const COLLAPSED = 'coord-collapsed';
const FOLDING = 'coord-folding';
export const VEILED_CLASS = 'coord-veiled';
const UNDER_COPY = 'coord-under-copy';
// The grains' flight, the layout's slide (under the veil or not) and the content fade; closing is no
// slower than opening (user report). The desktop reads the same keys (app/chrome/PanelSlide.hpp).
export const PANEL_DUST_IN_MS = TUNE.PANEL_DUST_IN_MS;
export const PANEL_DUST_OUT_MS = TUNE.PANEL_DUST_OUT_MS;
export const PANEL_SLIDE_IN_MS = TUNE.PANEL_SLIDE_IN_MS;
export const PANEL_SLIDE_OUT_MS = TUNE.PANEL_SLIDE_OUT_MS;
export const PANEL_FADE_MS = TUNE.PANEL_FADE_MS;
// The CSS each clock drives (animations/collapse.css, layout/coord/panel.css), set on the panel.
export const PANEL_CLOCK_VARS = Object.freeze({
  '--panel-slide-ms': PANEL_SLIDE_IN_MS, '--panel-slide-out-ms': PANEL_SLIDE_OUT_MS,
  '--panel-fade-ms': PANEL_FADE_MS,
});
// Sliding's home: a strip on the column's right edge level with the chevron, as the desktop's (DockChrome::pourPanel
// lands on the chevron past the panel's edge): the column folds sideways into it, never up through its own card.
const edgeHome = (panel, toggle) => () => {
  const p = panel.getBoundingClientRect();
  const t = (toggle ?? panel).getBoundingClientRect();
  return { left: p.left + p.width, top: t.top, width: 2, height: Math.max(2, t.height) };
};

// Stacked, the list folds its height on the slide's clock while .coord-folding keeps it displayed and clipped
// (animations/responsive.css); folded, it holds an inline 0: the late display flip would show it whole for a beat.
const foldEase = () => globalThis.getComputedStyle?.(document.documentElement).getPropertyValue('--fold-ease').trim() || 'ease-out';
const foldHeight = (body, panel, hidden, ms, running) => {
  // Opened, the list stands below the fold as often as not: the page follows it (user report).
  const show = () => { if (!hidden) try { panel.scrollIntoView?.({ block: 'nearest', behavior: ms ? 'smooth' : 'instant' }); } catch { /* decoration */ } };
  const midway = running?.playState === 'running' ? `${body.getBoundingClientRect().height}px` : null;
  running?.cancel();
  body.style.height = '';
  const open = `${body.offsetHeight || 0}px`;
  const [from, to] = [midway ?? (hidden ? open : '0px'), hidden ? '0px' : open];
  if (!ms || open === '0px' || typeof body.animate !== 'function') { body.style.height = hidden ? '0px' : ''; show(); return null; }
  body.style.height = from;   // the flight's first frame is the next one: pinned till then
  const f = body.animate([{ height: from }, { height: to }], { duration: ms, easing: foldEase() });
  f.finished.then(() => { body.style.height = hidden ? '0px' : ''; show(); }, () => {});
  return f;
};

// Stacked, the list's picture flies into (or out of) the chevron as its height folds: grains under the particle
// modes, a pour under Sliding and Neon (desktop NarrowLayout::flyFold); Transition is the fold alone.
const flyStacked = (body, chevron, hidden, ms, running) => {
  if (!ms || !chevron || running?.playState === 'running') return;
  const held = body.style.height;
  body.style.height = '';   // its open box, measured and photographed before it folds from (or to) 0
  const r = body.getBoundingClientRect();
  if (r.width >= 8 && r.height >= 8) {
    const dust = () => ({ box: { left: r.left, top: r.top, width: r.width, height: r.height },
      ms: hidden ? PANEL_DUST_OUT_MS : PANEL_DUST_IN_MS, belowChat: true, picture: true });
    if (!genieEnabled()) (hidden ? surfaceOut : surfaceIn)(body, rectCenter(chevron), dust());
    else if (hidden) genieOut(body, chevron, null, { ms });
    else genieIn(body, chevron, { ms, keep: false, follow: body });   // the page scrolls as the list grows: the picture rides it
  }
  body.style.height = held;
};

const span = (a, b) => {
  const left = Math.min(a.left, b.left);
  const top = Math.min(a.top, b.top);
  return { left, top, width: Math.max(a.left + a.width, b.left + b.width) - left,
           height: Math.max(a.top + a.height, b.top + b.height) - top };
};
const pin = (el, box, as = 'pin') => {
  for (const k of ['left', 'top', 'width', 'height']) el.style.setProperty(`--${as}-${k}`, `${box[k]}px`);
};
// The open card's own look, read before the veil clears it, for the stand-in pinned under the picture
// (animations/collapse.css .coord-veiled::before): the card stays whole while its dust flies, nothing pops after.
const CARD_LOOK = ['background', 'border-width', 'border-style', 'border-color', 'border-radius', 'box-shadow', 'backdrop-filter', 'clip-path'];
const holdCardLook = (panel, box) => {
  const wasShut = panel.classList.contains(COLLAPSED);
  panel.classList.add(FOLD_INSTANT_CLASS);
  panel.classList.remove(COLLAPSED);
  const under = getComputedStyle(panel, '::before');
  const look = under.content && under.content !== 'none' ? under : getComputedStyle(panel);   // a skin's card may be the ::before (vice's cut)
  for (const k of CARD_LOOK) panel.style.setProperty(`--veil-${k}`, look.getPropertyValue(k));
  panel.classList.toggle(COLLAPSED, wasShut);
  void panel.offsetWidth;   // the revert lands while the transitions are off, or the width's slide never starts
  panel.classList.remove(FOLD_INSTANT_CLASS);
  pin(panel, box, 'pin-card');
};

// Transition's fold: a copy of the open card slides right into the rail (or back out of it), cut at the rail's left
// edge, over the panel folding beneath it. Ids are kept for its styles; the panel comes first, so lookups find it.
const slideCard = (panel, body, ms, hidden) => {
  const r = foldBox(panel, panel, COLLAPSED, false, FOLD_INSTANT_CLASS);
  const rail = foldBox(panel, panel, COLLAPSED, true, FOLD_INSTANT_CLASS);
  if (!r || !rail || typeof panel.animate !== 'function') return null;
  const copy = panel.cloneNode(true);
  copy.inert = true;
  copy.setAttribute('aria-hidden', 'true');
  copy.classList.remove(COLLAPSED, FOLDING, VEILED_CLASS, UNDER_COPY);
  copy.classList.add(FOLD_INSTANT_CLASS);   // or the table's entrance fade plays again on the copy
  Object.assign(copy.style, { position: 'fixed', left: `${r.left}px`, top: `${r.top}px`, width: `${r.width}px`,
    height: `${r.height}px`, margin: '0', pointerEvents: 'none' });
  copy.querySelector('#toggle-coord-panel')?.style.setProperty('visibility', 'hidden');
  document.body.appendChild(copy);
  const list = copy.querySelector('#coord-body');
  if (list) list.scrollTop = body.scrollTop;
  const open = { transform: 'none', clipPath: 'inset(0 0 0 0)' };
  const shut = { transform: `translateX(${Math.max(0, rail.left - r.left)}px)`, clipPath: `inset(0 ${r.width}px 0 0)` };
  const a = copy.animate(hidden ? [open, shut] : [shut, open], { duration: ms, easing: foldEase(), fill: 'forwards' });
  const done = () => copy.remove();
  a.finished.then(done, done);
  return a;
};

// Returns `fold(hidden)`, which plays the panel into (or out of) its rail.
export function createCoordFold(panel, header, body) {
  for (const [name, ms] of Object.entries(PANEL_CLOCK_VARS)) panel.style.setProperty(name, `${ms}ms`);
  let timer = 0;
  let lift = null;   // the stacked list's height run
  let away = null;   // Transition's fold: the card's sliding copy
  // One class off, flushed, then the other, so the table's `display` never changes on the way: a
  // collapsed table dropped last kept it in the rail for its allow-discrete fade, and an open
  // one held out last came back through its @starting-style fade, a beat of empty panel.
  const settle = (hidden) => {
    const [first, then] = hidden ? [VEILED_CLASS, FOLDING] : [FOLDING, VEILED_CLASS];
    panel.classList.remove(first);
    void getComputedStyle(body).display;
    panel.classList.remove(then);
  };
  return (hidden) => {
    clearTimeout(timer);
    away?.cancel();
    away = null;
    panel.classList.remove(VEILED_CLASS, FOLDING, UNDER_COPY);
    if (hidden) sweepDust(panel);
    const still = motionReduced();
    const slideMs = hidden ? PANEL_SLIDE_OUT_MS : PANEL_SLIDE_IN_MS;
    const chevron = panel.querySelector('#toggle-coord-panel') ?? header;
    if (isStacked()) {   // photographed open: before it collapses, or once it is laid out open again
      const slide = still ? 0 : slideMs;
      // Opening, it is photographed laid out open: a skin's card padding (vice's) snaps rather than slides from the rail's.
      if (!hidden) panel.classList.add(FOLD_INSTANT_CLASS);
      if (!hidden) panel.classList.remove(COLLAPSED);
      panel.classList.add(FOLDING);
      flyStacked(body, chevron, hidden, slide, lift);
      if (!hidden) { void panel.offsetWidth; panel.classList.remove(FOLD_INSTANT_CLASS); }
      panel.classList.toggle(COLLAPSED, hidden);
      lift = foldHeight(body, panel, hidden, motionMs(slide), lift);
      timer = setTimeout(() => panel.classList.remove(FOLDING), motionMs(slide));
      return;
    }
    const head = still ? null : foldBox(header, panel, COLLAPSED, false, FOLD_INSTANT_CLASS);
    const table = still ? null : foldBox(body, panel, COLLAPSED, false, FOLD_INSTANT_CLASS);
    // The card's flight is the card as it stands, never the column below it (user report).
    const card = head && table ? foldBox(panel, panel, COLLAPSED, false, FOLD_INSTANT_CLASS) : null;
    if (card && dustEnabled()) holdCardLook(panel, card);   // only a dust flight veils the card
    if (!still && motionFlow() === 'transition') away = slideCard(panel, body, motionMs(slideMs), hidden);
    const flew = foldDust(panel, panel, COLLAPSED, hidden, 'right', {
      box: head && table && (card ? span(card, span(head, table)) : span(head, table)), inMs: PANEL_DUST_IN_MS, outMs: PANEL_DUST_OUT_MS,
      picture: true, edge: true, toggle: () => panel.classList.toggle(COLLAPSED, hidden),
      home: edgeHome(panel, chevron), pourMs: slideMs,
    });
    if (flew === FOLD_POURED) return;   // Sliding: hidden under its picture, the width slides on its own
    panel.classList.add(FOLDING);
    if (flew && head && table) {
      pin(header, head);
      pin(body, table);
      panel.classList.add(VEILED_CLASS);
      // Closing, the rail is back as the last grains go; opening, the card as the slide lands.
      timer = setTimeout(settle, motionMs(hidden ? PANEL_DUST_OUT_MS : PANEL_SLIDE_IN_MS), hidden);
      return;
    }
    if (away && !hidden) {   // shown as its copy lands, in the same frame: a see-through card (feelstencil's) shows its fade-in
      panel.classList.add(UNDER_COPY);   // the copy IS the card: the panel's own, sliding a header high beneath, would double it
      const shown = () => {
        panel.classList.add(FOLD_INSTANT_CLASS);
        panel.classList.remove(FOLDING, UNDER_COPY);
        void panel.offsetWidth;
        panel.classList.remove(FOLD_INSTANT_CLASS);
      };
      away.finished.then(shown, () => {});
      return;
    }
    // The table is held out of the layout for half the slide (.coord-folding, animations/collapse.css),
    // by when the out-sine ease is ~70% done.
    timer = setTimeout(() => panel.classList.remove(FOLDING), still ? 0 : motionMs(slideMs / 2));
  };
}
