// Hover styles held off from a focus loss, a fullscreen switch or a hidden page until the pointer moves again.

/** The body class that keeps every element off the pointer meanwhile. */
export declare const HOVER_STALE_CLASS: 'hover-stale';
/** Re-inserts each element Chrome still calls hovered off the pointer's `path`, deepest first; returns how many. */
export declare const clearStuckHovers: (doc: Document, path: EventTarget[]) => number;
/** Wires the window and the document; returns the teardown, which also clears the class. */
export declare const wireHoverResync: (win?: Window, doc?: Document) => () => void;
