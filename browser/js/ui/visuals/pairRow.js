// The Pairing row: whether a new guest joins as a Viewer or an Editor (contracts/pair §6b), the start every
// invite card, tab invite and joiner takes until the host changes it. Desktop twin: SettingsDialogMotionRows.cpp.
import { enhanceSelect } from '../control/customSelect.js';
import { newGuestAccess, setNewGuestAccess } from '../../core/settings/pairAccess.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

// `root`: the Visuals window, which holds the row.
export const wirePairRow = (root) => {
  const select = root.querySelector('#vs-pair-access');
  enhanceSelect(select);
  const sync = () => { select.value = newGuestAccess(); };
  select.addEventListener('change', () => { setNewGuestAccess(select.value); });
  return { populate: sync, isDefault: () => newGuestAccess() === PAIR.access.default, reset: () => setNewGuestAccess(PAIR.access.default) };
};
