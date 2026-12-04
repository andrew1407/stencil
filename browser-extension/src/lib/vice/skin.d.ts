// The vice skin's live half (browser twins: js/ui/vice/toggle.js, icons.js, logo.js).
import type { SessionSkin } from '../skin/install.js';
/** True while `<html data-skin="vice">` is stamped. */
export declare const isViceOn: (doc?: Document) => boolean;
/** The glyphs `selector` names at or under `root` as weapon cards, the mark in `accent` (on), or as they were (off). */
export declare const swapViceIcons: (root: ParentNode | null | undefined, on: boolean, accent?: string | null, selector?: string) => void;
/** The skin's painters over `doc`, as lib/skin/install.js drives them. */
export declare const makeViceSkin: (doc: Document) => SessionSkin;
