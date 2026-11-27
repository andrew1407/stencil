// The fullscreen reveal bands and where the panels stand: each band lies along the canvas's own edge, and the strip,
// the selection overlay, the points list and its handle take the canvas's columns, clear of a chat docked beside it.
// The panels' reveal and flight are panels.js. Desktop twin: app/view/FullscreenController.hpp.

// The reveal band, the desktop's PANEL_REVEAL_PX. A revealed panel is its own keep-zone, so its
// band shrinks into the panel's padding and never covers a control.
export const FS_TRIGGER_PX = 28;
const REVEALED_TRIGGER_PX = 8;
// The drag handle's strip at the list's left edge (#fs-panel-resizer): dusted with the list.
export const HANDLE_PX = 10;
export const VISIBLE_CLASS = 'fs-panel-visible';

// A fixed box by its layout offsets: the client rect carries the entrance's stretch transform.
const layoutBox = (el) => {
  if (!el?.getBoundingClientRect) return null;
  if (globalThis.getComputedStyle?.(el)?.position !== 'fixed') return el.getBoundingClientRect();
  const left = el.offsetLeft, top = el.offsetTop;
  return { left, top, right: left + el.offsetWidth, width: el.offsetWidth, height: el.offsetHeight };
};

// A chat on its way out keeps its box until its dust settles; the panels give it up at once.
const dockedChat = (chat) => (chat?.classList?.contains('chat-open') && !chat.classList.contains('chat-closing') ? chat : null);

// The canvas's box less a chat docked over its left or right side; null when either is unmeasured.
export const canvasSpan = (viewport, chat) => {
  const vp = layoutBox(viewport);
  if (!vp || !(vp.width > 0 && vp.height > 0)) return null;
  let { left, right } = vp;
  const c = layoutBox(dockedChat(chat));
  if (c && c.width > 0 && c.height > 0) {
    if (c.left <= left + 1 && c.right < right) left = Math.max(left, c.right);
    else if (c.right >= right - 1 && c.left > left) right = Math.min(right, c.left);
  }
  return { left, right, top: vp.top, width: right - left, height: vp.height };
};

// The strip and the selection overlay under it take the canvas's own columns, as the desktop's tool rows stop at a
// docked chat; in px even when they are the window's, as a width the stylesheet leaves auto cannot ease to the next.
const placeAcross = (el, span) => {
  if (!el) return;
  const winW = globalThis.window?.innerWidth;
  const placed = !!(span && winW);
  const left = placed ? Math.max(0, Math.round(span.left)) : 0;
  const right = placed ? Math.min(winW, Math.round(span.right)) : 0;
  el.style.left = placed ? `${left}px` : '';
  el.style.width = placed ? `${right - left}px` : '';
};

// The list and its handle keep their stylesheet offsets from the right, shifted by a chat docked
// there (--fs-dock-right, components/fullscreen.css); nothing is set while no chat is in the way.
const placeAtRight = (el, span) => {
  if (!el) return;
  const winW = globalThis.window?.innerWidth;
  const off = span && winW ? Math.max(0, winW - Math.round(span.right)) : 0;
  if (off > 0) el.style.setProperty('--fs-dock-right', `${off}px`);
  else el.style.removeProperty('--fs-dock-right');
};

// Placed only in fullscreen: outside it the viewport's columns are the page's, not the window's.
const placePanels = (el, span, fsSel, sel) => {
  const placed = document.body?.classList?.contains('fullscreen-mode') ? span : null;
  placeAcross(el('fs-controls-panel'), placed);
  placeAcross(fsSel, placed);
  placeAtRight(el('fs-points-panel'), placed);
  placeAtRight(el('fs-panel-resizer'), placed);
  // The list's tabs clear the overlay where its top is going (it eases there), not where it stands.
  const selBottom = sel && Math.round((parseFloat(fsSel.style.top) || 0) + fsSel.offsetHeight);
  el('fs-points-panel')?.parentElement?.style.setProperty('--fs-sel-bottom', `${selBottom}px`);
};

// With the strip away the top band also spans a shown selection overlay at the top edge; revealed, the strip and the
// overlay under it keep it up (panels.js), so the band covers neither. Both bands lie along the canvas's own edges.
const sizeBands = (el, span, sel) => {
  const band = (panel) => (panel?.classList.contains(VISIBLE_CLASS) ? REVEALED_TRIGGER_PX : FS_TRIGGER_PX);
  const list = el('fs-points-panel');
  const topRight = span && list?.classList.contains(VISIBLE_CLASS)
    ? Math.min(span.right, list.offsetLeft - HANDLE_PX) : span?.right;
  const top = el('fs-top-trigger');
  if (top) {
    const strip = el('fs-controls-panel');
    top.style.height = (strip?.classList.contains(VISIBLE_CLASS) ? REVEALED_TRIGGER_PX : Math.max(FS_TRIGGER_PX, sel)) + 'px';
    top.style.left = span ? `${Math.round(span.left)}px` : '';
    top.style.width = span ? `${Math.round(Math.max(0, topRight - span.left))}px` : '';
    top.style.right = span ? 'auto' : '';
  }
  const right = el('fs-right-trigger');
  if (right) {
    right.style.width = band(el('fs-points-panel')) + 'px';
    right.style.right = span ? `${Math.round(window.innerWidth - span.right)}px` : '';
    right.style.top = span ? `${Math.round(span.top)}px` : '';
    right.style.height = span ? `${Math.round(span.height)}px` : '';
    right.style.bottom = span ? 'auto' : '';
  }
};

export const syncFsTriggers = () => {
  const el = (id) => document.getElementById(id);
  const fsSel = el('fs-selection-panel');
  const sel = fsSel && fsSel.style.display !== 'none' ? fsSel.getBoundingClientRect().bottom : 0;
  const span = canvasSpan(el('canvas-viewport'), document.querySelector?.('stencil-chat-panel'));
  placePanels(el, span, fsSel, sel);
  sizeBands(el, span, sel);
};
