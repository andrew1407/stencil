// The feelstencil skin as a session: on, and off again.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { SkinSession } from '../skin/session.js';
/** The inline property on `<html>` holding the colour every tile is laid in. */
export declare const TILE_VAR: string;
export declare const ON_TILE_VAR: string;
export declare const ON_TILE_SHADOW_VAR: string;
/** The skin's session: its name, its off notice, `active` and `toggle`. */
export declare const feelStencilSkin: SkinSession;
/** True while `<html data-skin="feelstencil">` is set. */
export declare const feelStencilActive: (doc?: Document) => boolean;
/** Flip the skin; resolves to the state it is left in. `scene: false` never opens the picture. */
export declare const toggleFeelStencil: (app: DrawingApp, doc?: Document,
  opts?: { scene?: boolean; entered?: boolean; store?: boolean }) => Promise<boolean>;
