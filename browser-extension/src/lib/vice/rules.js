// The vice skin's pure rules: every glyph a map-legend weapon card (iconsVice.json) and the script mark and favicon in
// the accent (vice.json `logo`). Both JSON files are byte copies of common/config/ (tests/dataParity.test.js). Browser
// twins: js/ui/vice/icons.js and logo.js (tests/portParityFunctions.test.js).
import VICE_DATA from './vice.json' with { type: 'json' };
import ART from './iconsVice.json' with { type: 'json' };

export const VICE = VICE_DATA;
export const VICE_LOGO = VICE.logo;
export const OFF_TOAST = VICE.strings.off;

const [INK, RIM] = ART.outline;
const [SHINE, SHINE_W, SHINE_A] = ART.shine;
const ROUND = 'stroke-linecap="round" stroke-linejoin="round"';

const sheen = (id) => `<defs><linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="0" y1="3" x2="0" y2="29">` +
  ART.sheen.map(([at, hex], i) => `<stop offset="${at}" style="stop-color:var(--vc-g${i + 1}, ${hex})"/>`).join('') +
  '</linearGradient></defs>';

const fillRule = (p) => (p.fr ? ' fill-rule="evenodd"' : '');
// A part's outlines (its solids, flat pieces and tubes, each widened by the rim), then its bodies over them.
const outlines = (p) =>
  (p.s ? `<g fill="${INK}" stroke="${INK}" stroke-width="${RIM}"${fillRule(p)}>${p.s}</g>` : '') +
  (p.c || []).map(([shape]) => `<g fill="${INK}" stroke="${INK}" stroke-width="${RIM}">${shape}</g>`).join('') +
  (p.t ? `<g fill="none" stroke="${INK}" stroke-width="${(p.w || 4) + RIM}">${p.t}</g>` : '');

// A tube's shine is the tube itself, thin and nudged up-left, so it stays on the tube's lit side.
const tubeShine = (p) => (p.t && !p.ns && (p.w || 4) >= 3.4
  ? `<g fill="none" stroke="${SHINE}" stroke-width="${round2(SHINE_W * (p.w || 4) / 4)}" opacity="${SHINE_A}" ` +
    `transform="translate(-0.5 -1)">${p.t}</g>` : '');
const round2 = (v) => Math.round(v * 100) / 100;

const bodies = (p, fill) =>
  (p.s ? `<g fill="${fill}"${fillRule(p)}>${p.s}</g>` : '') +
  (p.c || []).map(([shape, hex]) => `<g fill="${hex}">${shape}</g>`).join('') +
  (p.t ? `<g fill="none" stroke="${fill}" stroke-width="${p.w || 4}">${p.t}</g>` : '') + tubeShine(p) +
  (p.k ? `<g fill="none" stroke="${INK}" stroke-width="${p.kw || 1.6}">${p.k}</g>` : '') +
  (p.kf ? `<g fill="${INK}">${p.kf}</g>` : '') +
  (p.g || []).map(([d, hex, w, cls]) => `<g${cls ? ` class="${cls}"` : ''} fill="none" stroke="${hex}" stroke-width="${w}">${d}</g>`).join('') +
  (p.h ? `<g fill="none" stroke="${SHINE}" stroke-width="${SHINE_W}" opacity="${SHINE_A}">${p.h.join('')}</g>` : '');

let minted = 0;
// `name`'s glyph with a sheen of its own; '' for a name the table does not have.
export const viceIconArt = (name) => {
  const parts = ART.icons[name];
  if (!parts) return '';
  const id = `vc${(minted += 1)}`, fill = `url(#${id})`;
  return `${sheen(id)}<g class="vc-card" ${ROUND}>` +
    parts.map((p) => `<g${p.cls ? ` class="${p.cls}"` : ''}>${outlines(p)}${bodies(p, fill)}</g>`).join('') + '</g>';
};

export const hasViceIcon = (name) => Object.hasOwn(ART.icons, name);

export const viceLogoArt = (art, accent) => art.replaceAll('%1', accent || '#ec4899');

export const viceFavicon = (hex) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">${viceLogoArt(VICE_LOGO.inner, hex)}</svg>`;
