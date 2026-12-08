// An edit the viewer lock overtook mid-gesture (pair contract §6b).
import type { DrawingApp } from '../drawingApp.js';

/** Ends the drag, band or stroke in flight without committing it; true when one was. */
export declare const abandonEdit: (app: DrawingApp) => boolean;

/** Drops the Shift+drag zoom band in flight without framing it; true when one was. */
export declare const cancelZoomRect: (app: DrawingApp) => boolean;
