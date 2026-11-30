/** The check/uncheck's length at the default speed (ms), and the class of the canvas it paints on. */
export declare const CHECK_NEON_MS: number;
export declare const CHECK_NEON_CLASS: string;
/** One frame at `t` (0–1) of a check (`on`) or an uncheck over the box `r`, in canvas coordinates. */
export declare function paintCheckNeon(ctx: CanvasRenderingContext2D, r: { x: number; y: number; w: number; h: number },
                                       on: boolean, t: number, look: import('../genie/neon.js').NeonLook): void;
/** Plays over `el`; false where nothing can paint (the state has already changed). */
export declare function checkNeon(el: Element, on: boolean, opts?: { ms?: number }): boolean;
