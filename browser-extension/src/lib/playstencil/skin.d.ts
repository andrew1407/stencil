// The playstencil skin's live half (browser twins: js/ui/playstencil/toggle.js, icons.js, logo.js).
import type { SessionSkin } from '../skin/install.js';
/** The custom property the accent's ground rides on `<html>` as. */
export declare const GROUND_VAR: string;
/** The attribute `<html>` carries while the ground is pale (White, a near-white). */
export declare const PALE_ATTR: string;
/** The skin's painters over `doc`, the sky worn and shed with the skin, as lib/skin/install.js drives them. */
export declare const makePlayStencilSkin: (doc: Document) => SessionSkin;
