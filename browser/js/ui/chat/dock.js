import { publish, EVENTS } from '../../eventBus/appBus.js';
import { trackPointer } from './view.js';
import {
  DOCKS, FLOAT_DEFAULT, DRAG_THRESHOLD_PX, DOCK_MIN_SIZE, DOCK_MAX_FRACTION,
  clampFloatRect, resizeFloatRect, dockZoneFor, floatRectAt, openingDock,
} from './geometry.js';
import { createDockZones } from './dockZones.js';
import { flipFrom } from '../motion/flip.js';
import { genieIn } from '../motion/genie/window.js';
import { surfaceOut } from '../motion/surface/surfaces.js';
import { dockAwayPoint } from '../motion/surface/motion.js';
import { CHAT_SURFACE_OUT_MS } from '../motion/control/chatFx.js';

// The panel's box while it is on screen, else null: only a shown panel plays its move.
const shownRect = (host) => (host.classList.contains('chat-open') && !host.classList.contains('chat-closing')
  ? host.getBoundingClientRect() : null);
// The middle of the window edge a docked box stood on, as a point-sized mark (MARK_PX along the edge, 2px deep).
const MARK_PX = 24;
const borderOf = (side) => {
  const vw = window.innerWidth, vh = window.innerHeight;
  if (side === 'left' || side === 'right') return { left: side === 'left' ? 0 : vw - 2, top: vh / 2 - MARK_PX / 2, width: 2, height: MARK_PX };
  return { left: vw / 2 - MARK_PX / 2, top: side === 'top' ? 0 : vh - 2, width: MARK_PX, height: 2 };
};
// Re-formed out of the middle of a window edge where particles fly or Sliding pours: docked, its own edge's; floated,
// the edge it left; any other moving mode carries the box into the new one.
const arriveMoved = (host, from, was, to, playDust, dropped = null) => {
  const side = DOCK_SIDES.includes(to) ? to : was;
  const edge = to === 'float' && dropped ? dropped : DOCK_SIDES.includes(side) ? borderOf(side) : from;
  const at = { x: edge.left + edge.width / 2, y: edge.top + edge.height / 2 };
  if (!playDust(true, at) && !genieIn(host, edge)) flipFrom(host, from);
};

// Unpinned in fullscreen (chat/fsLock.js) and on screen, it leaves through the edge it was at as it moves:
// shown at the new edge it flashed there, before that edge's band ever brought it in (fullscreen/zones.js).
const leaveEdge = (host, from, side) => {
  host.classList.remove('fs-panel-visible', 'fs-panel-leaving');
  surfaceOut(host, dockAwayPoint(from, side), { box: from, ms: CHAT_SURFACE_OUT_MS });
};

const DOCK_SIDES = Object.freeze(['left', 'right', 'top', 'bottom']);
// A docked drag's band: the grabbed extent plus the pointer's travel toward the window's middle.
const draggedBand = (side, at, ev) => (side === 'left' ? at.w + (ev.clientX - at.x) : side === 'right' ? at.w + (at.x - ev.clientX)
  : side === 'top' ? at.h + (ev.clientY - at.y) : at.h + (at.y - ev.clientY));
// A skin's rim (--chat-rim, px) widens a side dock past --chat-size (chat/panel.css): a drag sizes the band alone.
const dockRim = (host) => parseFloat(globalThis.getComputedStyle?.(host)?.getPropertyValue?.('--chat-rim')) || 0;
// --chat-size, cleared from every element that carries it: the stylesheet's band again.
const clearChatSize = (host) => {
  for (const el of [host, document.body, ...document.querySelectorAll('stencil-drop-overlay')]) el.style.removeProperty('--chat-size');
};
// The band a docked chat takes from each window edge; the fullscreen viewport sits beside it, and under an
// unpinned one (chat/fsLock.js), which comes in over the canvas.
const writeDockInsets = (host) => {
  const open = host.classList.contains('chat-open') && !host.classList.contains('chat-fs-autohide');
  const r = open ? host.getBoundingClientRect() : { width: 0, height: 0 };
  for (const side of DOCK_SIDES) {
    const edge = side === 'left' || side === 'right' ? r.width : r.height;
    const px = open && host.classList.contains(`chat-dock-${side}`) ? Math.round(edge) : 0;
    document.body.style.setProperty(`--chat-inset-${side}`, `${px}px`);
  }
};

