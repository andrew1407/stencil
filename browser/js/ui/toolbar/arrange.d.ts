import type { ToolbarLayout } from '../../core/settings/toolbarLayout.js';

/** Each toolbar item's elements (selectors), moved as one in this order. */
export declare const ITEM_PARTS: Record<string, string[]>;
/** Every item id this toolbar has. */
export declare const TOOLBAR_ITEM_IDS: Set<string>;
/** Moves the live nodes into `layout`'s order; returns the sections now shown. */
export declare const arrangeToolbar: (root: HTMLElement, layout: ToolbarLayout) => HTMLElement[];
/** Applies the saved layout unless it is the default, then each one saved; returns the unsubscribe. */
export declare const followToolbarLayout: (root: HTMLElement, onArranged?: (sections: HTMLElement[]) => void) => () => void;
