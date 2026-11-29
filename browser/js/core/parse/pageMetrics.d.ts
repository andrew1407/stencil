// Pixels → page centimetres. A wasm-parity surface (core/page/pageMetrics): the core owns
// the named-size table and the pixel→cm scaling when loaded; the JS is the reference and
// the fallback.
import type { DrawingApp } from '../drawingApp.js';
import type { FormulaContext } from './formulaContext.js';

/** Page size in cm, swapped to landscape when the canvas is wider than tall. */
export declare const getPageDimensions: (app: DrawingApp) => { width: number; height: number };
/** The crop-mode page an edit measures cm against, whatever the page fit. */
export declare const getEditPageDimensions: (app: DrawingApp) => { width: number; height: number };
/** The pixel→page affine map under the app's page fit: page = o + s·pixel, in cm. */
export declare const getPageMapping: (app: DrawingApp) => { sx: number; sy: number; ox: number; oy: number };
/** The page (cm), image (px) and display unit a formula's names resolve against. */
export declare const formulaContext: (app: DrawingApp,
  ps?: { width: number; height: number }) => FormulaContext;
/** Raw scaling, then the app's x/y formulas when formulas are allowed. */
export declare const pixelToPageCoords: (app: DrawingApp, x: number, y: number) => { x: number; y: number };
/** pixelToPageCoords for every point, the formulas evaluated in one core call. */
export declare const pixelToPageCoordsAll: (app: DrawingApp, points: ReadonlyArray<{ x: number; y: number }>) => Array<{ x: number; y: number }>;
