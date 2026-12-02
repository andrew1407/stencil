// The retrowave skin's pure rules: every line-art glyph of lib/icons.js as a neon tube (retrowave.json `icons`) and
// the night mark and favicon in the accent (`logo`). retrowave.json is a byte copy of common/config/ (tests/dataParity
// .test.js). Browser twins: js/ui/retrowave/icons.js and logo.js (tests/portParityFunctions.test.js).
import RETROWAVE_DATA from './retrowave.json' with { type: 'json' };
import { ICONS } from '../icons.js';

export const RETROWAVE = RETROWAVE_DATA;
export const RETROWAVE_LOGO = RETROWAVE.logo;
export const OFF_TOAST = RETROWAVE.strings.off;

const LOOK = RETROWAVE.icons;
const SHAPES = ICONS;
const round2 = (v) => Math.round(v * 100) / 100;

// A path's own stroke-width (the mic's, of the line-art's 2) scaled to the layer, or it would override the layer's width.
const OWN_WIDTH = /stroke-width="([\d.]+)"/g;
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

export const hasRetrowaveIcon = (name) => Object.hasOwn(SHAPES, name);

export const retrowaveLogoArt = (art, accent) => art.replaceAll('%1', accent || '#7c3aed');

export const retrowaveFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${retrowaveLogoArt(RETROWAVE_LOGO.inner, hex)}</svg>`;
