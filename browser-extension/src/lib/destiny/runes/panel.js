// The destiny emblems of the extension's own glyphs (lib/icons.js has them, the browser does not): the side
// panel a framed window with its docked pane ruled off at the right, three diamonds down the pane, beside the
// browser's window and talk emblems (chrome.js, a byte copy). Extension only.
import { bar, diamond, frame } from './shapes.js';
import { CHROME_RUNES as BROWSER_CHROME_RUNES } from './chrome.js';

const part = (s, more = {}) => ({ s, ...more });
const all = (...lists) => lists.flat();

export const PANEL_RUNES = Object.freeze({
  sidebar: [
    part(frame(2.5, 2.5, 19, 19, 2.1, 2.5)),
    part(all(bar([15, 3.5], [15, 20.5], 2.2), ...[8, 12, 16].map((y) => diamond(17.75, y, 1.1)))),
  ],
});

export const CHROME_RUNES = Object.freeze({ ...BROWSER_CHROME_RUNES, ...PANEL_RUNES });
