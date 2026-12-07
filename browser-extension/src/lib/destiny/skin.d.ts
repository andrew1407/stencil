// The destiny skin's live half (browser twins: js/ui/destiny/toggle.js, icons.js, logo.js).
import type { SessionSkin } from '../skin/install.js';
/** True while `<html data-skin="destiny">` is stamped. */
export declare const isDestinyOn: (doc?: Document) => boolean;
/** The glyphs `selector` names at or under `root` as silver emblems, the mark in `accent` (on), or as they were (off). */
export declare const swapDestinyIcons: (root: ParentNode | null | undefined, on: boolean, accent?: string | null, selector?: string) => void;
/** The skin's painters over `doc`, as lib/skin/install.js drives them. */
export declare const makeDestinySkin: (doc: Document) => SessionSkin;
