// Neon's show and hide for a control or a group (revealControls, the project name's buttons): shown, its rim is
// traced in as two laser lines from its left side with hot tips while the control is wiped in behind them, and lands
// in a flash; hidden, the tube flickers, the control is cut away from the right and the rim retracts. In the accent.
import { motionMs, motionReduced } from '../motionPrefs.js';
import { neonLook } from '../genie/neon.js';
import { NEON_LIGHT_Z, flare, playLight, smooth, stutter } from '../genie/neonLight.js';
import { rimArms, traceArcs } from '../genie/neonRim.js';
import { followDrift } from '../genie/flight.js';
import { isSeen } from '../../../utils/onScreen.js';

const REVEAL_NEON_MS = 340;
const REVEAL_NEON_CLASS = 'reveal-neon';
// A group led out of its opener opens almost at once, every field rimmed and wiped in together; it holds its width
// while their rims retract and folds only as the light goes home.
export const NEON_GROW_EASE = 'cubic-bezier(0.1, 0.9, 0.2, 1)';
export const NEON_FOLD_EASE = 'cubic-bezier(0.9, 0, 1, 0.4)';
// Glow room round the box (px); the rim's corner radius is the control's own, capped at half its short side.
const PAD_PX = 14;
// Clearance (px) between a whole-framed badge's box and its rim: the tube's bright layers never reach its text or icon.
export const RIM_GAP_PX = 4;
const TUBE = [[9, 0.12], [4, 0.38], [1.8, 0.95], [0.8, 1, [255, 255, 255]]];
const stops = new WeakMap();   // the element → the light playing over it, a reveal's or a check's (checkNeon.js)

// Whether a light can play over `el` at all: motion on, a page to paint on, a frame clock, `el` in sight.
export const canLight = (el) => !motionReduced() && typeof document !== 'undefined' && !!document.body?.appendChild
  && !!el?.getBoundingClientRect && typeof requestAnimationFrame === 'function' && isSeen(el);
// `el`'s one light: `paint` over the page box `area` (left, top, w, h) for `ms` at `z`, any light still over it
// stopped first; `done` runs as it ends or is stopped. False where none can play.
export function lightOver(el, area, className, z, ms, paint, done = null) {
  stops.get(el)?.();
  const stop = playLight(area, className, z, ms, paint, () => { if (stops.get(el) === stop) stops.delete(el); done?.(); });
  if (!stop) return false;
  stops.set(el, stop);
  return true;
}
// The page box from (left, top) to (right, bottom), with `pad` px of glow room all round.
export const padded = (left, top, right, bottom, pad) => ({ left: left - pad, top: top - pad, w: right - left + 2 * pad, h: bottom - top + 2 * pad });

// A box's arms (neonRim.js rimArms), refilled in place only when the box moved or resized (a live group, every frame).
const armsOf = (radius) => {
  let x = NaN, y = NaN, w = NaN, h = NaN, arms;
  return (r) => {
    if (r.x !== x || r.y !== y || r.w !== w || r.h !== h) { ({ x, y, w, h } = r); arms = rimArms(r, radius, arms); }
    return arms;
  };
};

// One frame at `t` (0–1) of a show (`on`) or a hide over the box `r` (canvas coordinates); `arms` are `r`'s.
export function paintRevealNeon(ctx, r, on, t, look, radius = 5, arms = rimArms(r, radius)) {
  const color = look.colors[0];
  const traced = on ? smooth(t / 0.6) : 1 - smooth((t - 0.2) / 0.7);
  const flicker = on ? 1 : stutter(t, 30, 0.35, 0.3);
  const fade = on ? 1 - smooth((t - 0.72) / 0.28) : 1 - smooth((t - 0.6) / 0.4);
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  traceArcs(ctx, arms, traced, color, fade * flicker, TUBE, 1, on ? 7 : 0);
  if (on && t > 0.55) flare(ctx, r.x + r.w / 2, r.y + r.h / 2, color, Math.max(r.w, r.h) * 0.7, 0.35 * fade);
  ctx.restore();
}

// The control wiped in behind its rim over the window [a, b] of the play, or cut away under the flicker there.
const wipe = (el, on, total, a = 0, b = 1) => {
  if (typeof el.animate !== 'function') return;
  const shut = 'inset(0 100% 0 0)', open = 'inset(0 0 0 0)', at = (k) => a + (b - a) * k;
  el.animate(on
    ? [{ clipPath: shut, opacity: 0 }, { clipPath: shut, opacity: 0.4, offset: a },
       { clipPath: open, opacity: 1, offset: at(0.6) }, { clipPath: open, opacity: 1 }]
    : [{ clipPath: open, opacity: 1 }, { clipPath: open, opacity: 1, offset: a }, { opacity: 0.35, offset: at(0.15) },
       { opacity: 1, offset: at(0.3) }, { clipPath: shut, opacity: 0, offset: b }, { clipPath: shut, opacity: 0 }],
  { duration: total, easing: 'linear' });
};

