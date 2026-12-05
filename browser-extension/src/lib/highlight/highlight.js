// The page highlight's injected call: content/pageKit/highlight.js does the work, loaded with the
// kit (HIGHLIGHT_FILES). `css` is lib/highlight/color.js highlightRules. Returns the count of
// elements outlined; closes over nothing.
import { kitFiles } from '../pageKit/inject.js';

export const HIGHLIGHT_FILES = kitFiles('highlight');

export const toggleStencilHighlight = (on, css = '') => {
  const kit = globalThis.__stencilPageKit;
  return kit && kit.toggleHighlight ? kit.toggleHighlight(on, css) : 0;
};
