/** What a look paints from: the vertex `at` (where it flies now), the drawn points and its index, the flight's
 *  `fly` and `ripple` phases (0–1), the line's colour, point radius and thickness, and a per-vertex `seed`. */
export interface StrokeLookFrame {
  at: { x: number; y: number }; pts: { x: number; y: number }[]; i: number;
  /** The flight's ends: the neighbour it leaves and the vertex's resting place. */
  from: { x: number; y: number }; to: { x: number; y: number };
  fly: number; ripple: number; color: string; r: number; thickness: number; seed: number;
}
export interface StrokeLook {
  /** Where the vertex sits at `fly` (0–1) of its flight. */
  point(from: { x: number; y: number }, to: { x: number; y: number }, fly: number): { x: number; y: number };
  /** The flight's length as a share of the plain one. */
  pace: number;
  /** The vertex's mark stays off until it lands. */
  hidesVertex: boolean;
  under: ((ctx: CanvasRenderingContext2D, k: StrokeLookFrame) => void) | null;
  over: (ctx: CanvasRenderingContext2D, k: StrokeLookFrame) => void;
}
/** The 'particles' and 'neon' drawing styles; 'transition' is strokeFx.js's own spark and wake. */
export declare const STROKE_LOOKS: Readonly<Record<'particles' | 'neon', StrokeLook>>;
