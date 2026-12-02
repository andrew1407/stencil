// The picture the retrowave word puts on the canvas (config/retrowave.json `image`): a starry night, a violet-to-cyan
// slit sun in its glow, a low-poly ridge along the horizon and nearer hills at the sides drawn as neon wireframe with
// small neon palms on them (scenery.js), and a magenta grid floor running to a glowing horizon, its middle in cyan.
import { RETROWAVE, horizonY, starPoints, sunDisc, sunBands, floorGrid, noise } from './rules.js';
import { paintRidges, paintPalms, paintTriangles } from './scenery.js';
import { paintedBlob } from '../skin/scene.js';

const IMG = RETROWAVE.image;
const TAU = Math.PI * 2;

const vertical = (ctx, y0, y1, stops) => {
  const g = ctx.createLinearGradient(0, y0, 0, y1);
  for (const [color, at] of stops) g.addColorStop(at, color);
  return g;
};

// A four-point glint: the brightest stars.
const sparkle = (ctx, x, y, r) => {
  ctx.beginPath();
  ctx.moveTo(x - r, y); ctx.lineTo(x + r, y); ctx.moveTo(x, y - r); ctx.lineTo(x, y + r);
  ctx.stroke();
};

const paintSky = (ctx, w, h) => {
  const top = horizonY(h), sky = vertical(ctx, 0, top, IMG.sky);
  ctx.fillStyle = sky;
  ctx.fillRect(0, 0, w, top);
  ctx.fillStyle = IMG.stars.color;
  ctx.strokeStyle = IMG.stars.color;
  ctx.lineWidth = 1;
  starPoints(w, h).forEach((s, i) => {
    ctx.globalAlpha = s.alpha;
    ctx.beginPath(); ctx.arc(s.x, s.y, s.r, 0, TAU); ctx.fill();
    if (i < IMG.stars.sparkles) sparkle(ctx, s.x, s.y, 4 + 5 * noise(i, 5));
  });
  ctx.globalAlpha = 1;
  return sky;
};

// The disc glows, then the slits are painted in the sky's own gradient, so they read as cut through.
const paintSun = (ctx, w, h, sky) => {
  const { cx, cy, r } = sunDisc(w, h);
  ctx.save();
  ctx.shadowColor = IMG.sun.glow;
  ctx.shadowBlur = h * IMG.sun.glowShare;
  ctx.fillStyle = vertical(ctx, cy - r, cy + r, IMG.sun.stops);
  ctx.beginPath(); ctx.arc(cx, cy, r, 0, TAU); ctx.fill();
  ctx.restore();
  ctx.save();
  ctx.beginPath(); ctx.arc(cx, cy, r + 1, 0, TAU); ctx.clip();
  ctx.fillStyle = sky;
  for (const b of sunBands(w, h)) ctx.fillRect(cx - r - 1, b.y, 2 * r + 2, b.h);
  ctx.restore();
};

const strokeGrid = (ctx, ys, rays, w) => {
  ctx.beginPath();
  for (const y of ys) { ctx.moveTo(0, y); ctx.lineTo(w, y); }
  for (const r of rays) { ctx.moveTo(r.x0, r.y0); ctx.lineTo(r.x1, r.y1); }
  ctx.stroke();
};

// The ground and its grid twice (a wide faint glow, then the bright core), the middle rays in the centre colour.
const paintFloor = (ctx, w, h) => {
  const top = horizonY(h), { ys, rays } = floorGrid(w, h), g = IMG.grid;
  ctx.fillStyle = vertical(ctx, top, h, IMG.floor);
  ctx.fillRect(0, top, w, h - top);
  ctx.save();
  ctx.beginPath(); ctx.rect(0, top, w, h - top); ctx.clip();
  ctx.lineCap = 'round';
  const side = rays.filter((r) => !r.center), middle = rays.filter((r) => r.center);
  for (const [color, width, alpha] of [[g.glow, g.glowWidth, 0.35], [g.color, g.lineWidth, 0.95]]) {
    ctx.strokeStyle = color; ctx.lineWidth = width; ctx.globalAlpha = alpha;
    strokeGrid(ctx, ys, side, w);
  }
  ctx.shadowColor = g.center; ctx.shadowBlur = 10;
  ctx.strokeStyle = g.center; ctx.lineWidth = g.lineWidth + 0.4; ctx.globalAlpha = 1;
  strokeGrid(ctx, [], middle, w);
  ctx.restore();
};

const paintHorizon = (ctx, w, h) => {
  const top = horizonY(h);
  ctx.save();
  ctx.shadowColor = IMG.grid.color; ctx.shadowBlur = 18;
  ctx.fillStyle = IMG.horizon;
  ctx.fillRect(0, top - 1, w, 2.5);
  ctx.restore();
};

export const paintRetrowaveImage = (ctx) => {
  const { width: w, height: h } = IMG;
  const sky = paintSky(ctx, w, h);
  paintSun(ctx, w, h, sky);
  paintRidges(ctx, w, h, IMG.mountains);
  paintFloor(ctx, w, h);
  paintHorizon(ctx, w, h);
  paintRidges(ctx, w, h, IMG.hills);
  paintPalms(ctx, w, h);
  paintTriangles(ctx, w, h);
};

export const retrowaveImageBlob = () => paintedBlob(IMG, paintRetrowaveImage, 'retrowave');
