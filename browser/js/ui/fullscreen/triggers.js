// The fullscreen reveal bands and where the panels stand: each band lies along the canvas's own edge, and the strip,
// the selection overlay, the points list and its handle take the canvas's columns, clear of a chat docked beside it.
// The panels' reveal and flight are panels.js. Desktop twin: app/view/FullscreenController.hpp.

// The reveal band, the desktop's EDGE_REVEAL_PX. A revealed panel is its own keep-zone, so its
// band shrinks into the panel's padding and never covers a control.
export const FS_TRIGGER_PX = 10;
// The top's is wider (TOP_REVEAL_PX): the last few px reveal the OS menu bar or the browser's own UI first (user report).
export const FS_TOP_TRIGGER_PX = 30;
const REVEALED_TRIGGER_PX = 8;
// The drag handle's strip at the list's left edge (#fs-panel-resizer): dusted with the list.
export const HANDLE_PX = 10;
export const VISIBLE_CLASS = 'fs-panel-visible';
// An unpinned chat (chat/fsLock.js) leaves the canvas whole and comes in from its edge like the panels.
export const AUTOHIDE_CLASS = 'chat-fs-autohide';
const SIDES = ['left', 'right', 'top', 'bottom'];

// A fixed box by its layout offsets: the client rect carries the entrance's stretch transform.
const layoutBox = (el) => {
  if (!el?.getBoundingClientRect) return null;
  if (globalThis.getComputedStyle?.(el)?.position !== 'fixed') return el.getBoundingClientRect();
  const left = el.offsetLeft, top = el.offsetTop;
  return { left, top, right: left + el.offsetWidth, width: el.offsetWidth, height: el.offsetHeight };
};

// A chat on its way out keeps its box until its dust settles; the panels give it up at once.
const openChat = (chat) => (chat?.classList?.contains('chat-open') && !chat.classList.contains('chat-closing') ? chat : null);
const dockedChat = (chat) => (openChat(chat) && !chat.classList.contains(AUTOHIDE_CLASS) ? chat : null);

// The edge an open chat is docked to, its band across it (layout px) and whether it hides; null for a float.
export const chatEdge = (chat) => {
  const c = openChat(chat);
  const side = c && SIDES.find((s) => c.classList.contains(`chat-dock-${s}`));
  if (!side) return null;
  const size = side === 'left' || side === 'right' ? c.offsetWidth : c.offsetHeight;
  return { side, size: Math.max(0, Math.round(size || 0)), autohide: c.classList.contains(AUTOHIDE_CLASS) };
};
// The band a docked chat takes along `side`: a pinned one beside the canvas, an unpinned one over it (the strip and
// the list stand clear of it when it comes in with them); `pinnedAt` counts only a chat that stays.
const bandAt = (edge, side) => (edge?.side === side ? edge.size : 0);
const pinnedAt = (edge, side) => (edge?.autohide ? 0 : bandAt(edge, side));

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
// docked chat, and stand below a chat docked on top; in px even when they are the window's, as a width the
// stylesheet leaves auto cannot ease to the next.
const placeAcross = (el, span, top) => {
  if (!el) return;
  const winW = globalThis.window?.innerWidth;
  const placed = !!(span && winW);
  const left = placed ? Math.max(0, Math.round(span.left)) : 0;
  const right = placed ? Math.min(winW, Math.round(span.right)) : 0;
  el.style.left = placed ? `${left}px` : '';
  el.style.width = placed ? `${right - left}px` : '';
  if (top !== undefined) el.style.top = top ? `${top}px` : '';
};

// The list and its handle keep their stylesheet offsets from the right and the bottom, shifted by a chat
// docked there (--fs-dock-right / --fs-dock-bottom, components/fullscreen.css); unset while none is.
const placeAtRight = (el, right, bottom) => {
  if (!el) return;
  for (const [name, px] of [['--fs-dock-right', right], ['--fs-dock-bottom', bottom]]) {
    if (px > 0) el.style.setProperty(name, `${px}px`);
    else el.style.removeProperty(name);
  }
};

