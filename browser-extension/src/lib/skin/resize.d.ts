// A skin canvas's window-resize watch, called as the browser's js/utils/frameSync.js onWindowResize.
/** `fn` on every resize of the window, at most once a frame; returns the unsubscribe. */
export declare const onWindowResize: (fn: () => void) => () => void;
