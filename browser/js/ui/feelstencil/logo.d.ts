// The feelstencil header mark and favicon.
export declare const FEELSTENCIL_LOGO: { inner: string };
/** `art` with its S of points (%1) in the tile colour `accent` lays every button in. */
export declare const feelStencilLogoArt: (art: string, accent: string | null | undefined) => string;
/** Dress the header mark under `root` in the feelstencil orb (on, again to repaint) or put the app's own back. */
export declare const swapFeelStencilLogo: (root: Element | null | undefined, on: boolean, accent?: string | null) => void;
/** The favicon in `hex`. */
export declare const feelStencilFavicon: (hex: string) => string;
