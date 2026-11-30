import type { GenieRect } from './warp.js';
import type { NeonLook } from './neon.js';

/** The class of the canvas the light paints on, and the view-transition layer it is named. */
export declare const NEON_SWAP_CLASS: string;
export declare const NEON_SWAP_LAYER: string;
/** The @keyframes name the page's own reveal plays. */
export declare const NEON_SWAP_KEYFRAMES: string;
/** The swap's length at the default speed (ms): a Neon window's opening. */
export declare const NEON_SWAP_MS: number;
/** The edge a `w × h` box lights from: 'left', or 'up' when it is taller than wide. */
export declare const neonSwapSide: (w: number, h: number) => 'left' | 'up';
/** The @keyframes `name` that lights a box from `side` as far as the seam, on a linear clock. */
export declare function neonSwapKeyframes(name: string, side?: 'left' | 'up'): string;
/** One frame of every opening (the page, then each window) at genie progress `p` (1 = unlit, 0 = whole). */
export declare function paintNeonSwap(ctx: CanvasRenderingContext2D, list: { win: GenieRect; icon: GenieRect; side?: 'left' | 'up' }[],
                                      p: number, look: NeonLook): void;
/** Mounts the light inside the transition's update; `play(ms)` from `ready`. Null where nothing can paint. */
export declare function mountNeonSwap(boxes?: DOMRect[], origin?: { x: number; y: number } | null): { play(ms: number): void; stop(): void } | null;
