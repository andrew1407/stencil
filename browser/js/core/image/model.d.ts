// Non-destructive crop + mirror + quarter-turn rotation over the app's `originalImage` (never
// modified) → the working cropped `image`, tracked by `cropRect` (rotated-original pixels)
// and `rotationQuarters` + `mirrored`. Pure geometry lives in cropGeometry.js; this orchestrates it.
import type { CropRect } from '../geometry.js';
import type { DrawingApp } from '../drawingApp.js';
import type { CropRectInput } from './loadFlow.js';
import type { EditorMemento } from '../historyStack.js';
import type { ViewAnchor } from '../zoom/pan.js';

/** `preview`: shown only (a drag over the canvas) — no undo step, motion, save or sync. */
export interface ReorientOptions { preview?: boolean; }

export declare class ImageModel {
  app: DrawingApp;
  constructor(app: DrawingApp);
  /** Centered page-aspect crop; orientation auto-matches the image unless `landscapeOverride` is given. */
  defaultCropRect(landscapeOverride?: boolean | null, fit?: string): CropRect;
  /** Original dimensions after the current rotation (odd quarter-turns swap width and height). */
  rotatedOriginalDims(): { width: number; height: number };
  effectiveOriginalDims(): { width: number; height: number };
  /** The stored data URL untouched when unrotated, else a freshly rotated canvas encoded. */
  effectiveOriginalDataUrl(): string;
  /** Snaps to integer pixels, clamped inside the rotated original. */
  roundRect(r: CropRectInput, iw?: number, ih?: number): CropRect;
  rebuildCroppedImage(): void;
  /** An undo step's crop and turn, rebuilt from the original when they differ; false when they match. */
  restoreView(m: Partial<EditorMemento>): boolean;
  /** The picture under the lines changed: clears the selection, refits (or returns to `anchor`'s zoom), persists and (unless `sync: false`) syncs. */
  settleView(opts?: { sync?: boolean; anchor?: ViewAnchor | null }): void;
  /** dir < 0 rotates left (CCW), dir > 0 right (CW); crop window and lines follow the picture — one undo step. */
  rotateImage(dir: number, opts?: ReorientOptions): void;
  /** `degrees` clockwise about `pivot` (shown px, the centre when absent): the image turn, lines along and
   *  stopped at the edge — one undo step, after the run with `burst`. The degrees applied. */
  turnImage(degrees: number, pivot?: { x: number; y: number } | null, opts?: ReorientOptions & { burst?: boolean }): number;
  /** A left-right flip of the shown picture; crop window and lines follow — one undo step. */
  flipImage(opts?: ReorientOptions): void;
  /** With `recalc`, lines are cleared on an orientation flip or rescaled to the new size — one undo step. */
  reframe(fromFit: string): boolean;
  followPageFit(prevFit: string): void;
  applyCrop(rect: CropRectInput, opts?: { recalc?: boolean }): void;
}
