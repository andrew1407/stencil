// The feelstencil skin's flat white pictograms, painted over the names of config/icons.json.
/** The faces redrawn solid, by glyph name. */
export declare const FEELSTENCIL_SOLIDS: Readonly<Record<string, string>>;
/** `name`'s face; '' for an unknown name. */
export declare const feelStencilIconArt: (name: string) => string;
/** Serve (on) or stop serving the glyphs from ui/icons.js. */
export declare const setFeelStencilIcons: (on: boolean) => void;
