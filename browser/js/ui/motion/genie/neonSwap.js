// Neon's theme and accent swap: the page and every open window light up as a Neon window opens (genie/neon.js) —
// beams shot from the control that made the change, the frame traced round, the new palette lit from the left (the
// top when taller than wide) behind the laser seam. The light is its own view-transition layer, above the page and the windows.
import { GENIE_OPEN_MS } from './flight.js';
import { NEON_MODAL_OPEN_PACE } from './play.js';
import { neonLit, neonLook, paintNeon } from './neon.js';
import { lightCanvas } from './neonLight.js';

export const NEON_SWAP_CLASS = 'swap-neon';
export const NEON_SWAP_LAYER = 'swap-neon-light';
// The page's own reveal (animations/themeSwap.css html.theme-swap-neon), written per swap by neonSwapKeyframes.
export const NEON_SWAP_KEYFRAMES = 'themeSwapNeon';
// As long as a Neon window's opening, at the default speed (ms).
export const NEON_SWAP_MS = Math.round(GENIE_OPEN_MS * NEON_MODAL_OPEN_PACE);
// The page's frame sits this far inside the viewport (px), so its glow shows.
const PAGE_INSET_PX = 4;
const KEYFRAME_STEPS = 24;

// The edge a box lights from: the left of a wide one, the top of one taller than it is wide.
export const neonSwapSide = (w, h) => (w < h ? 'up' : 'left');

// A box's reveal on the light's own curve: the new palette lit from `side` as far as the seam, linear in time.
export function neonSwapKeyframes(name, side = 'left') {
  const frames = [];
  for (let k = 0; k <= KEYFRAME_STEPS; k++) {
    const t = k / KEYFRAME_STEPS, dark = Math.round((1 - neonLit(t)) * 10000) / 100;
    const inset = side === 'up' ? `inset(0 0 ${dark}% 0)` : `inset(0 ${dark}% 0 0)`;
    frames.push(`${Math.round(t * 1000) / 10}% { clip-path: ${inset}; }`);
  }
  return `@keyframes ${name} { ${frames.join(' ')} }`;
}

// The windows the light opens: the page inside the viewport, then each open window, all shot at from `origin` (the
// control that made the change) and lit from the left, or from the top when taller than wide.
const openings = (w, h, boxes, origin) => [
  { left: PAGE_INSET_PX, top: PAGE_INSET_PX, width: w - 2 * PAGE_INSET_PX, height: h - 2 * PAGE_INSET_PX },
  ...boxes.map((r) => ({ left: r.left, top: r.top, width: r.width, height: r.height })),
].filter((r) => r.width > 8 && r.height > 8)
  .map((win) => ({ win, side: neonSwapSide(win.width, win.height),
                   icon: { left: origin.x - 1, top: origin.y - 1, width: 2, height: 2 } }));

// One frame of every opening at genie progress `p` (1 = unlit, 0 = whole: every line burnt out).
export function paintNeonSwap(ctx, list, p, look) {
  for (const { win, icon, side } of list) paintNeon(ctx, null, win, icon, side ?? 'left', p, look);
}

// The page's reveal as it plays: the light reads its progress, so the seam rides the clip's edge to the frame.
const findPageReveal = () => globalThis.document?.getAnimations?.().find((a) => a.animationName === NEON_SWAP_KEYFRAMES) ?? null;
let current = null;   // the swap's light on screen; a newer swap ends it

// Mounted inside the transition's update (so it is in the new state only), named as its own layer; `play(ms)` from
// `ready` runs the clock the keyframes share. `boxes` are the open windows' client rects, `origin` the control's
// centre (px; the left edge's middle without one).
export function mountNeonSwap(boxes = [], origin = null) {
  try {
    if (typeof document === 'undefined' || !document.body?.appendChild || typeof requestAnimationFrame !== 'function') return null;
    current?.stop();
    const w = window.innerWidth, h = window.innerHeight;
    const made = lightCanvas(w, h, NEON_SWAP_CLASS);
    if (!made) return null;
    const { stage, ctx } = made;
    stage.style.viewTransitionName = NEON_SWAP_LAYER;
    document.body.appendChild(stage);
    const list = openings(w, h, boxes, origin ?? { x: 0, y: h / 2 });
    const look = neonLook(document);
    let raf = 0, reveal = null;
    const light = {
      stop: () => { cancelAnimationFrame(raf); stage.remove(); if (current === light) current = null; },
      play: (ms) => {
        const t0 = performance.now();
        const frame = (now) => {
          reveal ??= findPageReveal();
          const shown = reveal?.effect?.getComputedTiming?.().progress;
          const t = Number.isFinite(shown) ? shown : (now - t0) / Math.max(1, ms);
          ctx.clearRect(0, 0, w, h);
          if (t >= 1) { light.stop(); return; }
          paintNeonSwap(ctx, list, 1 - t, look);
          raf = requestAnimationFrame(frame);
        };
        raf = requestAnimationFrame(frame);
      },
    };
    current = light;
    return light;
  } catch { return null; }   // a stub environment: the palette is already written
}
