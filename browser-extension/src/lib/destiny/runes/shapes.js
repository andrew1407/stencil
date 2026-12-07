// The destiny glyphs' geometry on the line-art's 24 grid: blades, diamonds, crescents and frames as polygons.
// A solid is wound one way and a hole the other, so a part's pieces fuse under nonzero fill. DOM-free.
// Browser twin: js/ui/destiny/runes/shapes.js, the whole file (tests/portParity.test.js).
const R = (v) => Math.round(v * 100) / 100;
const rad = (deg) => (deg * Math.PI) / 180;

const piece = (p, hole = false) => ({ p, hole });
const area = (p) => p.reduce((s, [x, y], i) => { const [x2, y2] = p[(i + 1) % p.length]; return s + x * y2 - x2 * y; }, 0);

// Polygons as one path: a solid's signed area positive, a hole's negative.
export const pathOf = (polys) => polys.map(({ p, hole }) => {
  const pts = (area(p) > 0) === !hole ? p : [...p].reverse();
  return `M${pts.map(([x, y]) => `${R(x)} ${R(y)}`).join('L')}Z`;
}).join('');

export const linesOf = (lines) => lines.map(([[x1, y1], [x2, y2]]) => `M${R(x1)} ${R(y1)}L${R(x2)} ${R(y2)}`).join('');

export const poly = (...pts) => [piece(pts)];

// A blade from a to b, `w` wide in the middle; `ta`/`tb` are the shares of its length each end tapers to a point (0 = square).
export const blade = ([ax, ay], [bx, by], w, ta = 0.25, tb = 0.25) => {
  const L = Math.hypot(bx - ax, by - ay), ux = (bx - ax) / L, uy = (by - ay) / L;
  const nx = (-uy * w) / 2, ny = (ux * w) / 2;
  const at = (t, s) => [ax + ux * L * t + nx * s, ay + uy * L * t + ny * s];
  const p = [];
  if (ta > 0) p.push([ax, ay]);
  p.push(at(ta, 1), at(1 - tb, 1));
  if (tb > 0) p.push([bx, by]);
  p.push(at(1 - tb, -1), at(ta, -1));
  return [piece(p)];
};
export const bar = (a, b, w) => blade(a, b, w, 0, 0);

export const diamond = (cx, cy, rx, ry = rx) => poly([cx, cy - ry], [cx + rx, cy], [cx, cy + ry], [cx - rx, cy]);
export const holeDiamond = (cx, cy, rx, ry = rx) => [piece([[cx, cy - ry], [cx + rx, cy], [cx, cy + ry], [cx - rx, cy]], true)];

const circle = (cx, cy, r, n = 28) =>
  Array.from({ length: n }, (_, i) => [cx + r * Math.cos((2 * Math.PI * i) / n), cy + r * Math.sin((2 * Math.PI * i) / n)]);
export const disc = (cx, cy, r) => [piece(circle(cx, cy, r))];
export const ring = (cx, cy, r, w) => [piece(circle(cx, cy, r + w / 2)), piece(circle(cx, cy, r - w / 2), true)];

// A crescent band along a circle from a0 to a1 (degrees, clockwise on screen), tapering to points over `ta`/`tb` of it.
export const arc = (cx, cy, r, w, a0, a1, ta = 0, tb = 0, n = 28) => {
  const outer = [], inner = [];
  for (let i = 0; i <= n; i++) {
    const t = i / n, a = rad(a0 + (a1 - a0) * t);
    const k = Math.min(1, ta > 0 ? t / ta : 1, tb > 0 ? (1 - t) / tb : 1);
    const hw = (w / 2) * Math.max(k, 0.04);
    outer.push([cx + (r + hw) * Math.cos(a), cy + (r + hw) * Math.sin(a)]);
    inner.push([cx + (r - hw) * Math.cos(a), cy + (r - hw) * Math.sin(a)]);
  }
  return [piece([...outer, ...inner.reverse()])];
};

// A barbed head: its tip, pointing along `deg`, `len` long and `wid` wide, its back notched in by `notch` of its length.
export const arrowHead = ([tx, ty], deg, len, wid, notch = 0.3) => {
  const ux = Math.cos(rad(deg)), uy = Math.sin(rad(deg)), nx = -uy, ny = ux;
  const bx = tx - ux * len, by = ty - uy * len;
  return poly([tx, ty], [bx + (nx * wid) / 2, by + (ny * wid) / 2],
    [tx - ux * len * (1 - notch), ty - uy * len * (1 - notch)], [bx - (nx * wid) / 2, by - (ny * wid) / 2]);
};

// A crescent with a barbed head at its a1 end, its tail tapering.
export const arcArrow = (cx, cy, r, w, a0, a1, len = 6, wid = 7) => {
  const a = rad(a1), s = Math.sign(a1 - a0);
  const tx = -Math.sin(a) * s, ty = Math.cos(a) * s;
  const ex = cx + r * Math.cos(a), ey = cy + r * Math.sin(a);
  const deg = (Math.atan2(ty, tx) * 180) / Math.PI;
  return [...arc(cx, cy, r, w, a0, a1, 0.35, 0), ...arrowHead([ex + tx * len * 0.7, ey + ty * len * 0.7], deg, len, wid)];
};

