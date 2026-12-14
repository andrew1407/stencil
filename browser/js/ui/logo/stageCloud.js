// The cloud around the stage's mark: motes born on its edge, posed by the shared styleFrame and
// shaped by the shared grain kit (cloud.js), so fire, water and dust look the same here as
// everywhere else. Desktop twin: app/logo/LogoStagePaint.cpp.
import { styleFrame, tintOf, stopOfTint, dustMix, fract, PARTICLE_STYLES, STYLE_WATER, STYLE_FIRE } from '../dust/flight.js';
import { grainShape, paletteCss, SHAPE_OVAL, SHAPE_WAVE, SHAPE_TRIANGLE, SHAPE_STREAK } from '../dust/grain.js';
import { fillGrains, resolveColour } from '../dust/cloud.js';
import { STAGE, markEdge } from './stageRules.js';

const CLOUD = STAGE.cloud;
const lerp = (range, t) => range[0] + (range[1] - range[0]) * t;

// The point `u` (0–1) of the way round a w×h box centred on 0, clockwise from its top-left, and its outward normal.
export const outlinePoint = (w, h, u, into = {}) => {
  const put = (x, y, nx, ny) => { into.x = x; into.y = y; into.nx = nx; into.ny = ny; return into; };
  let d = fract(u) * 2 * (w + h);
  if (d < w) return put(d - w / 2, -h / 2, 0, -1);
  if ((d -= w) < h) return put(w / 2, d - h / 2, 1, 0);
  if ((d -= h) < w) return put(w / 2 - d, h / 2, 0, 1);
  return put(-w / 2, h / 2 - (d - w), -1, 0);
};

// A box's edge as a birthplace (`rim` {w, h, spread}): born anywhere along it, thrown out along its normal
// fanned by `spread` turns and leaning off the centre, so the corners spray as the stage's mark does.
const rimMote = (size, reach, rnd, rim) => {
  const p = outlinePoint(rim.w, rim.h, rnd());
  const d = Math.hypot(p.x, p.y) || 1;
  const angle = Math.atan2(p.ny + 0.35 * p.y / d, p.nx + 0.35 * p.x / d) + (rnd() - 0.5) * 2 * rim.spread * 2 * Math.PI;
  const speed = lerp(CLOUD.speedShare, rnd()) * size * reach;
  return { x: p.x, y: p.y, vx: Math.cos(angle) * speed, vy: Math.sin(angle) * speed, age: 0,
    life: lerp(CLOUD.lifeMs, rnd()), r: lerp(CLOUD.sizeShare, rnd()) * size * 0.5, w: rnd(), len: size * CLOUD.styleThrowShare };
};

// A mote leaving the mark's edge at a random heading: it drifts outward, ages, and fades.
// `reach` carries the hold's intensity into how far it travels, so the cloud widens under a press.
export const newStageMote = (size, reach = 1, rnd = Math.random, dir = null, rim = null) => {
  // With a heading the grains form a PLUME clear of the mark: born a gap behind it, thrown
  // further back, so the trail reads beside the icon instead of under it. `dir`'s LENGTH is how
  // strongly it forms, so the ring becomes a tail as the mark picks up speed instead of at a step.
  const pull = dir ? Math.min(1, Math.hypot(dir.x, dir.y)) : 0;
  if (rim && (pull === 0 || rnd() >= pull)) return rimMote(size, reach, rnd, rim);
  const spread = Math.PI - (Math.PI - CLOUD.tailSpreadTurns * 2 * Math.PI) * pull;
  const angle = pull > 0 ? Math.atan2(-dir.y, -dir.x) + (rnd() - 0.5) * 2 * spread
                         : rnd() * 2 * Math.PI;
  const speed = lerp(CLOUD.speedShare, rnd()) * size * reach * (1 + (CLOUD.tailSpeedScale - 1) * pull);
  // At rest a grain is born along the mark's own rounded-square outline — a ring of radius size/2
  // buries its four corners under the art — and slides out to the plume's gap as the tail forms.
  const ring = markEdge(size, angle);
  const gap = size * CLOUD.tailGapShare;
  const at = { x: ring.x + (Math.cos(angle) * gap - ring.x) * pull,
               y: ring.y + (Math.sin(angle) * gap - ring.y) * pull };
  return {
    x: at.x, y: at.y,
    vx: Math.cos(angle) * speed, vy: Math.sin(angle) * speed,
    age: 0, life: lerp(CLOUD.lifeMs, rnd()),
    r: lerp(CLOUD.sizeShare, rnd()) * size * 0.5,
    w: rnd(), len: size * CLOUD.styleThrowShare,
  };
};

// A styled grain keeps dust's size; one too thin for a line wears its body shape, since under
// lineMinPx a streak or a wave reads as a dash. Its heading is its own hash's, never radial.
const BODY = Object.freeze({ [STYLE_WATER]: SHAPE_OVAL, [STYLE_FIRE]: SHAPE_TRIANGLE });
export const styleStageMote = (m, code) => {
  m.a = fract(m.w * 5.19 + 0.63) * 2 * Math.PI;
  m.shape = grainShape(code, m.w);
  const isLine = m.shape === SHAPE_STREAK || m.shape === SHAPE_WAVE;
  if (isLine && m.r < CLOUD.lineMinPx) m.shape = BODY[code];   // only water and fire draw lines
  return m;
};

