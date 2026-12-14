// A lit drop target's rim drawn on the drag's overlay from its box, so a table cell, a title or a clipped
// field shows it as a button does: a clear outline (under the shards too), or a neon rim that pulses.
// Hovered, each is brighter and thicker. Desktop twin: desktop/src/support/drag/dropGlow.cpp.
import { LOOK_NEON } from './mode.js';
import { resolveColour } from '../../dust/cloud.js';

// Widths, pads and a glow's reach (blurPx) in CSS px; alphas 0–1; a neon pulse's period in ms (the old CSS 1.4s / 0.6s alternate).
export const RIM_LINE = Object.freeze({
  padPx: 2, edgePx: 1,
  outline: { width: [2, 3], alpha: [0.75, 1], coreAlpha: [0.5, 0.8] },
  motes: { width: [2, 3], alpha: [0.75, 1], blurPx: [0, 8], coreAlpha: [0.5, 0.8] },
  neon: { width: [2.5, 3], alpha: [0.55, 1], blurPx: [12, 22], periodMs: [2800, 1200], coreAlpha: [0.7, 0.95] },
});

// The rim's box: the target grown by padPx, held inside the window so a page-sized frame keeps its edge.
export const rimBox = (rect, pad = RIM_LINE.padPx, vw = globalThis.innerWidth || 0, vh = globalThis.innerHeight || 0) => {
  const e = RIM_LINE.edgePx;
  const left = Math.max(e, rect.left - pad), top = Math.max(e, rect.top - pad);
  const right = vw > 0 ? Math.min(vw - e, rect.left + rect.width + pad) : rect.left + rect.width + pad;
  const bottom = vh > 0 ? Math.min(vh - e, rect.top + rect.height + pad) : rect.top + rect.height + pad;
  return { left, top, width: Math.max(0, right - left), height: Math.max(0, bottom - top) };
};

// The target's own paint: its ring colour (--drop-ring, the drag's accent) and corner radius, read once. The ring is
// resolved to a computed colour: a skin's relative oklch(from …) is no colour a canvas stroke takes.
export const rimStyleOf = (el) => {
  const cs = typeof getComputedStyle === 'function' ? getComputedStyle(el) : null;
  const ring = cs?.getPropertyValue?.('--drop-ring')?.trim() || cs?.getPropertyValue?.('--accent')?.trim() || '#7c3aed';
  return { colour: resolveColour(el.ownerDocument ?? globalThis.document, ring), radius: parseFloat(cs?.borderTopLeftRadius) || 0 };
};

// The glow as wide faint strokes under the line, [share of the blur each side, share of the alpha]: a canvas
// shadowBlur re-blurs every rim's box each frame, ~10 ms a frame for 17 neon rims in WebKit.
export const GLOW_PASSES = Object.freeze([[1, 0.14], [0.6, 0.2], [0.3, 0.3]]);

const path = (ctx, b, radius) => {
  ctx.beginPath();
  const r = Math.min(radius + RIM_LINE.padPx, b.width / 2, b.height / 2);
  if (ctx.roundRect && r > 0) ctx.roundRect(b.left, b.top, b.width, b.height, r);
  else ctx.rect(b.left, b.top, b.width, b.height);
};

// `look` is mode.js's; `over` the hovered target; `tMs` the overlay's clock.
export const paintRimLine = (ctx, rect, { look, over, style }, tMs) => {
  const b = rimBox(rect);
  if (!(b.width > 0 && b.height > 0)) return;
  const i = over ? 1 : 0;
  const isNeon = look === LOOK_NEON;
  const t = RIM_LINE[look] ?? RIM_LINE.outline;
  const beat = isNeon ? 0.5 - 0.5 * Math.cos((2 * Math.PI * tMs) / t.periodMs[i]) : 1;
  const alpha = isNeon ? t.alpha[0] + (t.alpha[1] - t.alpha[0]) * beat : t.alpha[i];
  const blur = (t.blurPx?.[i] ?? 0) * (0.6 + 0.4 * beat);
  ctx.save();
  ctx.strokeStyle = style.colour;
  ctx.lineJoin = 'round';
  path(ctx, b, style.radius);
  for (const [reach, share] of blur > 0 ? GLOW_PASSES : []) {
    ctx.lineWidth = t.width[i] + 2 * blur * reach;
    ctx.globalAlpha = alpha * share;
    ctx.stroke();
  }
  ctx.lineWidth = t.width[i];
  ctx.globalAlpha = alpha;
  ctx.stroke();
  if (isNeon) ctx.stroke();   // a second pass: one stroke is too faint to read off an accent title
  if (t.coreAlpha) {
    // A white core, so the rim still reads round a control filled with the accent itself (a Lines-table title).
    ctx.strokeStyle = '#ffffff';
    ctx.lineWidth = 1;
    ctx.globalAlpha = t.coreAlpha[i] * (0.5 + 0.5 * beat);
    ctx.stroke();
  }
  ctx.restore();
};
