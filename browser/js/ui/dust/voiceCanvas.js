// The voice visual's canvas (voiceDust.js): above every layer the mic's tile sits in and punched out under it, or,
// for the orb, under the tile itself in the tile's own row. Placed each frame onto the tile's box plus its margin.
// The canvas must paint ABOVE the wearer's own layer: a z-index one above the highest on the
// wearer's ancestor chain, never below 5.
export const layerAbove = (el, get = (typeof getComputedStyle === 'function' ? getComputedStyle : null)) => {
  let z = 4;
  for (let node = el; node && node.nodeType === 1 && get; node = node.parentElement) {
    const v = parseInt(get(node).zIndex, 10);
    if (Number.isFinite(v) && v > z) z = v;
  }
  return z + 1;
};

export const mountCanvas = (el, behind) => {
  const canvas = document.createElement('canvas');
  canvas.className = 'voice-dust';
  canvas.setAttribute('aria-hidden', 'true');
  canvas.__behind = behind;
  const row = behind ? el.parentElement : null;
  Object.assign(canvas.style, { position: row ? 'absolute' : 'fixed', pointerEvents: 'none', left: '0', top: '0',
    zIndex: row ? '-1' : String(layerAbove(el)) });
  if (row) {
    canvas.__isolation = row.style.isolation;
    row.style.isolation = 'isolate';
    row.insertBefore(canvas, row.firstChild);
  } else document.body.appendChild(canvas);
  canvas.__at = { x: 0, y: 0 };
  return canvas;
};
export const unmountCanvas = (canvas, el) => {
  if (canvas.__behind && canvas.parentElement === el.parentElement) canvas.parentElement.style.isolation = canvas.__isolation ?? '';
  canvas.remove();
};
// Its top-left onto (x, y) in the viewport: a fixed one directly, a row's one by the gap its last place left.
export const placeCanvas = (canvas, x, y) => {
  const at = canvas.__at;
  if (canvas.__behind) {
    const now = canvas.getBoundingClientRect();
    at.x += x - now.left; at.y += y - now.top;
  } else { at.x = x; at.y = y; }
  canvas.style.transform = `translate(${at.x}px, ${at.y}px)`;
};
