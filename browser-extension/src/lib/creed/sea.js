// The creed page's sea of light on one canvas in the sky (sky.js): field.js poses every mote each frame, each drawn
// as a cached glow sprite in its depth's colour, added as light. Its colours are the accent's; under reduced motion it
// paints one still frame. startSea returns the stop that cancels the frame and the listener. Browser twin:
// js/ui/creed/sea.js (tests/portParityFunctions.test.js); the resize watch is lib/skin/resize.js.
import { FIELD, fieldMotes, projectMote, spriteIndex, spriteColors } from './field.js';
import { motionReduced } from '../prefs/motionPrefs.js';
import { onWindowResize } from '../skin/resize.js';

const SPRITE_PX = 64;
// The one posed mote a frame writes each mote into in turn: no allocation per mote per frame.
const POSED = { x: 0, y: 0, r: 0, alpha: 0, far: 0 };

// A disc of light `SPRITE_PX` wide: a bright core in a halo (`soft` = an even, out-of-focus disc).
const sprite = (doc, color, soft) => {
  const c = doc.createElement('canvas');
  c.width = c.height = SPRITE_PX;
  const ctx = c.getContext('2d'), m = SPRITE_PX / 2;
  const g = ctx.createRadialGradient(m, m, 0, m, m, m);
  g.addColorStop(0, color);
  g.addColorStop(soft ? 0.7 : 0.18, color);
  g.addColorStop(soft ? 0.82 : 0.4, soft ? `${color}88` : `${color}55`);
  g.addColorStop(1, `${color}00`);
  ctx.fillStyle = g;
  ctx.fillRect(0, 0, SPRITE_PX, SPRITE_PX);
  return c;
};

export const paintSea = (ctx, motes, sprites, t, w, h, spec = FIELD) => {
  ctx.clearRect(0, 0, w, h);
  ctx.globalCompositeOperation = 'lighter';
  for (const m of motes) {
    const p = projectMote(m, t, w, h, spec, POSED);
    if (!p || p.alpha <= 0.01) continue;
    const soft = p.r > spec.softPx;
    const d = (soft ? 2 : 4) * Math.max(p.r, 0.6);
    ctx.globalAlpha = soft ? p.alpha * spec.softAlpha : p.alpha;
    ctx.drawImage(sprites[soft ? 1 : 0][spriteIndex(p.far, spec)], p.x - d / 2, p.y - d / 2, d, d);
  }
  ctx.globalAlpha = 1;
  ctx.globalCompositeOperation = 'source-over';
};

// A CSS colour as #rrggbb, through a one-pixel canvas: the sprites append their own alpha to it.
const hexOf = (doc, css) => {
  const ctx = Object.assign(doc.createElement('canvas'), { width: 1, height: 1 }).getContext('2d');
  ctx.fillStyle = css;
  ctx.fillRect(0, 0, 1, 1);
  const d = ctx.getImageData(0, 0, 1, 1).data;
  return `#${[0, 1, 2].map((i) => d[i].toString(16).padStart(2, '0')).join('')}`;
};

// The motes' colours near to far from the page's tokens (css/creed/tokens.css), so the sea takes the accent; the
// table's own without them.
const themedStops = (doc, canvas, spec) => {
  const view = doc.defaultView;
  if (!view.getComputedStyle) return spec.colors;
  const read = (v) => { canvas.style.color = `var(${v})`; return view.getComputedStyle(canvas).color; };
  const stops = [['--cr-mote-near', 0], ['--cr-mote', 0.55], ['--cr-mote-far', 1]].map(([v, at]) => [read(v), at]);
  canvas.style.color = '';
  return stops.every(([c]) => c) ? stops.map(([c, at]) => [hexOf(doc, c), at]) : spec.colors;
};

export const startSea = (doc, canvas, table = FIELD) => {
  const ctx = canvas?.getContext?.('2d');
  const view = doc?.defaultView;
  if (!ctx || !view) return () => {};
  const spec = { ...table, colors: themedStops(doc, canvas, table) };
  const colors = spriteColors(spec);
  const sprites = [colors.map((c) => sprite(doc, c, false)), colors.map((c) => sprite(doc, c, true))];
  const motes = fieldMotes(spec);
  let w = 0, h = 0, frame = 0;
  const fit = () => {
    const dpr = Math.min(view.devicePixelRatio || 1, spec.dprMax);
    w = view.innerWidth; h = view.innerHeight;
    canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  };
  const t0 = view.performance.now();
  const draw = (now) => paintSea(ctx, motes, sprites, (now - t0) / 1000, w, h, spec);
  // Every mote is repainted a frame: at most one a display's 60 Hz step, a 30 Hz one where a paint costs over 6 ms
  // (a slow device), back under 3 ms. `cost` is the paint's running mean, ms.
  let frameMs = 16, cost = 0, painted = -frameMs;
  const tick = (now) => {
    if (now - painted >= frameMs) {
      painted = now;
      const t = view.performance.now();
      draw(now);
      cost += (view.performance.now() - t - cost) * 0.1;
      frameMs = cost > 6 ? 33 : cost < 3 ? 16 : frameMs;
    }
    frame = view.requestAnimationFrame(tick);
  };
  const still = motionReduced();
  const unResize = onWindowResize(() => { fit(); draw(still ? t0 : view.performance.now()); });   // a refit clears the canvas
  fit();
  if (still) draw(t0);
  else frame = view.requestAnimationFrame(tick);
  return () => { view.cancelAnimationFrame(frame); frame = 0; unResize(); };
};
