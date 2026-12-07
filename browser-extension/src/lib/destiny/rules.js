// The destiny skin's pure rules: every glyph a silver emblem of blades, diamonds and crescents (runes/, destiny.json
// `icons`) and the orb mark and favicon in the accent (`logo`). destiny.json is a byte copy of common/config/
// (tests/dataParity.test.js), runes/ the browser's (tests/portParity.test.js). Browser twins: js/ui/destiny/icons.js
// and logo.js (tests/portParityFunctions.test.js).
import DESTINY_DATA from './destiny.json' with { type: 'json' };
import { pathOf, linesOf } from './runes/shapes.js';
import { EDITING_RUNES } from './runes/editing.js';
import { DOCUMENT_RUNES } from './runes/documents.js';
import { CHROME_RUNES } from './runes/panel.js';

export const DESTINY = DESTINY_DATA;
export const DESTINY_LOGO = DESTINY.logo;
export const OFF_TOAST = DESTINY.strings.off;

const LOOK = DESTINY.icons;
export const DESTINY_RUNES = Object.freeze({ ...EDITING_RUNES, ...DOCUMENT_RUNES, ...CHROME_RUNES });

const sheen = (id) => `<defs><linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="0" y1="2" x2="0" y2="22">` +
  LOOK.sheen.map(([at, hex], i) => `<stop offset="${at}" style="stop-color:var(--ds-g${i + 1}, ${hex})"/>`).join('') +
  '</linearGradient></defs>';

const INK = `style="fill:var(--ds-rune-ink, ${LOOK.ink})"`;
const paintPart = (part, fill) => {
  const solid = part.s?.length ? pathOf(part.s) : '';
  return `<g${part.cls ? ` class="${part.cls}"` : ''}>` +
    (solid ? `<path d="${solid}" style="fill:var(--ds-rune-ink, ${LOOK.ink});stroke:var(--ds-rune-ink, ${LOOK.ink})" ` +
      `stroke-width="${LOOK.rim}" stroke-linejoin="miter" stroke-miterlimit="3"/><path d="${solid}" fill="${fill}"/>` : '') +
    (part.i?.length ? `<path d="${pathOf(part.i)}" ${INK}/>` : '') +
    (part.k?.length ? `<path d="${linesOf(part.k)}" fill="none" style="stroke:var(--ds-rune-ink, ${LOOK.ink})" ` +
      `stroke-width="${part.kw ?? LOOK.cut}" stroke-linecap="round"/>` : '') + '</g>';
};

let minted = 0;
// `name`'s emblem with a sheen of its own; '' for a name the table does not have.
export const destinyIconArt = (name) => {
  const parts = DESTINY_RUNES[name];
  if (!parts) return '';
  const id = `ds${(minted += 1)}`;
  // Each hook's parts in a group of their own: the hover CSS counts them with :nth-of-type, as the line-art's.
  const hooks = new Map();
  for (const p of parts) hooks.set(p.cls ?? '', [...(hooks.get(p.cls ?? '') ?? []), p]);
  const groups = [...hooks.values()].map((ps) => `<g>${ps.map((p) => paintPart(p, `url(#${id})`)).join('')}</g>`);
  return `${sheen(id)}<g class="ds-rune">${groups.join('')}</g>`;
};

export const hasDestinyIcon = (name) => Object.hasOwn(DESTINY_RUNES, name);

export const destinyLogoArt = (art, accent) => art.replaceAll('%1', accent || '#be123c');

export const destinyFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${destinyLogoArt(DESTINY_LOGO.inner, hex)}</svg>`;
