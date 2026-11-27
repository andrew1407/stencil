// The Viewer / Editor choice a host makes for each guest (contract §6b), on an invite card and on a
// connected guest's row: a select whose tip says what each allows. Desktop twin: dialogs/pair/PairDialogAccess.cpp.
import { escapeHtml } from '../../base.js';
import { enhanceSelect } from '../../control/customSelect.js';

export const ACCESS_TIP = 'What this guest may do · Viewer: looks at and opens the shared projects · '
  + 'Editor: also edits lines, points, colours, the tint and the picture';

// `attr` marks whose choice it is (an invite card's, or one guest's by id).
export const accessSelect = (access, attr, name = '') => `<select class="modal-filter pair-access" ${attr} `
  + `data-title="${ACCESS_TIP}" aria-label="${escapeHtml(name ? `What ${name} may do` : 'What this guest may do')}">`
  + `<option value="view"${access === 'view' ? ' selected' : ''}>Viewer</option>`
  + `<option value="edit"${access === 'view' ? '' : ' selected'}>Editor</option></select>`;

export const enhanceAccess = (root) => { for (const s of root.querySelectorAll('select.pair-access')) enhanceSelect(s); };
