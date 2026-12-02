// The retrowave header mark and favicon.
export declare const RETROWAVE_LOGO: { inner: string };
/** `art` with its accent slot (%1) filled; Violet without one. */
export declare const retrowaveLogoArt: (art: string, accent: string | null | undefined) => string;
/** Dress the header mark under `root` in the retrowave art (on, again to repaint) or put the app's own back. */
export declare const swapRetrowaveLogo: (root: Element | null | undefined, on: boolean, accent?: string | null) => void;
/** The favicon in `hex`. */
export declare const retrowaveFavicon: (hex: string) => string;
