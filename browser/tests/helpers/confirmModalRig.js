// The confirm modal's page (js/ui/modal/confirmModal.js) on a stub document: the overlay holding its .app-modal box and
// its .settings-body, and every control the modal reaches by id. `rect` is the box's getBoundingClientRect.
import { createStubElement } from './dom.js';

export const CONFIRM_IDS = ['confirm-modal-close', 'confirm-modal-cancel', 'confirm-modal-confirm',
  'confirm-modal-title-text', 'confirm-modal-title-icon', 'confirm-modal-message',
  'confirm-modal-confirm-text', 'confirm-modal-cancel-text'];

export const registerConfirmModal = (doc, { rect = () => ({ left: 0, top: 0, width: 200, height: 100, bottom: 100 }) } = {}) => {
  const body = createStubElement('div');
  const box = createStubElement('div', { getBoundingClientRect: rect });
  const overlay = createStubElement('div', {
    querySelector: (sel) => (sel === '.settings-body' ? body : sel === '.app-modal' ? box : null),
  });
  doc.register('confirm-modal-overlay', overlay);
  for (const id of CONFIRM_IDS) doc.register(id, createStubElement('button', { id }));
  return { overlay, body, box };
};
