// Sliding's and Transition's voice visual: a glowing orb of three rippling loops round the listening mic, swelling with the voice.

export interface VoiceOrb { level: number; t: number; }
export declare const ORB_POINTS: number;
export declare const ORB_SWELL: number;
export declare const createWave: () => VoiceOrb;
/** Eases toward the 0..1 `level` and advances the clock by `dt` ms. */
export declare const stepWave: (wave: VoiceOrb, level: number, dt: number) => VoiceOrb;
/** Loop `i`'s radius, px, at angle `a` (rad) round its rest r0. */
export declare const orbRadius: (wave: VoiceOrb, i: number, a: number, r0: number) => number;
/** The orb in `accent` ([r, g, b]) and its cool partner. */
export declare const drawOrb: (ctx: CanvasRenderingContext2D, wave: VoiceOrb, cx: number, cy: number, r0: number,
  accent: [number, number, number]) => void;
