// The cloud around the stage's mark, over the shared grain kit.
import type { StageStyle, StagePoint } from './stageRules.js';

export interface StageMote {
  x: number; y: number; vx: number; vy: number;
  age: number; life: number; r: number; w: number; len: number;
  /** Set by styleStageMote: the drawn shape and heading. */
  shape?: number; a?: number;
}
/** A box's edge to be born on: w×h px centred on the cloud's origin, fanned `spread` turns off its normal. */
export interface StageRim { w: number; h: number; spread: number }
export interface OutlinePoint { x: number; y: number; nx: number; ny: number }
/** The point `u` (0–1) round a w×h box centred on 0, clockwise from its top-left, with its outward normal. */
export declare const outlinePoint: (w: number, h: number, u: number, into?: Partial<OutlinePoint>) => OutlinePoint;
/** A mote leaving the edge of a mark of `size` (or of `rim`); `reach` widens its flight under a press, and
 *  `dir` (the way the mark travels) lays it behind as a tail instead of all round. */
export declare const newStageMote: (size: number, reach?: number, rnd?: () => number,
  dir?: StagePoint | null, rim?: StageRim | null) => StageMote;
/** Fix a mote's shape and heading for `code` (a PARTICLE_STYLES value) at dust's size. */
export declare const styleStageMote: (m: StageMote, code: number | null) => StageMote;
/** Advance a mote by dt ms; false once its life is spent. */
export declare const stepStageMote: (m: StageMote, dt: number) => boolean;
export declare const stageMoteAlpha: (m: StageMote) => number;
export declare const spawnStageCount: (intensity: number, dt: number, rnd?: () => number) => number;

/** A grain's drawn place: the style's drift `f` (styleFrame's sx/sy) pushed out of the mark
 *  instead of down the screen, its sway turned to follow the edge. */
export declare const driftedStageMote: (m: StageMote, f: { sx: number; sy: number },
  into?: StagePoint) => StagePoint;

export interface StageCloud {
  readonly live: number;
  /** Each grain's drawn place at `tMs`, relative to the mark's centre. */
  placed(tMs: number): StagePoint[];
  /** `boost` is the stage's: 1 at rest, more under the pointer, most while it is held. */
  step(dt: number, size: number, boost?: number,
    opts?: { dir?: StagePoint | null; rnd?: () => number; rim?: StageRim | null; births?: number; cap?: number }): number;
  draw(ctx: CanvasRenderingContext2D, doc: Document, x: number, y: number, tMs: number,
    scale?: number): void;
}
/** One emitter per stage; a null style flies nothing. A small mark scales its grains by `grainScale`;
 *  `palette` replaces the dust's colours. */
export declare const createStageCloud: (style: StageStyle | null,
  opts?: { grainScale?: number; palette?: readonly string[] | null }) => StageCloud;
