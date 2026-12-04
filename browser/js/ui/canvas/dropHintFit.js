// The drop hint under the canvas shows whole or not at all: past HINT_MAX_LINES lines it folds away rather than
// wrap down the page or shrink past reading (user report); layout/canvas/frame.css plays the fold.
const HINT_MAX_LINES = 2;
export const HINT_UNFIT_CLASS = 'drop-hint-unfit';
export const HINT_PROBE_CLASS = 'drop-hint-probe';   // the unseen copy, which the fold rules leave whole

/** Whether a hint `height` px tall, at `lineHeight` px a line plus `padY` px of padding, runs past the cap. */
export const hintOverflows = (height, lineHeight, padY) =>
  lineHeight > 0 && height - padY > HINT_MAX_LINES * lineHeight + 1;

// Measured on an unseen copy at the hint's own width, so its fold (the class, or no picture open) never skews the
// reading; one line's height is the copy held to one line (a `normal` line height is the font's own).
const measureCopy = (hint, width, win) => {
  const copy = hint.cloneNode(true);
  copy.classList.remove(HINT_UNFIT_CLASS);
  copy.classList.add(HINT_PROBE_CLASS);
  Object.assign(copy.style, { position: 'absolute', visibility: 'hidden', pointerEvents: 'none', left: '0', top: '0',
    width: `${width}px`, maxHeight: 'none', transition: 'none', opacity: '0' });
  copy.setAttribute('aria-hidden', 'true');
  hint.parentElement.appendChild(copy);
  const cs = win.getComputedStyle(copy);
  const padY = (parseFloat(cs.paddingTop) || 0) + (parseFloat(cs.paddingBottom) || 0);
  const height = copy.getBoundingClientRect().height;
  copy.style.whiteSpace = 'nowrap';
  const one = copy.getBoundingClientRect().height;
  copy.remove();
  return { height, one, padY };
};

export function fitDropHint(hint, win = globalThis) {
  if (!hint?.parentElement || typeof win.ResizeObserver !== 'function') return () => {};
  const host = hint.parentElement;
  // What the wrap depends on: the fold's own height change resizes the host without moving any of it.
  let seen = null;
  const measure = () => {
    const width = hint.getBoundingClientRect().width;
    if (!(width > 0)) return;
    const skin = hint.ownerDocument?.documentElement?.getAttribute?.('data-skin') ?? '';
    const key = `${width}|${win.getComputedStyle(hint).font}|${skin}|${hint.textContent}`;
    if (key === seen) return;
    seen = key;
    const { height, one, padY } = measureCopy(hint, width, win);
    hint.classList.toggle(HINT_UNFIT_CLASS, hintOverflows(height, one - padY, padY));
  };
  const watch = new win.ResizeObserver(measure);
  watch.observe(host);
  measure();
  return () => watch.disconnect();
}
