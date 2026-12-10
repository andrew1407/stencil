// The playstencil skin's bold white glyphs (browser twin: js/ui/playstencil/icons.js).
/** The faces redrawn solid, by glyph name; `%g` is the face's gradient id. */
export declare const PLAYSTENCIL_SOLIDS: Readonly<Record<string, string>>;
/** `name`'s face with a gradient of its own; '' for an unknown name. */
export declare const playStencilIconArt: (name: string) => string;
/** True for a glyph the skin redraws: a solid face or a line-art name of lib/icons.js. */
export declare const hasPlayStencilIcon: (name: string) => boolean;
