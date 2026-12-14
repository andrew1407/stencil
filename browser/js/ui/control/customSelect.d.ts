export type DragOut = (li: HTMLElement, value: string, st: { restorePreview(): void }) => unknown;

export interface EnhanceSelectOptions {
  search?: boolean;
  /** Returns an icon's HTML for one option value, or ''. */
  icons?: ((value: string) => string) | null;
  /** A canvas-only hover repaint; only a real pick commits, through the native `change`. */
  preview?: ((value: string) => void) | null;
  /** Wires one rebuilt row so it can be dragged out of the open list (the hover-preview setting aside). */
  dragOut?: DragOut | null;
  /** Wires the trigger so dragging the closed selector lifts its value; it then takes no press-drag pick. */
  lift?: ((trigger: HTMLButtonElement) => unknown) | null;
  /** Lift the 280px menu cap so a short fixed list shows every row (the window still bounds it). */
  fitRows?: boolean;
}

/** Overlays a native <select> with a themed dropdown; the native element stays the source of truth. */
export declare function enhanceSelect(selectEl: HTMLSelectElement, opts?: EnhanceSelectOptions): void;

export declare function enhanceAllSelects(
  root?: ParentNode,
  opts?: {
    search?: string[];
    preview?: ((selectEl: HTMLSelectElement) => ((value: string) => void) | null) | null;
    dragOut?: ((selectEl: HTMLSelectElement) => DragOut | null) | null;
    lift?: ((selectEl: HTMLSelectElement) => ((trigger: HTMLButtonElement) => unknown) | null) | null;
  },
): void;
