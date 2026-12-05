// The sync-to-server toggle: whether a fetched server project's edits push live, kept in
// localStorage beside the saved servers, every access guarded.

/** Defaults ON: edits to a fetched server project push live; OFF = edit-in-memory only. */
export declare const getSyncToServer: () => boolean;
export declare const setSyncToServer: (on: boolean) => void;
