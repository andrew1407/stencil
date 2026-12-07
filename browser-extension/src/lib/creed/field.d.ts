// The creed page's sea of light as pure math (config/creed.json `field`).
import type { Field } from './rules.js';
/** A mote's seed: across, in depth, height in the slab, size and brightness. */
export interface FieldMote { x: number; z: number; dy: number; size: number; alpha: number }
/** A posed mote on the window: centre, radius px, alpha, farness 0 near – 1 far. */
export interface PosedMote { x: number; y: number; r: number; alpha: number; far: number }
export declare const FIELD: Field;
export declare const fieldMotes: (spec?: Field) => FieldMote[];
/** The sea's height at (x, z) at `t` s. */
export declare const surfaceAt: (x: number, z: number, t: number, waves?: Field['waves']) => number;
/** 0 at the far end, 1 at the eye. */
export declare const runOf: (z: number, spec?: Field) => number;
/** One mote at `t` s on a w×h window, written into `out` (a fresh one by default), or null off it. */
export declare const projectMote: (m: FieldMote, t: number, w: number, h: number, spec?: Field, out?: PosedMote) => PosedMote | null;
export declare const spriteIndex: (far: number, spec?: Field) => number;
export declare const spriteColors: (spec?: Field) => string[];
