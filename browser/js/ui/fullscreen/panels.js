import { motionMs } from '../motion/motionPrefs.js';
import { SURFACE_DRIVEN_CLASS, SURFACE_IN_MS, dockAwayPoint } from '../motion/surface/motion.js';
import { settleSurface, surfaceIn, surfaceOut } from '../motion/surface/surfaces.js';
import { FOLD_DUST_OUT_MS, FOLD_POURED } from '../motion/control/tips.js';
import { genieEnabled, genieIn, genieOut, settleGenie } from '../motion/genie/window.js';
import { EVENTS, subscribe } from '../../eventBus/appBus.js';
import { aimListsUp } from '../modal/imageAnchor.js';
import { anyPopoverOpen } from '../modal/registry.js';
import { HANDLE_PX, VISIBLE_CLASS, chatEdge, syncFsTriggers } from './triggers.js';

// The two slide-in panels and their auto-hide timers; the hover wiring and the resizer drag
// pause them through `pauseControlsHide` / `pausePointsHide`. Each comes and goes as dust past
// its own edge, the fold the toolbar rows and the points panel play (toolbar.js, mainContent.js).
const HIDE_GRACE_MS = 400;
// The list gathers on the coord panel's clock (mainContent.js), the strip on the toolbar's.
export const POINTS_DUST_IN_MS = 460;
// The selection overlay's own top slide (components/fullscreen.css).
const SELECTION_TOP_MS = 260;
export const LEAVING_CLASS = 'fs-panel-leaving';   // the whole exit, poured or dusted (modal/imageAnchor.js toolbarAway)

// The overlay rides under the revealed strip, and at the strip's top edge (below a chat docked there) without it.
const placeSelectionOverlay = (fsControlsPanel, ctrlsVisible) => {
  const fsSel = document.getElementById('fs-selection-panel');
  if (!fsSel || fsSel.style.display === 'none') return;
  // offsetTop / offsetHeight: no transform in them
  fsSel.style.top = (fsControlsPanel.offsetTop || 0) + (ctrlsVisible ? fsControlsPanel.offsetHeight : 0) + 'px';
  requestAnimationFrame(syncFsTriggers);
};

// The box a fixed panel holds once revealed: the offsets, never the client rect, which carries
// the slide's transform. The list's box takes in its drag handle, so the motes cover that too.
const revealedBox = (panel, dock) => {
  const box = { left: panel.offsetLeft, top: panel.offsetTop, width: panel.offsetWidth, height: panel.offsetHeight };
  if (dock === 'right' && panel.id === 'fs-points-panel') { box.left -= HANDLE_PX; box.width += HANDLE_PX; }
  return box.width >= 8 && box.height >= 8 ? box : null;
};

// Sliding's home, a 24px strip just past the edge the panel hangs from, where the pointer crossed it:
// the strip at the pointer's x, the list at its y (desktop DockChromePour edgePoint); mid-edge without one.
const along = (v, lo, len) => Math.min(Math.max(Number.isFinite(v) ? v : lo + len / 2, lo + 12), lo + len - 12);
const EDGE_HOME = Object.freeze({
  top: (b, p) => b && { left: along(p?.x, b.left, b.width) - 12, top: b.top - 2, width: 24, height: 2 },
  right: (b, p) => b && { left: b.left + b.width, top: along(p?.y, b.top, b.height) - 12, width: 2, height: 24 },
  left: (b, p) => b && { left: b.left - 2, top: along(p?.y, b.top, b.height) - 12, width: 2, height: 24 },
  bottom: (b, p) => b && { left: along(p?.x, b.left, b.width) - 12, top: b.top + b.height, width: 24, height: 2 },
});

