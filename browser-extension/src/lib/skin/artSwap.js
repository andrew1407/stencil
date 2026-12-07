// A session skin's glyph swap: every glyph it has art for redrawn in that art, the mark as its 64-grid crest in the
// accent and the crop page's <img> mark as its favicon; off, each glyph takes back what its keeper set aside. Shared by
// lib/retrowave/, lib/vice/, lib/destiny/ and lib/creed/ skin.js, which supply only the art.
import { GLYPHS, glyphKeeper, glyphOf, glyphsAt } from './page.js';

const svgSrc = (svg) => `data:image/svg+xml,${encodeURIComponent(svg)}`;

// `grid` is the icon art's viewBox (null keeps the line-art's); `clear` drops the kept attrs so the art's paint is the
// only one. Returns swap(root, on, accent, selector).
export const artSwap = ({ attrs, flag, has, iconArt, logoArt, favicon, grid = null, clear = false }) => {
  const kept = glyphKeeper(attrs, flag);
  const wear = (el, name, accent) => {
    const isLogo = name === 'logo';
    if (kept.has(el) && !isLogo) return;
    kept.keep(el);
    if (el.tagName.toLowerCase() === 'img') el.setAttribute('src', svgSrc(favicon(accent)));
    else {
      if (clear) for (const a of attrs) el.removeAttribute(a);
      const box = isLogo ? '0 0 64 64' : grid;
      if (box) el.setAttribute('viewBox', box);
      el.innerHTML = isLogo ? logoArt(accent) : iconArt(name);
    }
    el.setAttribute(flag, '');
  };
  return (root, on, accent = null, selector = GLYPHS) => {
    for (const el of glyphsAt(root, selector)) {
      const name = glyphOf(el, has);
      if (!name) continue;
      if (on) wear(el, name, accent); else kept.restore(el);
    }
  };
};
