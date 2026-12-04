// The console prompt's block caret, drawn as an element under a skin: Chrome's own caret-shape: block is
// clipped at the field's left edge and drawn as a half-moon in an empty field (user report). One solid cell at
// the insertion point, the letter under it reprinted in the screen's colour. Desktop twin: ConsoleWindowInput.cpp paintBlockCaret.

/** The cell's left edge and width, in px from the field's text start: `widthOf` measures a run of text. */
export const caretCell = (value, at, widthOf, spacing = 0) => {
  const pos = Math.max(0, Math.min(at ?? value.length, value.length));
  const under = value[pos];
  const cell = under && under !== ' ' ? under : '0';   // an empty cell is a digit wide, as a terminal's is
  return { x: widthOf(value.slice(0, pos)) + spacing * pos, w: widthOf(cell) + spacing, under: under ?? '' };
};

const MOVES = ['input', 'keydown', 'keyup', 'mouseup', 'select', 'scroll', 'focus', 'blur'];
const SKIN_STAMP = 'data-skin';

/** Keeps `caret` on `input`'s insertion point; the returned function removes every listener. */
export const attachBlockCaret = (input, caret, doc = input.ownerDocument) => {
  const ctx = doc.createElement('canvas').getContext('2d');
  let frame = 0;
  let font = null, tracking = null;
  const root = doc.documentElement;
  const place = () => {
    frame = 0;
    // Shown under a skin only (components/console/window.css): unskinned, the field keeps its own bar.
    if (!root?.hasAttribute?.(SKIN_STAMP)) { caret.hidden = true; return; }
    const cs = getComputedStyle(input);
    if (ctx) ctx.font = cs.font;
    const widthOf = (s) => (ctx ? ctx.measureText(s).width : s.length * 8);
    const spacing = parseFloat(cs.letterSpacing) || 0;
    const shown = input.value || input.placeholder || '';   // empty, the cell sits on the hint's first letter
    const { x, w, under } = caretCell(shown, input.value ? input.selectionStart : 0, widthOf, spacing);
    const h = parseFloat(cs.fontSize) * 1.25;
    const left = input.offsetLeft + (parseFloat(cs.paddingLeft) || 0) + x - input.scrollLeft;
    caret.style.transform = `translate(${left}px, ${input.offsetTop + (input.offsetHeight - h) / 2}px)`;
    caret.style.width = `${w}px`;
    caret.style.height = `${h}px`;
    if (font !== cs.font) caret.style.font = font = cs.font;
    caret.style.lineHeight = `${h}px`;   // after `font`, whose shorthand resets it
    if (tracking !== cs.letterSpacing) caret.style.letterSpacing = tracking = cs.letterSpacing;
    caret.textContent = under;
    caret.hidden = doc.activeElement !== input;
    caret.classList.remove('is-blinking');
    void caret.offsetWidth;   // restart the blink: a moved caret shows solid first
    caret.classList.add('is-blinking');
  };
  const schedule = () => { if (!frame) frame = requestAnimationFrame(place); };
  for (const type of MOVES) input.addEventListener(type, schedule);
  const skinWatch = root && typeof MutationObserver === 'function' ? new MutationObserver(schedule) : null;
  skinWatch?.observe(root, { attributes: true, attributeFilter: [SKIN_STAMP] });
  schedule();
  return () => {
    for (const type of MOVES) input.removeEventListener(type, schedule);
    skinWatch?.disconnect();
    if (frame) cancelAnimationFrame(frame);
    caret.hidden = true;
  };
};
