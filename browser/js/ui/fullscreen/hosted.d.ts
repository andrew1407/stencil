/** Moves `node` to the end of `host`; returns the move back to where it stood, which first undoes `dress(node)`. */
export declare const hostIn: (node: Element | null, host: Element | null, dress?: (node: Element) => () => void) => () => void;
/** Wears the points panel open, unfolded and without its chevron; returns the undress. */
export declare const dressPointsList: (panel: HTMLElement) => () => void;
/** True while `el` stands in a fullscreen strip rather than in its own place. */
export declare const isHosted: (el: Element | null | undefined) => boolean;
