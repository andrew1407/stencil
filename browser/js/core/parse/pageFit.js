// How the image sits on its page (constants.json PAGE_FIT): the orientation each mode forces
// and the pixel→page affine map. Reference + fallback of core/page/pageMetrics pageDimensions
// (fit arg) and pageMapping; the wasm twins are the pageFitDimensions / pageMapping ops.
import { core } from '../abi/stencilCore.js';
import { asciiLower } from './ascii.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };
const { PAGE_SIZES, PAGE_FIT } = constants;

export const PAGE_FIT_MODES = Object.freeze(Object.keys(PAGE_FIT.modes));
export const PAGE_ANCHORS = Object.freeze(Object.keys(PAGE_FIT.anchors));
export const DEFAULT_PAGE_FIT = PAGE_FIT.default;
export const DEFAULT_PAGE_ANCHOR = PAGE_FIT.defaultAnchor;

// The table's spelling of `word` in any case (every surface matches so); `fallback` otherwise.
const spelled = (names, word, fallback) =>
  names.find((n) => asciiLower(n) === asciiLower(word ?? '')) ?? fallback;
export const normalizePageFit = (fit) => spelled(PAGE_FIT_MODES, fit, DEFAULT_PAGE_FIT);
export const normalizePageAnchor = (a) => spelled(PAGE_ANCHORS, a, DEFAULT_PAGE_ANCHOR);
// Per mode: the orientation it forces ('' = the image's own) and whether it keeps the aspect.
const FIT_RULES = Object.freeze({
  crop: { orientation: '', keepsAspect: false },
  fitPortrait: { orientation: 'portrait', keepsAspect: false },
  fitLandscape: { orientation: 'landscape', keepsAspect: false },
  placePortrait: { orientation: 'portrait', keepsAspect: true },
  placeLandscape: { orientation: 'landscape', keepsAspect: true },
});
const ORIENT = Object.freeze({
  portrait: (lo, hi) => ({ width: lo, height: hi }),
  landscape: (lo, hi) => ({ width: hi, height: lo }),
});

export const isPlaceFit = (fit) => FIT_RULES[normalizePageFit(fit)].keepsAspect;

export const pageFitDimensionsJs = (name, cw, ch, customW, customH, fit) => {
  const ps = name === 'custom' ? { width: customW, height: customH }
    : { ...(PAGE_SIZES[name] || { width: 0, height: 0 }) };
  const lo = Math.min(ps.width, ps.height), hi = Math.max(ps.width, ps.height);
  const forced = ORIENT[FIT_RULES[normalizePageFit(fit)].orientation];
  if (forced) return forced(lo, hi);
  if (name !== 'custom' && cw > ch) return { width: ps.height, height: ps.width };
  return ps;
};
export const pageFitDimensions = core.bind('pageFitDimensions', pageFitDimensionsJs);

// page = (ox + sx·px, oy + sy·py) in cm, origin at the page's top-left.
export const pageMappingJs = (dims, cw, ch, fit, anchor) => {
  if (!(cw > 0) || !(ch > 0)) return { sx: 0, sy: 0, ox: 0, oy: 0 };
  const sx = dims.width / cw, sy = dims.height / ch;
  if (!isPlaceFit(fit)) return { sx, sy, ox: 0, oy: 0 };
  const [ax, ay] = PAGE_FIT.anchors[normalizePageAnchor(anchor)];
  const s = Math.min(sx, sy);
  return { sx: s, sy: s, ox: (dims.width - cw * s) * ax, oy: (dims.height - ch * s) * ay };
};
export const pageMapping = core.bind('pageMapping', pageMappingJs);
