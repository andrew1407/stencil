// Print: the whole picture with its lines as one borderless sheet; blank with no picture.
import type { DrawingApp } from '../../core/drawingApp.js';

export interface PrintSize { w: number; h: number }

export declare const SHEET_ID: 'print-sheet';
/** The sheet's backing px, at the overlay's density when finer; null with no picture. */
export declare function printSize(canvasW: number, canvasH: number, overlayW?: number): PrintSize | null;
/** The picture and its lines on a #print-sheet canvas, with its size; null with no picture. */
export declare function buildSheet(app: DrawingApp, doc: Document, Offscreen?: typeof OffscreenCanvas): { sheet: HTMLCanvasElement; size: PrintSize } | null;
/** Adds the sheet on beforeprint and removes it on afterprint; returns the teardown. */
export declare function wirePrint(app: DrawingApp, win?: Window, doc?: Document): () => void;
