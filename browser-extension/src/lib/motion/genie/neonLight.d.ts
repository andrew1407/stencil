type Rgb = [number, number, number];

/** The factor every Neon line's width is scaled by. */
export declare const NEON_THIN: number;
export declare const clamp01: (v: number) => number;
/** Smoothstep over 0–1, clamped. */
export declare const smooth: (v: number) => number;
export declare const lerp: (a: number, b: number, t: number) => number;
/** A stable 0–1 noise per integer pair. */
export declare const hash: (a: number, b?: number) => number;
export declare const rgba: (rgb: Rgb, a: number) => string;
/** A function that traces `pts` onto the context's current path. */
export declare const polyline: (ctx: CanvasRenderingContext2D, pts: [number, number][]) => () => void;
/** `trace` stroked once per [width, alpha, colour?] layer, widths scaled by NEON_THIN. */
export declare function strokeLayers(ctx: CanvasRenderingContext2D, trace: () => void, color: Rgb, alpha: number,
                                     layers: ([number, number] | [number, number, Rgb])[]): void;
/** A line drawn as light: wide and faint, then brighter, a white core last. */
export declare const glowStroke: (ctx: CanvasRenderingContext2D, trace: () => void, color: Rgb, alpha: number, width: number) => void;
/** The frame as a neon tube inside `rimPath`, `lit` of the way traced. */
export declare function tubeStroke(ctx: CanvasRenderingContext2D, trace: () => void, rimPath: () => void, color: Rgb,
                                   alpha: number, lit: number): void;
/** A glow of radius `size` round (x, y), white at its centre. */
export declare function flare(ctx: CanvasRenderingContext2D, x: number, y: number, color: Rgb, size: number, alpha: number): void;
/** A `w × h` CSS px canvas at the device scale (2× at most), its context in CSS px; null where none can be made. */
export declare function lightCanvas(w: number, h: number, className: string): { stage: HTMLCanvasElement; ctx: CanvasRenderingContext2D } | null;
