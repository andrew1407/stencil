// The playstencil skin's bold white glyphs, painted over the names of config/icons.json.
/** The faces redrawn solid, by glyph name; `%g` is the face's gradient id. */
export declare const PLAYSTENCIL_SOLIDS: Readonly<Record<string, string>>;
/** `name`'s face with a gradient of its own; '' for an unknown name. */
export declare const playStencilIconArt: (name: string) => string;
/** Serve (on) or stop serving the glyphs from ui/icons.js. */
export declare const setPlayStencilIcons: (on: boolean) => void;
