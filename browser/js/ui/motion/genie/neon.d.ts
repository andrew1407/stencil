import type { GenieFlow, GenieRect } from './warp.js';

type Rgb = [number, number, number];
/** The accent and its hue neighbours the beams alternate with; `radius` rounds the traced frame (CSS px). */
export interface NeonLook { radius: number; colors: Rgb[]; }

/** Phase windows over the reveal (1 - genie progress). */
export declare const NEON_BEAMS: Readonly<{ from: number; span: number; stagger: number; fade: number }>;
export declare const NEON_FRAME: Readonly<{ from: number; span: number; fade: number }>;
export declare const NEON_LIGHT: Readonly<{ from: number; span: number }>;
/** How far the glow reaches past the window (CSS px). */
export declare const NEON_PAD_PX: number;
/** The factor every Neon line's width is scaled by. */
export declare const NEON_THIN: number;

/** How much of the window is lit at `reveal` (1 - progress), 0–1: the seam's place. */
export declare const neonLit: (reveal: number) => number;
/** The accent resolved off the page (the brand violet without one). */
export declare function neonLook(doc?: Document, radius?: number): NeonLook;
/** The window's rounded rim, closed, from the middle of the edge facing the opener. */
export declare function neonRim(win: GenieRect, side: GenieFlow | null, radius?: number): [number, number][];
/** One frame at genie progress `p` (0 = at rest, 1 = in the opener), in CSS px. */
export declare function paintNeon(ctx: CanvasRenderingContext2D, shot: (CanvasImageSource & { width: number; height: number }) | null,
                                  win: GenieRect, icon: GenieRect, side: GenieFlow, p: number, look: NeonLook): void;
/** The four colours a neon light alternates, kept readable over its face (`dark`): the tube and two neighbours. */
export declare const neonColors: (rgb: Rgb, dark: boolean) => Rgb[];
