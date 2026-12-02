// Where the app's retrowave lamps burn: its big tubes, and the windows that, open, keep every flicker to themselves.
// Handed to startLamps (lamps.js, byte-equal in the extension). Extension twin: lib/retrowave/lampFrames.js.
// The big tubes: the canvas, the toolbar, the panels and every open window, menu and chat.
export const FRAME_SELECTOR = '.canvas-viewport, .controls-wrapper, .coordinates-panel, .app-modal, #settings-modal, '
  + '.exp-modal, .script-modal, #chat-panel, #ctx-menu, .project-menu, .chat-row-menu';
// While windows block the app (one at a time, its backdrop blurring the page) only they are lit, never the blurred
// app behind them. The console never blurs it.
export const OPEN_WINDOW_SELECTOR = '.app-modal-overlay.modal-open:not(#console-overlay)';
const BACKDROP_ATTR = 'data-modal-backdrop';
export const blockingWindows = (doc) =>
  (doc.documentElement.hasAttribute?.(BACKDROP_ATTR) ? [...doc.querySelectorAll(OPEN_WINDOW_SELECTOR)] : []);
export const LAMP_PAGE = Object.freeze({ frames: FRAME_SELECTOR, blocking: blockingWindows });
