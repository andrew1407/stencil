import type { ToolbarLayoutSection } from '../../core/settings/toolbarLayout.js';

export declare const EMPTY_TITLE_REASON: string;
/** A typed section name with its runs of space folded and its ends trimmed. */
export declare const cleanSectionTitle: (v: unknown) => string;
/** Opens the name field with ✓/✗ over `secEl`'s caption: `keep(title)` a new name, `drop()` none. */
export declare const renameSection: (root: HTMLElement, secEl: HTMLElement, sec: ToolbarLayoutSection,
  hooks: { keep: (title: string) => void; drop: () => void; swallow: (isOn: boolean) => void }) => void;
/** Paints section `id`'s caption `color` ('' = the theme's) and shows or hides its reset chip. */
export declare const showSectionColor: (root: HTMLElement, id: string, color: string) => void;
/** The palettes' picker over `input`; returns the arming run after each render. */
export declare const wireTitleColor: (root: HTMLElement, input: HTMLInputElement | null,
  hooks: { colorOf: (id: string) => string; recolor: (id: string, color: string) => void }) => () => void;