// The fields a led group traces, each on its own border; the group itself where it holds none.
const fieldsOf = (el) => {
  const f = [...(el.querySelectorAll?.('input, textarea, select') ?? [])].filter((x) => x.getBoundingClientRect?.().width > 0);
  return f.length ? f : [el];
};

// The open windows that do not hold `el`: what a light or a cloud on the page's top layer would play over.
export const windowsOver = (el) =>
  [...(globalThis.document?.querySelectorAll?.('.app-modal-overlay.modal-open') ?? [])].filter((o) => !o.contains(el));
// The light's level: over the page, under any of those windows (modalShell.css), or a project removed from the
// Projects window lit the canvas card over it (user report).
export const levelFor = (el) => {
  let z = NEON_LIGHT_Z;
  for (const o of windowsOver(el)) {
    const oz = parseInt(globalThis.getComputedStyle?.(o)?.zIndex, 10);
    if (oz > 0) z = Math.min(z, oz - 1);
  }
  return z;
};
const radiusOf = (x) => parseFloat(globalThis.getComputedStyle?.(x)?.borderTopLeftRadius) || 5;

// The rim's page box over the control's current box `c` (null: not followed): `whole`, its full measured size `b` with
// RIM_GAP_PX all round wherever it stands; else the slot as it slides, inside `b`.
export const rimBox = (b, c, whole) => {
  const at = c && c.width >= 2 && c.height >= 2 ? c : null;
  const g = RIM_GAP_PX, { left, top } = at ?? b;
  if (whole) return { left: left - g, top: top - g, width: b.width + 2 * g, height: b.height + 2 * g };
  return at ? { left, top, width: Math.min(at.width, b.width), height: Math.min(at.height, b.height) } : b;
};

// One control's light: its rim over the box `b` it was measured at, or, `live` or `whole`, over where it stands now.
const boxPainter = (el, b, boxOf, on, look, live, whole) => {
  const radius = radiusOf(el), arms = armsOf(radius);
  const follow = live || whole;
  return (ctx, t) => {
    const at = boxOf(rimBox(b, follow ? el.getBoundingClientRect() : null, whole));
    paintRevealNeon(ctx, at, on, t, look, radius, arms(at));
  };
};

// A led group's light: each field's own rim at once, as the name buttons' (projectNameField.js), each wiped in or cut away.
const fieldsPainter = (fields, boxOf, on, look) => {
  const radii = fields.map(radiusOf), arms = radii.map(armsOf);
  return (ctx, t) => {
    for (let i = 0; i < fields.length; i++) {
      const fb = boxOf(fields[i].getBoundingClientRect());
      paintRevealNeon(ctx, fb, on, t, look, radii[i], arms[i](fb));
    }
  };
};

// Plays over `el`; `r` is its box when it was measured before a change hid it. `live`: the box grows or shrinks under
// the light. `whole`: a badge framed whole, clear of its text, as its slot slides. `from`: the control that opens it, the
// light led out of its right edge through each field. False where nothing can paint.
export function neonReveal(el, on, { ms = REVEAL_NEON_MS, r = null, live = false, whole = false, from = null } = {}) {
  try {
    if (!canLight(el)) return false;
    const b = r ?? el.getBoundingClientRect();
    if (!(b.width >= 6 && b.height >= 6)) return false;
    const src = from?.getBoundingClientRect?.() ?? null;
    const led = !!(src && src.width > 0);
    const left = led ? Math.min(b.left, src.right) : b.left, top = led ? Math.min(b.top, src.top) : b.top;
    const right = Math.max(b.left + b.width, led ? src.right : 0), bottom = Math.max(b.top + b.height, led ? src.bottom : 0);
    const pad = PAD_PX + (whole && !led ? RIM_GAP_PX : 0);
    const boxOf = (c) => ({ x: c.left - left + pad, y: c.top - top + pad, w: c.width, h: c.height });
    const look = neonLook(document), total = motionMs(ms);
    const fields = led ? fieldsOf(el) : [];
    const paint = led ? fieldsPainter(fields, boxOf, on, look) : boxPainter(el, b, boxOf, on, look, live, whole);
    // A box still on the page is followed as a layout moves it (the toolbar re-wrapping above the canvas card).
    const drift = r || live || whole ? null : followDrift(el);
    let shift = '';
    const played = lightOver(el, padded(left, top, right, bottom, pad), REVEAL_NEON_CLASS, levelFor(el), total, (ctx, t, stage) => {
      const now = drift ? drift() : shift;
      if (now !== shift) stage.style.transform = shift = now;
      paint(ctx, t);
    });
    if (played) for (const f of led ? fields : [el]) wipe(f, on, total);
    return played;
  } catch { return false; }
}
