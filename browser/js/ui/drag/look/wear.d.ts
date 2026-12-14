/** Past this many descendants the ghost keeps its clone's own paint. */
export declare const WEAR_MAX_NODES: number;
/** Copies `source`'s computed face (box, border, colours, its glyph's ink) onto its clone `ghost`; false when
 *  the two trees differ or are too big to copy. */
export declare function wearSourceLook(ghost: HTMLElement | null, source: Element | null,
  get?: (el: Element) => CSSStyleDeclaration | null): boolean;
/** The lifted ghost's light: the accent's share of its face, of its icon's hot core, and the icon glow's radii (px). */
export declare const LIT: Readonly<{ facePct: number; corePct: number; glowPx: readonly number[] }>;
/** Lights a lifted ghost: its face tinted in the accent, its icon a hot core in the accent's glow; false off-DOM. */
export declare function lightGhost(ghost: HTMLElement | null): boolean;