// The box a group of panels revealed together holds (an unpinned chat beside its edge's panel): one block,
// so each member's flight leaves from and returns to the group's outer edge. Null when none measures.
export const unionBox = (panels, dock) => {
  const boxes = panels.map((p) => revealedBox(p, dock)).filter(Boolean);
  if (!boxes.length) return null;
  const left = Math.min(...boxes.map((b) => b.left)), top = Math.min(...boxes.map((b) => b.top));
  const right = Math.max(...boxes.map((b) => b.left + b.width)), bottom = Math.max(...boxes.map((b) => b.top + b.height));
  return { left, top, width: right - left, height: bottom - top };
};

// The panel's own CSS slide: `.dust-driven` stills the transform, and the dust measure snaps it even
// when it declines. A reveal re-arms it from the hidden pose, or the class change would land it unslid.
const cssSlide = (panel, hiding) => {
  panel.classList.add(SURFACE_DRIVEN_CLASS);
  if (!hiding) panel.classList.remove(VISIBLE_CLASS);
  void panel.offsetWidth;
  panel.classList.remove(SURFACE_DRIVEN_CLASS);
  if (!hiding) panel.classList.add(VISIBLE_CLASS);
};

// Where the motes leave for and come from: past the edge, or at its middle when a pinned chat docked there stands
// between it and the window's (desktop DockChrome::chatStandsAt); far past it they flew inside the chat (user report).
export const awayFrom = (box, dock, chat = document.querySelector?.('stencil-chat-panel')) => {
  const edge = chatEdge(chat);
  return box && dockAwayPoint(box, dock, edge && !edge.autohide && edge.side === dock ? 0.5 : undefined);
};

// FOLD_POURED while Sliding's picture flies (`landed` runs as it does), true while the motes fly,
// false once the reveal is handed back to the CSS slide (Transition, or the motion off). `outer`: the group's
// box (unionBox), whose edge the flight leaves from instead of the panel's own.
export const panelDust = (panel, dock, hiding, inMs = SURFACE_IN_MS, landed = null, pointer = null, outer = null) => {
  const box = revealedBox(panel, dock);
  const edgeBox = outer || box;
  if (genieEnabled()) {
    panel.classList.add(SURFACE_DRIVEN_CLASS);   // the picture is the motion: no slide beneath it
    const home = EDGE_HOME[dock](edgeBox, pointer);
    if (home && (hiding ? genieOut(panel, home, landed) : genieIn(panel, home, { keep: false }))) return FOLD_POURED;
  }
  const away = awayFrom(edgeBox, dock);
  const flew = (hiding ? surfaceOut : surfaceIn)(panel, away || null, { box, ms: hiding ? FOLD_DUST_OUT_MS : inMs });
  if (!flew) cssSlide(panel, hiding);
  return flew;
};

