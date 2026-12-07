// The destiny skin's pure rules (browser twins: js/ui/destiny/icons.js, logo.js).
import type { RunePart } from './runes/shapes.js';
/** The skin's table, a byte copy of common/config/destiny.json. */
export declare const DESTINY: {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  logo: { inner: string };
  icons: { rim: number; ink: string; cut: number; sheen: [number, string][] };
  strings: { off: string; project: string; imageName: string };
} & Record<string, unknown>;
/** The orb mark for a 64-grid header svg; %1 is the accent its orb and inner diamond take. */
export declare const DESTINY_LOGO: { inner: string };
/** The notice the word shows when it takes the skin off. */
export declare const OFF_TOAST: string;
/** Every emblem by glyph name (runes/). */
export declare const DESTINY_RUNES: Readonly<Record<string, RunePart[]>>;
/** `name`'s emblem on the 24 grid with a sheen gradient of its own; '' for a name the table lacks. */
export declare const destinyIconArt: (name: string) => string;
export declare const hasDestinyIcon: (name: string) => boolean;
/** `art` with its %1 filled with `accent` (Crimson when none). */
export declare const destinyLogoArt: (art: string, accent: string | null | undefined) => string;
/** The favicon: the whole orb mark in `hex`. */
export declare const destinyFavicon: (hex: string | null | undefined) => string;
