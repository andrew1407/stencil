// The destiny header mark and favicon.
export declare const DESTINY_LOGO: { inner: string };
/** `art` with its accent slot (%1) filled; Crimson without one. */
export declare const destinyLogoArt: (art: string, accent: string | null | undefined) => string;
/** Dress the header mark under `root` in the destiny art (on, again to repaint) or put the app's own back. */
export declare const swapDestinyLogo: (root: Element | null | undefined, on: boolean, accent?: string | null) => void;
/** The favicon in `hex`. */
export declare const destinyFavicon: (hex: string) => string;
