import type { DrawingApp } from '../../core/drawingApp.js';
import type { IconDragHandle } from './iconDrag.js';
import type { CanvasDropOptions } from './canvasDrop.js';

/** The toolbar selects whose value repaints the picture: select id → setting key. */
export declare const IMAGE_SELECTS: Readonly<Record<string, string>>;
/** The toolbar's Line style select id: its rows restyle every line. */
export declare const STYLE_SELECT: string;

/** How a row's drag starts, previews and follows its pick. */
export interface ListItemDropOptions {
  calm?: (() => void) | null;
  show?: (app: DrawingApp) => unknown;
  then?: (() => void) | null;
}

/** One row's canvas-drop options: the frame, the pick as `act`, the value's preview. */
export declare function listItemDrop(
  app: DrawingApp, li: HTMLElement, key: string, value: string, opts?: ListItemDropOptions,
): CanvasDropOptions;

/** A Line style row's canvas-drop options: previews every line in `value`, a drop picks it and restyles them. */
export declare function styleRowDrop(
  app: DrawingApp, li: HTMLElement, value: string, opts?: { calm?: (() => void) | null },
): CanvasDropOptions;

/** enhanceSelect's `dragOut` for `sel`, or null when its value drags nowhere. */
export declare function listDragOut(
  app: DrawingApp, sel: HTMLSelectElement | null,
): ((li: HTMLElement, value: string, st?: { restorePreview?(): void }) => IconDragHandle | null) | null;
