// The vice header mark and favicon.
export declare const VICE_LOGO: { inner: string };
/** `art` with its accent slot (%1) filled; Pink without one. */
export declare const viceLogoArt: (art: string, accent: string | null | undefined) => string;
/** Dress the header mark under `root` in the vice art (on, again to repaint) or put the app's own back. */
export declare const swapViceLogo: (root: Element | null | undefined, on: boolean, accent?: string | null) => void;
/** The favicon in `hex`. */
export declare const viceFavicon: (hex: string) => string;
