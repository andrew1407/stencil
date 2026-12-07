// The playstencil page's wave on one canvas in the sky (js/ui/playstencil/sky.js): rules.js poses every ribbon's strands and the
// sparkles each frame, drawn in the page's --ps-wave colour (as light, or as ink on a pale ground), faded out at both
// ends. Under reduced motion it paints one still frame. startWave returns the stop that cancels the frame and the listener.
import { WAVE, strandAt, centreAt, sparkleSeeds, sparkleAt } from './rules.js';
import { onWindowResize } from '../../utils/frameSync.js';
import { motionReduced } from '../motion/motionPrefs.js';

const strokeCurve = (ctx, at, w, h, steps) => {
  ctx.beginPath();
  for (let n = 0; n <= steps; n++) {
    const u = n / steps;
    if (n) ctx.lineTo(u * w, at(u) * h); else ctx.moveTo(0, at(u) * h);
  }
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

// `blend` 'lighter' adds the wave as light (a coloured or dark ground); 'source-over' lays it as ink (a pale one).
export const paintWave = (ctx, seeds, color, t, w, h, spec = WAVE, blend = 'lighter') => {
  ctx.clearRect(0, 0, w, h);
  ctx.globalCompositeOperation = blend;
  ctx.lineCap = 'round';
  const ink = edgeFade(ctx, w, color);
  ctx.strokeStyle = ink;
  for (const r of spec.ribbons) {
    ctx.globalAlpha = r.glow.alpha;
    for (const k of [1, 0.55, 0.25]) {
      ctx.lineWidth = r.glow.widthShare * h * k;
      strokeCurve(ctx, (u) => centreAt(r, u, t), w, h, spec.steps);
    }
    ctx.lineWidth = r.width;
    for (let i = 0; i < r.strands; i++) {
      // The middle strands are the brightest, as the ribbon's core catches the light.
      ctx.globalAlpha = r.alpha * (0.45 + 0.55 * Math.sin((Math.PI * (i + 0.5)) / r.strands));
      strokeCurve(ctx, (u) => strandAt(r, i, u, t), w, h, spec.steps);
    }
  }
  ctx.fillStyle = color;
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
  let w = 0, h = 0, frame = 0;
  const fit = () => {
    const dpr = Math.min(view.devicePixelRatio || 1, spec.dprMax);
    w = view.innerWidth; h = view.innerHeight;
    canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  };
  const t0 = view.performance.now();
  const draw = (now) => paintWave(ctx, seeds, color, (now - t0) / 1000, w, h, spec, blend);
  const tick = (now) => { draw(now); frame = view.requestAnimationFrame(tick); };
  const still = motionReduced();
  const unResize = onWindowResize(() => { fit(); if (still) draw(t0); });
  fit();
  if (still) draw(t0);
  else frame = view.requestAnimationFrame(tick);
  return () => { view.cancelAnimationFrame(frame); frame = 0; unResize(); };
};
