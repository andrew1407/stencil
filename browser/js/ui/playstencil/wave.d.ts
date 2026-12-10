// The playstencil page's ribbon wave on a canvas.
import type { SparkleSeed, WaveSpec } from './rules.js';
/** Paint the ribbons and sparkles at `t` s onto a cleared w×h context, the strands in `ink.line` and the sparkles in `ink.dot`, added as light or laid as ink. */
export declare const paintWave: (ctx: CanvasRenderingContext2D, seeds: SparkleSeed[], ink: { line: string | CanvasGradient | null; dot: string }, t: number,
  w: number, h: number, spec?: WaveSpec, blend?: 'lighter' | 'source-over') => void;
/** Run the wave on `canvas` in the page's --ps-wave colour; returns the stop. */
export declare const startWave: (doc: Document, canvas: HTMLCanvasElement | null | undefined, spec?: WaveSpec) => () => void;