export const stepStageMote = (m, dt) => {
  const k = dt / 1000;
  m.x += m.vx * k; m.y += m.vy * k;
  const drag = Math.exp(-dt / 700);
  m.vx *= drag; m.vy *= drag;
  m.age += dt;
  return m.age < m.life;
};

// Quick in, long ease-out — the voice cloud's shape, so one fade reads across the app.
export const stageMoteAlpha = (m) => {
  const p = m.age / m.life;
  return p < 0.1 ? p / 0.1 : 1 - (p - 0.1) / 0.9;
};

export const spawnStageCount = (intensity, dt, rnd = Math.random) => {
  const n = CLOUD.rate * intensity * (dt / 16.7);
  return Math.floor(n) + (rnd() < n % 1 ? 1 : 0);
};

// The style's drift points out of the mark, not down the screen, so the ring stays even.
export const driftedStageMote = (m, f, into = {}) => {
  const d = Math.hypot(m.x, m.y);
  if (d <= 0) { into.x = m.x + f.sx; into.y = m.y + f.sy; return into; }
  const ux = m.x / d, uy = m.y / d, out = Math.abs(f.sy);
  into.x = m.x + ux * out + uy * f.sx;
  into.y = m.y + uy * out - ux * f.sx;
  return into;
};

// One emitter per stage: `style` is a dustCloud style name, null for a show that flies none. A small mark
// (a drag's ghost) takes `grainScale` x bigger grains, and `palette` the CSS colours in place of the dust's
// own (paletteCss: a drag's shards fly in the skin's drag colours).
export const createStageCloud = (style, { grainScale = 1, palette = null } = {}) => {
  const motes = [];
  const code = PARTICLE_STYLES[style] ?? null;
  let colours = null;
  const out = {};
  const spot = {};
  // Per (colour, alpha step) key: 5 doubles a grain, grown by doubling and reused every frame,
  // painted in the order the keys first appeared.
  const grains = [];
  const counts = [];
  const order = [];
  const poly = [];
  return {
    get live() { return motes.length; },
    // Each grain's drawn place at tMs, relative to the mark's centre.
    placed(tMs) {
      return motes.map((m) => {
        const p = Math.min(1, m.age / m.life);
        return driftedStageMote(m, styleFrame(code, p, p, m.w, m.len, tMs, {}));
      });
    },
    // `boost` is the stage's: 1 at rest, more under the pointer, most while it is held down. A box's `rim` is
    // born on instead of the mark, `births` scales the rate alone and `cap` bounds the live grains.
    step(dt, size, boost = 1, { dir = null, rnd = Math.random, rim = null, births = 1, cap = CLOUD.maxLive } = {}) {
      if (code === null) return 0;
      const want = Math.min(spawnStageCount(boost * births, dt, rnd), cap - motes.length);
      for (let i = 0; i < want; i++) {
        const m = newStageMote(size, boost, rnd, dir, rim);
        m.r *= grainScale;
        motes.push(styleStageMote(m, code));
      }
      let kept = 0;
      for (const m of motes) if (stepStageMote(m, dt)) motes[kept++] = m;
      motes.length = kept;
      return kept;
    },
    // Painted around (x, y) in the same batched fills every other cloud uses. `scale` is the
    // mark's own: the grains grow out of the header logo with it and shrink back into it.
    draw(ctx, doc, x, y, tMs, scale = 1) {
      if (code === null || !motes.length) return;
      if (!colours) colours = (palette ?? paletteCss()).map((css) => resolveColour(doc, css));
      for (const key of order) counts[key] = 0;
      for (const m of motes) {
        const p = Math.min(1, m.age / m.life);
        styleFrame(code, p, p, m.w, m.len, tMs, out);
        const alpha = stageMoteAlpha(m) * out.glow;
        if (alpha < 0.01) continue;
        const at = driftedStageMote(m, out, spot);
        const tint = tintOf(m.w);
        const mix = tint < 0 && code === PARTICLE_STYLES.dust ? dustMix(m.w, false) : out.mix;
        const key = Math.min(colours.length - 1, stopOfTint(mix, tint)) * 10 + Math.round(alpha * 9);
        if (grains[key] === undefined) { order.push(key); counts[key] = 0; }
        const n = counts[key];
        let b = grains[key];
        if (!b || (n + 1) * 5 > b.length) {
          const grown = new Float64Array(Math.max(320, (b?.length ?? 0) * 2));
          if (b) grown.set(b);
          grains[key] = b = grown;
        }
        const o = n * 5;
        b[o] = x + at.x * scale; b[o + 1] = y + at.y * scale; b[o + 2] = m.r * out.scale * scale;
        b[o + 3] = m.shape; b[o + 4] = m.a;
        counts[key] = n + 1;
      }
      for (const key of order) {
        if (!counts[key]) continue;
        ctx.globalAlpha = (key % 10) / 9;
        ctx.fillStyle = colours[Math.floor(key / 10)];
        fillGrains(ctx, grains[key], counts[key], poly);
      }
      ctx.globalAlpha = 1;
    },
  };
};
