// Neon's check and uncheck (ui/control/swap.js): ticked, the box's rim is traced in neon from its left side and the
// tick is shot in as a laser line with a hot tip; unticked, the tick burns out with a flicker and the rim retracts.
// A small canvas over the box, in the accent. Desktop twin: support/control/swap/checkNeon.hpp.
import { motionMs, motionReduced } from '../motionPrefs.js';
import { neonLook, neonRim } from '../genie/neon.js';
import { clamp01, flare, hash, lightCanvas, polyline, smooth, strokeLayers } from '../genie/neonLight.js';
import { lengths, rimSpan } from '../genie/neonRim.js';

export const CHECK_NEON_MS = 380;
export const CHECK_NEON_CLASS = 'check-neon';
// Glow room around the box (px) and the rim's corner radius.
const PAD_PX = 12;
const RADIUS_PX = 3;
// The tick, in shares of the box: down into the elbow, then up to the right.
const TICK = [[0.22, 0.52], [0.42, 0.72], [0.8, 0.3]];

const WHITE = [255, 255, 255];
const stops = new WeakMap();   // the box → the light playing over it

// `pts` from its start to `k` (0–1) of its length.
const partial = (pts, k) => { const lens = lengths(pts); return rimSpan(pts, lens, 0, lens.at(-1) * clamp01(k)); };

const glow = (ctx, pts, color, alpha, width) => {
  if (pts.length < 2 || alpha <= 0) return;
  strokeLayers(ctx, polyline(ctx, pts), color, alpha, [[width * 5, 0.14], [width * 2.2, 0.4], [width, 0.95], [width * 0.45, 1, WHITE]]);
};

// One frame at `t` (0–1) of a check (`on`) or an uncheck, over the box `r` (canvas coordinates).
export function paintCheckNeon(ctx, r, on, t, look) {
  const color = look.colors[0];
  const rim = neonRim({ left: r.x, top: r.y, width: r.w, height: r.h }, 'left', RADIUS_PX);
  const tick = TICK.map(([u, v]) => [r.x + r.w * u, r.y + r.h * v]);
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  const fade = on ? 1 - smooth((t - 0.75) / 0.25) : 1 - smooth((t - 0.55) / 0.45);
  const traced = on ? smooth(t / 0.55) : 1 - smooth(t / 0.7);
  const half = Math.ceil(rim.length / 2);
  glow(ctx, partial(rim.slice(0, half + 1), traced), color, fade, 1.6);
  glow(ctx, partial(rim.slice(half).reverse(), traced), color, fade, 1.6);
  const drawn = on ? smooth((t - 0.3) / 0.45) : 1;
  const flicker = on ? 1 : (hash(Math.floor(t * 24)) < 0.3 ? 0.35 : 1) * (1 - smooth((t - 0.1) / 0.5));
  if (drawn > 0) {
    const pts = partial(tick, drawn);
    glow(ctx, pts, color, fade * flicker, 2.2);
    if (on && drawn < 1) flare(ctx, pts.at(-1)[0], pts.at(-1)[1], color, 6, 1);
  }
  ctx.restore();
}

// Plays over the box `el` in the page; false where nothing can paint (the state itself has already changed).
export function checkNeon(el, on, { ms = CHECK_NEON_MS } = {}) {
  try {
    if (motionReduced() || typeof document === 'undefined' || !document.body?.appendChild || !el?.getBoundingClientRect) return false;
    const b = el.getBoundingClientRect();
    if (!(b.width >= 6 && b.height >= 6) || typeof requestAnimationFrame !== 'function') return false;
    stops.get(el)?.();
    const w = b.width + 2 * PAD_PX, h = b.height + 2 * PAD_PX;
    const made = lightCanvas(w, h, CHECK_NEON_CLASS);
    if (!made) return false;
    const { stage, ctx } = made;
    Object.assign(stage.style, { position: 'fixed', left: `${b.left - PAD_PX}px`, top: `${b.top - PAD_PX}px`,
      pointerEvents: 'none', zIndex: '100012' });
    document.body.appendChild(stage);
    const look = neonLook(document), box = { x: PAD_PX, y: PAD_PX, w: b.width, h: b.height };
    const total = motionMs(ms), t0 = performance.now();
    let raf = 0;
    const stop = () => { cancelAnimationFrame(raf); stage.remove(); if (stops.get(el) === stop) stops.delete(el); };
    stops.set(el, stop);
    const frame = (now) => {
      const t = (now - t0) / Math.max(1, total);
      ctx.clearRect(0, 0, w, h);
      if (t >= 1) { stop(); return; }
      paintCheckNeon(ctx, box, on, t, look);
      raf = requestAnimationFrame(frame);
    };
    raf = requestAnimationFrame(frame);
    return true;
  } catch { return false; }
}
