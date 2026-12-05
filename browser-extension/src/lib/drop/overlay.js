// The quick-crop / editor modal's injected call: content/pageKit/modal.js does the work, loaded
// with the kit and its stylesheet (MODAL_FILES) into the page's ISOLATED world. Closes over nothing.
import { kitFiles } from '../pageKit/inject.js';

export const MODAL_FILES = kitFiles('modalStyle', 'modal');

export const mountStencilModal = (url, title, readyTimeoutMs, theme) => {
  const kit = globalThis.__stencilPageKit;
  if (!kit || !kit.mountModal) throw new Error('the page kit is not loaded');
  kit.mountModal(url, title, readyTimeoutMs, theme);
};
