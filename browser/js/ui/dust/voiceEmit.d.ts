// What the voice visuals throw off a listening mic's tile: edge points and per-frame birth counts.

/** Where a ray at `angle` from the centre of a w×h tile meets its edge. */
export declare const edgePoint: (w: number, h: number, angle: number) => { x: number; y: number };
/** Births this frame: rate·level² per 60 Hz frame scaled by dt, none at or below `silence`. */
export declare const rollCount: (rate: number, silence: number, level: number, dt?: number, rnd?: () => number) => number;
