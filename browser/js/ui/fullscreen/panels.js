import { motionMs } from '../motion/motionPrefs.js';
import { SURFACE_DRIVEN_CLASS, SURFACE_IN_MS, dockAwayPoint } from '../motion/surface/motion.js';
import { settleSurface, surfaceIn, surfaceOut } from '../motion/surface/surfaces.js';
import { FOLD_DUST_OUT_MS, FOLD_POURED } from '../motion/control/tips.js';
import { genieEnabled, genieIn, genieOut, settleGenie } from '../motion/genie/window.js';
import { EVENTS, subscribe } from '../../eventBus/appBus.js';
import { aimListsUp } from '../modal/imageAnchor.js';
import { HANDLE_PX, VISIBLE_CLASS, syncFsTriggers } from './triggers.js';

// The two slide-in panels and their auto-hide timers; the hover wiring and the resizer drag
// pause them through `pauseControlsHide` / `pausePointsHide`. Each comes and goes as dust past
// its own edge, the fold the toolbar rows and the points panel play (toolbar.js, mainContent.js).
const HIDE_GRACE_MS = 400;
// The list gathers on the coord panel's clock (mainContent.js), the strip on the toolbar's.
export const POINTS_DUST_IN_MS = 460;
// The selection overlay's own top slide (components/fullscreen.css).
const SELECTION_TOP_MS = 260;
const LEAVING_CLASS = 'fs-panel-leaving';   // the whole exit, poured or dusted (modal/imageAnchor.js toolbarAway)

// The overlay rides under the revealed strip and at the top edge without it.
const placeSelectionOverlay = (fsControlsPanel, ctrlsVisible) => {
  const fsSel = document.getElementById('fs-selection-panel');
  if (!fsSel || fsSel.style.display === 'none') return;
  fsSel.style.top = ctrlsVisible ? fsControlsPanel.offsetHeight + 'px' : '0px';   // offsetHeight: no transform in it
  requestAnimationFrame(syncFsTriggers);
};

// The box a fixed panel holds once revealed: the offsets, never the client rect, which carries
// the slide's transform. The list's box takes in its drag handle, so the motes cover that too.
const revealedBox = (panel, dock) => {
  const box = { left: panel.offsetLeft, top: panel.offsetTop, width: panel.offsetWidth, height: panel.offsetHeight };
  if (dock === 'right') { box.left -= HANDLE_PX; box.width += HANDLE_PX; }
  return box.width >= 8 && box.height >= 8 ? box : null;
};

// Sliding's home, a 24px strip just past the edge the panel hangs from, where the pointer crossed it:
// the strip at the pointer's x, the list at its y (desktop DockChromePour edgePoint); mid-edge without one.
const along = (v, lo, len) => Math.min(Math.max(Number.isFinite(v) ? v : lo + len / 2, lo + 12), lo + len - 12);
const EDGE_HOME = Object.freeze({
  top: (b, p) => b && { left: along(p?.x, b.left, b.width) - 12, top: b.top - 2, width: 24, height: 2 },
  right: (b, p) => b && { left: b.left + b.width, top: along(p?.y, b.top, b.height) - 12, width: 2, height: 24 },
});
const edgeHome = (panel, dock, p) => EDGE_HOME[dock](revealedBox(panel, dock), p);

// The panel's own CSS slide: `.dust-driven` stills the transform, and the dust measure snaps it even
// when it declines. A reveal re-arms it from the hidden pose, or the class change would land it unslid.
const cssSlide = (panel, hiding) => {
  panel.classList.add(SURFACE_DRIVEN_CLASS);
  if (!hiding) panel.classList.remove(VISIBLE_CLASS);
  void panel.offsetWidth;
  panel.classList.remove(SURFACE_DRIVEN_CLASS);
  if (!hiding) panel.classList.add(VISIBLE_CLASS);
};

// FOLD_POURED while Sliding's picture flies (`landed` runs as it does), true while the motes fly,
// false once the reveal is handed back to the CSS slide (Transition, or the motion off).
export const panelDust = (panel, dock, hiding, inMs = SURFACE_IN_MS, landed = null, pointer = null) => {
  if (genieEnabled()) {
    panel.classList.add(SURFACE_DRIVEN_CLASS);   // the picture is the motion: no slide beneath it
    const home = edgeHome(panel, dock, pointer);
    if (home && (hiding ? genieOut(panel, home, landed) : genieIn(panel, home, { keep: false }))) return FOLD_POURED;
  }
  const box = revealedBox(panel, dock);
  const away = box && dockAwayPoint(box, dock);
  const flew = (hiding ? surfaceOut : surfaceIn)(panel, away || null, { box, ms: hiding ? FOLD_DUST_OUT_MS : inMs });
  if (!flew) cssSlide(panel, hiding);
  return flew;
};

