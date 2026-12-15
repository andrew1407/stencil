import type { ToolbarLayout } from '../../core/settings/toolbarLayout.js';

export interface ToolbarLookBoard { set(layout: ToolbarLayout): void; get(): ToolbarLayout; }
/** Wires the board inside `root`; `onChange(layout)` after each edit, `colorInput` the title colour's picker. */
export declare const wireBoard: (root: HTMLElement, opts?: { onChange?: (layout: ToolbarLayout) => void; colorInput?: HTMLInputElement | null }) => ToolbarLookBoard;
