// The picture the creed word puts on the canvas (config/creed.json `image`): a misty teal sky, soft haze, a sea of
// glowing motes on a ground plane running to a bright horizon, and big out-of-focus bokeh floating over it.
import { CREED, seaMotes, hazeBlobs, bokehDiscs, wavePoints } from './rules.js';
import { paintedBlob } from '../skin/scene.js';

const IMG = CREED.image;

// A soft disc: a radial gradient from `color` at `alpha` to nothing at its rim.
const softDisc = (ctx, d, color, core = 0) => {
  const g = ctx.createRadialGradient(d.x, d.y, 0, d.x, d.y, d.r);
  g.addColorStop(0, color);
  g.addColorStop(core, color);
  g.addColorStop(1, 'transparent');
  ctx.globalAlpha = d.alpha;
  ctx.fillStyle = g;
  ctx.beginPath();
  ctx.arc(d.x, d.y, d.r, 0, 2 * Math.PI);
  ctx.fill();
};

const paintSky = (ctx, w, h) => {
  const g = ctx.createLinearGradient(0, 0, 0, h);
  for (const [color, at] of IMG.sky) g.addColorStop(at, color);
  ctx.fillStyle = g;
  ctx.fillRect(0, 0, w, h);
};

const paintGlow = (ctx, w, h) => {
  const G = IMG.glow, hy = h * IMG.horizonShare, half = h * G.heightShare;
  const g = ctx.createLinearGradient(0, hy - half, 0, hy + half);
  g.addColorStop(0, 'transparent');
  g.addColorStop(0.5, G.color);
  g.addColorStop(1, 'transparent');
  ctx.globalAlpha = G.alpha;
  ctx.fillStyle = g;
  ctx.fillRect(0, hy - half, w, 2 * half);
  const line = ctx.createLinearGradient(0, 0, w, 0);
  line.addColorStop(0, 'transparent');
  line.addColorStop(0.5, G.color);
  line.addColorStop(1, 'transparent');
  // The line itself rides a gentle wave, as the page's horizon does.
  ctx.globalAlpha = G.lineAlpha;
  ctx.strokeStyle = line;
  ctx.lineWidth = 2;
  ctx.beginPath();
  for (const [x, y] of wavePoints(w / 2, hy, CREED.field.swell.px * 0.6)) ctx.lineTo(x, y);
  ctx.stroke();
};

// Each mote adds its light: a wide soft glow under it, then its core.
const paintSea = (ctx, w, h) => {
  const S = IMG.sea;
  for (const m of seaMotes(w, h)) {
    ctx.fillStyle = m.color;
    ctx.globalAlpha = m.alpha * S.glowAlpha;
    ctx.beginPath(); ctx.arc(m.x, m.y, m.r * S.glow, 0, 2 * Math.PI); ctx.fill();
    ctx.globalAlpha = m.alpha;
    ctx.beginPath(); ctx.arc(m.x, m.y, m.r, 0, 2 * Math.PI); ctx.fill();
  }
};

export const paintCreedImage = (ctx) => {
  const { width: w, height: h } = IMG;
  paintSky(ctx, w, h);
  ctx.save();
  ctx.globalCompositeOperation = 'lighter';
  for (const d of hazeBlobs(w, h)) softDisc(ctx, d, IMG.haze.color);
  paintGlow(ctx, w, h);
  paintSea(ctx, w, h);
  for (const d of bokehDiscs(w, h)) softDisc(ctx, d, IMG.bokeh.color, 0.55);
  ctx.restore();
};

export const creedImageBlob = () => paintedBlob(IMG, paintCreedImage, 'creed');
