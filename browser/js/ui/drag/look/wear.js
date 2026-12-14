// The ghost wears its source's own face: a skin dresses a control through its place on the page (creed's
// `#controls-body` HUD lens), which a copy on <body> loses, so the computed paint is copied on, node by node.
// The rim and the shadow stay the ghost's (css/animations/icon/drag.css); the desktop's ghost is a grab of the control.
const BOX = ['background-color', 'background-image', 'background-size', 'background-position', 'background-repeat',
  'background-clip', 'box-sizing', 'width', 'height', 'color', 'font-weight',
  ...['top', 'right', 'bottom', 'left'].flatMap((s) => [`border-${s}-color`, `border-${s}-width`, `border-${s}-style`,
    `padding-${s}`]),
  ...['top-left', 'top-right', 'bottom-right', 'bottom-left'].map((c) => `border-${c}-radius`)];
const INK = ['color', 'fill', 'stroke', 'stroke-width', 'filter', 'opacity', 'width', 'height',
  'background-color', 'background-image'];
// A row or a window section is not a control: past this many nodes the copy keeps the clone's own paint.
export const WEAR_MAX_NODES = 64;

const copy = (from, to, props, get) => {
  const cs = get(from);
  if (!cs || !to.style?.setProperty) return;
  for (const p of props) {
    const v = cs.getPropertyValue(p);
    if (v) to.style.setProperty(p, v, 'important');
  }
  to.style.setProperty('transition', 'none', 'important');
};

export const wearSourceLook = (ghost, source, get = globalThis.getComputedStyle) => {
  if (!ghost || !source || typeof get !== 'function') return false;
  const from = [...(source.querySelectorAll?.('*') ?? [])];
  const to = [...(ghost.querySelectorAll?.('*') ?? [])];
  if (from.length !== to.length || from.length > WEAR_MAX_NODES) return false;
  copy(source, ghost, BOX, get);
  from.forEach((n, i) => copy(n, to[i], INK, get));
  return true;
};

// Lifted, the ghost lights: its face takes the accent and its icon burns as a hot core in the accent's glow (user report).
export const LIT = Object.freeze({ facePct: 24, corePct: 35, glowPx: [2, 6] });
const ACCENT = 'var(--drag-accent, var(--accent))';
export const lightGhost = (ghost) => {
  if (!ghost?.style?.setProperty) return false;
  const face = ghost.style.getPropertyValue('background-color') || 'transparent';
  ghost.style.setProperty('background-color', `color-mix(in srgb, ${ACCENT} ${LIT.facePct}%, ${face})`, 'important');
  const core = `color-mix(in srgb, ${ACCENT} ${LIT.corePct}%, white)`;
  const glow = LIT.glowPx.map((px) => `drop-shadow(0 0 ${px}px ${ACCENT})`).join(' ');
  for (const svg of ghost.querySelectorAll?.('svg') ?? []) {
    for (const n of [svg, ...svg.querySelectorAll('*')]) n.style?.setProperty?.('color', core, 'important');
    svg.style?.setProperty?.('filter', glow, 'important');
  }
  return true;
};
