// The page as a session skin touches it (browser twin: js/ui/skin/glyphs.js).
/** The selector of every glyph and mark a skin swaps. */
export declare const GLYPHS: string;
/** The selector of the header marks alone. */
export declare const MARKS: string;
/** The elements `selector` names at or under `root`, `root` included when it matches. */
export declare const glyphsAt: (root: ParentNode | null | undefined, selector?: string) => Element[];
/** 'logo' for a mark, else the first ic-* name `has` accepts; undefined for a glyph without art. */
export declare const glyphOf: (el: Element, has: (name: string) => boolean) => string | undefined;
/** Points the page's favicon link at `svg`; nothing without a link or an svg. */
export declare const setFavicon: (doc: Document, svg: string | null | undefined) => void;
/** A glyph's art and its `attrs` set aside while a skin wears it, and given back with `flag` removed. */
export interface GlyphKeeper {
  /** True while `el` is worn. */
  has(el: Element): boolean;
  /** Sets aside what `el` wears now; a glyph already kept keeps its first record. */
  keep(el: Element): void;
  /** Gives `el` back its art and attributes, an attribute it lacked removed; nothing for one never kept. */
  restore(el: Element): void;
}
/** A keeper over `attrs`, its worn glyphs carrying the `flag` attribute. */
export declare const glyphKeeper: (attrs: readonly string[], flag: string) => GlyphKeeper;
