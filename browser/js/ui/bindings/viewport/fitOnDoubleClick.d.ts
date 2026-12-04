// A double-click on the canvas fits the picture to the window, never while drawing nor on a control.
import type { DrawingApp } from '../../../core/drawingApp.js';

/** Whether a double-click on `target` fits: a picture shown, not drawing, not on a control. */
export declare const shouldFitOnDoubleClick: (app: DrawingApp, target: Element | null) => boolean;
/** On the canvas viewport: a double-click no line's erase took fits the picture, once; with Alt or the middle button, always. */
export declare function wireFitOnDoubleClick(app: DrawingApp, viewport: HTMLElement | null): void;
