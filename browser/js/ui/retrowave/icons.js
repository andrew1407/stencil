// The retrowave skin's icons: every line-art glyph of config/icons.json redrawn as a neon tube in one style — a faint
// halo, the tube and a hot core (config/retrowave.json `icons`) — all in the glyph's own colour, so whatever neon a
// control is lit in its glyph wears too. Installed into ui/icons.js, so every glyph assembled afterwards wears it.
import ICONS from '../../../../common/config/icons.json' with { type: 'json' };
import { setIconSkin } from '../icons.js';
import { RETROWAVE } from './rules.js';
import { round2 } from '../skin/rules.js';

const LOOK = RETROWAVE.icons;
// The draw-mode toggle's two faces on the same 24 grid (svgArt.json drawMode, scaled 1.5×).
const DRAW_MODE = Object.freeze({
  'draw-mode-line': '<line x1="4.5" y1="19.5" x2="19.5" y2="4.5"/><circle cx="4.5" cy="19.5" r="2.4"/><circle cx="19.5" cy="4.5" r="2.4"/>',
  'draw-mode-rect': '<rect x="4.5" y="4.5" width="15" height="15" rx="1.5"/><circle cx="4.5" cy="19.5" r="2.4"/><circle cx="19.5" cy="4.5" r="2.4"/>',
});
const SHAPES = Object.freeze({ ...ICONS, ...DRAW_MODE });

// A path's own stroke-width (the mic's, of the line-art's 2) scaled to the layer, or it would override the layer's width.
const OWN_WIDTH = /stroke-width="([\d.]+)"/g;
// A solid shape (the "more" dots) is a tube too: filled and unstroked, every layer drew it the same speck (user report).
const layer = (shape, width) => shape.replace(/ fill="currentColor" stroke="none"/g, '')
  .replace(OWN_WIDTH, (_, w) => `stroke-width="${round2((w / 2) * width)}"`);

// `name`'s glyph as a neon tube; '' for a name the line-art does not have.
export const retrowaveIconArt = (name) => {
  const shape = SHAPES[name];
  if (!shape) return '';
  const [haloW, haloA] = LOOK.halo, [coreW, coreA] = LOOK.core;
  return '<g class="rw-neon" fill="none" stroke-linecap="round" stroke-linejoin="round">' +
    `<g stroke="currentColor" stroke-width="${haloW}" opacity="${haloA}">${layer(shape, haloW)}</g>` +
    `<g stroke="currentColor" stroke-width="${LOOK.tube}">${layer(shape, LOOK.tube)}</g>` +
    `<g style="stroke:var(--rw-core, #ffffff)" stroke-width="${coreW}" opacity="${coreA}">${layer(shape, coreW)}</g></g>`;
};

const TABLE = Object.freeze(Object.fromEntries(Object.keys(SHAPES).map((name) => [name, () => retrowaveIconArt(name)])));

export const setRetrowaveIcons = (on) => setIconSkin(on ? TABLE : null, { grid: 24, crisp: false });
