// Neon's incognito frame: a laser beam runs the canvas viewport's frame clockwise from its top-left, revealing the
// skin's own dashed frame behind its hot head, and on leaving erases it the same way. The dashes are the skin's real
// ones (the .ig-edge parts, or a twin of the outline it draws on the viewport), masked along the perimeter.
// Desktop twin: canvas/overlay/IncognitoOverlay (beamSpan, spanRects).
import { motionMs, neonMotion } from '../motion/motionPrefs.js';
import { flare, rgbOf, smooth, strokeLayers } from '../motion/genie/neonLight.js';
import { canLight, levelFor, lightOver } from '../motion/control/revealNeon.js';
import { TUNE } from '../motion/tune.js';

const BEAM_MS = TUNE.BEAM_MS;
// Worn by the body while a beam plays: the skin's frame stands full under the mask (css/components/incognito.css).
const BEAM_CLASS = 'ig-beam';
const BEAM_LIGHT_CLASS = 'incognito-beam';
const TWIN_CLASS = 'ig-beam-frame';
const PAD_PX = 16;
// The glow trailing the head (px of the frame), the head's flare radius, and the share of the run where it starts to fade.
const TRAIL_PX = TUNE.BEAM_TRAIL_PX;
const HEAD_PX = TUNE.BEAM_HEAD_PX;
const FADE_AT = TUNE.BEAM_FADE_AT;
const GLOW = [[10, 0.12], [5, 0.3], [2.2, 0.85], [1, 1, [255, 255, 255]]];
// How deep (px) a lit strip reaches in from the box's edge: past any frame's line, short of the far side.
const BAND_PX = TUNE.BEAM_BAND_PX;

// The frame's lit share [from, to] of its perimeter at `t` (0–1): a show grows from the start, a hide erases from it.
export const beamSpan = (on, t) => { const s = smooth(t); return on ? [0, s] : [s, 1]; };

// The point `d` px along the rect's perimeter, clockwise from its top-left.
const perimeterPoint = ({ x, y, w, h }, d) => {
  const p = ((d % (2 * (w + h))) + 2 * (w + h)) % (2 * (w + h));
  if (p <= w) return [x + p, y];
  if (p <= w + h) return [x + w, y + p - w];
  if (p <= 2 * w + h) return [x + w - (p - w - h), y + h];
  return [x, y + h - (p - 2 * w - h)];
};

// An edge's strip from `lo` to `hi` px along it, `d` deep: top, right, bottom, left.
const EDGE_STRIP = [
  (w, h, d, lo, hi) => ({ x: lo, y: 0, w: hi - lo, h: d }),
  (w, h, d, lo, hi) => ({ x: w - d, y: lo, w: d, h: hi - lo }),
  (w, h, d, lo, hi) => ({ x: w - hi, y: h - d, w: hi - lo, h: d }),
  (w, h, d, lo, hi) => ({ x: 0, y: h - hi, w: d, h: hi - lo }),
];
// The strips of a `w × h` box lit over the perimeter span [a, b] (px, clockwise from the top-left), each `band` deep.
export const spanRects = (w, h, a, b, band = BAND_PX) => {
  const d = Math.min(band, w / 2, h / 2), out = [];
  for (let i = 0; i < 4; i++) {
    const e0 = i === 0 ? 0 : i === 1 ? w : i === 2 ? w + h : 2 * w + h, len = i % 2 ? h : w;
    const lo = Math.max(a, e0) - e0, hi = Math.min(b, e0 + len) - e0;
    if (hi > lo) out.push(EDGE_STRIP[i](w, h, d, lo, hi));
  }
  return out;
};

// A mask showing only `rects` of its element, as inline style values.
const maskOf = (rects) => rects.length
  ? { image: rects.map(() => 'linear-gradient(#000, #000)').join(', '),
      size: rects.map((r) => `${r.w}px ${r.h}px`).join(', '),
      position: rects.map((r) => `${r.x}px ${r.y}px`).join(', ') }
  : { image: 'linear-gradient(transparent, transparent)', size: '100% 100%', position: '0 0' };
const MASKS = ['mask', '-webkit-mask'];
// The one mask value no frame moves, laid before the first of them.
const holdMask = (el) => { for (const k of MASKS) el.style.setProperty(`${k}-repeat`, 'no-repeat'); };
const setMask = (el, m) => {
  for (const k of MASKS) {
    el.style.setProperty(`${k}-image`, m.image);
    el.style.setProperty(`${k}-size`, m.size);
    el.style.setProperty(`${k}-position`, m.position);
  }
};
const clearMask = (el) => {
  for (const k of MASKS) for (const p of ['image', 'size', 'position', 'repeat']) el.style.removeProperty(`${k}-${p}`);
};

