import type { DrawingApp } from '../../core/drawingApp.js';
import type { IconDragHandle } from './iconDrag.js';
import type { CanvasDropOptions } from './canvasDrop.js';

/** The toolbar selects whose value repaints the picture: select id → setting key. */
export declare const IMAGE_SELECTS: Readonly<Record<string, string>>;
/** The toolbar's Line style select id: its rows restyle every line. */
export declare const STYLE_SELECT: string;

/** Alpha 0..1 of a computed CSS colour; 0 for 'transparent' or empty. */
export declare function alphaOf(css: string | null | undefined): number;
/** A computed comma list (background-image, -size …) split into its top-level layers, 'none' dropped. */
export declare function layersOf(css: string | null | undefined): string[];
/** The inline style a ghost of `li` wears: an opaque background built from the list's, its gradients placed as
 *  they fall behind the row, its text and corners. */
export declare function rowLook(
  li: Element, style?: (el: Element) => Partial<CSSStyleDeclaration>,
): Record<string, string>;
/** wireIconDrag's `dressGhost` for a list row. */
export declare function dressRowGhost(ghost: HTMLElement, li: Element): void;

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

/** Wires one list row so a drop on the canvas picks it, previewing `key` = `value` over the canvas. */
export declare function wireListItemDrag(
  app: DrawingApp, li: HTMLElement, key: string, value: string, opts?: ListItemDropOptions,
): IconDragHandle | null;

/** enhanceSelect's `dragOut` for `sel`, or null when its value drags nowhere. */
export declare function listDragOut(
  app: DrawingApp, sel: HTMLSelectElement | null,
): ((li: HTMLElement, value: string, st?: { restorePreview?(): void }) => IconDragHandle | null) | null;
