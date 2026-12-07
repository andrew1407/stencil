// The feelstencil skin's table (config/feelstencil.json) and the pure rules over it: the tile colour a pick lays every
// button in, the picture's tiles placed on a w×h image, and STENCIL LIVE's lines over the glyphs of webcore.json.
// DOM-free; the browser's alone.
import FEELSTENCIL_DATA from '../../../../common/config/feelstencil.json' with { type: 'json' };
import { WEBCORE } from '../webcore/rules.js';
import { round2, wordLinesOf } from '../skin/rules.js';
import { relativeLuminance, ON_ACCENT_DARK } from '../../core/settings/accents.js';

export const FEELSTENCIL = FEELSTENCIL_DATA;
export const SKIN_NAME = 'feelstencil';
export const OFF_TOAST = FEELSTENCIL.strings.off;
export const PROJECT_NAME = FEELSTENCIL.strings.project;
export const IMAGE_NAME = FEELSTENCIL.strings.imageName;
export const DEFAULT_TILE = '#16a34a';

// The colour every tile is laid in: the accent's own, lower-cased; null for junk (the page's --accent then).
export const tileHex = (hex) => {
  const s = String(hex ?? '').trim();
  return /^#[0-9a-f]{6}$/i.test(s) ? s.toLowerCase() : null;
};

// The type and pictograms on a tile: white, the dashboard's own, until white falls under this WCAG contrast on it
// (white, pale yellow, lime), then the page's dark ink.
export const MIN_WHITE_CONTRAST = 2.2;
export const tileInk = (hex) => {
  const l = relativeLuminance(tileHex(hex) ?? DEFAULT_TILE);
  return 1.05 / (l + 0.05) < MIN_WHITE_CONTRAST ? ON_ACCENT_DARK : '#ffffff';
};

// The picture's tiles in px on a w×h image: { x, y, w, h, label, dark, focus }.
export const tileRects = (w, h, tiles = FEELSTENCIL.image.tiles) => tiles.map((t) => {
  const [x, y, tw, th] = t.rect;
  return { x: round2(x * w), y: round2(y * h), w: round2(tw * w), h: round2(th * h),
    label: t.label ?? '', dark: !!t.dark, focus: !!t.focus };
});

// STENCIL over LIVE as closed, locked, filled lines inside the picture's panel: webcore's glyphs and the word's own on
// the same grid, every line centred across at one cell size.
const GLYPHS = { ...WEBCORE.word.glyphs, ...FEELSTENCIL.word.glyphs };
export const wordLines = (w, h) => {
  const { lines, cellShare, ...style } = FEELSTENCIL.word;
  const [gw] = WEBCORE.word.grid, gap = WEBCORE.word.gapCells;
  return lines.flatMap(({ text, centerYShare }) => {
    const widthShare = (text.length * gw + (text.length - 1) * gap) * cellShare;
    return wordLinesOf(w, h, { ...WEBCORE.word, text, glyphs: GLYPHS }, { ...style, widthShare, centerYShare });
  });
};
