// Neon's voice visual: tubes of light thrown off the listening mic's tile, more and longer the louder.

export interface Splash { x: number; y: number; a: number; age: number; speed: number; len: number; width: number; life: number; }
export declare const SPLASH_SILENCE: number;
export declare const SPLASH_MAX: number;
/** Splashes to throw this frame: the full-level rate times level², scaled by dt. */
export declare const splashCount: (level: number, dt?: number, rnd?: () => number) => number;
export declare const newSplash: (w: number, h: number, level: number, rnd?: () => number) => Splash;
/** Advance by dt ms; false once its life is spent. */
export declare const stepSplash: (s: Splash, dt: number) => boolean;
export declare const splashAlpha: (s: Splash) => number;
export declare const drawSplashes: (ctx: CanvasRenderingContext2D, splashes: Splash[], cx: number, cy: number, glow: string, core?: string) => void;
