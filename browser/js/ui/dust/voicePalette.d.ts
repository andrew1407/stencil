// The voice visuals' colours: CSS colours parsed to RGB, and the ink → accent ramp they are painted from.

/** 'rgb(r, g, b)' / 'rgba(…)' / '#rrggbb' → [r, g, b]; anything else → null. */
export declare const parseRgb: (str: unknown) => [number, number, number] | null;
export declare const mixRgb: (a: number[], b: number[], t: number) => number[];
/** `stops` evenly spaced tints from the ink to the accent. */
export declare const dustPalette: (ink: unknown, accent: unknown, stops?: number) => string[];
/** The theme's ink → accent ramp, read through a hidden probe span. */
export declare const themePalette: (stops: number) => string[];
/** A palette's accent stop with its [r, g, b] (null when it is no rgb()), its ring stop `light` and that stop at zero alpha. */
export declare const paletteTones: (palette: string[]) => { accent: string; rgb: [number, number, number] | null; light: string; clear: string };
