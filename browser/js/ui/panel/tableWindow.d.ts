// The table shape of a RowWindow: striped <tr> rows in the panel's #coord-body scroller.
import type { RowWindow, RowWindowOptions } from './rowWindow.js';

export type TableWindowOptions = Omit<RowWindowOptions, 'shape'> & { columns: number };

/** The item position `p` shows, newest first. */
export declare const newestAt: (n: number, p: number) => number;
/** The item that took removed item `i`'s place among the `n` left. */
export declare const olderAt: (n: number, i: number) => number;
export declare const placeRows: (body: HTMLTableSectionElement, nodes: HTMLElement[]) => void;

export declare const makeTableWindow: (body: HTMLTableSectionElement, opts: TableWindowOptions) => RowWindow;