// Placed only in fullscreen: outside it the viewport's columns are the page's, not the window's.
const placePanels = (el, span, edge, fsSel, sel) => {
  const on = document.body?.classList?.contains('fullscreen-mode');
  const placed = on ? span : null;
  const winW = globalThis.window?.innerWidth ?? 0;
  // Below a chat docked on top, by its band: the canvas's own top glides in from the page as fullscreen opens.
  const top = placed ? bandAt(edge, 'top') : 0;
  placeAcross(el('fs-controls-panel'), placed, top);
  placeAcross(fsSel, placed);
  const right = placed && winW ? Math.max(winW - Math.round(span.right), bandAt(edge, 'right')) : 0;
  const bottom = placed ? pinnedAt(edge, 'bottom') : 0;
  placeAtRight(el('fs-points-panel'), right, bottom);
  placeAtRight(el('fs-panel-resizer'), right, bottom);
  // The list's tabs clear the overlay where its top is going (it eases there), not where it stands, and a pinned
  // top chat: an unpinned one comes in with the strip alone, and the list keeps the window's height.
  const selBottom = sel ? Math.round((parseFloat(fsSel.style.top) || 0) + fsSel.offsetHeight) : (on ? pinnedAt(edge, 'top') : 0);
  el('fs-points-panel')?.parentElement?.style.setProperty('--fs-sel-bottom', `${selBottom}px`);
};

// One band's box, in px: unplaced (no measured canvas), its stylesheet edges stand and only its depth is set;
// `null` hides it.
const setBand = (band, box, placed = true) => {
  if (!band) return;
  band.style.display = box ? '' : 'none';
  if (!box) return;
  for (const k of ['left', 'top', 'width', 'height', 'right', 'bottom']) {
    if (k in box) band.style[k] = `${Math.round(box[k])}px`;
    else if (placed) band.style[k] = 'auto';
  }
};

// The top band spans a shown selection overlay while the strip is away, neither once it is up (panels.js holds it);
// bands lie along the canvas's edges, or the window's where an unpinned chat waits to come in.
const sizeBands = (el, span, edge, sel) => {
  const list = el('fs-points-panel'), strip = el('fs-controls-panel');
  const depth = (panel) => (panel?.classList.contains(VISIBLE_CLASS) ? REVEALED_TRIGGER_PX : FS_TRIGGER_PX);
  const hides = (side) => !!span && edge?.autohide && edge.side === side;
  // At a pinned top chat's foot, never the gliding canvas's top: a band riding the entrance swept the pointer.
  const top = hides('top') ? 0 : bandAt(edge, 'top');
  const topH = strip?.classList.contains(VISIBLE_CLASS) ? REVEALED_TRIGGER_PX : Math.max(FS_TOP_TRIGGER_PX, sel - top);
  const winW = globalThis.window?.innerWidth ?? 0, winH = globalThis.window?.innerHeight ?? 0;
  if (!span) {
    setBand(el('fs-top-trigger'), { height: topH }, false);
    setBand(el('fs-right-trigger'), { width: depth(list) }, false);
  } else {
    const topRight = list?.classList.contains(VISIBLE_CLASS) ? Math.min(span.right, list.offsetLeft - HANDLE_PX) : span.right;
    setBand(el('fs-top-trigger'), { left: span.left, top, width: Math.max(0, topRight - span.left), height: topH });
    // By the chats' bands, never the canvas's box, which glides in from the page as fullscreen opens.
    const bandTop = pinnedAt(edge, 'top'), bandBottom = pinnedAt(edge, 'bottom');
    setBand(el('fs-right-trigger'), { right: pinnedAt(edge, 'right'), top: bandTop, width: depth(list), height: Math.max(0, winH - bandTop - bandBottom) });
  }
  setBand(el('fs-left-trigger'), hides('left') ? { left: 0, top: 0, width: FS_TRIGGER_PX, height: winH } : null);
  setBand(el('fs-bottom-trigger'), hides('bottom') ? { left: 0, bottom: 0, width: winW, height: FS_TRIGGER_PX } : null);
};

// The page whose panels stand unplaced: outside fullscreen one pass clears them, and no later one measures anything.
let unplaced = null;

export const syncFsTriggers = () => {
  const body = document.body;
  const on = !!body?.classList?.contains('fullscreen-mode');
  if (!on && body && unplaced === body) return;
  unplaced = on ? null : body;
  const el = (id) => document.getElementById(id);
  const fsSel = el('fs-selection-panel');
  const sel = fsSel && fsSel.style.display !== 'none' ? fsSel.getBoundingClientRect().bottom : 0;
  const chat = document.querySelector?.('stencil-chat-panel');
  const span = canvasSpan(el('canvas-viewport'), chat);
  const edge = chatEdge(chat);
  placePanels(el, span, edge, fsSel, sel);
  sizeBands(el, span, edge, sel);
};
