// Visuals ▸ Reset All: its question, what it puts back, and whether it would change anything at all.
/** The confirm's message and options, spread into `app.confirm`. */
export declare const RESET_ASK: [string, Record<string, unknown>];
/** The motion prefs Reset All restores, as [key, value] pairs. */
export declare const motionDefaults: () => Array<[string, unknown]>;
/** True when `app` holds `defaults`, the default accent and motion, and every row is at its default. */
export declare const atDefaults: (app: Record<string, unknown>, defaults: Record<string, unknown>,
  rows: Array<{ isDefault(): boolean }>) => boolean;
/** Keeps `btn` disabled while `isAtDefaults()`; returns the re-check. */
export declare const wireResetState: (overlay: EventTarget, btn: { disabled: boolean }, isAtDefaults: () => boolean) => () => void;
