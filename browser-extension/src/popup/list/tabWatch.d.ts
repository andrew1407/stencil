// Shapes for popup/list/tabWatch.js — the side panel's rescan triggers, scoped to its window.

/** `ownWindowId` defaults to the panel's own window; an unknown window hears every tab. */
export declare function watchOwnWindowTabs(rescan: () => unknown, ownWindowId?: Promise<number | null> | number | null): void;
