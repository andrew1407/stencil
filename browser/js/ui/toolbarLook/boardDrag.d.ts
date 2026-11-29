import type { ToolbarLayout } from '../../core/settings/toolbarLayout.js';

/** Pointer dragging of items and sections on the board in `root`; returns the teardown. */
export declare const wireBoardDrag: (root: HTMLElement, hooks: { get: () => ToolbarLayout; commit: (next: ToolbarLayout) => void }) => () => void;
