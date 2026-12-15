import type { DrawingApp } from '../drawingApp.js';

/** Which look: the line's stroke, its points ('' pointColor follows the line), its style, thickness or point size. */
export type LookKind = 'color' | 'pointColor' | 'style' | 'thickness' | 'pointSize';
/** The values a drop restyles with: the toolbar's (the app) or a dragged one. */
export type Look = Partial<Record<LookKind, string | number>>;

export declare const linesStray: (app: DrawingApp, kind: LookKind, look?: Look) => boolean;
export declare const canRestyle: (app: DrawingApp, kind: LookKind, look?: Look) => boolean;
export declare const canTakeLook: (app: DrawingApp, kind: LookKind, look?: Look) => boolean;
export declare const wearLook: (app: DrawingApp, kind: LookKind, lines?: DrawingApp['lines'], look?: Look) => void;
export declare const restyleLines: (app: DrawingApp, kind: LookKind, look?: Look) => boolean;
