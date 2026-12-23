import type { DrawingApp } from '../../core/drawingApp.js';

/** Wears the custom accent and drawing defaults the synced tabs share. */
export declare const adoptSharedLook: (app: DrawingApp, opts?: { flood?: boolean }) => void;
/** The "Sync visuals across tabs" switch: on, every tab wears this one's look; off, each keeps its own. */
export declare const setLookSync: (app: DrawingApp, on: boolean) => void;
/** Pins this tab's look and follows the other tabs' while they are synced. */
export declare const followLook: (app: DrawingApp) => void;
