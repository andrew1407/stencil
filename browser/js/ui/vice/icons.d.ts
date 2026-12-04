// The vice skin's weapon-card icons (config/iconsVice.json).
export declare const VICE_ICONS: { size: number; outline: [string, number]; sheen: [string, string][];
  shine: [string, number, number]; icons: Record<string, object[]> };
/** `name`'s glyph with a sheen gradient of its own; '' for an unknown name. */
export declare const viceIconArt: (name: string) => string;
/** Serve (on) or stop serving the vice art from ui/icons.js. */
export declare const setViceIcons: (on: boolean) => void;
