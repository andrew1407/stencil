import { getSettings } from '../stencil.js';

// Mirrors the accent list in lib/accent/accent.js — keep in sync (tests/lib/accent/accent.test.js pins it).
export const ACCENT_HEX = Object.freeze({
  violet: '#7c3aed', burgundy: '#660033', pink: '#ec4899', crimson: '#be123c',
  maroon: '#550000', orange: '#ea580c', brown: '#a87c50', yellow: '#eab308',
  grass: '#16a34a', green: '#047857', turquoise: '#40e0d0', aqua: '#0891b2',
  sky: '#0ea5e9', bluegray: '#7394b3', grey: '#64748b', blue: '#2563eb',
});
export const DEFAULT_HL = ACCENT_HEX.violet;
// Same string as the localStorage key in lib/accent/accent.js.
export const ACCENT_STORAGE_KEY = 'stencil_accent';

// 'theme' (or empty) → the accent's hex; otherwise the setting IS the hex.
export const resolveHighlightColor = (setting, accentKey) =>
  (!setting || setting === 'theme') ? (ACCENT_HEX[accentKey] || DEFAULT_HL) : setting;

// Pass an already-loaded `settings` to skip the chrome.storage read.
export const highlightColorValue = async (settings) => {
  const { highlightColor } = settings || await getSettings();
  let accentKey = 'violet';
  try { accentKey = window.StencilAccent.get(); } catch { /* default */ }
  return resolveHighlightColor(highlightColor, accentKey);
};

// The highlight's outline, and a hover ring and glow lifted 28% toward white from the same colour.
// content/pageApiHighlight.js builds the same rules in the MAIN world.
const toRgb = (hex) => {
  let h = String(hex || '').trim().replace('#', '');
  if (h.length === 3) h = h[0] + h[0] + h[1] + h[1] + h[2] + h[2];
  const n = parseInt(h, 16);
  return Number.isFinite(n) && h.length === 6 ? { r: (n >> 16) & 255, g: (n >> 8) & 255, b: n & 255 } : { r: 124, g: 58, b: 237 };
};
export const hexToRgb = toRgb;

export const highlightRules = (color = DEFAULT_HL) => {
  const ATTR = 'data-stencil-hl', HOVER = 'data-stencil-hl-hover';
  const { r, g, b } = toRgb(color);
  const lift = (v) => Math.round(v + (255 - v) * 0.28);
  const hover = `rgb(${lift(r)},${lift(g)},${lift(b)})`;
  const glow = `rgba(${lift(r)},${lift(g)},${lift(b)},.45)`;
  // Transitions on !important rules still animate, so the ring eases without a keyframe
  // running on hundreds of marked elements at once.
  return '[' + ATTR + ']{outline:2px solid ' + color + ' !important;outline-offset:-2px !important;' +
    'transition:outline-color .16s ease,outline-offset .16s ease,box-shadow .18s ease !important;}' +
    '[' + HOVER + ']{outline:3px solid ' + hover + ' !important;outline-offset:-3px !important;' +
    'box-shadow:0 0 0 3px ' + glow + ' !important;}';
};

export const listHoverRules = (color = DEFAULT_HL) => {
  const ATTR = 'data-stencil-listhover';
  const { r, g, b } = toRgb(color);
  return '@keyframes stencil-listhover-pulse{0%{box-shadow:0 0 0 0 rgba(' + r + ',' + g + ',' + b + ',.9),0 0 0 0 rgba(' + r + ',' + g + ',' + b + ',.35);}'
    + '100%{box-shadow:0 0 0 4px rgba(' + r + ',' + g + ',' + b + ',.85),0 0 22px 10px rgba(' + r + ',' + g + ',' + b + ',.35);}}'
    + '[' + ATTR + ']{outline:4px solid ' + color + ' !important;outline-offset:2px !important;'
    + 'box-shadow:0 0 0 4px rgba(' + r + ',' + g + ',' + b + ',.85),0 0 22px 10px rgba(' + r + ',' + g + ',' + b + ',.35) !important;'
    + 'animation:stencil-listhover-pulse .22s ease-out !important;'
    + 'transition:outline-color .12s ease,box-shadow .12s ease !important;}';
};
