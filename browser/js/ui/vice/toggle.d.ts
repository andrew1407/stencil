// The vice skin as a session: on, and off again.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { SkinSession } from '../skin/session.js';
/** The skin's session: its name, its off notice, `active` and `toggle`. */
export declare const viceSkin: SkinSession;
/** True while `<html data-skin="vice">` is set. */
export declare const viceActive: (doc?: Document) => boolean;
/** Flip the skin; resolves to the state it is left in. `scene: false` never opens the map page. */
export declare const toggleVice: (app: DrawingApp, doc?: Document,
  opts?: { scene?: boolean; entered?: boolean; store?: boolean }) => Promise<boolean>;