// One panel's reveal, auto-hide and flight, closed over its own timer and shown flag. `before`
// runs on each edge ahead of the dust, `after` once the hidden state has landed.
const makeFsPanel = ({ panel, dock, inMs, dust, before = () => {}, after = () => {} }) => {
  let hideTimer = null;
  let shown = false;
  let pointer = null;   // where the pointer last crossed a band or the panel, client px
  const at = (e) => { if (Number.isFinite(e?.clientX)) pointer = { x: e.clientX, y: e.clientY }; };
  const show = (e) => {
    at(e); clearTimeout(hideTimer);
    before(true);   // before the class, so the CSS transitions start together
    panel.classList.remove(LEAVING_CLASS);
    panel.classList.add(VISIBLE_CLASS);
    if (!shown) dust(panel, dock, false, inMs, null, pointer);
    shown = true;
    syncFsTriggers();
  };
  const hide = (e) => {
    at(e); clearTimeout(hideTimer);
    hideTimer = setTimeout(() => {
      before(false);
      panel.classList.add(LEAVING_CLASS);
      // The panel keeps its box for the whole out-flight; the class goes with the last motes or the picture.
      const drop = () => { panel.classList.remove(VISIBLE_CLASS, LEAVING_CLASS); syncFsTriggers(); after(); };
      const played = shown && dust(panel, dock, true, undefined, drop, pointer);
      shown = false;
      if (played === FOLD_POURED) return;
      if (played) hideTimer = setTimeout(drop, motionMs(FOLD_DUST_OUT_MS));
      else drop();
    }, HIDE_GRACE_MS);
  };
  // A cursor back on a panel still dissolving brings it back, as the slide used to reverse.
  const pause = (e) => { if (shown) clearTimeout(hideTimer); else show(e); };
  // Leaving fullscreen: whatever is in the air goes with the mode (desktop: stopDustClouds).
  const settle = () => {
    clearTimeout(hideTimer);
    shown = false;
    settleSurface(panel);
    settleGenie(panel);
    panel.classList.remove(VISIBLE_CLASS, LEAVING_CLASS);
  };
  return { show, hide, pause, settle };
};

export const createFsPanels = ({ fsControlsPanel, fsPointsPanel, showPoints, dust = panelDust }) => {
  const controls = makeFsPanel({
    panel: fsControlsPanel, dock: 'top', inMs: SURFACE_IN_MS, dust,
    before: (revealing) => { placeSelectionOverlay(fsControlsPanel, revealing); if (!revealing) aimListsUp(fsControlsPanel); },
    after: () => setTimeout(syncFsTriggers, motionMs(SELECTION_TOP_MS)),   // …again once the overlay has landed
  });
  const points = makeFsPanel({
    panel: fsPointsPanel, dock: 'right', inMs: POINTS_DUST_IN_MS, dust,
    before: (revealing) => { if (revealing) showPoints(); },
  });
  const reset = () => { controls.settle(); points.settle(); syncFsTriggers(); };
  // The overlay under the revealed strip keeps the strip up as the strip itself does: the band spans neither (triggers.js).
  const fsSel = document.getElementById?.('fs-selection-panel');
  fsSel?.addEventListener?.('mouseenter', controls.pause);
  fsSel?.addEventListener?.('mouseleave', controls.hide);
  // The bands and the panels follow the canvas as a chat opens, closes, docks or resizes beside
  // it, and take their places on the way into fullscreen, ahead of any reveal.
  const chat = document.querySelector?.('stencil-chat-panel');
  if (typeof ResizeObserver !== 'undefined') {
    const ro = new ResizeObserver(() => syncFsTriggers());
    for (const n of [document.getElementById?.('canvas-viewport'), chat]) if (n) ro.observe(n);
  }
  // A close is announced only once its dust has settled; the class says it is leaving now.
  if (chat && typeof MutationObserver !== 'undefined')
    new MutationObserver(() => syncFsTriggers()).observe(chat, { attributes: true, attributeFilter: ['class'] });
  subscribe(EVENTS.chatLayoutChanged, () => syncFsTriggers());
  subscribe(EVENTS.fullscreenChanged, () => (typeof requestAnimationFrame === 'function'
    ? requestAnimationFrame(syncFsTriggers) : syncFsTriggers()));

  return {
    showControlsPanel: controls.show, hideControlsPanel: controls.hide,
    showPointsPanel: points.show, hidePointsPanel: points.hide,
    pauseControlsHide: controls.pause, pausePointsHide: points.pause, reset,
  };
};
