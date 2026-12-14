import type { StageCloud, StageRim } from '../../logo/stageCloud.js';
import type { StagePoint, StageStyle } from '../../logo/stageRules.js';

type Range = [number, number];
/** The grains' tuning: the stage size px a box flies at (its short side, clamped), the grain lift, throw multiple, pad, births and live cap per px of rim (cap
 *  clamped), spread turns off the normal, and the hovered multiples. */
export declare const SHARDS: Readonly<{ sizePx: Range; grainScale: number; reach: number; padPx: number;
  birthsPerPx: number; capPerPx: number; capPx: Range; spreadTurns: number;
  over: Readonly<{ reach: number; births: number; cap: number }> }>;
export interface BoxRect { left: number; top: number; width: number; height: number }
/** The shards' colour pair: --drag-accent and --drag-shard, each falling back to the dust's. */
export declare const SHARD_PAIR: readonly [string, string];
/** The shards' CSS palette: the dust's ramp over SHARD_PAIR, then its tints. */
export declare const SHARD_PALETTE: readonly string[];
/** A stage cloud of the dustCloud `style` at the logo's grain size, in the skin's drag colours. */
export declare function createShards(style: StageStyle | null): StageCloud;
/** What a box flies this frame: stage size, reach, birth scale, live cap and the rim it is born on. */
export declare function shardBudget(rect: { width: number; height: number }, over?: boolean):
  { size: number; reach: number; births: number; cap: number; rim: StageRim };
/** One frame of `cloud` round `rect`; `dir` turns the burst into a trail. Returns the live count. */
export declare function stepShards(cloud: StageCloud, dt: number, rect: BoxRect, over?: boolean,
  dir?: StagePoint | null, rnd?: () => number): number;
export declare function drawShards(cloud: StageCloud, ctx: CanvasRenderingContext2D, doc: Document, rect: BoxRect, tMs: number): void;
