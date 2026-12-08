// What Escape cancels before anything else hears it. Desktop twin: WindowEventsChrome.cpp.
import type { DrawingApp } from '../../../core/drawingApp.js';

/** Drops the selection on this press; true when it did, or an earlier listener did on the same press. */
export declare const dropSelectionOnEscape: (app: DrawingApp, e?: Event) => boolean;

/** Escape cancels a zoom band in flight ahead of every other listener; returns the unwire. */
export declare function wireEscapeFirst(app: DrawingApp, win?: Window): () => void;
