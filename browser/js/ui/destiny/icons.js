// The destiny skin's icons: every glyph redrawn as a silver emblem of blades, diamonds and crescents (runes/) — each
// part a heavy dark outline under a silver sheen (config/destiny.json `icons`, stops overridable per tile through
// --ds-g1..3), dark cuts over it — on the line-art's 24 grid, so its hover hooks keep their origins.
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { setIconSkin } from '../icons.js';
import { DESTINY } from './rules.js';
import { pathOf, linesOf } from './runes/shapes.js';
import { EDITING_RUNES } from './runes/editing.js';
import { DOCUMENT_RUNES } from './runes/documents.js';
import { CHROME_RUNES } from './runes/chrome.js';

const LOOK = DESTINY.icons;
export const DESTINY_RUNES = Object.freeze({ ...EDITING_RUNES, ...DOCUMENT_RUNES, ...CHROME_RUNES });
export const DESTINY_RUNE_NAMES = Object.freeze([...Object.keys(ICONS), 'draw-mode-line', 'draw-mode-rect']);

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

const TABLE = Object.freeze(Object.fromEntries(Object.keys(DESTINY_RUNES).map((name) => [name, () => destinyIconArt(name)])));

export const setDestinyIcons = (on) => setIconSkin(on ? TABLE : null, { grid: 24, crisp: false });