// One panel's reveal, auto-hide and flight. `dock` may be a function (a chat's edge moves); while `holds()` the hide
// waits, re-asked each grace; `setFlight` answers a group's shared { outer, inMs }, or null when it flies alone.
export const makeFsPanel = ({ panel, dock, inMs, dust, before = () => {}, after = () => {}, holds = () => false }) => {
  const edge = () => (typeof dock === 'function' ? dock() : dock);
  let flight = () => null;
  let hideTimer = null;
  let dropTimer = null;   // the out-flight's end; a later hide never cancels it, a take-over does
  let shown = false;
  let gone = 0;   // bumped by every exit and every take-over: an exit's late drop only ends its own leave
  let leaving = false;   // its exit still plays: out of reach of every band until it has gone
  let pointer = null;   // where the pointer last crossed a band or the panel, client px
  const at = (e) => { if (Number.isFinite(e?.clientX)) pointer = { x: e.clientX, y: e.clientY }; };
  const show = (e) => {
    at(e);
    if (leaving) return;   // hovered back mid-exit it blinked in and went (user report)
    clearTimeout(hideTimer);
    before(true);   // before the class, so the CSS transitions start together
    panel.classList.remove(LEAVING_CLASS);
    panel.classList.add(VISIBLE_CLASS);
    const f = shown ? null : flight();
    if (!shown) dust(panel, edge(), false, f?.inMs ?? inMs, null, pointer, f?.outer ?? null);
    shown = true;
    syncFsTriggers();
  };
  const hide = (e) => {
    at(e); clearTimeout(hideTimer);
    hideTimer = setTimeout(() => {
      if (leaving) return;   // already on its way: a second exit would cut the first short
      if (holds()) { hide(); return; }
      before(false);
      panel.classList.add(LEAVING_CLASS);
      leaving = shown;
      // The panel keeps its box for the whole out-flight; the class goes with the last motes or the picture.
      const own = ++gone;
      const drop = () => {
        if (own !== gone) return;
        leaving = false; panel.classList.remove(VISIBLE_CLASS, LEAVING_CLASS); syncFsTriggers(); after();
      };
      const played = shown && dust(panel, edge(), true, undefined, drop, pointer, flight()?.outer ?? null);
      shown = false;
      if (played === FOLD_POURED) return;
      if (played) dropTimer = setTimeout(drop, motionMs(FOLD_DUST_OUT_MS));
      else drop();
    }, HIDE_GRACE_MS);
  };
  // The pointer back on a panel within its grace keeps it; one already leaving or gone is never brought back by a
  // hover where it stood, only by its edge (a menu reappeared under a pointer resting over a float chat).
  // A neighbour holding it up (a chat docked beside it) does the same: a pending hide is called off, nothing revealed.
  const pause = () => { if (shown) clearTimeout(hideTimer); };
  // Already on screen by other means (the chat it stands for opened, or was just unpinned): shown, no flight.
  const adopt = () => { clearTimeout(hideTimer); clearTimeout(dropTimer); gone++; leaving = false; shown = true; panel.classList.remove(LEAVING_CLASS); panel.classList.add(VISIBLE_CLASS); };
  // Leaving fullscreen: whatever is in the air goes with the mode (desktop: stopDustClouds).
  const settle = () => {
    clearTimeout(hideTimer); clearTimeout(dropTimer); gone++; leaving = false;
    shown = false;
    settleSurface(panel);
    settleGenie(panel);
    panel.classList.remove(VISIBLE_CLASS, LEAVING_CLASS);
  };
  // Its place is gone (an unpinned chat moved to another edge, leaving on its own): not shown, nothing settled.
  const forget = () => { clearTimeout(hideTimer); clearTimeout(dropTimer); gone++; leaving = false; shown = false; panel.classList.remove(VISIBLE_CLASS, LEAVING_CLASS); };
  return { show, hide, pause, keep: pause, adopt, settle, forget, isShown: () => shown, el: panel, ms: inMs, setFlight: (fn) => { flight = fn; } };
};

// A list or a popover the strip or the list opened is still up (control/dropdownMenu.js portals, modal/shell.js
// popovers). Desktop twin: FullscreenMode::fsHoverTick, held while a popup is up.
const stripOpened = (strip) => [...document.querySelectorAll?.('body > .dd-portal') ?? []]
  .some((m) => !m.hidden && strip.contains?.(m.__ddTrigger)) || anyPopoverOpen();

export const createFsPanels = ({ fsControlsPanel, fsPointsPanel, dust = panelDust }) => {
  const controls = makeFsPanel({
    panel: fsControlsPanel, dock: 'top', inMs: SURFACE_IN_MS, dust, holds: () => stripOpened(fsControlsPanel),
    before: (revealing) => { placeSelectionOverlay(fsControlsPanel, revealing); if (!revealing) aimListsUp(fsControlsPanel); },
    after: () => setTimeout(syncFsTriggers, motionMs(SELECTION_TOP_MS)),   // …again once the overlay has landed
  });
  const points = makeFsPanel({ panel: fsPointsPanel, dock: 'right', inMs: POINTS_DUST_IN_MS, dust, holds: () => stripOpened(fsPointsPanel) });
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
    pauseControlsHide: controls.pause, pausePointsHide: points.pause, reset, controls, points,
  };
};
