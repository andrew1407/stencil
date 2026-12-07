// The playstencil header mark and favicon.
export declare const PLAYSTENCIL_LOGO: { inner: string };
/** The mark's ink on a pale ground. */
export declare const PALE_INK: string;
/** `art` with its wash (%1, the ground `accent` lays the page on) and its ink (%2, grey on a pale ground) filled. */
export declare const playStencilLogoArt: (art: string, accent: string | null | undefined) => string;
/** Dress the header mark under `root` in the playstencil art (on, again to repaint) or put the app's own back. */
export declare const swapPlayStencilLogo: (root: Element | null | undefined, on: boolean, accent?: string | null) => void;
/** The favicon in `hex`. */
export declare const playStencilFavicon: (hex: string) => string;
