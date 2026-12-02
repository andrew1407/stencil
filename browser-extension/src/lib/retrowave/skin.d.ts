// The retrowave skin's live half (browser twins: js/ui/retrowave/toggle.js, icons.js, logo.js).
import type { SessionSkin } from '../skin/install.js';
/** True while `<html data-skin="retrowave">` is stamped. */
export declare const isRetrowaveOn: (doc?: Document) => boolean;
/** The glyphs `selector` names at or under `root` as neon tubes, the mark in `accent` (on), or as they were (off). */
export declare const swapRetrowaveIcons: (root: ParentNode | null | undefined, on: boolean, accent?: string | null, selector?: string) => void;
/** The skin's painters over `doc`, the lamps started on enter and stopped on leave, as lib/skin/install.js drives them. */
export declare const makeRetrowaveSkin: (doc: Document) => SessionSkin;
