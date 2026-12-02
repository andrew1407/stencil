// The retrowave picture's scenery (config/retrowave.json `image`): the low-poly ridges drawn as neon wireframe, the
// small neon palms on the side hills and the triangle outlines at the edges. Geometry from rules.js.
import { RETROWAVE, ridgeWire, palmShape, edgeTriangles } from './rules.js';

const IMG = RETROWAVE.image;

const trace = (ctx, pts, close) => {
  pts.forEach((p, i) => (i ? ctx.lineTo(p.x, p.y) : ctx.moveTo(p.x, p.y)));
  if (close) ctx.closePath();
};
const path = (ctx, pts, close = true) => { ctx.beginPath(); trace(ctx, pts, close); };
// Several open polylines as one path, so one stroke lights them all.
const paths = (ctx, list) => { ctx.beginPath(); for (const pts of list) trace(ctx, pts, false); };

// A line as light: a wide faint glow under a bright core.
const neon = (ctx, draw, color, width, glow = 10) => {
  ctx.save();
  ctx.lineCap = 'round'; ctx.lineJoin = 'round';
  ctx.strokeStyle = color; ctx.shadowColor = color; ctx.shadowBlur = glow;
  ctx.globalAlpha = 0.35; ctx.lineWidth = width * 3; draw(); ctx.stroke();
  ctx.globalAlpha = 1; ctx.lineWidth = width; draw(); ctx.stroke();
  ctx.restore();
};

// `set` is mountains or hills: each ridge filled dark, its struts thin, its crest bright.
export const paintRidges = (ctx, w, h, set = IMG.mountains) => {
  for (const ridge of set.ridges) {
    const { outline, peaks, wires } = ridgeWire(ridge, w, h);
    path(ctx, outline);
    ctx.fillStyle = set.fill;
    ctx.fill();
    neon(ctx, () => { ctx.beginPath(); for (const [a, b] of wires) { ctx.moveTo(a.x, a.y); ctx.lineTo(b.x, b.y); } }, set.wire, 1, 6);
    neon(ctx, () => path(ctx, peaks, false), set.edge, 2, 12);
  }
};

export const paintPalms = (ctx, w, h) => {
  const color = IMG.palm.color;
  for (const palm of IMG.palms) {
    const { trunk, leaves } = palmShape(palm, w, h);
    neon(ctx, () => path(ctx, trunk, false), color, 2.2, 10);
    neon(ctx, () => paths(ctx, leaves), color, 1.6, 10);
  }
};

export const paintTriangles = (ctx, w, h) => {
  const t = IMG.triangles;
  for (const tri of edgeTriangles(w, h)) {
    neon(ctx, () => path(ctx, tri), t.glow, 3, 14);
    neon(ctx, () => path(ctx, tri), t.color, 1.2, 4);
  }
};
