/** The check/uncheck's length at the default speed (ms), and the class of the canvas it paints on. */
export declare const CHECK_NEON_MS: number;
export declare const CHECK_NEON_CLASS: string;
/** Worn by the box while its tick is on the way in: it shows its empty state until the light lands. */
export declare const CHECK_LIT_CLASS: string;
type Box = { x: number; y: number; w: number; h: number };
type Arc = import('../genie/neonRim.js').Arc;
/** The lines one box's light runs along (the rim's two arms and the tick), built once for a play. */
export declare const checkShape: (r: Box) => { arms: [Arc, Arc]; tick: Arc };
/** One frame at `t` (0–1) of a check (`on`) or an uncheck over the box `r`, in canvas coordinates; `shape` is `r`'s. */
export declare function paintCheckNeon(ctx: CanvasRenderingContext2D, r: Box, on: boolean, t: number,
                                       look: import('../genie/neon.js').NeonLook, shape?: ReturnType<typeof checkShape>): void;
/** Plays over `el`; false where nothing can paint (the state has already changed). */
export declare function checkNeon(el: Element, on: boolean, opts?: { ms?: number }): boolean;
