// Grains shed off a box's outline in the mode's particle style: the logo stage's emitter (logo/stageCloud.js) at
// the stage's own grain size and speed, born along the box's edge and out along its normal, dense at the rim and
// thinning with distance; a moving ghost streams them behind it as the logo's tail. Hovered, more fly, farther.
import { createStageCloud } from '../../logo/stageCloud.js';
import { STAGE } from '../../logo/stageRules.js';
import { paletteCss, DUST_PAIR } from '../../dust/grain.js';
import { PALETTE_STOPS } from '../../dust/flight.js';

/** The grains' colour pair: a skin's --drag-accent and --drag-shard, each falling back to the dust's. */
export const SHARD_PAIR = Object.freeze([`var(--drag-accent, ${DUST_PAIR[0]})`, `var(--drag-shard, ${DUST_PAIR[1]})`]);
export const SHARD_PALETTE = Object.freeze(paletteCss(PALETTE_STOPS, SHARD_PAIR));

// The logo stage's cloud scaled to the box as the stage scales it to its mark: sizePx the stage size a box flies at
// (its short side, clamped), so throw, drift and tail stay proportional to it; grainScale lifts the grain the small
// size would shrink to nothing; reach the throw's multiple; births and the live cap per px of rim, the cap clamped.
export const SHARDS = Object.freeze({ sizePx: [28, 60], grainScale: 3, reach: 1, padPx: 2,
  birthsPerPx: 1 / 600, capPerPx: 2, capPx: [80, 3000], spreadTurns: 0.08,
  over: Object.freeze({ reach: 1.3, births: 1.5, cap: 1.5 }) });

const clamp = (v, [lo, hi]) => Math.min(hi, Math.max(lo, v));

export const createShards = (style) => createStageCloud(style, { palette: SHARD_PALETTE, grainScale: SHARDS.grainScale });

// What a box of `rect` flies this frame: the stage size, its reach, the birth scale, the live cap and its rim.
export const shardBudget = (rect, over = false) => {
  const w = rect.width + 2 * SHARDS.padPx, h = rect.height + 2 * SHARDS.padPx;
  const perim = 2 * (w + h);
  const k = over ? SHARDS.over : { reach: 1, births: 1, cap: 1 };
  return {
    size: clamp(Math.min(rect.width, rect.height), SHARDS.sizePx),
    reach: SHARDS.reach * k.reach,
    births: perim * SHARDS.birthsPerPx * k.births,
    cap: Math.round(clamp(perim * SHARDS.capPerPx, SHARDS.capPx) * k.cap),
    rim: { w, h, spread: SHARDS.spreadTurns },
  };
};

// One frame of `cloud` round `rect`; `dir` (the ghost's heading) turns the burst into a trail behind it, and a
// ghost sheds at the logo's own full rate and count, so its tail is the stage's plume.
export const stepShards = (cloud, dt, rect, over = false, dir = null, rnd = Math.random) => {
  const b = shardBudget(rect, over);
  const births = dir ? Math.max(1, b.births) : b.births;
  const cap = dir ? Math.max(STAGE.cloud.maxLive, b.cap) : b.cap;
  return cloud.step(dt, b.size, b.reach, { dir, rnd, rim: b.rim, births, cap });
};

export const drawShards = (cloud, ctx, doc, rect, tMs) =>
  cloud.draw(ctx, doc, rect.left + rect.width / 2, rect.top + rect.height / 2, tMs);
