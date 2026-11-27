// The fullscreen reveal bands and where the panels stand along the canvas.

/** The hover band that reveals a hidden panel, in px (the desktop's PANEL_REVEAL_PX). */
export declare const FS_TRIGGER_PX: number;

/** The drag handle's strip at the points list's left edge, in px. */
export declare const HANDLE_PX: number;

/** The class a revealed panel wears. */
export declare const VISIBLE_CLASS: string;

/** The canvas's box less a chat docked over its left or right side; null when either is unmeasured. */
export declare const canvasSpan: (viewport: Element | null | undefined, chat: Element | null | undefined) =>
  { left: number; right: number; top: number; width: number; height: number } | null;

/**
 * Size both trigger bands to the panels' current state: wide while away, inside the padding once
 * revealed, the top one spanning a shown selection overlay; and lay the strip, that overlay, the
 * points list and its handle along the canvas's own columns, clear of a chat docked beside it.
 */
export declare function syncFsTriggers(): void;
