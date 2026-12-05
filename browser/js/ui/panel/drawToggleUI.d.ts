import type { DrawingApp } from '../../core/drawingApp.js';

/** The Draw group's Start/Stop face; core holds no icon markup. */
export declare const syncDrawToggleUI: (app: DrawingApp, opts?: { repin?: boolean }) => void;
/** The Draw group's Line/Rect mode face. */
export declare const syncDrawModeUI: (app: DrawingApp, opts?: { repin?: boolean }) => void;
/** Both faces' boxes measured again in the page's present type and glyphs. */
export declare const repinDrawFaces: (app: DrawingApp) => void;
