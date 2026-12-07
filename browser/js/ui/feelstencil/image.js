// The picture the feelstencil word puts on the canvas (config/feelstencil.json `image`): the grey studio ground, the
// pivots row, the green tiles round a charcoal panel with the focus tile in a white rim; the panel holds the orb and
// a caption, and STENCIL LIVE rides in it as lines.
import { FEELSTENCIL, tileRects } from './rules.js';
import { paintedBlob } from '../skin/scene.js';

const IMG = FEELSTENCIL.image;
const FACE = '"Segoe UI", "Helvetica Neue", Arial, sans-serif';

const paintTile = (ctx, t) => {
  if (t.focus) {
    ctx.shadowColor = 'rgba(0, 0, 0, 0.45)';
    ctx.shadowBlur = 18;
    ctx.shadowOffsetY = 6;
  }
  const [from, to] = t.dark ? [IMG.dark, IMG.dark] : IMG.tile;
  const g = ctx.createLinearGradient(t.x, t.y, t.x + t.w, t.y + t.h);
  g.addColorStop(0, from);
  g.addColorStop(1, to);
  ctx.fillStyle = g;
  ctx.fillRect(t.x, t.y, t.w, t.h);
  ctx.shadowColor = 'transparent';
  ctx.shadowBlur = 0;
  ctx.shadowOffsetY = 0;
  if (t.focus) {
    ctx.strokeStyle = 'rgba(255, 255, 255, 0.9)';
    ctx.lineWidth = 2;
    ctx.strokeRect(t.x + 1, t.y + 1, t.w - 2, t.h - 2);
  }
  if (!t.label) return;
  ctx.fillStyle = '#ffffff';
  ctx.font = `500 ${Math.round(t.h * 0.12)}px ${FACE}`;
  ctx.textBaseline = 'alphabetic';
  ctx.fillText(t.label, t.x + t.w * 0.07, t.y + t.h * 0.88);
};

// The mark's orb on the canvas: the S of points on the 64 grid of config/feelstencil.json `logo`, scaled to `r`.
const S_POINTS = [[44, 20], [32, 16], [20, 24], [32, 32], [44, 40], [32, 48], [20, 44]];
const paintOrb = (ctx, cx, cy, r) => {
  const orb = ctx.createRadialGradient(cx - r * 0.25, cy - r * 0.4, 0, cx, cy, r * 1.1);
  orb.addColorStop(0, '#ffffff');
  orb.addColorStop(0.5, '#dcdfe2');
  orb.addColorStop(1, '#868b91');
  ctx.fillStyle = orb;
  ctx.beginPath(); ctx.arc(cx, cy, r, 0, 2 * Math.PI); ctx.fill();
  const at = ([x, y]) => [cx + ((x - 32) / 29) * r, cy + ((y - 32) / 29) * r];
  ctx.strokeStyle = ctx.fillStyle = IMG.tile[1];
  ctx.lineWidth = r * 0.17;
  ctx.lineCap = ctx.lineJoin = 'round';
  const points = S_POINTS.map(at);
  ctx.beginPath();
  points.forEach(([x, y], i) => (i ? ctx.lineTo(x, y) : ctx.moveTo(x, y)));
  ctx.stroke();
  for (const [x, y] of points) { ctx.beginPath(); ctx.arc(x, y, r * 0.11, 0, 2 * Math.PI); ctx.fill(); }
};

export const paintFeelStencilImage = (ctx) => {
  const { width: w, height: h } = IMG;
  const ground = ctx.createLinearGradient(0, 0, 0, h);
  for (const [color, at] of IMG.ground) ground.addColorStop(at, color);
  ctx.fillStyle = ground;
  ctx.fillRect(0, 0, w, h);
  ctx.font = `300 ${Math.round(h * 0.05)}px ${FACE}`;
  ctx.textBaseline = 'alphabetic';
  let x = w * 0.13;
  IMG.pivots.forEach((word, i) => {
    ctx.fillStyle = i ? 'rgba(255, 255, 255, 0.45)' : '#ffffff';
    ctx.fillText(word, x, h * IMG.pivotYShare);
    x += ctx.measureText(word).width + w * 0.035;
  });
  for (const t of tileRects(w, h)) paintTile(ctx, t);
  paintOrb(ctx, w * IMG.orb.xShare, h * IMG.orb.yShare, h * IMG.orb.rShare);
  ctx.fillStyle = 'rgba(255, 255, 255, 0.78)';
  ctx.font = `400 ${Math.round(h * 0.026)}px ${FACE}`;
  ctx.textAlign = 'center';
  ctx.fillText(IMG.caption.text, w / 2, h * IMG.caption.yShare);
  ctx.textAlign = 'start';
};

export const feelStencilImageBlob = () => paintedBlob(IMG, paintFeelStencilImage, 'feelstencil');
