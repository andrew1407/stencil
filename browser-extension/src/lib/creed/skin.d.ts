// The creed skin's live half (browser twins: js/ui/creed/toggle.js, logo.js).
import type { SessionSkin } from '../skin/install.js';
/** True while `<html data-skin="creed">` is stamped. */
export declare const isCreedOn: (doc?: Document) => boolean;
/** The marks at or under `root` as the gold crest in `accent` (on), or as they were (off). */
export declare const swapCreedLogo: (root: ParentNode | null | undefined, on: boolean, accent?: string | null) => void;
/** The skin's painters over `doc`, the sky worn and shed with the skin, as lib/skin/install.js drives them. */
export declare const makeCreedSkin: (doc: Document) => SessionSkin;
