// A session skin's switch over the pre-paint window.StencilSkin (lib/prefs/shellPrefs.js): the skin
// <html data-skin> carries, and one skin flipped. Browser twin: js/ui/logo/stageTrigger.js SKIN.
import { SKINS } from '../logo/stageRules.js';
import { SESSION_SKINS } from './registry.js';

// The skin stamped on the page, or null.
export const skinOn = (doc = globalThis.document) => {
  const name = doc?.documentElement?.getAttribute?.('data-skin');
  return SKINS.has(name) ? name : null;
};

// True for a skin this page has a switch for.
export const hasSkinSwitch = (name) => Object.hasOwn(SESSION_SKINS, name);

// A skin's `get`/`set` pair on the facade: webcore is the facade's own, the others its member of their name.
const switchOf = (name, win) => (name === 'webcore' ? win.StencilSkin : win.StencilSkin?.[name]);

// Flips `name` and answers the state it is left in; false without the facade.
export const toggleSkin = (name, win = globalThis) => {
  const sw = hasSkinSwitch(name) ? switchOf(name, win) : null;
  return sw ? !!sw.set(!sw.get()) : false;
};
