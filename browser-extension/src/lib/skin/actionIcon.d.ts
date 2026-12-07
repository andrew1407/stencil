// The toolbar icon under a session skin, rasterized on a page and stored for the service worker.
/** The chrome.storage.local key holding the skin's toolbar PNGs, keyed by size. */
export declare const SKIN_ICON_KEY: string;
/** The toolbar sizes the mark is rasterized at. */
export declare const SKIN_ICON_SIZES: readonly number[];
/** `svg` as one PNG data URL per toolbar size. */
export declare const rasterizeIcon: (doc: Document, svg: string) => Promise<Record<number, string>>;
/** Stores the skin's mark for the toolbar, or with no `svg` removes it; never throws. */
export declare const syncSkinActionIcon: (doc: Document, svg: string | null) => Promise<void>;
