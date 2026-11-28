// A toolbar control's on-screen stand-in: in fullscreen the live toolbar is hidden and the strip's copy
// (clones.js) is what the pointer reaches, so a popover or a list it opens is placed against the copy,
// and the copy hands the live control the gestures that open them. Desktop: its strip is the real toolbar.

const STRIP = '#fs-controls-panel .controls';
const LIVE = '#controls-body .controls';

const onScreen = (el) => {
  const r = el?.getBoundingClientRect?.();
  return !!r && (r.width > 0 || r.height > 0);
};

// The child-index path from `root` down to `el`; null when `el` is not under it.
export const pathIn = (root, el) => {
  const path = [];
  for (let n = el; n !== root; n = n.parentElement) {
    const up = n?.parentElement;
    if (!up) return null;
    path.unshift([...up.children].indexOf(n));
  }
  return path;
};
export const follow = (root, path) => (path ? path.reduce((n, i) => n?.children?.[i] ?? null, root) : null);

// The copy standing in for `el` while `el` measures nothing; `el` itself when it is on screen or has no shown copy.
export const onScreenTwin = (el) => {
  if (!el || onScreen(el) || typeof document === 'undefined') return el;
  const strip = document.querySelector?.(STRIP);
  const live = document.querySelector?.(LIVE);
  if (!strip || !live?.contains?.(el)) return el;
  const twin = (el.id && strip.querySelector(`[id="${el.id}"]`)) || follow(strip, pathIn(live, el));
  return twin && onScreen(twin) ? twin : el;
};

// The live icon's popover gestures (tip/popover.js) answered on its copy: a double-click, a right-click,
// a long press and an Alt glide open the mini window; the plain click already relays (clones.js).
export const relayPopoverGestures = (copy, live) => {
  const g = live?.__stencilGestures;
  if (!g || !copy) return;
  const on = () => !live.disabled;
  copy.addEventListener('dblclick', (e) => { e.preventDefault(); if (on()) g.dblclick(); });
  copy.addEventListener('contextmenu', (e) => { e.preventDefault(); if (on()) g.contextmenu(); });
  copy.addEventListener('pointerdown', (e) => { if (on()) g.pressStart({ x: e.clientX, y: e.clientY, touch: e.pointerType !== 'mouse' }); });
  copy.addEventListener('pointermove', (e) => g.pressMove({ x: e.clientX, y: e.clientY }));
  copy.addEventListener('pointerup', () => g.pressEnd());
  copy.addEventListener('pointercancel', () => g.pressEnd());
  copy.addEventListener('mouseenter', (e) => { if (e.altKey && on()) g.altHover(); });
};

// A copied dropdown face (control/customSelectFace.js) has no id: its press opens the live list, placed at the copy.
// The list's outside-press close runs first on the copy, so a press on an open face only closes it.
export const relayDropdowns = (copyRoot, liveRoot) => {
  for (const face of copyRoot.querySelectorAll?.('.accent-dd-trigger') ?? []) {
    const live = follow(liveRoot, pathIn(copyRoot, face));
    if (!live) continue;
    let wasOpen = false;
    face.addEventListener('pointerdown', () => { wasOpen = live.getAttribute('aria-expanded') === 'true'; });
    face.addEventListener('click', (e) => {
      e.preventDefault();
      if (!wasOpen) live.click();
      wasOpen = false;
    });
  }
};
