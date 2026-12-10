// Every session skin this extension wears, by name: the favicon it draws in a hex and the notice its off shows. A skin
// joins here, in lib/skin/install.js MAKERS (its painters) and in the pre-paint LOOK of lib/prefs/shellPrefs.js, a
// classic script that imports nothing. Browser twin: js/ui/logo/stageTrigger.js SKIN_SESSIONS.
import { pixelIconSvg } from '../webcore/icons.js';
import { AQUA, aquaFavicon } from '../aqua/rules.js';
import { OFF_TOAST as RETROWAVE_OFF, retrowaveFavicon } from '../retrowave/rules.js';
import { OFF_TOAST as VICE_OFF, viceFavicon } from '../vice/rules.js';
import { OFF_TOAST as DESTINY_OFF, destinyFavicon } from '../destiny/rules.js';
import { OFF_TOAST as CREED_OFF, creedFavicon } from '../creed/rules.js';
import { OFF_TOAST as PLAYSTENCIL_OFF, playStencilFavicon } from '../playstencil/rules.js';
import { OFF_TOAST as FEELSTENCIL_OFF, feelStencilFavicon } from '../feelstencil/rules.js';

// `favicon(hex, dark)`: the mark as an SVG document; `dark` is the page's face, which only a pixel mark reads.
export const SESSION_SKINS = Object.freeze({
  // browser config/webcore.json strings.off, pinned by tests/options/secrets/secrets.test.js.
  webcore: { favicon: (hex, dark) => pixelIconSvg('logo', { accent: hex, dark }, 16), offToast: 'Webcore off — your own look is back' },
  aqua: { favicon: (hex) => aquaFavicon(hex), offToast: AQUA.strings.off },
  retrowave: { favicon: (hex) => retrowaveFavicon(hex), offToast: RETROWAVE_OFF },
  vice: { favicon: (hex) => viceFavicon(hex), offToast: VICE_OFF },
  destiny: { favicon: (hex) => destinyFavicon(hex), offToast: DESTINY_OFF },
  creed: { favicon: (hex) => creedFavicon(hex), offToast: CREED_OFF },
  playstencil: { favicon: (hex) => playStencilFavicon(hex), offToast: PLAYSTENCIL_OFF },
  feelstencil: { favicon: (hex) => feelStencilFavicon(hex), offToast: FEELSTENCIL_OFF },
});
