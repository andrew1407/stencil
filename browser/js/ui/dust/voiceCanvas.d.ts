// The voice visual's canvas: above the mic's layers, or under the tile in its own row (the orb).

/** A z-index one above the highest on `el`'s ancestor chain, never below 5. */
export declare const layerAbove: (el: Element, get?: typeof getComputedStyle | null) => number;
/** A new frame canvas for `el`'s visual; `behind` puts it under the tile, its row made a stacking layer meanwhile. */
export declare const mountCanvas: (el: Element, behind: boolean) => HTMLCanvasElement;
/** Removes it, giving the row back its own isolation. */
export declare const unmountCanvas: (canvas: HTMLCanvasElement, el: Element) => void;
/** Its top-left onto viewport (x, y). */
export declare const placeCanvas: (canvas: HTMLCanvasElement, x: number, y: number) => void;
