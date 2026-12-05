// The destiny skin's silver emblems (runes/), painted over the names of config/icons.json.
import type { RunePart as Part } from './runes/shapes.js';
export type RunePart = Part;
/** Every emblem by glyph name. */
export declare const DESTINY_RUNES: Readonly<Record<string, RunePart[]>>;
/** The names the table must cover: the line-art's and the draw-mode faces. */
export declare const DESTINY_RUNE_NAMES: readonly string[];
/** `name`'s emblem with a sheen of its own; '' for an unknown name. */
export declare const destinyIconArt: (name: string) => string;
/** Serve (on) or stop serving the emblems from ui/icons.js. */
export declare const setDestinyIcons: (on: boolean) => void;
