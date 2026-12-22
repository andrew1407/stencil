// The image turn on the app: its wire form, the canvas transform that draws it, and the turn edit.
// Geometry: parse/turnGeometry.js; twin of core/raster/imageOps turnImageRGBA.
import type { ImageTurn } from '../parse/turnGeometry.js';
import type { ImageModel } from './model.js';
import type { ViewAnchor } from '../zoom/pan.js';

/** The app's turn, or null for an unturned picture. */
export declare const turnOrNull: (t: ImageTurn | null | undefined) => ImageTurn | null;
/** Wire → the app's turn; null for none or anything that is not three finite numbers. */
export declare const readTurn: (v: unknown) => ImageTurn | null;
/** A stored layout's quarter turns, mirror and image turn onto the app. */
export declare const adoptOrientation: (app: { rotationQuarters: number; mirrored: boolean; imageTurn: ImageTurn | null },
  layout: { rotationQuarters?: unknown; mirrored?: unknown; imageTurn?: unknown }) => void;
export declare const sameTurn: (a: ImageTurn | null | undefined, b: ImageTurn | null | undefined) => boolean;
/** Set before any other transform on a w × h canvas. */
export declare const applyTurnTransform: (ctx: CanvasRenderingContext2D | OffscreenCanvasRenderingContext2D, turn: ImageTurn | null | undefined, w: number, h: number) => void;
export declare const turnImageEdit: (model: ImageModel, degrees: number, pivot: { x: number; y: number } | null | undefined,
  opts: { preview?: boolean; burst?: boolean } | undefined,
  hooks: { after(anchor: ViewAnchor | null | undefined): void; show(anchor: ViewAnchor | null | undefined): void }) => number;
/** Degrees one wheel tick or arrow press tilts the picture by. */
export const TILT_STEP_DEG: number;
