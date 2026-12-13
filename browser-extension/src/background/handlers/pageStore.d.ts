// Shapes for background/handlers/pageStore.js — the worker end of every content script's
// storage access: reads of the content-visible keys, the page API's filter write, and the
// change push to the tabs.

/** The storage keys a content script may read or hear about, per area. */
export declare const CONTENT_KEYS: Readonly<{ local: readonly string[]; sync: readonly string[] }>;
/** The present values of the asked keys that are content-visible. */
export declare const readContentKeys: (keys: unknown) => Promise<Record<string, unknown>>;
/** The popup's filter shape from a page's write, or null for a non-object. */
export declare const cleanFilters: (raw: unknown) => Record<string, unknown> | null;
/** Keyed by MSG.STORE_READ (`{ keys }` → `{ ok, values }`) and MSG.PAGE_SET_FILTERS (`{ filters }`). */
export declare const pageStoreHandlers: Record<string, (msg: Record<string, unknown>, sender: unknown, sendResponse: (res: unknown) => void) => true | void>;
/** The content-visible part of a storage change, or null. */
export declare const contentChanges: (changes: Record<string, { newValue?: unknown; oldValue?: unknown }>, area: string) => Record<string, unknown> | null;
/** `changes` as one tab hears them: the pins and opened entries of that tab's own site. */
export declare const changesForTab: (changes: Record<string, { newValue?: unknown }>, tabUrl: string | undefined) => Record<string, unknown>;
/** Pushes each content-visible change to every tab as MSG.STORE_CHANGED. */
export declare const watchPageStore: () => void;
/** Restricts storage.local and storage.sync to trusted contexts where Chrome supports it. */
export declare const lockContentAreas: () => Promise<void>;
