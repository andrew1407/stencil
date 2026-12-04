// The vice skin's pure rules (browser twins: js/ui/vice/icons.js, logo.js).
/** The skin's table, a byte copy of common/config/vice.json. */
export declare const VICE: {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  logo: { inner: string };
  strings: { off: string; project: string; imageName: string };
} & Record<string, unknown>;
/** The script mark for a 64-grid header svg; %1 is the accent its S and rim take. */
export declare const VICE_LOGO: { inner: string };
/** The notice the word shows when it takes the skin off. */
export declare const OFF_TOAST: string;
/** `name`'s glyph as a 32-grid weapon card with a sheen gradient of its own; '' for a name the table lacks. */
export declare const viceIconArt: (name: string) => string;
export declare const hasViceIcon: (name: string) => boolean;
/** `art` with its %1 filled with `accent` (pink when none). */
export declare const viceLogoArt: (art: string, accent: string | null | undefined) => string;
/** The favicon: the whole script mark in `hex`. */
export declare const viceFavicon: (hex: string | null | undefined) => string;
