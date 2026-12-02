// The retrowave lamps: about once a second a random neon element on screen flickers like a tired tube.
/** The share of picks a frame (the page's `frames` selector) takes while any is on screen. */
export declare const FRAME_SHARE: number;
/** The class that runs the flicker (the skin's tokens.css rwFlicker). */
export declare const FLICKER_CLASS: string;
/** Every rule of `sheets` that lights by --rw-on, as one selector list: the tubes a flicker may pick. */
export declare const litSelector: (sheets: Iterable<{ cssRules?: ArrayLike<unknown> }> | null | undefined) => string;
/** [min, max] ms one flicker lasts. */
export declare const FLICKER_MS: readonly [number, number];
/** The keyframes a flicker plays, one picked at random each time. */
export declare const FLICKER_NAMES: readonly string[];
/** [min, max] ms between two flickers starting. */
export declare const WAIT_MS: readonly [number, number];
/** Flickers running at once, at most. */
export declare const MAX_LIT: number;
/** Starts the lamps on `doc`, favouring `frames` and keeping to `blocking(doc)` while any; the returned stop clears
 * every timer and relights every tube mid-flicker. */
export declare const startLamps: (doc: Document, opts?: {
  frames?: string; blocking?: (doc: Document) => Element[];
  random?: () => number; setTimer?: typeof setTimeout; clearTimer?: typeof clearTimeout;
}) => () => void;
