// What the voice visuals throw off a listening mic's tile (voiceDust.js motes, voiceNeon.js splashes): where on its
// edge a ray leaves, and how many are born this frame. Pure, node-testable.

// Where a ray at `angle` from the centre of a w×h tile meets its edge.
export const edgePoint = (w, h, angle) => {
  const c = Math.cos(angle), sn = Math.sin(angle);
  const r = 1 / Math.max(Math.abs(c) / (w / 2), Math.abs(sn) / (h / 2));
  return { x: c * r, y: sn * r };
};

// Births this frame: rate·level² per 60 Hz frame scaled by the real dt, none at or below `silence`, the fractional
// part rolled so a low rate still yields the odd one.
export const rollCount = (rate, silence, level, dt = 16.7, rnd = Math.random) => {
  if (!(level > silence)) return 0;
  const n = rate * level * level * (dt / 16.7);
  return Math.floor(n) + (rnd() < n % 1 ? 1 : 0);
};