// Where the chat panel lives: dock edge or float rect, the gestures that change it, and
// the insets a docked panel takes out of the editor column. Session-only by design.
export function createChatDock(deps) {
  const {
    host, resizer, header, floatHandles, playDust, invalidatePillRects, phoneModal, onAdopt, dropOrigin = () => null,
  } = deps;
  let dock = openingDock(), chosen = false;   // closed at load, at the default sizes; `chosen` once the user places it
  const clampRect = (r) => clampFloatRect(r, window.innerWidth, window.innerHeight);
  let floatRect = clampRect(FLOAT_DEFAULT);

  const applyFloatRect = () => Object.assign(host.style, {
    left: `${floatRect.x}px`, top: `${floatRect.y}px`, width: `${floatRect.w}px`, height: `${floatRect.h}px`, right: 'auto', bottom: 'auto',
  });
  const dockBtns = [...host.querySelectorAll('.chat-dock-btn')];
// Announced as an event, not a ResizeObserver: the listeners resize the elements such an
// observer would watch. The notify stack reads these vars to dodge a docked chat.
  const updateNotifyInset = () => {
    invalidatePillRects();
    writeDockInsets(host);
  };
  if (typeof ResizeObserver !== 'undefined') new ResizeObserver(updateNotifyInset).observe(host);
  const announceLayout = () => {
    updateNotifyInset();
    publish(EVENTS.chatLayoutChanged);
  };
// --chat-size does not inherit (panel.css), so it is written on each element that reads it.
  let chatSize = '';
  const applySize = () => {
    if (!chatSize) return;
    for (const el of [host, document.body, ...document.querySelectorAll('stencil-drop-overlay')])
      el.style.setProperty('--chat-size', chatSize);
  };
  const setDock = (mode) => {
    const from = shownRect(host), was = dock;
    const unpinned = host.classList.contains('chat-fs-autohide') && mode !== 'float';
    dock = mode;
    for (const d of DOCKS) host.classList.toggle(`chat-dock-${d}`, d === mode);
    host.removeAttribute('style');
    applySize();
    if (mode === 'float') applyFloatRect();
    for (const b of dockBtns) b.classList.toggle('chat-dock-btn-active', b.dataset.dock === mode);
    if (from && unpinned) { if (host.classList.contains('fs-panel-visible')) leaveEdge(host, from, was); }
    else if (from) arriveMoved(host, from, was, mode, playDust, dropOrigin());
    announceLayout();
  };
// A compact float opened by the popover gestures is transient: once it closes the prior
// layout comes back; only a layout the user chose sticks for the session.
  let compactPopover = false;
  let dockBeforeCompact = dock;
  let floatRectBeforeCompact = null;
// Adopting a layout resets the gesture machine, so an Alt glide cannot closeFromGlide this panel.
  const adoptLayout = () => { compactPopover = false; chosen = true; onAdopt?.(); };
  const restoreFromCompact = () => {
    if (!compactPopover) return;
    compactPopover = false;
    if (floatRectBeforeCompact) floatRect = clampRect(floatRectBeforeCompact);
    setDock(dockBeforeCompact);
  };
  // The placement it already has plays nothing: a second click on Float re-formed the open window.
  for (const b of dockBtns) b.addEventListener('click', () => { adoptLayout(); if (b.dataset.dock !== dock) setDock(b.dataset.dock); });
  const wireGestures = () => {
    const setSize = (px) => {
      const max = (dock === 'top' || dock === 'bottom' ? window.innerHeight : window.innerWidth) * DOCK_MAX_FRACTION;
      const clamped = Math.max(DOCK_MIN_SIZE, Math.min(Math.round(max), Math.round(px)));
      chatSize = clamped + 'px';
      applySize();
    };
// Window-level move/up (pointer capture as an assist) so the resize keeps tracking off
// the 16px handle. One starter for the docked-axis handle and the float-only handles.
    const beginResize = (handle, dir) => (e) => {
      e.preventDefault();
      e.stopPropagation();
      const startX = e.clientX, startY = e.clientY;
      const rect = host.getBoundingClientRect();
      const grabbed = { x: startX, y: startY, w: rect.width - dockRim(host), h: rect.height };
      const start = { ...floatRect };
      adoptLayout();
      try { handle.setPointerCapture(e.pointerId); } catch { /* capture is best-effort */ }
      handle.classList.add('dragging');
// CSS gates other handles' hover affordances on this class.
      host.classList.add('chat-gesturing');
      trackPointer((ev) => {
        if (dock === 'float') {
          floatRect = resizeFloatRect(start, dir, ev.clientX - startX, ev.clientY - startY, window.innerWidth, window.innerHeight);
          applyFloatRect();
        } else setSize(draggedBand(dock, grabbed, ev));
      }, () => {
        handle.classList.remove('dragging');
        host.classList.remove('chat-gesturing');
      });
    };
    resizer.addEventListener('pointerdown', beginResize(resizer, 'se'));
    for (const fh of floatHandles()) fh.addEventListener('pointerdown', beginResize(fh, fh.dataset.dir));
    // A double-click on any of them gives the panel its default size: a dock's band, or a float's box where it stands.
    const resetSize = (e) => {
      e.preventDefault(); e.stopPropagation();
      if (dock === 'float') {
        floatRect = clampRect({ ...floatRect, w: FLOAT_DEFAULT.w, h: FLOAT_DEFAULT.h });
        applyFloatRect();
      } else { chatSize = ''; clearChatSize(host); }
      announceLayout();
    };
    for (const h of [resizer, ...floatHandles()]) h.addEventListener('dblclick', resetSize);

    const zones = createDockZones();
    const armedAt = (ev) => dockZoneFor(floatRect, ev.clientX, ev.clientY, window.innerWidth, window.innerHeight);

// Header = drag handle. Floating moves the window; docked undocks into float at the
// pointer and continues the gesture. Releasing over an edge zone docks there.
    header.addEventListener('pointerdown', (e) => {
      if (e.target.closest('button')) return;
// Phones present the panel as an ordinary modal (components/chat/touch.css).
      if (phoneModal()) return;
      e.preventDefault();
      try { header.setPointerCapture(e.pointerId); } catch { /* capture is best-effort */ }
      const downX = e.clientX, downY = e.clientY;
      let started = false;
      let offX = 0, offY = 0;
      const begin = (ev) => {
        started = true;
        adoptLayout();
        if (dock !== 'float') {
          floatRect = clampRect({ ...floatRect, x: ev.clientX - Math.min(floatRect.w / 2, 140), y: ev.clientY - 14 });
          setDock('float');
        }
        offX = ev.clientX - floatRect.x;
        offY = ev.clientY - floatRect.y;
        header.classList.add('chat-dragging');
        host.classList.add('chat-gesturing');
        zones.show();
      };
      trackPointer((ev) => {
        if (!started) {
          if (Math.abs(ev.clientX - downX) < DRAG_THRESHOLD_PX && Math.abs(ev.clientY - downY) < DRAG_THRESHOLD_PX) return;
          begin(ev);
        }
        floatRect = clampRect({ ...floatRect, x: ev.clientX - offX, y: ev.clientY - offY });
        applyFloatRect();
        zones.highlight(armedAt(ev));
      }, (ev) => {
        header.classList.remove('chat-dragging');
        host.classList.remove('chat-gesturing');
        zones.hide();
        if (!started) return;
        const zone = ev.type === 'pointercancel' ? null : armedAt(ev);
        if (zone) setDock(zone);
      });
    });
  };

  return {
    mode: () => dock,
    setDock: (m) => { chosen ||= m !== dock; setDock(m); }, wireGestures, announceLayout, adoptLayout, restoreFromCompact,
    rect: () => floatRect,
    clampRect,
    floatAt: (x, y) => {
      floatRect = floatRectAt(floatRect, x, y, window.innerWidth, window.innerHeight);
      if (dock === 'float') applyFloatRect();
    },
    fitOpening: () => { if (!chosen && !compactPopover && openingDock() !== dock) setDock(openingDock()); },
    isCompact: () => compactPopover,
    enterCompact: (r) => {
      if (!compactPopover) { dockBeforeCompact = dock; floatRectBeforeCompact = { ...floatRect }; }
      compactPopover = true;
      floatRect = r;
      setDock('float');
    },
  };
}
