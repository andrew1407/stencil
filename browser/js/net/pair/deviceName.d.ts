// What a browser calls itself to a peer: "Chrome on macOS", else the one it knows, else 'Stencil'.
export declare const deviceName: (nav?: Navigator | { userAgent?: string; userAgentData?: { brands?: { brand: string }[]; platform?: string } }) => string;
/** A string's length in code points, the unit of every `*Chars` cap. */
export declare const charCount: (s: string) => number;
/** `s` cut to at most `max` code points. */
export declare const cutChars: (s: string, max: number) => string;
/** A peer's string as shown: well-formed, §4's control characters removed, cut to `max` (default `caps.maxNameChars`). */
export declare const cleanName: (s: unknown, max?: number) => string;
