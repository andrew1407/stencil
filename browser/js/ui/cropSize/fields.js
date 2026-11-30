// The crop's W × H read-out as two editable fields: a committed width drives the height by the
// page aspect (and back), each clamped to [1, the biggest box that fits the picture].
// Desktop twin: CropDialog's sizeW/sizeH spin boxes; extension port: src/lib/image/cropSizeFields.js.
import { cropSizeLimits, sizeCropSide } from '../../core/parse/cropSize.js';

/**
 * @param {object} args - `width`/`height` the two `<input type="number">`s, `read()` → {rect,
 *   aspect, iw, ih} now, `apply(rect)` stores and draws a typed size.
 */
export const wireCropSizeFields = ({ width, height, read, apply }) => {
  let syncing = false;   // our own write-back, not a typed commit
  const write = (el, text) => {
    if (el.value === text) return;
    el.value = text;
    syncing = true;
    try { el.dispatchEvent(new Event('change')); } finally { syncing = false; }
  };
  const render = () => {
    const { rect, aspect, iw, ih } = read();
    const max = cropSizeLimits(aspect, iw, ih);
    width.max = String(Math.max(1, Math.round(max.width)));
    height.max = String(Math.max(1, Math.round(max.height)));
    // The change re-baselines the enhanced field (numericInput.js), so Escape and "* 2" start here.
    write(width, String(Math.round(rect.width)));
    write(height, String(Math.round(rect.height)));
  };

  const onCommit = (side, el) => () => {
    if (syncing) return;
    const value = Number(el.value);
    if (!Number.isFinite(value) || el.value.trim() === '') { render(); return; }
    const { rect, aspect, iw, ih } = read();
    apply(sizeCropSide(rect, side, value, aspect, iw, ih));
    render();
  };
  const onWidth = onCommit('width', width);
  const onHeight = onCommit('height', height);
  width.addEventListener('change', onWidth);
  height.addEventListener('change', onHeight);

  const dispose = () => {
    width.removeEventListener('change', onWidth);
    height.removeEventListener('change', onHeight);
  };
  return { render, dispose };
};
