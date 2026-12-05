// The on-page drop overlay's injected calls: content/pageKit/dropZones.js does the work, loaded
// with the kit (DROPZONE_FILES) while a row is dragged out of the panel. Each closes over nothing.
import { kitFiles } from '../pageKit/inject.js';

export const DROPZONE_FILES = kitFiles('dropZones');

export const mountDropZones = (accent = '#7c3aed', editor = false, mode = 'system') => {
  const kit = globalThis.__stencilPageKit;
  if (kit && kit.mountDropZones) kit.mountDropZones(accent, editor, mode);
};

// Injected on DROPZONES_DISARM; needs no kit.
export const unmountDropZones = () => {
  const host = document.getElementById('stencil-ext-dropzones');
  // Its own remove() unhooks the window listeners and the 12 s timer, not just the node.
  host?.dispatchEvent(new Event('stencil-teardown'));
  host?.remove();
  window.__stencilDropZones = false;
};
