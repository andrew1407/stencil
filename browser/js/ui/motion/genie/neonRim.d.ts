import type { GenieFlow, GenieRect } from './warp.js';

type Pt = [number, number];
/** The window's rounded rim, closed, clockwise from the middle of the edge facing the opener. */
export declare function neonRim(win: GenieRect, side: GenieFlow | null, radius?: number): Pt[];
/** A polyline as flat arrays: `xy` = [x0, y0, x1, y1, …], `at[i]` the arc length up to point i, `total` its length. */
export interface Arc { xy: Float64Array; at: Float64Array; total: number }
export declare const arcOf: (pts: Pt[]) => Arc;
/** The point at arc length `s`, written to out[o], out[o + 1]. */
export declare const arcPoint: <T extends { [i: number]: number }>(arc: Arc, s: number, out: T, o?: number, i?: number) => T;
/** Adds `arc` from arc length `a` to `b` to the context's path. */
export declare const spanTo: (ctx: CanvasRenderingContext2D, arc: Arc, a: number, b: number) => void;
/** Adds the whole of `arc` to the context's path. */
export declare const arcTo: (ctx: CanvasRenderingContext2D, arc: Arc) => void;
/** Each of `arcs` traced to `k` (0–1) of its length in `layers` at `alpha`, `width` wide, a `tip` px flare at its hot end while it runs. */
export declare function traceArcs(ctx: CanvasRenderingContext2D, arcs: readonly Arc[], k: number, color: [number, number, number],
                                  alpha: number, layers: readonly ([number, number] | [number, number, [number, number, number]])[],
                                  width?: number, tip?: number): void;
/** A box's rim as the two arcs a control's light traces, out of the middle of its left edge; `into` is refilled in place. */
export declare const rimArms: (r: { x: number; y: number; w: number; h: number }, radius: number, into?: [Arc, Arc]) => [Arc, Arc];
/** The part of `win` lit `w` (0–1) of the way from `side`, as [x, y, width, height]. */
export declare const litRect: (win: GenieRect, side: GenieFlow, w: number) => [number, number, number, number];
/** The seam at that lit part's front, across the window. */
export declare const seamLine: (win: GenieRect, side: GenieFlow, w: number) => [Pt, Pt];
/** The rim as an arc and `beams` points spread evenly along it ([x0, y0, x1, y1, …]), kept per window. */
export declare function rimOf(win: GenieRect, side: GenieFlow, radius: number, beams: number):
  { arc: Arc; targets: Float64Array };
