// Each tab's own look over the browser-wide one, and the switch that lets the tabs follow each other.
export declare const LOOK_SYNC_KEY: string;
export declare const TAB_LOOK_KEY: string;
export declare const SHARED_LOOK_KEY: string;
/** The localStorage keys a tab keeps its own copy of. */
export declare const LOOK_KEYS: readonly string[];
/** The app fields new lines and highlights are drawn by. */
export declare const DRAWING_LOOK: readonly string[];
/** False until turned on in any tab of this browser. */
export declare const lookSynced: () => boolean;
/** At boot: takes the browser-wide look as this tab's own, unless it holds one already. */
export declare const pinLook: () => void;
export declare const lookItem: (key: string) => string | null;
export declare const setLookItem: (key: string, value: string | null) => void;
/** Takes the browser-wide value; false when nothing moved. */
export declare const adoptLookItem: (key: string) => boolean;
export declare const sharedLook: () => Record<string, unknown>;
/** Does nothing unless the tabs are synced, as shareDrawing. */
export declare const shareLook: (patch: Record<string, unknown>) => void;
export declare const shareDrawing: (app: object, ...fields: string[]) => void;
/** `cb(on)` after the switch moved in any tab, or another tab's look was worn; returns the unsubscribe. */
export declare const onLookSync: (cb: (on: boolean) => void) => () => void;
export declare const announceLookSync: () => void;
export declare const storeLookSync: (on: boolean, shared?: Record<string, unknown>) => void;
