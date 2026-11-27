// The fullscreen selection overlay's entrance and exit in the motion mode.
/** Up, or still standing on its way out. */
export declare const fsBarShown: (panel: HTMLElement) => boolean;
/** Plays the entrance; call with the overlay laid out and filled, on the hidden -> visible edge. */
export declare const fsBarIn: (panel: HTMLElement) => void;
/** Plays the exit, then hides the overlay. */
export declare const fsBarOut: (panel: HTMLElement) => void;
/** Hides it at once, stopping any exit in flight. */
export declare const fsBarSettle: (panel: HTMLElement) => void;
