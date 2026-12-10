// The feelstencil skin's live half (browser twins: js/ui/feelstencil/toggle.js, icons.js, logo.js).
import type { SessionSkin } from '../skin/install.js';
/** The custom property the accent's tile colour rides on `<html>` as. */
export declare const TILE_VAR: string;
/** The custom property the ink on a tile rides on `<html>` as. */
export declare const ON_TILE_VAR: string;
/** The custom property that ink's shadow rides on `<html>` as. */
export declare const ON_TILE_SHADOW_VAR: string;
/** The skin's painters over `doc`, the light worn and shed with the skin, as lib/skin/install.js drives them. */
export declare const makeFeelStencilSkin: (doc: Document) => SessionSkin;
