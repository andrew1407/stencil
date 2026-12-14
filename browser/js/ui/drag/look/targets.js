// A drop target's look while a drag is live (drag/iconDrag.js markDropTarget): the class its mode gives it, and on
// the shared overlay its rim (rimLine.js) and, under a particle mode, its shards (rimMotes.js) — drawn from its box,
// so a table cell or a clipped field wears it as a button does. An entry leaves when unmarked, at the drag's end
// (endTargetLooks) or once its node has left the page.
import { particleStyle } from '../../motion/motionPrefs.js';
import { dragLook, LOOK_CLASS, LOOK_MOTES } from './mode.js';
import { joinOverlay } from './overlay.js';
import { paintRimLine, rimStyleOf } from './rimLine.js';
import { createShards, stepShards, drawShards } from './rimMotes.js';

const marked = new Map();   // el → { look, over, style, shards }
let leave = null;

const unmark = (el, entry) => {
  el.classList.remove(LOOK_CLASS[entry.look]);
  marked.delete(el);
  if (leave && !marked.size) { leave(); leave = null; }
};

const paint = (ctx, dt, now) => {
  for (const [el, e] of marked) {   // a Map visits on past an entry deleted mid-walk
    if (el.isConnected === false) { unmark(el, e); continue; }
    const rect = el.getBoundingClientRect?.();
    if (!rect) continue;
    if (e.shards) stepShards(e.shards, dt, rect, e.over);
    if (!ctx) continue;
    paintRimLine(ctx, rect, e, now);
    if (e.shards) drawShards(e.shards, ctx, document, rect, now);
  }
};

export const lookTarget = (el, on, over = false) => {
  if (!el?.classList) return;
  let e = marked.get(el);
  if (!on) { if (e) unmark(el, e); return; }
  if (el.checkVisibility?.({ visibilityProperty: true }) === false) return;   // an unseen target draws no rim
  if (!e) {
    const look = dragLook();
    e = { look, over: false, style: rimStyleOf(el), shards: look === LOOK_MOTES ? createShards(particleStyle()) : null };
    marked.set(el, e);
    el.classList.add(LOOK_CLASS[look]);
    leave ??= joinOverlay(paint);
  }
  e.over = !!over;
};

export const endTargetLooks = () => { for (const [el, e] of [...marked]) unmark(el, e); };
export const litTargets = () => marked.size;
export const targetShards = (el) => marked.get(el)?.shards?.live ?? 0;
