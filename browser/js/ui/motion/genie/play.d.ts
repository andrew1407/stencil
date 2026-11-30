import type { GeniePainter } from './flight.js';
import type { GenieRect } from './warp.js';

export { GENIE_OPEN_MS, GENIE_CLOSE_MS } from './flight.js';

/** Neon's frame painter in the accent, or null in any other mode. */
export declare const neonPainter: () => GeniePainter | null;
/** How much longer a modal's opening runs under Neon. */
export declare const NEON_MODAL_OPEN_PACE: number;
/** A modal's opening length (ms, before the speed setting): GENIE_OPEN_MS, × NEON_MODAL_OPEN_PACE under Neon. */
export declare const modalOpenMs: () => number;
/** flight.js playGenie, painted as Neon when that mode is on. */
export declare const playGenie: (shot: CanvasImageSource & { width: number; height: number }, win: GenieRect, target: GenieRect,
  opts?: Parameters<typeof import('./flight.js').playGenie>[3]) => () => void;
