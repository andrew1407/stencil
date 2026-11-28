// stencil.fullscreen's three modes, their frozen enum and the members over the app's fullscreen layer.

/** The three fullscreen modes: off, fullscreen inside the browser window, or the whole screen. */
export declare const FullscreenMode: Readonly<{ NONE: 'none'; WINDOWED: 'windowed'; FULLSCREEN: 'fullscreen' }>;
export type FullscreenModeName = 'none' | 'windowed' | 'fullscreen';
/** The mode a layer kind stands for (`'window'` → windowed, `'screen'` → fullscreen); `on` reads a kindless layer. */
export declare const fullscreenModeOf: (kind: 'window' | 'screen' | null | undefined, on?: boolean) => FullscreenModeName;
/** A mode as set: one of the three words; anything else, a boolean included, throws. */
export declare const toFullscreenMode: (v: FullscreenModeName) => FullscreenModeName;
/** The facade's fullscreen members over `app`; `gate` refuses a mode other than none while CLI mode is on. */
export declare const createFullscreenApi: (deps: { app: unknown; gate: (what: string) => void }) => {
  api: { readonly FullscreenMode: typeof FullscreenMode; fullscreen: FullscreenModeName; readonly isFullscreen: boolean };
  setFacade: (facade: unknown) => void;
};
