import type { IconDragHooks, IconDragStart } from '../iconDrag.js';
import type { DragPreview } from '../../../core/app/dragPreview.js';

export declare const CHIP_OFFSET_PX: number;
export declare const VALUE_CHIP_CLASS: string;

export interface ValueChip {
  move(x: number, y: number): void;
  destroy(): void;
}

/** One target a value drag can land on, its value already bound. */
export interface ValueTarget {
  el: Element;
  apply(): unknown;
  /** Shown on the canvas while the pointer is over the target. */
  preview?: DragPreview | null;
  /** Shows the value on the target; returns its undo. */
  face?: (() => () => void) | null;
}

export declare const keptTarget: (el: Element) => ValueTarget;

type Hooks = Required<Pick<IconDragHooks, 'start' | 'move' | 'drop' | 'cancel'>>;

export declare const createDragChip: (className: string, dress: (chip: HTMLElement) => void) => ValueChip;
export declare const laidOut: (el: Element | null | undefined) => boolean;
export declare const createValueChip: (text: string | number) => ValueChip;
export declare const valueDragHooks: <V>(seams: {
  /** `release` runs as the drag ends, however it ends, before the chip goes. */
  lift(p: IconDragStart): { chip: ValueChip | null; value: V; release?: (() => void) | null } | null;
  targets(value: V): Array<ValueTarget | null>;
  canvas?(value: V): Hooks | null;
}) => Hooks;
