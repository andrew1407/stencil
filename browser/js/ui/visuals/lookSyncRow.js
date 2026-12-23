// The Sync visuals row: whether every tab of this browser wears one look, or each its own. It says where a look goes and
// is no look itself, so Reset All leaves it. Desktop twin: dialogs/settings/SettingsDialogMotionRows.cpp.
import { lookSynced } from '../../core/settings/tabLook.js';
import { setLookSync } from '../bindings/lookFollow.js';

// `root`: the Visuals window, which holds the row.
export const wireLookSyncRow = (root, app) => {
  const box = root.querySelector('#vs-sync-look');
  const sync = () => { if (box) box.checked = lookSynced(); };
  box?.addEventListener('change', () => setLookSync(app, box.checked));
  return { populate: sync, isDefault: () => true, reset: () => {} };
};
