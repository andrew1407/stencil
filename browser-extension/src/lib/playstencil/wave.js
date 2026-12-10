// The playstencil page's wave on one canvas in the sky (sky.js): rules.js poses every ribbon's strands and the
// sparkles each frame, drawn in the page's --ps-wave colour (as light, or as ink on a pale ground), faded out at both
// ends. Under reduced motion it paints one still frame. startWave returns the stop that cancels the frame and the
// listener. Browser twin: js/ui/playstencil/wave.js (tests/portParityFunctions.test.js).
import { WAVE, centreAt, spreadAt, turnAt, lagOf, sparkleSeeds, sparkleAt } from './rules.js';
import { onWindowResize } from '../skin/resize.js';
import { motionReduced } from '../prefs/motionPrefs.js';

const FRAME_MS = 42;   // the wave's own frame, as the desktop's WAVE_FRAME_MS (support/playstencil/frames.cpp)
const GLOW = Object.freeze([1, 0.55, 0.25]);   // the glow's three passes, each a share of its width

// One frame's scratch, kept between frames: a ribbon's centre, spread and turn a step, and the line being stroked.
let rows = null;
const rowsFor = (steps) => {
  const row = () => new Float64Array(steps + 1);
  if (rows?.steps !== steps) rows = { steps, centre: row(), spread: row(), turn: row(), line: row() };
  return rows;
};

// A line across the window through `ys`, shares of the height at even steps.
const strokeLine = (ctx, ys, w, h) => {
  const steps = ys.length - 1;
  ctx.beginPath();
  ctx.moveTo(0, ys[0] * h);
  for (let n = 1; n <= steps; n++) ctx.lineTo((n / steps) * w, ys[n] * h);
  ctx.stroke();
};

// A left-to-right gradient that is `color` in the middle and nothing at either edge.
const edgeFade = (ctx, w, color) => {
  const g = ctx.createLinearGradient(0, 0, w, 0);
  g.addColorStop(0, 'transparent');
  g.addColorStop(0.18, color);
  g.addColorStop(0.82, color);
  g.addColorStop(1, 'transparent');
  return g;
};

// `ink` is the strands' edge-faded line and the sparkles' dot colour; `blend` 'lighter' adds the wave as light (a coloured
// or dark ground), 'source-over' lays it as ink (a pale one).
export const paintWave = (ctx, seeds, ink, t, w, h, spec = WAVE, blend = 'lighter') => {
  const { centre, spread, turn, line } = rowsFor(spec.steps);
  ctx.clearRect(0, 0, w, h);
  ctx.globalCompositeOperation = blend;
  ctx.lineCap = 'round';
  ctx.strokeStyle = ink.line;
  for (const r of spec.ribbons) {
    for (let n = 0; n <= spec.steps; n++) {
      const u = n / spec.steps;
      centre[n] = centreAt(r, u, t); spread[n] = spreadAt(r, u, t); turn[n] = turnAt(r, u, t);
    }
    ctx.globalAlpha = r.glow.alpha;
    for (const k of GLOW) {
      ctx.lineWidth = r.glow.widthShare * h * k;
      strokeLine(ctx, centre, w, h);
    }
    ctx.lineWidth = r.width;
    for (let i = 0; i < r.strands; i++) {
      const lag = lagOf(r, i);
      for (let n = 0; n <= spec.steps; n++) line[n] = centre[n] + spread[n] * Math.sin(turn[n] + lag);   // rules.js strandAt
      // The middle strands are the brightest, as the ribbon's core catches the light.
      ctx.globalAlpha = r.alpha * (0.45 + 0.55 * Math.sin((Math.PI * (i + 0.5)) / r.strands));
      strokeLine(ctx, line, w, h);
    }
  }
  ctx.fillStyle = ink.dot;
  for (const s of seeds) {
    const p = sparkleAt(s, t, w, h, spec.sparkles, spec.ribbons[0]);
    if (p.alpha <= 0.01) continue;
    ctx.globalAlpha = p.alpha;
    ctx.beginPath(); ctx.arc(p.x, p.y, p.r, 0, 2 * Math.PI); ctx.fill();
    ctx.globalAlpha = p.alpha * 0.25;
    ctx.beginPath(); ctx.arc(p.x, p.y, p.r * 3, 0, 2 * Math.PI); ctx.fill();
  }
  ctx.globalAlpha = 1;
  ctx.globalCompositeOperation = 'source-over';
};

// The wave's colour and blend from the page's tokens (css/playstencil/tokens.css); white light without them.
const waveInk = (doc, canvas) => {
  const view = doc.defaultView;
  if (!view.getComputedStyle) return { color: '#ffffff', blend: 'lighter' };
  canvas.style.color = 'var(--ps-wave, #ffffff)';
  const style = view.getComputedStyle(canvas);
  const color = style.color || '#ffffff';
  const blend = style.getPropertyValue?.('--ps-wave-blend')?.trim() === 'ink' ? 'source-over' : 'lighter';
  canvas.style.color = '';
  return { color, blend };
};

export const startWave = (doc, canvas, spec = WAVE) => {
  const ctx = canvas?.getContext?.('2d');
  const view = doc?.defaultView;
  if (!ctx || !view) return () => {};
  const { color, blend } = waveInk(doc, canvas);
  const seeds = sparkleSeeds(spec.sparkles);
  const ink = { line: null, dot: color };
  let w = 0, h = 0, frame = 0, beat = 0;
  const fit = () => {
    const dpr = Math.min(view.devicePixelRatio || 1, spec.dprMax);
    w = view.innerWidth; h = view.innerHeight;
    canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ink.line = edgeFade(ctx, w, color);
  };
  const draw = () => paintWave(ctx, seeds, ink, (beat * FRAME_MS) / 1000, w, h, spec, blend);
  // The page's own clock in FRAME_MS steps: a retint picks the wave up where it flowed. Still, it stands at 0.
  const tick = (now) => {
    const at = Math.floor(now / FRAME_MS);
    if (at !== beat) { beat = at; draw(); }
    frame = view.requestAnimationFrame(tick);
  };
  const still = motionReduced();
  const unResize = onWindowResize(() => { fit(); draw(); });   // a refit clears the canvas: its frame goes straight back
  fit();
  if (still) draw();
  else frame = view.requestAnimationFrame(tick);
  return () => { view.cancelAnimationFrame(frame); frame = 0; unResize(); };
};
