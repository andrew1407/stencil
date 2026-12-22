import { isTypingTarget } from '../../../utils.js';
import { selectedIndices } from '../../../core/line/selection.js';
import { rotateSelectedLine, rotateSelectionAbout, nudgeSelected } from '../../../core/draw/transformOps.js';
import { canvasCoords } from '../../../core/pointer/canvasCoords.js';
import { TILT_STEP_DEG } from '../../../core/image/turn.js';
// Alt+R + ←/→ turns the selection (← CCW, → CW) 3°/press about its centre; Alt+T + ←/→ about the
// cursor, stopped at the image edge — with no selection, Alt+T tilts the picture there instead.
const arrowTurn = (app, e, rHeld, tHeld) => {
  if (!e.altKey || !(rHeld || tHeld) || (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight')) return false;
  if (app.compareReadOnly()) return false;
  const lines = selectedIndices(app).length > 0;
  if (!lines && !(tHeld && app.image)) return false;
  e.preventDefault();
  const sign = e.key === 'ArrowLeft' ? -1 : 1;
  const atCursor = Number.isFinite(app.lastMouseClientX);
  if (lines && (rHeld || !atCursor)) { rotateSelectedLine(app, sign * (Math.PI / 60)); return true; }
  const at = atCursor ? canvasCoords(app, app.lastMouseClientX, app.lastMouseClientY) : null;
  if (lines) rotateSelectionAbout(app, at.x, at.y, sign * (Math.PI / 60));
  else app.imageModel.turnImage(sign * TILT_STEP_DEG, at && { x: at.x, y: at.y }, { burst: true });
  return true;
};

export function wireArrowPan(app) {
  // Alt/Ctrl/Meta are reserved for other chords (Alt+ArrowUp = zoom); opposing arrows cancel.
  const arrowsHeld = new Set();
  let arrowPanRaf = null;
  // Whether R is currently held — the Alt+R+←/→ line-rotate chord.
  let rHeld = false;
  // T for Alt+T+←/→, the turn about the cursor; by code, since Option+T types '†' on a Mac.
  let tHeld = false;
  const ARROW_KEYS = ['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown'];
  const arrowPanTick = () => {
    const vp = document.getElementById('canvas-viewport');
    // Shift only sets the speed: held alone, it keeps no frame loop running.
    if (!vp || !ARROW_KEYS.some((k) => arrowsHeld.has(k))) { arrowPanRaf = null; return; }
    const speed = arrowsHeld.has('Shift') ? 22 : 7;
    let dx = 0;
    let dy = 0;
    if (arrowsHeld.has('ArrowLeft'))  dx -= 1;
    if (arrowsHeld.has('ArrowRight')) dx += 1;
    if (arrowsHeld.has('ArrowUp'))    dy -= 1;
    if (arrowsHeld.has('ArrowDown'))  dy += 1;
    if (dx) vp.scrollLeft += dx * speed;
    if (dy) vp.scrollTop  += dy * speed;
    arrowPanRaf = requestAnimationFrame(arrowPanTick);
  };
  document.addEventListener('keydown', e => {
    if (isTypingTarget(e.target)) return;
    if (e.key === 'r' || e.key === 'R') rHeld = true;  // track the Alt+R+←/→ chord
    if (e.code === 'KeyT') {
      tHeld = true;
      if (e.altKey && (selectedIndices(app).length >= 1 || app.image)) e.preventDefault();
    }
    if (e.key === 'Shift') { arrowsHeld.add('Shift'); return; }
    if (!ARROW_KEYS.includes(e.key)) return;

    if (arrowTurn(app, e, rHeld, tHeld)) return;
    // Don't steal other Alt/Ctrl/Meta+Arrow combos used by other shortcuts (e.g. zoom).
    if (e.ctrlKey || e.altKey || e.metaKey) return;

    // With a line selected, plain arrows NUDGE the selection (1px, Shift = 10px, in image space);
    // with nothing selected they pan. In a compare (read-only) view nudging is off.
    if (selectedIndices(app).length >= 1 && !app.compareReadOnly()) {
      e.preventDefault();
      const step = e.shiftKey ? 10 : 1;
      let dx = 0, dy = 0;
      if (e.key === 'ArrowLeft') dx = -step;
      else if (e.key === 'ArrowRight') dx = step;
      else if (e.key === 'ArrowUp') dy = -step;
      else if (e.key === 'ArrowDown') dy = step;
      nudgeSelected(app, dx, dy);
      return;
    }

    e.preventDefault();
    arrowsHeld.add(e.key);
    arrowPanRaf ??= requestAnimationFrame(arrowPanTick);
  });
  document.addEventListener('keyup', e => {
    if (e.key === 'r' || e.key === 'R') rHeld = false;
    if (e.code === 'KeyT') tHeld = false;
    if (e.key === 'Shift') arrowsHeld.delete('Shift');
    if (ARROW_KEYS.includes(e.key)) arrowsHeld.delete(e.key);
  });
  // Clear held keys if the window loses focus while arrows are held
  window.addEventListener('blur', () => { arrowsHeld.clear(); rHeld = false; tHeld = false; });
}
