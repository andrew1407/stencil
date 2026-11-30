import type { GenieFlow, GenieRect } from './warp.js';

type Pt = [number, number];
/** The window's rounded rim, closed, clockwise from the middle of the edge facing the opener. */
export declare function neonRim(win: GenieRect, side: GenieFlow | null, radius?: number): Pt[];
/** The arc length at each point, from the start. */
export declare const lengths: (pts: Pt[]) => number[];
/** The point at arc length `s`. */
export declare const rimPoint: (pts: Pt[], lens: number[], s: number) => Pt;
/** `pts` from arc length `a` to `b`, as a polyline. */
export declare const rimSpan: (pts: Pt[], lens: number[], a: number, b: number) => Pt[];
/** The part of `win` lit `w` (0–1) of the way from `side`, as [x, y, width, height]. */
export declare const litRect: (win: GenieRect, side: GenieFlow, w: number) => [number, number, number, number];
/** The seam at that lit part's front, across the window. */
export declare const seamLine: (win: GenieRect, side: GenieFlow, w: number) => [Pt, Pt];
/** The rim, its lengths, its total and `beams` points spread evenly along it, kept per window. */
export declare function rimOf(win: GenieRect, side: GenieFlow, radius: number, beams: number):
  { rim: Pt[]; lens: number[]; total: number; targets: Pt[] };
