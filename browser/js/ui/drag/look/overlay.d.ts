/** The overlay's backing-store density cap, in device px per CSS px. */
export declare const OVERLAY_MAX_DPR: number;
/** A painter on the drag's overlay: `ctx` in CSS px (null where no 2d context exists), `dt` the frame's ms. */
export type OverlayPainter = (ctx: CanvasRenderingContext2D | null, dt: number, now: number) => void;
/** Joins the shared overlay; the returned leave takes the canvas and its frame with the last painter. */
export declare function joinOverlay(paint: OverlayPainter): () => void;
/** What the overlay holds now, for the teardown tests. */
export declare function overlayState(): { painters: number; mounted: boolean; frame: boolean };
