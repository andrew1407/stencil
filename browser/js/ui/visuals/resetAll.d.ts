// Visuals ▸ Reset All: its question, what it puts back, and whether it would change anything at all.
/** The confirm's message and options, spread into `app.confirm`, and `reset` guarded to run once: as its beforeClose, else after the yes. */
export declare const resetAsk: (reset: () => void) => [[string, Record<string, unknown>], () => void];
/** The motion prefs Reset All restores, as [key, value] pairs. */
export declare const motionDefaults: () => Array<[string, unknown]>;
/** True when `app` holds `defaults`, the default accent and motion, and every row is at its default. */
export declare const atDefaults: (app: Record<string, unknown>, defaults: Record<string, unknown>,
  rows: Array<{ isDefault(): boolean }>) => boolean;
/** Keeps `btn` disabled while `isAtDefaults()`; returns the re-check. */
export declare const wireResetState: (overlay: EventTarget, btn: { disabled: boolean }, isAtDefaults: () => boolean) => () => void;
