// The destiny skin as a session: on, and off again.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { SkinSession } from '../skin/session.js';
/** The skin's session: its name, its off notice, `active` and `toggle`. */
export declare const destinySkin: SkinSession;
/** True while `<html data-skin="destiny">` is set. */
export declare const destinyActive: (doc?: Document) => boolean;
/** Flip the skin; resolves to the state it is left in. `scene: false` never opens the picture. */
export declare const toggleDestiny: (app: DrawingApp, doc?: Document,
  opts?: { scene?: boolean; entered?: boolean; store?: boolean }) => Promise<boolean>;
