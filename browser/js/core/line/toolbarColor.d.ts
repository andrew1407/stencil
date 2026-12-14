import type { DrawingApp } from '../drawingApp.js';

/** Which look: the line's stroke, its points ('' pointColor follows the line), its style, thickness or point size. */
export type ToolbarColorKind = 'color' | 'pointColor' | 'style' | 'thickness' | 'pointSize';
/** The values a drop restyles with: the toolbar's (the app) or a dragged one. */
export type Look = Partial<Record<ToolbarColorKind, string | number>>;

export declare const linesStray: (app: DrawingApp, kind: ToolbarColorKind, look?: Look) => boolean;
export declare const canFollowToolbarColor: (app: DrawingApp, kind: ToolbarColorKind, look?: Look) => boolean;
export declare const canTakeToolbarLook: (app: DrawingApp, kind: ToolbarColorKind, look?: Look) => boolean;
export declare const followToolbarColor: (app: DrawingApp, kind: ToolbarColorKind, lines?: DrawingApp['lines'], look?: Look) => void;
export declare const applyToolbarColor: (app: DrawingApp, kind: ToolbarColorKind, look?: Look) => boolean;
