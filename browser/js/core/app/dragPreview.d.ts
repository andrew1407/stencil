import type { DrawingApp } from '../drawingApp.js';
import type { ToolbarColorKind, Look } from '../line/toolbarColor.js';

/** How a previewer moved the zoom: 'snap' (the picture changed shape) or 'glide' (a fit). */
export type PreviewView = 'snap' | 'glide' | null;
export type Previewer = (app: DrawingApp) => PreviewView;

export interface DragPreview {
  readonly shown: boolean;
  /** Snapshots the editor, holds persistence and shows the action. */
  show(): void;
  /** Puts the snapshot back silently. */
  hide(): void;
  /** The snapshot back (unless `keep`), then `act`, so history records the action once. */
  commit(act?: () => unknown, opts?: { keep?: boolean }): void;
  cancel(): void;
}

/** True when a push must wait for the preview on screen to end. */
export declare function pushWaitsForPreview(app: DrawingApp): boolean;
/** Takes back the preview on screen, if any, before a change from outside lands. */
export declare function endDragPreview(app: DrawingApp | null): void;
export declare function createDragPreview(app: DrawingApp, preview: Previewer): DragPreview;
/** The step one undo (dir < 0) or redo away; the history cursor is left where it was. */
export declare function peekStep<T>(h: { undo(): T | null; redo(): T | null } | null, dir: number): T | null;

export declare const PREVIEW: Readonly<{
  turn(dir: number): Previewer;
  flip(): Previewer;
  clearLines(): Previewer;
  history(dir: number): Previewer;
  fit(): Previewer;
  /** Every line shown wearing the look's `kind` (core/line/toolbarColor.js), the toolbar's when no look is given. */
  toolbarColor(kind: ToolbarColorKind, look?: Look): Previewer;
  /** Line `idx` shown with `prop` set to `value`, clamped as its own control clamps it. */
  lineValue(idx: number, prop: string, value: unknown): Previewer;
  toolbarStyle(style: string): Previewer;
  setting(key: string, value: unknown): Previewer;
}>;
