// The fullscreen reveal bands and where the panels stand along the canvas.

/** The hover band that reveals a hidden panel, in px (the desktop's EDGE_REVEAL_PX). */
export declare const FS_TRIGGER_PX: number;
export declare const FS_TOP_TRIGGER_PX: number;

/** The drag handle's strip at the points list's left edge, in px. */
export declare const HANDLE_PX: number;

/** The class a revealed panel wears. */
export declare const VISIBLE_CLASS: string;

/** The class an unpinned chat wears in fullscreen (chat/fsLock.js): it gives the canvas back and comes in from its edge. */
export declare const AUTOHIDE_CLASS: string;

/** The edge an open chat is docked to, its band across it in layout px, and whether it is unpinned; null for a float or a closed chat. */
export declare const chatEdge: (chat: Element | null | undefined) =>
  { side: 'left' | 'right' | 'top' | 'bottom'; size: number; autohide: boolean } | null;

/** The canvas's box less a chat docked over its left or right side; null when either is unmeasured. */
export declare const canvasSpan: (viewport: Element | null | undefined, chat: Element | null | undefined) =>
  { left: number; right: number; top: number; width: number; height: number } | null;

/**
 * Size both trigger bands to the panels' current state: wide while away, inside the padding once
 * revealed, the top one spanning a shown selection overlay; and lay the strip, that overlay, the
 * points list and its handle along the canvas's own columns, clear of a chat docked beside it.
 */
export declare function syncFsTriggers(): void;
