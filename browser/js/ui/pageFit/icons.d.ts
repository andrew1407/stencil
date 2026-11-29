// The page-fit modes' and anchors' 16-unit glyphs for the toolbar dropdowns; the desktop
// paints the same shapes.
export declare const CROP_DASH: string;
/** The `i`-th (0–7) dash of the crop square as a path, clockwise from the top-left. */
export declare const cropDashPath: (i: number) => string;
export declare const INNER_DASH: string;
export declare const FIT_SHAFT_LEN: number;
export declare const PAGE_RECTS: Readonly<Record<'portrait' | 'landscape', { x: number; y: number; w: number; h: number }>>;
/** The inner square's top-left for an anchor (unknown = centre). */
export declare const anchorSquare: (anchor: string) => { x: number; y: number };
/** PAGE_FIT mode key → its inline-SVG glyph. */
export declare const PAGE_FIT_ICONS: Readonly<Record<string, string>>;
/** PAGE_FIT anchor key → its inline-SVG glyph. */
export declare const PAGE_ANCHOR_ICONS: Readonly<Record<string, string>>;
/** '' for an unknown/stale key. */
export declare const pageFitIcon: (fit: string) => string;
export declare const pageAnchorIcon: (anchor: string) => string;
