type Rgb = [number, number, number];

/** The factor every Neon line's width is scaled by. */
export declare const NEON_THIN: number;
/** The z-index a control's light plays at: over the page, under the windows. */
export declare const NEON_LIGHT_Z: number;
export declare const clamp01: (v: number) => number;
/** Smoothstep over 0–1, clamped. */
export declare const smooth: (v: number) => number;
export declare const lerp: (a: number, b: number, t: number) => number;
export { hash } from './noise.js';
/** 1, or `low` on the steps (`rate` per play) whose noise falls under `odds`. */
export declare const stutter: (t: number, rate: number, odds: number, low: number) => number;
export declare const rgba: (rgb: Rgb, a: number) => string;
/** Any CSS colour (oklch included) as [r, g, b], read off a 1-px canvas; the rgb() numbers without one. */
export declare const rgbOf: (css: string) => Rgb;
/** The context's current path stroked once per [width, alpha, colour?] layer, widths scaled by `width` and NEON_THIN. */
export declare function strokeLayers(ctx: CanvasRenderingContext2D, color: Rgb, alpha: number,
                                     layers: readonly ([number, number] | [number, number, Rgb])[], width?: number): void;
/** The current path drawn as light: wide and faint, then brighter, a white core last. */
export declare const glowStroke: (ctx: CanvasRenderingContext2D, color: Rgb, alpha: number, width: number) => void;
/** The frame as a neon tube inside `rimPath`, `lit` of the way traced; `trace` lays the traced part once. */
export declare function tubeStroke(ctx: CanvasRenderingContext2D, trace: () => void, rimPath: () => void, color: Rgb,
                                   alpha: number, lit: number): void;
/** A glow of radius `size` round (x, y), white at its centre. */
export declare function flare(ctx: CanvasRenderingContext2D, x: number, y: number, color: Rgb, size: number, alpha: number): void;
/** A `w × h` CSS px canvas at the device scale (2× at most), its context in CSS px; null where none can be made. */
export declare function lightCanvas(w: number, h: number, className: string): { stage: HTMLCanvasElement; ctx: CanvasRenderingContext2D } | null;
/** A fixed light canvas over the page, `paint(ctx, t, stage)` each frame of `ms` (t 0–1), removed at its end; its stop, or null. */
export declare function playLight(at: { left: number; top: number; w: number; h: number }, className: string, zIndex: number | string,
                                  ms: number, paint: (ctx: CanvasRenderingContext2D, t: number, stage: HTMLCanvasElement) => void,
                                  done?: (() => void) | null): (() => void) | null;
