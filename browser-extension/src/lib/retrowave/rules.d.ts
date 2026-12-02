// The retrowave skin's pure rules (browser twins: js/ui/retrowave/icons.js, logo.js).
/** The skin's table, a byte copy of common/config/retrowave.json. */
export declare const RETROWAVE: {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  logo: { inner: string };
  icons: { halo: [number, number]; tube: number; core: [number, number] };
  strings: { off: string; project: string; imageName: string };
} & Record<string, unknown>;
/** The night mark for a 64-grid header svg; %1 is the accent its sky takes. */
export declare const RETROWAVE_LOGO: { inner: string };
/** The notice the word shows when it takes the skin off. */
export declare const OFF_TOAST: string;
/** `name`'s glyph as a three-layer neon tube in currentColor; '' for a name the line-art lacks. */
export declare const retrowaveIconArt: (name: string) => string;
export declare const hasRetrowaveIcon: (name: string) => boolean;
/** `art` with its %1 filled with `accent` (violet when none). */
export declare const retrowaveLogoArt: (art: string, accent: string | null | undefined) => string;
/** The favicon: the whole night mark in `hex`. */
export declare const retrowaveFavicon: (hex: string | null | undefined) => string;
