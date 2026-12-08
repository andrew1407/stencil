/** True while the document holds the OS fullscreen. */
export declare const isScreenFull: () => boolean;
/** Requests OS fullscreen on the document; false when the page may not. */
export declare const enterScreen: () => Promise<boolean>;
/** The browser's reason the last enterScreen() was refused; '' when it was not. */
export declare const screenRefusal: () => string;
/** Leaves OS fullscreen (a no-op when not in it) and hands Escape back to the browser. */
export declare const exitScreen: () => Promise<void>;
/** Calls `cb(isFull)` on every `fullscreenchange`; returns the unsubscribe. */
export declare const onScreenChange: (cb: (isFull: boolean) => void) => () => void;
/** The screen ending without us leaves through `leave`; after a tab switch, `onReturn(capture())` runs once the tab shows. Returns the unsubscribe. */
export declare const onScreenExit: <T>(hooks: { isOurs: () => boolean; capture: () => T; leave: () => void; onReturn: (held: T) => void }) => () => void;