// Two blades meeting at b, their free ends tapered, the joint filled with a diamond.
export const vee = (a, b, c, w) => [...blade(a, b, w, 0.3, 0), ...blade(b, c, w, 0, 0.3), ...diamond(b[0], b[1], w * 0.72)];

const octagon = (x, y, w, h, c) =>
  [[x + c, y], [x + w - c, y], [x + w, y + c], [x + w, y + h - c], [x + w - c, y + h], [x + c, y + h], [x, y + h - c], [x, y + c]];
export const plate = (x, y, w, h, c = 2) => [piece(octagon(x, y, w, h, c))];
export const frame = (x, y, w, h, t = 2, c = 2.5) =>
  [piece(octagon(x, y, w, h, c)), piece(octagon(x + t, y + t, w - 2 * t, h - 2 * t, Math.max(c - t * 0.6, 0.3)), true)];

// A page with its corner folded: a frame `t` thick and the fold's solid triangle.
export const page = (x0, y0, x1, y1, fold = 6, t = 2) => [
  piece([[x0, y0], [x1 - fold, y0], [x1, y0 + fold], [x1, y1], [x0, y1]]),
  piece([[x0 + t, y0 + t], [x1 - fold - t * 0.4, y0 + t], [x1 - fold - t * 0.4, y0 + fold + t * 0.4], [x1 - t, y0 + fold + t * 0.4],
    [x1 - t, y1 - t], [x0 + t, y1 - t]], true),
];

// A stadium round the segment a–b, radius r; `w` > 0 makes it a ring that thick.
const stadiumPts = ([ax, ay], [bx, by], r, n = 12) => {
  const d = Math.atan2(by - ay, bx - ax), pts = [];
  for (let i = 0; i <= n; i++) { const t = d - Math.PI / 2 + (Math.PI * i) / n; pts.push([bx + r * Math.cos(t), by + r * Math.sin(t)]); }
  for (let i = 0; i <= n; i++) { const t = d + Math.PI / 2 + (Math.PI * i) / n; pts.push([ax + r * Math.cos(t), ay + r * Math.sin(t)]); }
  return pts;
};
export const stadium = (a, b, r, w = 0) => (w > 0
  ? [piece(stadiumPts(a, b, r + w / 2)), piece(stadiumPts(a, b, r - w / 2), true)] : [piece(stadiumPts(a, b, r))]);

// A pointed lens from a to b, `hw` at its widest; `w` > 0 makes it a ring that thick.
const lensPts = ([ax, ay], [bx, by], hw, n = 16) => {
  const L = Math.hypot(bx - ax, by - ay), ux = (bx - ax) / L, uy = (by - ay) / L;
  const side = (s) => Array.from({ length: n + 1 }, (_, i) => {
    const t = s > 0 ? i / n : 1 - i / n, h = hw * Math.sin(Math.PI * t) * s;
    return [ax + ux * L * t - uy * h, ay + uy * L * t + ux * h];
  });
  return [...side(1), ...side(-1).slice(1, -1)];
};
export const lens = (a, b, hw, w = 0) => {
  if (!(w > 0)) return [piece(lensPts(a, b, hw))];
  const L = Math.hypot(b[0] - a[0], b[1] - a[1]), ux = (b[0] - a[0]) / L, uy = (b[1] - a[1]) / L, inset = w * 1.8;
  const a2 = [a[0] + ux * inset, a[1] + uy * inset], b2 = [b[0] - ux * inset, b[1] - uy * inset];
  return [piece(lensPts(a, b, hw)), piece(lensPts(a2, b2, hw - w), true)];
};

// A star of n points, r out and ri in, its first point at `rot` degrees.
export const star = (cx, cy, r, ri, n = 4, rot = -90) => [piece(Array.from({ length: n * 2 }, (_, i) => {
  const a = rad(rot + (180 / n) * i), rr = i % 2 ? ri : r;
  return [cx + rr * Math.cos(a), cy + rr * Math.sin(a)];
}))];

// A cog: a ring with `teeth` blunt teeth round it.
export const gear = (cx, cy, r, teeth = 8) => [
  ...ring(cx, cy, r * 0.72, r * 0.5),
  ...Array.from({ length: teeth }, (_, i) => {
    const a = (2 * Math.PI * i) / teeth, c = Math.cos(a), s = Math.sin(a);
    return blade([cx + c * r * 0.8, cy + s * r * 0.8], [cx + c * r * 1.42, cy + s * r * 1.42], r * 0.5, 0, 0.3)[0];
  }),
];

// A part list mirrored across the grid's vertical centre line.
const flip = ([x, y]) => [24 - x, y];
export const mirror = (parts) => parts.map((part) => ({
  ...part,
  s: part.s?.map(({ p, hole }) => piece(p.map(flip), hole)),
  i: part.i?.map(({ p, hole }) => piece(p.map(flip), hole)),
  k: part.k?.map((l) => l.map(flip)),
}));
