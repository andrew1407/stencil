// The feelstencil skin's icons: the dashboard's flat white pictograms. A dozen are redrawn solid (the shortcuts a cog,
// the picture a disc, the network a globe, a pin a pushpin…); every other one is the line-art on its
// 24 grid in a heavier stroke, so its hover hooks keep their origins. Flat currentColor throughout.
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { setIconSkin } from '../icons.js';

const circlePath = (cx, cy, r) => `M${cx - r} ${cy}a${r} ${r} 0 1 0 ${2 * r} 0a${r} ${r} 0 1 0 ${-2 * r} 0Z`;
const r2 = (v) => Math.round(v * 100) / 100;
// A cog of `teeth` square-cut teeth: each tooth spans 40% of its pitch at the tip and 60% at the root.
const cogPath = (cx, cy, rTip, rRoot, teeth) => {
  const at = (r, a) => `${r2(cx + r * Math.cos(a))} ${r2(cy + r * Math.sin(a))}`;
  const pitch = (2 * Math.PI) / teeth, pts = [];
  for (let k = 0; k < teeth; k++) {
    const a = k * pitch - Math.PI / 2;
    pts.push(at(rRoot, a - 0.3 * pitch), at(rTip, a - 0.2 * pitch), at(rTip, a + 0.2 * pitch), at(rRoot, a + 0.3 * pitch));
  }
  return `M${pts.join('L')}Z`;
};

const DOTS = `<path d="${circlePath(5, 12, 2.2)}${circlePath(12, 12, 2.2)}${circlePath(19, 12, 2.2)}"/>`;
const CUT = 'fill="none" style="stroke:var(--fl-cut, #2f8f14)" stroke-width="1.6" stroke-linecap="round"';

// Solid faces, filled even-odd so an inner shape cuts a hole.
export const FEELSTENCIL_SOLIDS = Object.freeze({
  gear: `<path d="${cogPath(12, 12, 10, 7.4, 8)}${circlePath(12, 12, 3.2)}"/>`,
  image: `<path d="${circlePath(12, 12, 9.5)}${circlePath(12, 12, 3.6)}"/><path d="${circlePath(12, 12, 1.6)}"/>`,
  dots: DOTS,
  more: DOTS,
  play: '<path d="M7 4.6v14.8a1 1 0 0 0 1.5.86l11.9-7.4a1 1 0 0 0 0-1.72L8.5 3.74A1 1 0 0 0 7 4.6Z"/>',
  pause: '<rect x="6" y="4" width="4" height="16"/><rect x="14" y="4" width="4" height="16"/>',
  stop: '<rect x="5" y="5" width="14" height="14"/>',
  folder: '<path d="M2.5 5h6.7l2 2.2h10.3V9h-19Z"/><path d="M2.5 10.3h19V20h-19Z"/>',
  globe: `<path d="${circlePath(12, 12, 9.4)}"/><g ${CUT}><ellipse cx="12" cy="12" rx="4" ry="9"/>`
    + '<path d="M12 2.8v18.4M3 12h18"/></g>',
  message: '<path d="M3 3.5h18v13H12l-5 4.3V16.5H3Z"/>',
  pin: '<path d="M15.6 2.4 21.6 8.4 19.9 9.4 16.6 12.7 17 17 15.4 18.6 11.6 14.8 5 21.4 3.4 21.4 3.4 19.4 9.6 12.6 5.6 8.6 7.2 7 11.4 7.4 14.6 4.1Z"/>',
  moon: '<path d="M20.2 14.6A8.6 8.6 0 1 1 9.4 3.8a7 7 0 0 0 10.8 10.8Z"/>',
  sun: `<path d="${circlePath(12, 12, 4.8)}"/><g fill="none" stroke="currentColor" stroke-width="2.4">`
    + '<path d="M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9 7 7M17 17l2.1 2.1M4.9 19.1 7 17M17 7l2.1-2.1"/></g>',
  trash: '<path d="M9 3h6l.7 1.6H20v2.1H4V4.6h4.3Z"/>'
    + '<path d="M5.4 8.4h13.2L17.4 21H6.6ZM9.2 11v7.4h1.5V11Zm4.1 0v7.4h1.5V11Z"/>',
  lock: '<path d="M8 11V8a4 4 0 0 1 8 0v3" fill="none" stroke="currentColor" stroke-width="2.4"/>'
    + '<path d="M4 10.5h16V21H4ZM12 13.4a1.4 1.4 0 0 0-.7 2.6V18h1.4v-2a1.4 1.4 0 0 0-.7-2.6Z"/>',
});

// `name`'s face; '' for a name the line-art does not have.
export const feelStencilIconArt = (name) => {
  const solid = FEELSTENCIL_SOLIDS[name];
  if (solid) return `<g class="fl-solid" fill="currentColor" fill-rule="evenodd">${solid}</g>`;
  if (!ICONS[name]) return '';
  return '<g class="fl-line" fill="none" stroke="currentColor" stroke-width="2.4" '
    + `stroke-linecap="square" stroke-linejoin="miter">${ICONS[name]}</g>`;
};

const TABLE = Object.freeze(Object.fromEntries(Object.keys(ICONS).map((name) => [name, () => feelStencilIconArt(name)])));

export const setFeelStencilIcons = (on) => setIconSkin(on ? TABLE : null, { grid: 24, crisp: false });
