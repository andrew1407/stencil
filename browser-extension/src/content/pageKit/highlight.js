// The page highlight (lib/highlight/highlight.js toggleStencilHighlight runs it): outlines every
// grabbable element; off, or a re-run, tears down. Teardown is a DOM event, so the page API's
// MAIN-world highlight (content/pageApiHighlight.js) hears it too. `css` is lib/highlight/color.js
// highlightRules. Loaded after kit.js; classic script.
pageKitHighlight: {
  const K = globalThis.__stencilPageKit;
  if (!K) break pageKitHighlight;
  const STYLE_ID = 'stencil-hl-style';
  const ATTR = 'data-stencil-hl';          // statically marked, Stencil-grabbable
  const HOVER = 'data-stencil-hl-hover';   // the one currently under the cursor
  const TEARDOWN = 'stencil-hl-teardown';
  // Elements judged per pass: lib/image/scan.js MAX_IMAGES, so a huge page costs a bounded walk.
  const MAX_ELEMENTS = 10000;
  // Literal lib/messages.js MSG.HL_HOVER — page code cannot import.
  const HL_HOVER = 'stencil-hl-hover';
  const PSEUDOS = [null, '::before', '::after'];

  const hasBgImage = (el) => PSEUDOS.some((pseudo) => K.extractCssUrls(getComputedStyle(el, pseudo).backgroundImage).length > 0);
  const isImageEl = (el) => !!(el.matches && (el.matches('img') || el.matches('image') || el.matches('video')));

  // Mirrors lib/image/model.js sourceOf and the scanner, so the panel can find the row.
  const absUrl = (raw) => { try { return new URL(raw, location.href).href; } catch { return ''; } };
  const sourceOfEl = (el) => {
    if (!el) return '';
    if (el.matches && (el.matches('img') || el.matches('video'))) return absUrl(el.currentSrc || el.src);
    if (el.matches && el.matches('image')) return absUrl(el.getAttribute('href') || el.getAttribute('xlink:href'));
    for (const pseudo of PSEUDOS) {
      const u = K.extractCssUrls(getComputedStyle(el, pseudo).backgroundImage)[0];
      if (u) return absUrl(u);
    }
    return '';
  };
  const reportHover = (el) => {
    try { chrome.runtime.sendMessage({ type: HL_HOVER, source: sourceOfEl(el) }, () => void chrome.runtime.lastError); }
    catch { /* no extension messaging in this context */ }
  };
  // A page-sized background is not a hover target: "whitespace" is usually body's background.
  const pageSizedBg = (el) => {
    if (isImageEl(el)) return false;
    if (el === document.documentElement || el === document.body) return true;
    const r = el.getBoundingClientRect();
    return r.width * r.height >= 0.8 * window.innerWidth * window.innerHeight;
  };

  // Three computed styles per element are the cost, so each verdict is kept until the element changes.
  const marker = () => {
    const verdicts = new WeakMap();
    const m = { budget: MAX_ELEMENTS };
    m.grabbable = (el) => {
      if (el.nodeType !== 1) return false;
      let v = verdicts.get(el);
      if (v === undefined) { v = isImageEl(el) || hasBgImage(el); verdicts.set(el, v); }
      return v;
    };
    m.forget = (el) => verdicts.delete(el);
    m.markWithin = (root) => {
      if (!root || root.nodeType !== 1 || m.budget <= 0) return;
      m.budget--;
      if (m.grabbable(root)) root.setAttribute(ATTR, '');
      if (!root.querySelectorAll) return;
      for (const el of root.querySelectorAll('*')) {
        if (m.budget-- <= 0) return;
        if (!el.hasAttribute(ATTR) && m.grabbable(el)) el.setAttribute(ATTR, '');
      }
    };
    return m;
  };

  // Lazy images and SPA routes add nodes later; a class change can add or remove a background.
  // Mutations are batched to one pass per frame, each pass under its own budget.
  const watchMutations = (m) => {
    const added = new Set(), changed = new Set();
    const raf = typeof requestAnimationFrame === 'function';
    const nextFrame = raf ? requestAnimationFrame : (fn) => setTimeout(fn, 16);
    let frame = 0;
    const flush = () => {
      frame = 0; m.budget = MAX_ELEMENTS;
      for (const el of changed) {
        if (m.budget-- <= 0) break;
        m.forget(el);
        if (m.grabbable(el)) el.setAttribute(ATTR, '');
        else el.removeAttribute(ATTR);
      }
      for (const root of added) m.markWithin(root);
      added.clear(); changed.clear();
    };
    const observer = new MutationObserver((mutations) => {
      for (const mu of mutations) {
        if (mu.type === 'childList') mu.addedNodes.forEach((n) => { if (n.nodeType === 1) added.add(n); });
        else if (mu.type === 'attributes' && mu.target.nodeType === 1 && mu.target.id !== STYLE_ID) changed.add(mu.target);
      }
      if (!frame && (added.size || changed.size)) frame = nextFrame(flush) || 1;
    });
    observer.observe(document.documentElement, {
      childList: true, subtree: true, attributes: true, attributeFilter: ['style', 'class', 'src', 'srcset']
    });
    return () => {
      observer.disconnect();
      if (frame) (raf ? cancelAnimationFrame : clearTimeout)(frame);
    };
  };

  K.toggleHighlight = (on, css = '') => {
    document.dispatchEvent(new CustomEvent(TEARDOWN));
    document.querySelectorAll('[' + ATTR + ']').forEach(el => el.removeAttribute(ATTR));
    document.querySelectorAll('[' + HOVER + ']').forEach(el => el.removeAttribute(HOVER));
    const prevStyle = document.getElementById(STYLE_ID);
    if (prevStyle) prevStyle.remove();
    if (!on) return 0;

    const m = marker();
    m.markWithin(document.body || document.documentElement);
    const style = document.createElement('style');
    style.id = STYLE_ID;
    style.textContent = css;
    (document.head || document.documentElement).appendChild(style);

    let current = null;
    const grabbableAt = (start) => {
      for (let n = start; n && n.nodeType === 1; n = n.parentElement) if (m.grabbable(n)) return n;
      return null;
    };
    const onOver = (e) => {
      const found = grabbableAt(e.target);
      const target = found && pageSizedBg(found) ? null : found;
      if (target === current) return;
      if (current) current.removeAttribute(HOVER);
      current = target;
      if (current) current.setAttribute(HOVER, '');
      reportHover(current);
    };
    document.addEventListener('mouseover', onOver, true);
    const stopWatching = watchMutations(m);
    const cleanup = () => {
      document.removeEventListener(TEARDOWN, cleanup);
      document.removeEventListener('mouseover', onOver, true);
      stopWatching();
      if (current) current.removeAttribute(HOVER);
      current = null;
      reportHover(null);
    };
    document.addEventListener(TEARDOWN, cleanup);
    return document.querySelectorAll('[' + ATTR + ']').length;
  };
}
