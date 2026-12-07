// The playstencil skin's icons: the console menu's bold white glyphs. A dozen are redrawn solid (the shortcuts a cog, the
// picture a camera, the network a globe, chat a speech bubble…); every other one is the line-art on its 24 grid in a
// heavier white stroke, so its hover hooks keep their origins. Each is lit top to foot by a gradient in currentColor.
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { setIconSkin } from '../icons.js';

const CUT = 'style="stroke:var(--ps-cut, #2f6fc4)" stroke-width="1.3" fill="none" stroke-linecap="round"';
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

const DOTS = `<path d="${circlePath(5, 12, 2.3)}${circlePath(12, 12, 2.3)}${circlePath(19, 12, 2.3)}"/>`;

// Solid faces, filled even-odd so an inner shape cuts a hole; `%g` is the face's gradient.
export const PLAYSTENCIL_SOLIDS = Object.freeze({
  gear: `<path d="${cogPath(12, 12, 10, 7.4, 8)}${circlePath(12, 12, 3.2)}"/>`,
  image: `<path d="M3 8.5a2 2 0 0 1 2-2h2.6l1.5-2.2h5.8l1.5 2.2H19a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2Z${circlePath(12, 13, 4.2)}M17.2 8.6h1.8V10h-1.8Z"/>`
    + `<path d="${circlePath(12, 13, 2.5)}"/>`,
  dots: DOTS,
  more: DOTS,
  play: '<path d="M7 4.6v14.8a1 1 0 0 0 1.5.86l11.9-7.4a1 1 0 0 0 0-1.72L8.5 3.74A1 1 0 0 0 7 4.6Z"/>',
  pause: '<rect x="6" y="4" width="4" height="16" rx="1"/><rect x="14" y="4" width="4" height="16" rx="1"/>',
  stop: '<rect x="5" y="5" width="14" height="14" rx="2.2"/>',
  folder: '<path d="M2.5 6.5A1.5 1.5 0 0 1 4 5h5.2l2 2.2H20a1.5 1.5 0 0 1 1.5 1.5V9h-19Z"/>'
    + '<path d="M2.5 10.3h19v8.2A1.5 1.5 0 0 1 20 20H4a1.5 1.5 0 0 1-1.5-1.5Z"/>',
  globe: `<path d="${circlePath(12, 12, 9.2)}"/><g ${CUT}><ellipse cx="12" cy="12" rx="4" ry="9"/>`
    + '<path d="M12 2.8v18.4M3 12h18M4.6 7.4h14.8M4.6 16.6h14.8"/></g>',
  message: '<path d="M4 3.5h16a2 2 0 0 1 2 2v9.5a2 2 0 0 1-2 2h-8.2L7 20.8V17H4a2 2 0 0 1-2-2V5.5a2 2 0 0 1 2-2Z"/>',
  moon: '<path d="M20.2 14.6A8.6 8.6 0 1 1 9.4 3.8a7 7 0 0 0 10.8 10.8Z"/>',
  sun: `<path d="${circlePath(12, 12, 4.6)}"/><g style="stroke:url(#%g)" stroke-width="2.2" stroke-linecap="round">`
    + '<path d="M12 2.5v2.4M12 19.1v2.4M2.5 12h2.4M19.1 12h2.4M5.3 5.3l1.7 1.7M17 17l1.7 1.7M5.3 18.7 7 17M17 7l1.7-1.7"/></g>',
  trash: '<path d="M9 3h6l.7 1.6H20v2.1H4V4.6h4.3Z"/>'
    + '<path d="M5.4 8.4h13.2l-1.1 11.3A1.5 1.5 0 0 1 16 21H8a1.5 1.5 0 0 1-1.5-1.3ZM9.2 11v7.4h1.5V11Zm4.1 0v7.4h1.5V11Z"/>',
  lock: '<path d="M8 11V8a4 4 0 0 1 8 0v3" fill="none" style="stroke:url(#%g)" stroke-width="2.3"/>'
    + '<path d="M5 10.5h14a1 1 0 0 1 1 1V20a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1v-8.5a1 1 0 0 1 1-1ZM12 13.4a1.4 1.4 0 0 0-.7 2.6V18h1.4v-2a1.4 1.4 0 0 0-.7-2.6Z"/>',
});

// White at the head, a touch sunk at the foot: currentColor both ways, so a dim or disabled glyph dims whole.
const light = (id) => `<defs><linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="0" y1="2" x2="0" y2="22">`
  + '<stop offset="0" style="stop-color:currentColor"/>'
  + '<stop offset="1" style="stop-color:color-mix(in oklab, currentColor 72%, var(--ps-glyph-foot, #9cc0ef))"/>'
  + '</linearGradient></defs>';

let minted = 0;
// `name`'s face with a gradient of its own; '' for a name the line-art does not have.
export const playStencilIconArt = (name) => {
  const solid = PLAYSTENCIL_SOLIDS[name];
  if (!solid && !ICONS[name]) return '';
  const id = `ps${(minted += 1)}`;
  if (solid) return `${light(id)}<g class="ps-solid" style="fill:url(#${id})" fill-rule="evenodd">${solid.replaceAll('%g', id)}</g>`;
  return `${light(id)}<g class="ps-line" fill="none" style="stroke:url(#${id})" stroke-width="2.3" `
    + `stroke-linecap="round" stroke-linejoin="round">${ICONS[name]}</g>`;
};

const TABLE = Object.freeze(Object.fromEntries(Object.keys(ICONS).map((name) => [name, () => playStencilIconArt(name)])));

export const setPlayStencilIcons = (on) => setIconSkin(on ? TABLE : null, { grid: 24, crisp: false });
