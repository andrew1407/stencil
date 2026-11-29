import type { ToolbarLayout } from '../../core/settings/toolbarLayout.js';

export declare const NEW_SECTION_TIP: string;
/** The window's frame: header, board host, reset and cancel/save. */
export declare const toolbarLookInner: () => string;
/** The board's sections, items and the ＋ tile for `layout`. */
export declare const boardHtml: (layout: ToolbarLayout) => string;
