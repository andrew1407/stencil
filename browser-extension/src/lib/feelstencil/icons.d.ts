// The feelstencil skin's flat white pictograms (browser twin: js/ui/feelstencil/icons.js).
/** The faces redrawn solid, by glyph name. */
export declare const FEELSTENCIL_SOLIDS: Readonly<Record<string, string>>;
/** `name`'s face; '' for an unknown name. */
export declare const feelStencilIconArt: (name: string) => string;
/** True for a glyph the skin redraws: a solid face or a line-art name of lib/icons.js. */
export declare const hasFeelStencilIcon: (name: string) => boolean;
