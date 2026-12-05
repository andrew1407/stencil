// The picture the destiny word puts on the canvas (config/destiny.json `image`): on a dark ground, a fire halo and a
// swirling burst of glowing embers, golden at its eye to crimson and plum at its rim, and in it the alchemical fire
// triangle as a heavy glowing band in a dark rim, embers spiralling inside it.
import { DESTINY, burstEmbers, sigilTriangle, swirlEmbers } from './rules.js';
import { paintedBlob } from '../skin/scene.js';

const IMG = DESTINY.image;

// Embers add their light ('lighter'): a soft wide glow under each, then its bright core.
const paintEmbers = (ctx, embers, glow, glowAlpha) => {
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  for (const e of embers) {
    ctx.fillStyle = e.color;
    if (glow > 1) {
      ctx.globalAlpha = e.alpha * glowAlpha;
      ctx.beginPath();
      ctx.ellipse(e.x, e.y, e.len * glow / 2, e.wid * glow / 2, e.rot, 0, 2 * Math.PI);
      ctx.fill();
    }
    ctx.globalAlpha = e.alpha;
    ctx.beginPath();
    ctx.ellipse(e.x, e.y, e.len / 2, e.wid / 2, e.rot, 0, 2 * Math.PI);
    ctx.fill();
  }
  ctx.restore();
};

const paintHalo = (ctx, w, h) => {
  const B = IMG.burst, H = IMG.halo, cx = w * B.cxShare, cy = h * B.cyShare;
  const g = ctx.createRadialGradient(cx, cy, 0, cx, cy, h * H.rShare);
  for (const [color, stop] of H.colors) g.addColorStop(stop, color);
  ctx.save();
  ctx.globalAlpha = H.alpha;
  ctx.fillStyle = g;
  ctx.fillRect(0, 0, w, h);
  ctx.restore();
};

const trace = (ctx, pts) => {
  ctx.moveTo(pts[0][0], pts[0][1]);
  for (const [x, y] of pts.slice(1)) ctx.lineTo(x, y);
  ctx.closePath();
};

const paintSigil = (ctx, w, h) => {
  const S = IMG.sigil, tri = sigilTriangle(w, h);
  // The swirl, held inside the inner triangle.
  ctx.save();
  ctx.beginPath(); trace(ctx, tri.inner); ctx.clip();
  paintEmbers(ctx, swirlEmbers(w, h), 2.2, 0.25);
  ctx.restore();
  // The band: its dark rim round both edges, then its fill glowing, a hole where the inner triangle is.
  const band = () => { ctx.beginPath(); trace(ctx, tri.outer); trace(ctx, [...tri.inner].reverse()); };
  ctx.lineJoin = 'miter';
  band();
  ctx.strokeStyle = S.rim;
  ctx.lineWidth = S.rimWidth;
  ctx.stroke();
  ctx.save();
  ctx.shadowColor = S.glow;
  ctx.shadowBlur = h * S.glowShare;
  const g = ctx.createLinearGradient(0, tri.cy - tri.R, 0, tri.cy + tri.R / 2);
  for (const [color, at] of S.fill) g.addColorStop(at, color);
  ctx.fillStyle = g;
  band();
  ctx.fill('nonzero');
  ctx.restore();
};

export const paintDestinyImage = (ctx) => {
  const { width: w, height: h } = IMG;
  ctx.fillStyle = IMG.background;
  ctx.fillRect(0, 0, w, h);
  paintHalo(ctx, w, h);
  paintEmbers(ctx, burstEmbers(w, h), IMG.burst.glow, IMG.burst.glowAlpha);
  paintSigil(ctx, w, h);
};

export const destinyImageBlob = () => paintedBlob(IMG, paintDestinyImage, 'destiny');
