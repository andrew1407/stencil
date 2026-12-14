import type { DrawingApp } from '../../core/drawingApp.js';
import type { IconDragHooks } from './iconDrag.js';
import type { ColorSwatch } from './colorDragSwatches.js';
import type { ToolbarColorKind, Look } from '../../core/line/toolbarColor.js';
import type { ValueTarget } from './value/session.js';

export declare const CHIP_CLASS: string;
/** On <html> while a colour is dragged: swatches kept hidden until hovered (the project colour) show as targets. */
export declare const DRAGGING_CLASS: string;
/** Marks a hover-only swatch that a colour drag shows, in the interface motion, for the drag. */
export declare const REVEAL_CLASS: string;
export declare const CHIP_OFFSET_PX: number;

/** The toolbar swatches every line can be made to wear: field id → app colour key. */
export declare const CANVAS_SWATCHES: Readonly<Record<string, ToolbarColorKind>>;
/** The canvas as one more target of a toolbar swatch's drag, lit while a line can take its colour. */
export declare const swatchCanvasDrop: (app: DrawingApp, kind: ToolbarColorKind, lookOf?: () => Look) =>
  Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>>;

/** The canvas as `el`'s target, when it is a line or point swatch (toolbar, Lines row, selected-line bar). */
export declare const swatchCanvas: (app: DrawingApp, el: Element) =>
  Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>> | null;

export interface ColorChip {
  move(x: number, y: number): void;
  destroy(): void;
}

/** The drag hooks of the swatch at `el`; `chipFor` and `targets` are the DOM seams a test replaces. */
export declare const colorDragHooks: (el: Element, seams?: {
  chipFor?(color: string): ColorChip;
  targets?(): ColorSwatch[];
  canvas?: Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>> | null;
  extra?(color: string): ValueTarget[];
}) => Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>>;

/** One capture listener on `root`: a swatch's first press wires it as a drag source. */
export declare const wireColorDrag: (app: DrawingApp, root?: Document | HTMLElement) => void;
