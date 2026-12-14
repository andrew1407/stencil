import type { DrawingApp } from '../../../core/drawingApp.js';
import type { IconDragHooks, IconDragHandle } from '../iconDrag.js';
import type { CanvasDropOptions } from '../canvasDrop.js';
import type { ValueChip } from './session.js';

type Hooks = Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>>;

/** A list row's drag: the canvas (its own `canvas` options when given) and every selector of its kind. */
export declare const selectRowHooks: (
  app: DrawingApp, sel: HTMLSelectElement, li: HTMLElement, v: string,
  opts?: { canvas?: CanvasDropOptions | null; calm?: (() => void) | null; doc?: Document },
) => Hooks;
/** The closed selector's drag: a chip of its current value onto the canvas and the other selectors. */
export declare const selectLiftHooks: (
  app: DrawingApp, sel: HTMLSelectElement, trigger: Element,
  opts?: { chipFor?: (text: string) => ValueChip; doc?: Document },
) => Hooks;
/** enhanceSelect's `lift` for `sel`, or null when its value drags nowhere. */
export declare const selectLift: (
  app: DrawingApp, sel: HTMLSelectElement | null,
) => ((trigger: HTMLElement) => IconDragHandle | null) | null;
