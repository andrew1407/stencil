// The one sender gate in front of every worker-bound `MSG`: who may send each type. 'extension'
// is this extension's own pages; 'editor' adds the configured editor origin, judged per call by
// `privileged` (editorRelay.js); 'page' is any content script. A type not listed is refused.
import { MSG } from '../lib/messages.js';
import { fromExtensionPage } from './editorRelay.js';

export const SENDER_CLASS = Object.freeze({
  [MSG.WAKE]: 'page', [MSG.CTX]: 'page', [MSG.REGISTRY]: 'page', [MSG.OPEN_TAB]: 'page',
  [MSG.PAGE_DROP]: 'page', [MSG.PAGE_OPEN]: 'page', [MSG.PAGE_CROP]: 'page', [MSG.PAGE_PIN]: 'page',
  [MSG.PAGE_DISABLE]: 'page', [MSG.PAGE_SET_FILTERS]: 'page', [MSG.STORE_READ]: 'page',
  [MSG.EDITOR_LIST]: 'editor', [MSG.EDITOR_STATE]: 'editor', [MSG.EDITOR_IMPORT]: 'editor',
  [MSG.EDITOR_SWITCH_PROJECT]: 'editor', [MSG.EDITOR_FOCUS_TAB]: 'editor', [MSG.SOURCE_TABS]: 'editor',
  [MSG.SCAN_TAB]: 'editor',
  [MSG.OPEN_OPTIONS]: 'extension', [MSG.DROPZONES_ARM]: 'extension', [MSG.DROPZONES_DISARM]: 'extension',
  [MSG.STORE_WRITE]: 'extension',
});

export const senderAdmitted = (type, sender) => {
  const cls = Object.hasOwn(SENDER_CLASS, type) ? SENDER_CLASS[type] : '';
  if (!cls) return false;
  return cls !== 'extension' || fromExtensionPage(sender);
};
