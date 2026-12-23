// Whether fullscreen's edges bring the strip, the list and a chat in, from Visuals & settings.
export declare const FS_REVEAL_KEY: string;
/** True unless turned off in this tab, or in any while the tabs are synced. */
export declare const fsEdgeReveal: () => boolean;
/** `cb(on)` after each change; returns the unsubscribe. */
export declare const onFsEdgeReveal: (cb: (on: boolean) => void) => () => void;
/** Restates it to the watchers: another tab's choice was taken. */
export declare const announceFsEdgeReveal: () => void;
/** Stores and returns it; anything but `false` is on. */
export declare const setFsEdgeReveal: (v: unknown) => boolean;
