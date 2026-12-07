// The playstencil skin as a session: on, and off again.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { SkinSession } from '../skin/session.js';
/** The inline property on `<html>` holding the ground the accent lays the page on. */
export declare const GROUND_VAR: string;
/** The attribute on `<html>` flagging a pale ground. */
export declare const PALE_ATTR: string;
/** The skin's session: its name, its off notice, `active` and `toggle`. */
export declare const playStencilSkin: SkinSession;
/** True while `<html data-skin="playstencil">` is set. */
export declare const playStencilActive: (doc?: Document) => boolean;
/** Flip the skin; resolves to the state it is left in. `scene: false` never opens the picture. */
export declare const togglePlayStencil: (app: DrawingApp, doc?: Document,
  opts?: { scene?: boolean; entered?: boolean; store?: boolean }) => Promise<boolean>;
