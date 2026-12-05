export interface AccentMap { [key: string]: string; }

export declare const ACCENT_HEX: AccentMap;
export declare const DEFAULT_HL: string;
export declare const ACCENT_STORAGE_KEY: string;

export declare function resolveHighlightColor(setting: string | null | undefined, accentKey: string): string;
export declare function highlightColorValue(settings?: { highlightColor?: string } | null): Promise<string>;
/** `#rgb` / `#rrggbb` as channels; anything else is the brand violet. */
export declare function hexToRgb(hex: string): { r: number; g: number; b: number };
/** The page highlight's outline and hover-ring rules, in `color`. */
export declare function highlightRules(color?: string): string;
/** The one hovered row's pulsing outline rules, in `color`. */
export declare function listHoverRules(color?: string): string;
