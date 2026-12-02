// Where an extension page's retrowave lamps burn: its big tubes, and the dialogs that, open, keep every flicker to
// themselves. Handed to startLamps (lamps.js, a byte-equal copy). Browser twin: js/ui/retrowave/lampFrames.js.
// The big tubes: the header, the filter bar, the lists and every open dialog, menu, panel and card.
export const FRAME_SELECTOR = 'header, .filters, .list, .ed-list, .src-list, .dialog, .confirm-box, #section-peek, '
  + '.panel, .card, .accent-dd-menu, .action-menu, .chat-more-menu';
// While a dialog blocks the page only it is lit. A popover dialog blocks nothing.
export const OPEN_WINDOW_SELECTOR = '.dialog-back:not(.dialog-popover), .confirm-overlay:not([hidden])';
export const blockingWindows = (doc) => [...doc.querySelectorAll(OPEN_WINDOW_SELECTOR)];
export const LAMP_PAGE = Object.freeze({ frames: FRAME_SELECTOR, blocking: blockingWindows });
