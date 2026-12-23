import type { DrawingApp } from '../../core/drawingApp.js';

export declare const THEME_STORAGE_KEY: string;
export declare const THEME_MODES: string[];

/** 'system' resolves against the OS now (or the injected `prefersDark`), never stored resolved. */
export declare const resolveThemeMode: (mode: string, prefersDark?: boolean) => 'dark' | 'light';

/** Writes theme/accent onto the document element and persists them; the app keeps the getters. */
export declare class AccentController {
  constructor(app: DrawingApp);
  setTheme(theme: string, originEl?: Element | null): void;
  setThemeMode(mode: string, originEl?: Element | null): void;
  readonly themeMode: string;
  updateThemeIcon(): void;
  applyGlyphContrast(hex: string): void;
  /** `persist: false` paints a session accent: no store write, no broadcast to other tabs. */
  setAccent(key: string, originEl?: Element | null, opts?: { persist?: boolean }): void;
  announce(value: string): void;
  applyAccent(key: string, originEl?: Element | null, opts?: { persist?: boolean }): string;
  previewAccent(key: string, originEl?: Element | null): void;
  endAccentPreview(originEl?: Element | null): void;
  /** Another tab's preset accent, worn here and told to no one. */
  followAccent(key: string | null): void;
  /** `flood` false paints in place (a colour picker's pick), never the pour; `share` false tells no other tab. */
  setCustomAccent(hex: string, originEl?: Element | null, opts?: { flood?: boolean; share?: boolean }): string | null;
  /** A picker being dragged: its latest colour painted at most every 60 ms, quietly; null when invalid. */
  dragCustomAccent(hex: string): string | null;
  /** A drag ended without a commit: the app's own accent painted again; nothing when no drag is open. */
  endCustomAccentDrag(): void;
}
