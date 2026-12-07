// A session skin's glyph swap, its art supplied by the skin (lib/<skin>/skin.js).
/** What a skin's swap draws with and keeps. */
export interface ArtSpec {
  /** The attributes set aside while a glyph is worn. */
  attrs: readonly string[];
  /** The attribute a worn glyph carries. */
  flag: string;
  /** True for a glyph name the skin has art for. */
  has: (name: string) => boolean;
  iconArt: (name: string) => string;
  logoArt: (accent: string | null) => string;
  favicon: (accent: string | null) => string;
  /** The icon art's viewBox; null keeps the line-art's. */
  grid?: string | null;
  /** True drops `attrs` before the art goes in. */
  clear?: boolean;
}
/** The glyphs `selector` names at or under `root` in the skin's art, the mark in `accent` (on), or as they were (off). */
export type ArtSwapFn = (root: ParentNode | null | undefined, on: boolean, accent?: string | null, selector?: string) => void;
export declare const artSwap: (spec: ArtSpec) => ArtSwapFn;
