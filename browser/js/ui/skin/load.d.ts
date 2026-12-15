// A session skin's module and stylesheets, fetched on its first wear (extension twin: lib/skin/install.js).
import type { SkinSession } from './session.js';

/** Each skin's stylesheets in cascade order, paths relative to index.html (config/skinSheets.json). */
export declare const SKIN_SHEETS: Readonly<Record<string, readonly string[]>>;
/** Every session skin's name, in index.html's sheet order. */
export declare const SKIN_NAMES: readonly string[];
/** Links the skin's sheets not linked yet after the app's own; resolves once each has loaded or failed. */
export declare const linkSkinSheets: (name: string, doc?: Document) => Promise<void>;
/** Switches the skin's linked sheets on or off: off while another skin, or none, is worn. */
export declare const enableSkinSheets: (name: string, on: boolean, doc?: Document) => void;
/** The session of a skin already fetched, or null. */
export declare const loadedSkin: (name: string) => SkinSession | null;
/** Every session fetched so far. */
export declare const loadedSkins: () => SkinSession[];
/** The skin's session once its module and sheets are in; null for an unknown name. */
export declare const loadSkin: (name: string, doc?: Document) => Promise<SkinSession | null>;
