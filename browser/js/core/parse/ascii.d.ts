// Shape of ascii.js — ASCII-only lower, trim and split, the twin of core/text.hpp.

export declare const isAsciiSpace: (c: string) => boolean;
/** A-Z folded to a-z; every other code unit kept. */
export declare const asciiLower: (s: unknown) => string;
/** Trimmed of ' \t\n\v\f\r' only. */
export declare const asciiTrim: (s: unknown) => string;
/** The non-empty runs between ASCII whitespace. */
export declare const asciiWords: (s: unknown) => string[];
/** True when the text holds nothing but ASCII whitespace (null and undefined are blank). */
export declare const isAsciiBlank: (s: unknown) => boolean;
