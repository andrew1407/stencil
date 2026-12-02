// The zooms that move the scroll offset with the scale, split out of ZoomPan: an eased 200 ms
// zoom about the viewport centre, the user's eased fit to window, and a focal zoom that pins an
// image-space point under its on-screen position. Each reads app state and the clamp through `zp`.
import type { ZoomPan } from './pan.js';

export declare const zoomAroundCenter: (zp: ZoomPan, newScale: number) => void;
/** ms a user's fit to window eases over. */
export declare const FIT_ZOOM_MS: number;
/** Eases to the fit scale with the view sliding home, then lands through fitToWindow. */
export declare const zoomToFit: (zp: ZoomPan) => void;
export declare const zoomToImagePoint: (zp: ZoomPan, newScale: number, imgX: number, imgY: number) => void;
