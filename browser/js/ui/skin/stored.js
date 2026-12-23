// The skin on when the app last closed, re-worn at boot over the stored motion and accent.
// Extension twin: lib/prefs/shellPrefs.js stencil_skin; desktop twin: fileStore::loadSkin.
import { SKINS as NAMES } from '../logo/stageRules.js';
import { lookItem, setLookItem } from '../../core/settings/tabLook.js';

export const SKIN_STORAGE_KEY = 'drawingApp_skin';

// The stored skin, or null (none, junk, or storage blocked).
export const storedSkin = () => {
  try {
    const name = lookItem(SKIN_STORAGE_KEY);
    return NAMES.has(name) ? name : null;
  } catch {
    return null;
  }
};

// `name` null forgets it.
export const storeSkin = (name) => {
  try {
    setLookItem(SKIN_STORAGE_KEY, NAMES.has(name) ? name : null);
  } catch { /* storage blocked: the skin stays for this session */ }
};
