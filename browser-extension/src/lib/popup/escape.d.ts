/** One popup's hold on Escape: `on()` puts it on top of the stack, `off()` takes it out. */
export interface EscapeLayer {
  on(): void;
  off(): void;
}
/** A layer whose `close(e)` runs, alone, on an Escape pressed while it is the topmost one. */
export declare const escapeLayer: (close: (e: KeyboardEvent) => void, doc?: Document | null) => EscapeLayer;
/** How many popups hold Escape in `doc` (the page's by default) now. */
export declare const escapeDepth: (doc?: Document) => number;
