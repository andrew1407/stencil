// A drawn pointer for clips: a screencast or a debugger-attached app paints no cursor, so the
// page under the camera gets an arrow that follows mouse, drag and touch input, a ring on each
// press or tap and a fingertip for touch. Installed on every document a context loads, or on a live page.

const SHADOW = 'filter:drop-shadow(0 1px 1.5px rgba(0,0,0,.45))';
const INK = { fill: '#ffffff', stroke: '#111111', 'stroke-linejoin': 'round' };
// [tag, attributes, ...children]: built with createElementNS, which a page's Trusted Types never refuse.
// The arrow, its tip on the hotspot; and a closed hand, its middle on the hotspot so it covers what it carries,
// shown while the page's own cursor is grab / grabbing (a drag the app runs), as the OS swaps the arrow for it.
const ARROW = ['svg', { width: 22, height: 30, style: `position:absolute;left:-2px;top:-2px;overflow:visible;${SHADOW}` },
  ['path', { ...INK, 'stroke-width': 1.6, d: 'M2 2 L2 24 L8 18.5 L12 27.5 L15.5 26 L11.6 17.2 L19.5 17.2 Z' }]];
const HAND = ['svg', { width: 26, height: 26, viewBox: '0 0 24 24',
  style: `position:absolute;left:-13px;top:-13px;overflow:visible;display:none;${SHADOW}` },
['g', { ...INK, 'stroke-width': 1.4 }, ['ellipse', { cx: 5, cy: 15, rx: 2, ry: 2.6 }],
  ...[[7.6, 9, 2.2], [11.1, 8.4, 2.2], [14.6, 8.6, 2.2], [18, 9.6, 2.1]].map(([cx, cy, r]) => ['circle', { cx, cy, r }])],
['rect', { x: 5.4, y: 9, width: 14.7, height: 12, rx: 4, fill: '#ffffff' }],
['path', { d: 'M5.4 9V15Q5.4 21 11 21H14.5Q20.1 21 20.1 15V9.6', fill: 'none', stroke: '#111111', 'stroke-width': 1.4 }],
['path', { d: 'M9.35 9.4V11.6M12.85 9.2V11.4M16.3 9.6V11.8', stroke: '#111111', 'stroke-width': 1, 'stroke-linecap': 'round' }]];

// Runs IN the page; everything it needs is inside it or in the shapes above, passed in.
const install = ({ arrowTree, handTree }) => {
  if (window.__docsPointer) return;
  const host = document.createElement('div');
  host.style.cssText = 'position:fixed;left:0;top:0;width:0;height:0;z-index:2147483647;pointer-events:none;display:none';
  const build = ([tag, attrs, ...kids]) => {
    const el = document.createElementNS('http://www.w3.org/2000/svg', tag);
    for (const [k, v] of Object.entries(attrs)) el.setAttribute(k, String(v));
    el.append(...kids.map(build));
    return el;
  };
  const [arrow, hand] = [build(arrowTree), build(handTree)];
  const tip = document.createElement('div');
  tip.style.cssText = 'position:absolute;left:-17px;top:-17px;width:34px;height:34px;border-radius:50%;'
    + 'background:rgba(255,255,255,.38);border:2px solid rgba(255,255,255,.92);box-shadow:0 0 0 1px rgba(0,0,0,.35);display:none';
  // A drag's image rides under the arrow, its grab point on the hotspot, as the OS draws it.
  const carried = document.createElement('img');
  carried.style.cssText = 'position:absolute;display:none;pointer-events:none';
  host.append(carried, arrow, hand, tip);
  const root = () => document.body || document.documentElement;
  // Kept the body's last child, so an overlay mounted after it never covers the pointer.
  const mount = () => { if (host !== root().lastElementChild) root().append(host); };
  if (document.body) mount(); else addEventListener('DOMContentLoaded', mount, { once: true });

  let pinned = false;
  let grabbing = false;   // the page's own cursor is a grabbing hand: the hand is drawn, not the arrow
  const place = (x, y, touch = false) => {
    if (pinned) return;
    mount();
    arrow.style.display = touch || grabbing ? 'none' : '';
    hand.style.display = !touch && grabbing ? '' : 'none';
    tip.style.display = touch ? 'block' : 'none';
    host.style.display = 'block';
    host.style.transform = `translate(${x}px, ${y}px)`;
  };
  // A press shows as a ring that grows and fades from the hotspot.
  const ring = (x, y) => {
    const r = document.createElement('div');
    r.style.cssText = `position:fixed;left:${x - 15}px;top:${y - 15}px;width:30px;height:30px;border-radius:50%;`
      + 'border:2px solid rgba(255,255,255,.95);box-shadow:0 0 0 1px rgba(0,0,0,.4);z-index:2147483646;pointer-events:none';
    root().append(r);
    r.animate([{ transform: 'scale(.35)', opacity: 1 }, { transform: 'scale(1.25)', opacity: 0 }],
      { duration: 420, easing: 'ease-out' }).onfinish = () => r.remove();
  };
  // A clip that starts on a touch screen hides the arrow a setup click left behind.
  window.__docsPointer = {
    hide: () => { pinned = false; host.style.display = 'none'; },
    // A still's pointer: held at (x, y) until hide(), whatever moves the page sees meanwhile.
    pin: (x, y) => { pinned = false; place(x, y); pinned = true; },
    // `src` (null drops it) is drawn `width` CSS px wide, grabbed at (dx, dy) of its own box.
    carry: (src, dx = 0, dy = 0, width = 0) => {
      carried.style.display = src ? 'block' : 'none';
      if (!src) return;
      carried.src = src;
      Object.assign(carried.style, { left: `${-dx}px`, top: `${-dy}px`, width: `${width}px` });
    },
  };
  const on = (type, fn) => addEventListener(type, fn, { capture: true, passive: true });
  // A page a finger has touched is a phone: the mouse events a tap synthesizes draw no arrow.
  let touched = false;
  // A drag's grabbing cursor is set by the move that starts it and cleared by the release, so the
  // page's cursor under the pointer is read once the page has handled the event.
  const reshape = (e) => setTimeout(() => {
    const was = grabbing, under = document.elementFromPoint(e.clientX, e.clientY) ?? e.target;
    grabbing = under instanceof Element && /^(grab|grabbing)$/.test(getComputedStyle(under).cursor);
    if (grabbing !== was && !touched) place(e.clientX, e.clientY);
  }, 0);
  on('mousemove', (e) => { if (!touched) place(e.clientX, e.clientY); reshape(e); });
  on('pointerup', reshape);
  on('pointermove', (e) => { if (e.pointerType === 'touch' || !touched) place(e.clientX, e.clientY, e.pointerType === 'touch'); });
  on('dragover', (e) => place(e.clientX, e.clientY));
  on('pointerdown', (e) => { if (e.pointerType !== 'touch' && !touched) ring(e.clientX, e.clientY); });
  on('touchstart', (e) => {
    touched = true;
    const t = e.touches[0];
    if (t) { place(t.clientX, t.clientY, true); ring(t.clientX, t.clientY); }
  });
  on('touchmove', (e) => { const t = e.touches[0]; if (t) place(t.clientX, t.clientY, true); });
  on('touchend', () => { host.style.display = 'none'; });
};

const SHAPES = Object.freeze({ arrowTree: ARROW, handTree: HAND });

// Every document the context (or page) loads from now on.
export const pointerOnLoad = (target) => target.addInitScript(install, SHAPES);

// A page that is already open, such as a debugger-attached app.
export const pointerOnPage = (page) => page.evaluate(install, SHAPES);
