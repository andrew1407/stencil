import type { IconDragHandle, IconDragHooks, IconDragStart } from './iconDrag.js';
import type { DragPreview } from '../../core/app/dragPreview.js';
import type { DrawingApp } from '../../core/drawingApp.js';
import type { ToolbarColorKind, Look } from '../../core/line/toolbarColor.js';

export interface CanvasDropOptions {
  /** The canvas frame, resolved as the drag starts; null refuses the drag. */
  frame(): Element | null;
  /** Runs once, when the release lands on the frame, given the release point. */
  act(p?: { x: number; y: number }): void;
  /** Shown while the pointer is over the frame, taken back as it leaves; committed on the drop. */
  preview?: DragPreview | null;
  /** The drop keeps what the preview shows instead of restoring it before `act`. */
  keep?: boolean;
  /** Runs as the drag starts; `false` refuses it. */
  start?(p: IconDragStart): boolean | void;
  /** Gives the ghost its own look (iconDrag.js wireIconDrag). */
  dressGhost?(ghost: HTMLElement, el: HTMLElement): void;
  /** Checked at each press (default: the control is not disabled). */
  enabled?(): boolean;
}

/** The drag hooks: the frame glows while live, brighter under the pointer; a release on it acts. */
export declare function canvasDropHooks(opts: CanvasDropOptions): Required<IconDragHooks>;

/** The canvas frame every canvas drop lights, or null. */
export declare const canvasFrame: (app: DrawingApp) => Element | null;
/** The canvas as a look's target: every line takes `lookOf()`'s `kind`, re-read as the drag starts. */
export declare function toolbarLookDrop(app: DrawingApp, kind: ToolbarColorKind, lookOf?: () => Look): Required<IconDragHooks>;

/** Wires `btn` so a drop on the canvas runs `act`; null without a control. */
export declare function wireCanvasDrop(btn: HTMLElement | null, opts: CanvasDropOptions): IconDragHandle | null;
