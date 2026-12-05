// Outlines the one page element whose source matches a hovered list row. Independent of
// lib/highlight/highlight.js (its own attribute + style); the injected function closes over
// nothing but the page kit (content/pageKit/kit.js) loaded ahead of it.
import { listHoverRules } from './color.js';
import { executeWithKit } from '../pageKit/inject.js';

// True when some frame marked the element; false on a restricted page. A falsy
// `source` clears the outline everywhere.
export const highlightSourceOnTab = async (tabId, source, color) => {
  try {
    const results = await executeWithKit({
      target: { tabId, allFrames: true }, func: highlightPageElementForSource,
      args: [source || '', listHoverRules(color || '#7c3aed')],
    });
    return results.some((r) => r && r.result);
  } catch {
    return false;
  }
};

// `css` is lib/highlight/color.js listHoverRules.
const highlightPageElementForSource = (source, css = '') => {
  const STYLE_ID = 'stencil-listhover-style';
  const ATTR = 'data-stencil-listhover';

  document.querySelectorAll('[' + ATTR + ']').forEach((el) => el.removeAttribute(ATTR));
  if (!source) {
    const s = document.getElementById(STYLE_ID);
    if (s) s.remove();
    return false;
  }

  const abs = (raw) => { try { return new URL(raw, location.href).href; } catch { return ''; } };
  const want = abs(source);
  if (!want) return false;

  const { extractCssUrls } = globalThis.__stencilPageKit;
  const bgUrls = (el, pseudo) => extractCssUrls(getComputedStyle(el, pseudo).backgroundImage).map(abs);
  const matches = (el) => {
    if (!el.matches) return false;
    if (el.matches('img')) return abs(el.currentSrc || el.src) === want;
    if (el.matches('image')) return abs(el.getAttribute('href') || el.getAttribute('xlink:href')) === want;
    if (el.matches('video')) return abs(el.currentSrc || el.src) === want || (el.poster && abs(el.poster) === want);
    return bgUrls(el, null).includes(want) || bgUrls(el, '::before').includes(want) || bgUrls(el, '::after').includes(want);
  };

  let target = null;
  for (const el of document.querySelectorAll('img, svg image, video')) {
    if (matches(el)) { target = el; break; }
  }
  if (!target) {
    // Elements judged per hover, as lib/image/scan.js MAX_IMAGES: a huge page costs a bounded walk.
    let budget = 10000;
    for (const el of document.querySelectorAll('*')) {
      if (budget-- <= 0) break;
      if (matches(el)) { target = el; break; }
    }
  }
  if (!target) return false;

  if (!document.getElementById(STYLE_ID)) {
    const style = document.createElement('style');
    style.id = STYLE_ID;
    style.textContent = css;
    (document.head || document.documentElement).appendChild(style);
  }
  target.setAttribute(ATTR, '');
  // Sweeping the list must not thrash the page's scroll position.
  const r = target.getBoundingClientRect();
  const inView = r.bottom > 0 && r.right > 0 && r.top < innerHeight && r.left < innerWidth;
  if (!inView) {
    try { target.scrollIntoView({ block: 'center', inline: 'center', behavior: 'smooth' }); } catch { /* older engine */ }
  }
  return true;
};
