// The creed header mark and favicon.
export declare const CREED_LOGO: { inner: string; crest: string[] };
/** The crest's shapes as SVG paths. */
export declare const CREST_PATHS: string;
/** `art` with its accent slot (%1) and crest (%2) filled; Blue without an accent. */
export declare const creedLogoArt: (art: string, accent: string | null | undefined) => string;
/** Dress the header mark under `root` in the creed art (on, again to repaint) or put the app's own back. */
export declare const swapCreedLogo: (root: Element | null | undefined, on: boolean, accent?: string | null) => void;
/** The favicon in `hex`. */
export declare const creedFavicon: (hex: string) => string;
