// The creed page's sea of light, painted on a canvas each frame.
import type { Field } from './rules.js';
import type { FieldMote } from './field.js';
type Sprites = [CanvasImageSource[], CanvasImageSource[]];
export declare const paintSea: (ctx: CanvasRenderingContext2D, motes: FieldMote[], sprites: Sprites, t: number,
  w: number, h: number, spec?: Field) => void;
/** Starts the sea on `canvas`; returns the stop that cancels its frame and resize listener. */
export declare const startSea: (doc: Document, canvas: HTMLCanvasElement, spec?: Field) => () => void;
