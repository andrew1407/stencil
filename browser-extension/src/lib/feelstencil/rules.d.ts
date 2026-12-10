// The feelstencil skin's pure rules (browser twins: js/ui/feelstencil/rules.js, logo.js).
/** The skin's table, a byte copy of common/config/feelstencil.json. */
export declare const FEELSTENCIL: {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string };
} & Record<string, unknown>;
/** The notice the word shows when it takes the skin off. */
export declare const OFF_TOAST: string;
/** Grass: the tile colour when the pick is junk. */
export declare const DEFAULT_TILE: string;
/** The colour every tile is laid in: the accent hex lower-cased, null for junk. */
export declare const tileHex: (hex: string | null | undefined) => string | null;
/** The WCAG contrast white needs on a tile before the dark ink takes over. */
export declare const MIN_WHITE_CONTRAST: number;
/** The type and pictograms on a tile: white, or the dark ink on a pick white cannot be read on. */
export declare const tileInk: (hex: string | null | undefined) => string;
/** The orb mark for a 64-grid header svg; %1 is the S's colour. */
export declare const FEELSTENCIL_LOGO: { inner: string };
/** `art` with its S of points (%1) in the tile colour `accent` lays every button in. */
export declare const feelStencilLogoArt: (art: string, accent: string | null | undefined) => string;
/** The favicon in `hex`. */
export declare const feelStencilFavicon: (hex: string | null | undefined) => string;