// The frame the skin draws, read while it shows: an outline on the viewport (its style, width, colour, offset), or
// the .ig-edge parts of the sticky frame. `inset`: the line's centre in from the box the mask is laid over.
export const frameLook = (vp, cs = globalThis.getComputedStyle) => {
  const v = cs(vp), width = parseFloat(v.outlineWidth) || 0;
  if (v.outlineStyle && v.outlineStyle !== 'none' && width > 0) {
    const offset = parseFloat(v.outlineOffset) || 0, grow = Math.max(0, offset + width);
    return { box: 'viewport', style: v.outlineStyle, color: v.outlineColor, width, offset, grow, inset: grow - offset - width / 2 };
  }
  const e = vp.querySelector?.('.ig-edge') ? cs(vp.querySelector('.ig-edge')) : null;
  const solid = e && !/^(transparent|rgba\(0, 0, 0, 0\))$/.test(e.backgroundColor) ? e.backgroundColor : '';
  const color = solid || (e?.backgroundImage.match(/(?:rgba?|hsla?|oklch|oklab|lch|lab|color)\([^)]*\)|#[\da-f]{3,8}\b/i)?.[0] ?? '');
  return { box: 'frame', color, width: 3, inset: 1.5 };
};

// The viewport's outline twinned beside it in its section, on a box `grow` px larger all round: the same rect at the
// same offset in the same layer paints the same dashes, inside a border box a mask can reach.
export const outlineTwin = (doc, vp, look) => {
  const sec = vp.parentElement, vb = vp.getBoundingClientRect(), sb = sec.getBoundingClientRect(), g = look.grow;
  const el = doc.createElement('div');
  el.className = TWIN_CLASS;
  el.setAttribute('aria-hidden', 'true');
  Object.assign(el.style, {
    position: 'absolute', left: `${vb.left - sb.left - sec.clientLeft - g}px`, top: `${vb.top - sb.top - sec.clientTop - g}px`,
    width: `${vb.width + 2 * g}px`, height: `${vb.height + 2 * g}px`, boxSizing: 'border-box', pointerEvents: 'none', zIndex: '7',
    outlineStyle: look.style, outlineWidth: `${look.width}px`, outlineColor: look.color, outlineOffset: `${look.offset - g}px`,
  });
  sec.appendChild(el);
  return el;
};

// The beam's trail and head over the lit span's moving end, along the line's centre (`inset` in from the `w × h` box
// at `origin`); the dashes are the skin's own, under the mask.
export function paintBeam(ctx, origin, w, h, look, rgb, on, t) {
  const total = 2 * (w + h), [a, b] = beamSpan(on, t).map((k) => k * total);
  const head = on ? b : a, fade = 1 - smooth((t - FADE_AT) / (1 - FADE_AT));
  if (!(fade > 0 && head > 0 && head < total)) return;
  const k = look.inset, at = (d) => {
    const [x, y] = perimeterPoint({ x: 0, y: 0, w, h }, d);
    return [origin.x + Math.min(Math.max(x, k), w - k), origin.y + Math.min(Math.max(y, k), h - k)];
  };
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  ctx.beginPath();
  const from = Math.max(0, head - TRAIL_PX);
  ctx.moveTo(...at(from));
  for (const c of [w, w + h, 2 * w + h]) if (c > from && c < head) ctx.lineTo(...at(c));
  ctx.lineTo(...at(head));
  strokeLayers(ctx, rgb, fade, GLOW, look.width / 3);
  const [hx, hy] = at(head);
  flare(ctx, hx, hy, rgb, HEAD_PX * 2.2, 0.55 * fade);
  flare(ctx, hx, hy, rgb, HEAD_PX, fade);
  ctx.restore();
}

let shown = null, look = null;
// Called with the incognito state on every info refresh: a change plays the beam under Neon; the first call and
// any other mode only note it (the skin's own frame comes and goes as before).
export function incognitoBeam(on, doc = globalThis.document) {
  const vp = doc?.getElementById?.('canvas-viewport');
  const was = shown;
  shown = !!on;
  if (!vp) return false;
  const body = doc.body;
  if (on && !body.classList.contains(BEAM_CLASS)) look = frameLook(vp);
  if (was === null || was === shown || !neonMotion() || !look || !canLight(vp)) return false;
  const viewportBox = vp.getBoundingClientRect();
  const frame = look.box === 'frame' ? vp.querySelector('.incognito-frame') : null;
  const b = frame ? frame.getBoundingClientRect() : viewportBox;
  if (!b || b.width < 8 || b.height < 8) return false;
  const playing = look, lit = shown, z = levelFor(vp), g = frame ? 0 : playing.grow;
  const w = b.width + 2 * g, h = b.height + 2 * g;
  const area = { left: b.left - g - PAD_PX, top: b.top - g - PAD_PX, w: w + 2 * PAD_PX, h: h + 2 * PAD_PX };
  const twin = frame ? null : outlineTwin(doc, vp, playing);
  const masked = frame ?? twin, rgb = rgbOf(playing.color || 'rgb(124, 58, 237)');
  const total = 2 * (w + h);
  // The parts land where the state leaves them without a transition of their own: the beam has drawn it.
  const end = () => {
    const parts = [...(frame?.querySelectorAll('.ig-edge') ?? [])];
    for (const p of parts) p.style.transition = 'none';
    body.classList.remove(BEAM_CLASS);
    twin?.remove();
    if (frame) { clearMask(frame); void frame.offsetWidth; }
    for (const p of parts) p.style.removeProperty('transition');
  };
  holdMask(masked);
  // Worn after lightOver: the beam it stops takes the class off as it goes.
  const played = lightOver(vp, area, BEAM_LIGHT_CLASS, z, motionMs(BEAM_MS), (ctx, t) => {
    const [a0, b0] = beamSpan(lit, t);
    setMask(masked, maskOf(spanRects(w, h, a0 * total, b0 * total)));
    paintBeam(ctx, { x: PAD_PX, y: PAD_PX }, w, h, playing, rgb, lit, t);
  }, end);
  if (!played) { end(); return false; }
  setMask(masked, maskOf(spanRects(w, h, 0, lit ? 0 : total)));
  body.classList.add(BEAM_CLASS);
  return true;
}
